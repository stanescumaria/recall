/* src/ai_import.c — partea comună a importului cu AI (nu depinde de furnizor).
 *
 * Aici: citim .env, pregătim promptul, alegem furnizorul, curățăm răspunsul,
 * îl verificăm cu json_validator și salvăm lecția. Cererea HTTP propriu-zisă
 * stă în fișierul furnizorului (ai_gemini.c; mai târziu ai_claude.c).
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cJSON.h"
#include "ai_import.h"
#include "json_validator.h"
#include "models.h"
#include "storage.h"

/* ---------- lista furnizorilor ---------- */

typedef struct {
    const char     *nume;              /* valoarea din AI_PROVIDER */
    const char     *variabila_cheie;   /* unde e cheia în .env */
    FunctieFurnizor trimite;
} Furnizor;

static const Furnizor FURNIZORI[] = {
    { "gemini", "GEMINI_API_KEY", gemini_trimite },
    /* Mai târziu: { "claude", "ANTHROPIC_API_KEY", claude_trimite }, */
};
#define NR_FURNIZORI ((int)(sizeof FURNIZORI / sizeof FURNIZORI[0]))

static const Furnizor *gaseste_furnizor(const char *nume)
{
    for (int i = 0; i < NR_FURNIZORI; i++)
        if (strcmp(FURNIZORI[i].nume, nume) == 0) return &FURNIZORI[i];
    return NULL;
}

/* ---------- ajutoare ---------- */

/* Suprascrie un text cu zerouri înainte de free (pentru texte cu cheia). */
static void elibereaza_secret(char *s)
{
    if (s == NULL) return;
    memset(s, 0, strlen(s));
    free(s);
}

static int model_valid(const char *m)
{
    if (m[0] == '\0') return 0;
    for (const char *p = m; *p != '\0'; p++)
        if (!isalnum((unsigned char)*p) && *p != '.' && *p != '-' && *p != '_')
            return 0;
    return 1;
}

static int scrie_fisier(const char *cale, const char *text)
{
    FILE *f = fopen(cale, "wb");
    if (f == NULL) return -1;
    size_t l = strlen(text);
    size_t scris = fwrite(text, 1, l, f);
    return (fclose(f) == 0 && scris == l) ? 0 : -1;
}

/* ---------- .env ---------- */

int ai_env_valoare(const char *text_env, const char *nume, char *rez, size_t n_rez)
{
    if (text_env == NULL || nume == NULL || rez == NULL || n_rez == 0) return -1;
    size_t lung_nume = strlen(nume);

    const char *linie = text_env;
    while (*linie != '\0') {
        const char *p = linie;
        const char *sfarsit = strchr(linie, '\n');
        if (sfarsit == NULL) sfarsit = linie + strlen(linie);
        linie = (*sfarsit == '\n') ? sfarsit + 1 : sfarsit;   /* următoarea linie */

        while (p < sfarsit && (*p == ' ' || *p == '\t')) p++;
        if (sfarsit - p >= 7 && strncmp(p, "export ", 7) == 0) p += 7;
        if (p >= sfarsit || *p == '#') continue;              /* goală sau comentariu */
        if ((size_t)(sfarsit - p) <= lung_nume || strncmp(p, nume, lung_nume) != 0) continue;
        p += lung_nume;
        while (p < sfarsit && (*p == ' ' || *p == '\t')) p++;
        if (p >= sfarsit || *p != '=') continue;              /* era alt nume, mai lung */
        p++;
        while (p < sfarsit && (*p == ' ' || *p == '\t')) p++;

        /* Valoarea: între ghilimele, sau până la „ #” / sfârșitul liniei. */
        const char *inceput = p, *final = sfarsit;
        if (p < sfarsit && (*p == '"' || *p == '\'')) {
            const char *inchis = memchr(p + 1, *p, (size_t)(sfarsit - p - 1));
            if (inchis != NULL) { inceput = p + 1; final = inchis; }
        } else {
            for (const char *c = p; c < sfarsit; c++)
                if (*c == '#' && c > p && (c[-1] == ' ' || c[-1] == '\t')) { final = c; break; }
            while (final > inceput && isspace((unsigned char)final[-1])) final--;
        }
        size_t l = (size_t)(final - inceput);
        if (l >= n_rez) return -1;
        memcpy(rez, inceput, l);
        rez[l] = '\0';
        return 0;
    }
    return -1;
}

int ai_citeste_config(const char *cale_env, ConfigAI *cfg, char *eroare, size_t n)
{
    if (cfg == NULL) return -1;
    memset(cfg, 0, sizeof *cfg);

    char eroare_fisier[256];
    char *text = fisier_citeste(cale_env, eroare_fisier, sizeof eroare_fisier);
    if (text == NULL) {
        snprintf(eroare, n, "nu am gasit o cheie API in %s; foloseste importul manual "
                 "(optiunea 6) sau vezi .env.example", cale_env);
        return -1;
    }

    int r = -1;
    char timp[32];

    if (ai_env_valoare(text, "AI_PROVIDER", cfg->furnizor, sizeof cfg->furnizor) != 0
        || cfg->furnizor[0] == '\0')
        strcpy(cfg->furnizor, AI_FURNIZOR_IMPLICIT);
    const Furnizor *f = gaseste_furnizor(cfg->furnizor);
    if (f == NULL) {
        snprintf(eroare, n, "AI_PROVIDER=\"%s\" nu e cunoscut (merge: gemini)", cfg->furnizor);
        goto final;
    }

    if (ai_env_valoare(text, "AI_MODEL", cfg->model, sizeof cfg->model) != 0
        || cfg->model[0] == '\0')
        strcpy(cfg->model, AI_MODEL_IMPLICIT);
    if (!model_valid(cfg->model)) {
        snprintf(eroare, n, "AI_MODEL contine caractere nepermise");
        goto final;
    }

    if (ai_env_valoare(text, f->variabila_cheie, cfg->cheie, sizeof cfg->cheie) != 0
        || cfg->cheie[0] == '\0') {
        snprintf(eroare, n, "lipseste %s in %s", f->variabila_cheie, cale_env);
        goto final;
    }

    if (ai_env_valoare(text, "AI_TIMEOUT_SECUNDE", timp, sizeof timp) == 0 && timp[0] != '\0') {
        char *capat;
        long s = strtol(timp, &capat, 10);
        if (*capat != '\0' || s < 10 || s > 7200) {
            snprintf(eroare, n, "AI_TIMEOUT_SECUNDE trebuie sa fie intre 10 si 7200");
            goto final;
        }
        cfg->timp_secunde = (int)s;
    }
    r = 0;

final:
    elibereaza_secret(text);           /* textul .env conține cheia */
    if (r != 0) ai_config_sterge(cfg);
    return r;
}

void ai_config_sterge(ConfigAI *cfg)
{
    if (cfg != NULL) memset(cfg, 0, sizeof *cfg);
}

/* ---------- timp, prompt, curățare ---------- */

int ai_timp_asteptare(size_t octeti)
{
    size_t bucati = octeti / 10240;                  /* câte bucăți de 10 KB */
    if (bucati > (size_t)AI_TIMP_MAXIM) bucati = AI_TIMP_MAXIM;   /* fără overflow */
    long secunde = AI_TIMP_BAZA + (long)bucati * AI_TIMP_PE_10KB;
    return secunde > AI_TIMP_MAXIM ? AI_TIMP_MAXIM : (int)secunde;
}

/* ---------- prompturi ---------- */

char *ai_completeaza_sablon(const char *sablon, const char *const chei[],
                            const char *const valori[], int nr)
{
    if (sablon == NULL) return NULL;

    /* Trecem de două ori: întâi numărăm cât loc trebuie, apoi copiem. */
    char *rez = NULL;
    for (int trecere = 0; trecere < 2; trecere++) {
        size_t poz = 0;
        const char *p = sablon;
        while (*p != '\0') {
            const char *valoare = NULL;
            size_t lung_cheie = 0;
            if (p[0] == '{' && p[1] == '{') {
                const char *inchis = strstr(p + 2, "}}");
                for (int i = 0; inchis != NULL && i < nr; i++) {
                    size_t l = strlen(chei[i]);
                    if ((size_t)(inchis - (p + 2)) == l && strncmp(p + 2, chei[i], l) == 0) {
                        valoare = valori[i] != NULL ? valori[i] : "";
                        lung_cheie = l + 4;              /* {{ + cheie + }} */
                        break;
                    }
                }
            }
            if (valoare != NULL) {
                size_t l = strlen(valoare);
                if (rez != NULL) memcpy(rez + poz, valoare, l);
                poz += l;
                p += lung_cheie;
            } else {
                if (rez != NULL) rez[poz] = *p;
                poz++;
                p++;
            }
        }
        if (rez == NULL) {
            rez = malloc(poz + 1);                       /* după prima trecere */
            if (rez == NULL) return NULL;
        } else {
            rez[poz] = '\0';
        }
    }
    return rez;
}

char *ai_extrage_json(const char *raspuns)
{
    if (raspuns == NULL) return NULL;
    const char *inceput = strchr(raspuns, '{');
    const char *final = strrchr(raspuns, '}');
    if (inceput == NULL || final == NULL || final < inceput) return NULL;

    size_t l = (size_t)(final - inceput) + 1;
    char *rez = malloc(l + 1);
    if (rez == NULL) return NULL;
    memcpy(rez, inceput, l);
    rez[l] = '\0';
    return rez;
}

/* ---------- unirea celor 4 răspunsuri ---------- */

static const char *NUME_PARTI[NR_PARTI] = { "arbore", "fisa de teorie", "quiz", "exercitii" };
static const char *FISIER_PARTI[NR_PARTI] = { "arbore.md", "fisa.md", "quiz.md", "exercitii.md" };

/* Scoate câmpul `camp` din obiect (îl „desprinde”, ca să-l mutăm în lecție).
   `obligatoriu`: dacă lipsește, e eroare. */
static cJSON *ia_camp(cJSON *obiect, const char *camp, int obligatoriu, int parte,
                      int *greseala, char *eroare, size_t n)
{
    cJSON *v = cJSON_DetachItemFromObjectCaseSensitive(obiect, camp);
    if (v == NULL && obligatoriu) {
        snprintf(eroare, n, "raspunsul pentru %s nu are \"%s\"", NUME_PARTI[parte], camp);
        *greseala = 1;
    }
    return v;
}

char *ai_uneste_parti(const char *materie, const char *titlu,
                      char *const raspunsuri[NR_PARTI], char *eroare, size_t n)
{
    cJSON *parti[NR_PARTI] = { NULL };
    cJSON *rad = NULL;
    char *text = NULL;
    int greseala = 0;

    /* 1. Citim fiecare răspuns ca JSON. */
    for (int i = 0; i < NR_PARTI; i++) {
        char *json = ai_extrage_json(raspunsuri[i]);
        parti[i] = json != NULL ? cJSON_Parse(json) : NULL;
        free(json);
        if (!cJSON_IsObject(parti[i])) {
            snprintf(eroare, n, "raspunsul pentru %s nu e JSON valid", NUME_PARTI[i]);
            goto final;
        }
        const cJSON *refuz = cJSON_GetObjectItemCaseSensitive(parti[i], "eroare");
        if (cJSON_IsString(refuz)) {
            snprintf(eroare, n, "AI-ul nu a putut face %s: %s", NUME_PARTI[i], refuz->valuestring);
            goto final;
        }
    }

    /* 2. Construim lecția în formatul din SPEC.md și mutăm bucățile în ea. */
    rad = cJSON_CreateObject();
    cJSON *lectii = cJSON_AddArrayToObject(rad, "lectii");
    cJSON *lectie = cJSON_CreateObject();
    cJSON *fisa = cJSON_CreateObject();
    if (cJSON_AddStringToObject(rad, "materie", materie) == NULL || lectii == NULL
        || lectie == NULL || fisa == NULL) {
        cJSON_Delete(lectie);
        cJSON_Delete(fisa);
        snprintf(eroare, n, "memorie insuficienta");
        goto final;
    }
    cJSON_AddItemToArray(lectii, lectie);

    /* titlul: cel dat de AI, dacă există; altfel numele ales de tine */
    const cJSON *t = cJSON_GetObjectItemCaseSensitive(parti[PARTE_ARBORE], "titlu_lectie");
    cJSON_AddStringToObject(lectie, "titlu",
                            (cJSON_IsString(t) && t->valuestring[0] != '\0') ? t->valuestring : titlu);

    cJSON *v;
    if ((v = ia_camp(parti[PARTE_ARBORE], "radacina", 1, PARTE_ARBORE, &greseala, eroare, n)) != NULL)
        cJSON_AddItemToObject(lectie, "arbore", v);
    if ((v = ia_camp(parti[PARTE_ARBORE], "ordine_pasi", 0, PARTE_ARBORE, &greseala, eroare, n)) != NULL)
        cJSON_AddItemToObject(lectie, "ordine_pasi", v);
    if ((v = ia_camp(parti[PARTE_QUIZ], "intrebari", 1, PARTE_QUIZ, &greseala, eroare, n)) != NULL)
        cJSON_AddItemToObject(lectie, "intrebari", v);
    if ((v = ia_camp(parti[PARTE_EXERCITII], "exercitii", 1, PARTE_EXERCITII, &greseala, eroare, n)) != NULL)
        cJSON_AddItemToObject(lectie, "exercitii", v);
    if ((v = ia_camp(parti[PARTE_FISA], "sectiuni", 1, PARTE_FISA, &greseala, eroare, n)) != NULL)
        cJSON_AddItemToObject(fisa, "sectiuni", v);
    if ((v = ia_camp(parti[PARTE_FISA], "retete_rapide", 0, PARTE_FISA, &greseala, eroare, n)) != NULL)
        cJSON_AddItemToObject(fisa, "retete_rapide", v);
    cJSON_AddItemToObject(lectie, "fisa", fisa);
    if (greseala) goto final;

    /* 3. Transformăm totul înapoi în text, frumos aranjat (îl poți citi). */
    char *tiparit = cJSON_Print(rad);
    if (tiparit != NULL) {
        size_t l = strlen(tiparit);
        text = malloc(l + 1);
        if (text != NULL) memcpy(text, tiparit, l + 1);
        cJSON_free(tiparit);
    }
    if (text == NULL) snprintf(eroare, n, "memorie insuficienta");

final:
    for (int i = 0; i < NR_PARTI; i++) cJSON_Delete(parti[i]);
    cJSON_Delete(rad);
    return text;
}

/* ---------- fluxul complet ---------- */

/* Citește un prompt din date/prompt/. NULL + mesaj dacă lipsește. */
static char *citeste_prompt(const char *fisier, char *eroare, size_t n)
{
    char cale[256];
    snprintf(cale, sizeof cale, "%s/%s", AI_DOSAR_PROMPT, fisier);
    char ignor[256];
    char *text = fisier_citeste(cale, ignor, sizeof ignor);
    if (text == NULL) snprintf(eroare, n, "lipseste promptul %s", cale);
    return text;
}

/* Salvează răspunsurile brute ale celor 4 cereri, ca să le poți vedea. */
static void salveaza_brut(char *const raspunsuri[NR_PARTI])
{
    FILE *f = fopen(AI_RASPUNS_BRUT, "wb");
    if (f == NULL) return;
    for (int i = 0; i < NR_PARTI; i++)
        fprintf(f, "===== %s =====\n%s\n\n", NUME_PARTI[i],
                raspunsuri[i] != NULL ? raspunsuri[i] : "(fara raspuns)");
    fclose(f);
}

int ai_importa_lectie(const char *cale_env, const char *radacina,
                      const char *materie, const char *lectie,
                      const char *cale_notite, char *eroare, size_t n)
{
    /* 1. Verificăm tot ce putem ÎNAINTE de cererile către AI. */
    ListaTexte tmp = {0};
    if (lectii_listeaza(radacina, materie, &tmp, eroare, n) != 0) return -1;  /* materia există? */
    lista_texte_elibereaza(&tmp);
    if (nume_valid(lectie, eroare, n) != 0) return -1;

    ConfigAI cfg;
    if (ai_citeste_config(cale_env, &cfg, eroare, n) != 0) return -1;

    int r = -1;
    char *notite = NULL, *sistem = NULL, *instructiuni = NULL, *json = NULL;
    char *sabloane[NR_PARTI] = { NULL }, *raspunsuri[NR_PARTI] = { NULL };
    Materie m = {0};

    notite = fisier_citeste(cale_notite, eroare, n);
    if (notite == NULL) goto final;
    if ((sistem = citeste_prompt("system.md", eroare, n)) == NULL) goto final;
    for (int i = 0; i < NR_PARTI; i++)
        if ((sabloane[i] = citeste_prompt(FISIER_PARTI[i], eroare, n)) == NULL) goto final;

    /* 2. Ce punem în locul fiecărui {{...}} din prompturi. */
    const char *chei[] = { "MATERIE", "TITLU_LECTIE", "TEXT_LECTIE", "NR_INTREBARI",
                           "NR_EXERCITII", "LIM_SCURT", "LIM_MAXIM" };
    const char *valori[] = { materie, lectie, notite, AI_NR_INTREBARI,
                             AI_NR_EXERCITII, AI_LIM_SCURT, AI_LIM_MAXIM };
    const int nr_chei = (int)(sizeof chei / sizeof chei[0]);

    instructiuni = ai_completeaza_sablon(sistem, chei, valori, nr_chei);
    if (instructiuni == NULL) { snprintf(eroare, n, "memorie insuficienta"); goto final; }

    int timp = cfg.timp_secunde > 0 ? cfg.timp_secunde : ai_timp_asteptare(strlen(notite));
    printf("Trimit %d cereri la AI (%s, %s). Fiecare poate dura cel mult %d min %d s.\n",
           NR_PARTI, cfg.furnizor, cfg.model, timp / 60, timp % 60);

    /* 3. Cele 4 cereri, una după alta, la furnizorul ales. */
    const Furnizor *f = gaseste_furnizor(cfg.furnizor);
    for (int i = 0; i < NR_PARTI; i++) {
        printf("  [%d/%d] %s... ", i + 1, NR_PARTI, NUME_PARTI[i]);
        fflush(stdout);

        char *prompt = ai_completeaza_sablon(sabloane[i], chei, valori, nr_chei);
        if (prompt == NULL) { snprintf(eroare, n, "memorie insuficienta"); goto final; }
        char eroare_parte[400];
        int ok = f->trimite(&cfg, instructiuni, prompt, timp, &raspunsuri[i],
                            eroare_parte, sizeof eroare_parte);
        free(prompt);
        if (ok != 0) {
            printf("eroare\n");
            snprintf(eroare, n, "la %s: %s", NUME_PARTI[i], eroare_parte);
            goto final;
        }
        printf("gata\n");
    }

    /* 4. Unim, verificăm, salvăm. Un rezultat greșit NU ajunge în materie. */
    char eroare_json[300];
    json = ai_uneste_parti(materie, lectie, raspunsuri, eroare_json, sizeof eroare_json);
    if (json == NULL) {
        salveaza_brut(raspunsuri);
        snprintf(eroare, n, "%s. Raspunsurile brute sunt in %s", eroare_json, AI_RASPUNS_BRUT);
        goto final;
    }
    if (materie_din_json(json, &m, eroare_json, sizeof eroare_json) != 0) {
        scrie_fisier(AI_RASPUNS_UNIT, json);
        snprintf(eroare, n, "lectia facuta de AI nu e valida (%s). Am pus-o in %s; "
                 "o poti corecta si importa cu optiunea 6", eroare_json, AI_RASPUNS_UNIT);
        goto final;
    }
    r = lectie_salveaza(radacina, materie, lectie, json, eroare, n);

final:
    ai_config_sterge(&cfg);            /* cheia nu mai stă în memorie */
    materie_elibereaza(&m);
    free(notite);
    free(sistem);
    free(instructiuni);
    free(json);
    for (int i = 0; i < NR_PARTI; i++) {
        free(sabloane[i]);
        free(raspunsuri[i]);
    }
    return r;
}
