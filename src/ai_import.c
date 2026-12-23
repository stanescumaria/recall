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
#include <unistd.h>            /* sleep */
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
    const char *const *modele;         /* le încercăm pe rând când unul e aglomerat */
    const int      *nr_modele;
} Furnizor;

static const Furnizor FURNIZORI[] = {
    { "gemini", "GEMINI_API_KEY", gemini_trimite, GEMINI_MODELE, &GEMINI_NR_MODELE },
    /* Mai târziu, la fel, un rând pentru "claude". */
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

/* ---------- încercări repetate ---------- */

int ai_pauza(int incercare, int nr_modele)
{
    if (nr_modele < 1 || incercare < 1 || incercare % nr_modele != 0) return 1;
    int tura = incercare / nr_modele;              /* de câte ori le-am încercat pe toate */
    return tura <= 3 ? 10 << (tura - 1) : 60;      /* 10, 20, 40, apoi 60 */
}

void ai_alt_model(ConfigAI *cfg)
{
    const Furnizor *f = gaseste_furnizor(cfg->furnizor);
    if (f == NULL) return;
    int urmator = 0;                               /* un model necunoscut: trecem la primul */
    for (int i = 0; i < *f->nr_modele; i++)
        if (strcmp(f->modele[i], cfg->model) == 0) urmator = (i + 1) % *f->nr_modele;
    snprintf(cfg->model, sizeof cfg->model, "%s", f->modele[urmator]);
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

    cJSON_AddStringToObject(lectie, "titlu", titlu);   /* numele ales de tine, nu cel dat de AI */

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

/* Lipește `bucata` la finalul lui `*text`, cu un rând gol între ele. 0 = succes. */
static int lipeste(char **text, const char *bucata)
{
    size_t vechi = *text != NULL ? strlen(*text) : 0;
    char *nou = realloc(*text, vechi + strlen(bucata) + 2);
    if (nou == NULL) return -1;
    if (vechi > 0) nou[vechi++] = '\n';
    strcpy(nou + vechi, bucata);
    *text = nou;
    return 0;
}

char *ai_prompt_manual(char *eroare, size_t n)
{
    static const char *TITLURI[NR_PARTI] = {
        "\n=== PARTEA 1 DIN 4 ===\n", "\n=== PARTEA 2 DIN 4 ===\n",
        "\n=== PARTEA 3 DIN 4 ===\n", "\n=== PARTEA 4 DIN 4 ===\n"
    };
    const char *chei[] = { "NR_INTREBARI", "NR_EXERCITII", "LIM_SCURT", "LIM_MAXIM",
                           "TEXT_LECTIE" };
    /* Lecția apare întreagă doar în partea 1; în rest trimitem la ea. */
    const char *valori[] = { AI_NR_INTREBARI, AI_NR_EXERCITII, AI_LIM_SCURT, AI_LIM_MAXIM,
                             "(aceeași lecție ca în partea 1)" };
    char *total = NULL;

    /* pasul 0: instrucțiunile; 1..4: părțile; 5: cum arată răspunsul unit */
    for (int i = 0; i < NR_PARTI + 2; i++) {
        const char *fisier = i == 0 ? "system.md"
                           : i <= NR_PARTI ? FISIER_PARTI[i - 1] : "raspuns_unic.md";
        char *sablon = citeste_prompt(fisier, eroare, n);
        if (sablon == NULL) {
            free(total);
            return NULL;
        }
        char *bucata = ai_completeaza_sablon(sablon, chei, valori, i <= 1 ? 4 : 5);
        free(sablon);
        int ok = bucata != NULL
              && (i == 0 || i > NR_PARTI || lipeste(&total, TITLURI[i - 1]) == 0)
              && lipeste(&total, bucata) == 0;
        free(bucata);
        if (!ok) {
            free(total);
            snprintf(eroare, n, "memorie insuficienta");
            return NULL;
        }
    }
    return total;
}

int ai_parte_buna(ParteLectie parte, const char *raspuns, char *eroare, size_t n)
{
    /* Punem răspunsul într-o lecție în care celelalte 3 părți sunt cele mai
       scurte corecte. Dacă lecția nu trece de validator, vina e a părții noastre. */
    char arbore[] = "{\"radacina\":{\"titlu\":\"-\"}}";
    char fisa[] = "{\"sectiuni\":[{\"titlu\":\"-\",\"definitie\":\"-\"}]}";
    char quiz[] = "{\"intrebari\":[]}", exercitii[] = "{\"exercitii\":[]}";
    char *raspunsuri[NR_PARTI] = { arbore, fisa, quiz, exercitii };

    raspunsuri[parte] = (char *)raspuns;           /* ai_uneste_parti doar îl citește */
    char *json = ai_uneste_parti("-", "-", raspunsuri, eroare, n);
    Materie m = {0};
    int bun = json != NULL && materie_din_json(json, &m, eroare, n) == 0;
    materie_elibereaza(&m);
    free(json);
    return bun;
}

/* Cere o parte a lecției până iese bună. Dacă modelul e aglomerat sau răspunsul
   nu e valid, trece la alt model; după ce le-a încercat pe toate, așteaptă puțin.
   Rămâne la modelul care a mers, pentru părțile următoare. */
static int cere_parte(const Furnizor *f, ConfigAI *cfg, ParteLectie parte,
                      const char *instructiuni, const char *prompt, int timp,
                      char **raspuns, char *eroare, size_t n)
{
    int gresite = 0;
    for (int i = 1; ; i++) {
        printf("  [%d/%d] %s... ", parte + 1, NR_PARTI, NUME_PARTI[parte]);
        fflush(stdout);
        int r = f->trimite(cfg, instructiuni, prompt, timp, raspuns, eroare, n);
        if (r == 0) {
            if (ai_parte_buna(parte, *raspuns, eroare, n)) {
                printf("gata\n");
                fflush(stdout);
                return 0;
            }
            scrie_fisier(AI_RASPUNS_BRUT, *raspuns);
            free(*raspuns);
            *raspuns = NULL;
            r = AI_GRESIT;
        }
        if (r == AI_GRESIT) gresite++;
        if (r == -1 || gresite == AI_RASPUNSURI_GRESITE || i == AI_INCERCARI) {
            printf("eroare\n");
            size_t l = strlen(eroare);
            if (i > 1) snprintf(eroare + l, n - l, ". Am incercat de %d ori; incearca mai tarziu", i);
            return -1;
        }
        int pauza = ai_pauza(i, *f->nr_modele);
        ai_alt_model(cfg);
        printf("nu inca\n    %s. Incerc din nou cu %s", eroare, cfg->model);
        if (pauza > 1) printf(", peste %d secunde", pauza);
        printf(".\n");
        fflush(stdout);
        sleep((unsigned)pauza);
    }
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
        char *prompt = ai_completeaza_sablon(sabloane[i], chei, valori, nr_chei);
        if (prompt == NULL) { snprintf(eroare, n, "memorie insuficienta"); goto final; }
        char eroare_parte[400];
        int ok = cere_parte(f, &cfg, (ParteLectie)i, instructiuni, prompt, timp,
                            &raspunsuri[i], eroare_parte, sizeof eroare_parte);
        free(prompt);
        if (ok != 0) {
            snprintf(eroare, n, "la %s: %s", NUME_PARTI[i], eroare_parte);
            goto final;
        }
    }

    /* 4. Unim, verificăm încă o dată totul, salvăm. O lecție greșită NU ajunge în materie. */
    json = ai_uneste_parti(materie, lectie, raspunsuri, eroare, n);
    if (json == NULL || materie_din_json(json, &m, eroare, n) != 0) goto final;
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
