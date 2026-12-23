/* src/json_validator.c — verificarea strictă a JSON-ului unei materii.
 *
 * Ideea: parcurgem JSON-ul cu cJSON și, câmp cu câmp, verificăm tipul și
 * limitele, apoi copiem valoarea în structurile noastre. La prima greșeală
 * ne oprim, eliberăm tot ce am construit și explicăm unde e problema.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cJSON.h"
#include "json_validator.h"

/* ---------- ajutoare pentru câmpuri ---------- */

/* Câmp text obligatoriu: există, e text, nu e gol, nu e prea lung.
   Întoarce o copie alocată sau NULL (cu mesaj în `eroare`). */
static char *text_obligatoriu(const cJSON *obiect, const char *camp,
                              const char *unde, char *eroare, size_t n)
{
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(obiect, camp);
    if (v == NULL) {
        snprintf(eroare, n, "%s: lipseste \"%s\"", unde, camp);
        return NULL;
    }
    if (!cJSON_IsString(v) || v->valuestring == NULL) {
        snprintf(eroare, n, "%s: \"%s\" trebuie sa fie text", unde, camp);
        return NULL;
    }
    if (v->valuestring[0] == '\0') {
        snprintf(eroare, n, "%s: \"%s\" este gol", unde, camp);
        return NULL;
    }
    if (strlen(v->valuestring) > MAX_TEXT_SIGURANTA) {
        snprintf(eroare, n, "%s: \"%s\" este prea lung (peste %d octeti)",
                 unde, camp, MAX_TEXT_SIGURANTA);
        return NULL;
    }
    char *copie = text_copiaza(v->valuestring);
    if (copie == NULL) snprintf(eroare, n, "memorie insuficienta");
    return copie;
}

/* Câmp text opțional: dacă lipsește, întoarce o copie a lui "".
   Dacă există, trebuie să fie text și să nu fie prea lung. */
static char *text_optional(const cJSON *obiect, const char *camp,
                           const char *unde, char *eroare, size_t n)
{
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(obiect, camp);
    const char *valoare = "";
    if (v != NULL) {
        if (!cJSON_IsString(v) || v->valuestring == NULL) {
            snprintf(eroare, n, "%s: \"%s\" trebuie sa fie text", unde, camp);
            return NULL;
        }
        if (strlen(v->valuestring) > MAX_TEXT_SIGURANTA) {
            snprintf(eroare, n, "%s: \"%s\" este prea lung (peste %d octeti)",
                     unde, camp, MAX_TEXT_SIGURANTA);
            return NULL;
        }
        valoare = v->valuestring;
    }
    char *copie = text_copiaza(valoare);
    if (copie == NULL) snprintf(eroare, n, "memorie insuficienta");
    return copie;
}

/* Un număr întreg (fără zecimale). Întoarce 0 și pune valoarea în `rez`. */
static int intreg(const cJSON *v, int *rez)
{
    if (!cJSON_IsNumber(v)) return -1;
    double d = v->valuedouble;
    if (d != floor(d) || d < -1000000 || d > 1000000) return -1;
    *rez = (int)d;
    return 0;
}

/* Câmp listă: dacă `obligatoriu` și lipsește -> eroare; dacă există și nu e
   listă -> eroare. Întoarce lista sau NULL (NULL fără eroare = lipsește). */
static const cJSON *lista(const cJSON *obiect, const char *camp, int obligatoriu,
                          const char *unde, char *eroare, size_t n, int *greseala)
{
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(obiect, camp);
    *greseala = 0;
    if (v == NULL) {
        if (obligatoriu) {
            snprintf(eroare, n, "%s: lipseste lista \"%s\"", unde, camp);
            *greseala = 1;
        }
        return NULL;
    }
    if (!cJSON_IsArray(v)) {
        snprintf(eroare, n, "%s: \"%s\" trebuie sa fie o lista [ ... ]", unde, camp);
        *greseala = 1;
        return NULL;
    }
    return v;
}

/* Câmp „listă de texte” (de ex. pașii unei soluții). Fiecare element trebuie
   să fie un text negol. `minim` = câte elemente trebuie să aibă cel puțin.
   Dacă lista lipsește și nu e obligatorie, `rez` rămâne goală. */
static int lista_texte(const cJSON *obiect, const char *camp, int obligatoriu, int minim,
                       ListaTexte *rez, const char *unde, char *eroare, size_t n)
{
    int greseala;
    const cJSON *l = lista(obiect, camp, obligatoriu, unde, eroare, n, &greseala);
    if (greseala) return -1;
    int nr = cJSON_GetArraySize(l);
    if (l != NULL && nr < minim) {
        snprintf(eroare, n, "%s: \"%s\" trebuie sa aiba cel putin %d elemente", unde, camp, minim);
        return -1;
    }
    for (int i = 0; i < nr; i++) {
        const cJSON *v = cJSON_GetArrayItem(l, i);
        if (!cJSON_IsString(v) || v->valuestring == NULL || v->valuestring[0] == '\0') {
            snprintf(eroare, n, "%s: elementul %d din \"%s\" trebuie sa fie un text negol",
                     unde, i + 1, camp);
            return -1;
        }
        if (strlen(v->valuestring) > MAX_TEXT_SIGURANTA) {
            snprintf(eroare, n, "%s: elementul %d din \"%s\" este prea lung", unde, i + 1, camp);
            return -1;
        }
        if (lista_texte_adauga(rez, v->valuestring) != 0) {
            snprintf(eroare, n, "memorie insuficienta");
            return -1;
        }
    }
    return 0;
}

/* Compară două texte ignorând literele mari/mici (doar pentru litere ASCII). */
static int egale_fara_majuscule(const char *a, const char *b)
{
    for (; *a != '\0' && *b != '\0'; a++, b++) {
        char x = (*a >= 'A' && *a <= 'Z') ? (char)(*a - 'A' + 'a') : *a;
        char y = (*b >= 'A' && *b <= 'Z') ? (char)(*b - 'A' + 'a') : *b;
        if (x != y) return 0;
    }
    return *a == *b;
}

/* ---------- arbore ---------- */

static NodArbore *nod_din_json(const cJSON *j, int adancime, const char *unde,
                               char *eroare, size_t n)
{
    if (!cJSON_IsObject(j)) {
        snprintf(eroare, n, "%s: nodul din arbore trebuie sa fie un obiect { ... }", unde);
        return NULL;
    }
    if (adancime > MAX_ADANCIME_ARBORE) {
        snprintf(eroare, n, "%s: arborele are peste %d niveluri", unde, MAX_ADANCIME_ARBORE);
        return NULL;
    }

    NodArbore *nod = calloc(1, sizeof *nod);
    if (nod == NULL) {
        snprintf(eroare, n, "memorie insuficienta");
        return NULL;
    }
    nod->titlu = text_obligatoriu(j, "titlu", unde, eroare, n);
    if (nod->titlu == NULL) goto esec;
    nod->explicatie = text_optional(j, "explicatie", unde, eroare, n);
    if (nod->explicatie == NULL) goto esec;

    const cJSON *pagina = cJSON_GetObjectItemCaseSensitive(j, "pagina_curs");
    if (pagina != NULL && (intreg(pagina, &nod->pagina_curs) != 0 || nod->pagina_curs < 0)) {
        snprintf(eroare, n, "%s: \"pagina_curs\" trebuie sa fie un numar intreg >= 0", unde);
        goto esec;
    }

    int greseala;
    const cJSON *copii = lista(j, "copii", 0, unde, eroare, n, &greseala);
    if (greseala) goto esec;

    const cJSON *c;
    cJSON_ArrayForEach(c, copii) {
        char unde_copil[256];
        snprintf(unde_copil, sizeof unde_copil, "%s > %s", unde, nod->titlu);
        NodArbore *copil = nod_din_json(c, adancime + 1, unde_copil, eroare, n);
        if (copil == NULL) goto esec;
        if (nod_adauga_copil(nod, copil) != 0) {
            nod_elibereaza(copil);
            snprintf(eroare, n, "memorie insuficienta");
            goto esec;
        }
    }
    return nod;

esec:
    nod_elibereaza(nod);       /* eliberează și ce apucasem să construim */
    return NULL;
}

/* ---------- întrebări și exerciții ---------- */

static int intrebare_din_json(const cJSON *j, IntrebareQuiz *q, const char *unde,
                              char *eroare, size_t n)
{
    if (!cJSON_IsObject(j)) {
        snprintf(eroare, n, "%s: intrebarea trebuie sa fie un obiect { ... }", unde);
        return -1;
    }
    if ((q->id = text_obligatoriu(j, "id", unde, eroare, n)) == NULL) return -1;
    if ((q->intrebare = text_obligatoriu(j, "intrebare", unde, eroare, n)) == NULL) return -1;
    if ((q->explicatie = text_obligatoriu(j, "explicatie", unde, eroare, n)) == NULL) return -1;
    if ((q->sectiune_teorie = text_optional(j, "sectiune_teorie", unde, eroare, n)) == NULL) return -1;

    int greseala;
    const cJSON *variante = lista(j, "variante", 1, unde, eroare, n, &greseala);
    if (greseala) return -1;
    int nr = cJSON_GetArraySize(variante);
    if (nr < MIN_VARIANTE || nr > MAX_VARIANTE) {
        snprintf(eroare, n, "%s: trebuie intre %d si %d variante (sunt %d)",
                 unde, MIN_VARIANTE, MAX_VARIANTE, nr);
        return -1;
    }
    for (int i = 0; i < nr; i++) {
        const cJSON *v = cJSON_GetArrayItem(variante, i);
        if (!cJSON_IsString(v) || v->valuestring == NULL || v->valuestring[0] == '\0') {
            snprintf(eroare, n, "%s: varianta %d trebuie sa fie un text negol", unde, i + 1);
            return -1;
        }
        if (strlen(v->valuestring) > MAX_TEXT_SIGURANTA) {
            snprintf(eroare, n, "%s: varianta %d este prea lunga", unde, i + 1);
            return -1;
        }
        if ((q->variante[i] = text_copiaza(v->valuestring)) == NULL) {
            snprintf(eroare, n, "memorie insuficienta");
            return -1;
        }
        q->nr_variante++;
    }

    /* Răspunsurile corecte: "corecte": [0, 2] (formatul nou, permite mai multe)
       sau "corect": 0 (formatul vechi, un singur răspuns). */
    const cJSON *corecte = cJSON_GetObjectItemCaseSensitive(j, "corecte");
    const cJSON *corect = cJSON_GetObjectItemCaseSensitive(j, "corect");
    const char *camp = corecte != NULL ? "corecte" : "corect";
    int nr_indici;

    if (corecte != NULL) {
        if (!cJSON_IsArray(corecte)) {
            snprintf(eroare, n, "%s: \"corecte\" trebuie sa fie o lista de indici, ex. [0, 2]", unde);
            return -1;
        }
        nr_indici = cJSON_GetArraySize(corecte);
        if (nr_indici < 1 || nr_indici > nr) {
            snprintf(eroare, n, "%s: \"corecte\" trebuie sa aiba intre 1 si %d indici", unde, nr);
            return -1;
        }
    } else if (corect != NULL) {
        nr_indici = 1;
    } else {
        snprintf(eroare, n, "%s: lipseste \"corecte\" (lista raspunsurilor corecte)", unde);
        return -1;
    }

    for (int i = 0; i < nr_indici; i++) {
        const cJSON *v = (corecte != NULL) ? cJSON_GetArrayItem(corecte, i) : corect;
        int idx;
        if (intreg(v, &idx) != 0) {
            snprintf(eroare, n, "%s: \"%s\" trebuie sa contina numere intregi", unde, camp);
            return -1;
        }
        if (idx < 0 || idx >= nr) {
            snprintf(eroare, n, "%s: \"%s\" are %d, in afara variantelor (0..%d)",
                     unde, camp, idx, nr - 1);
            return -1;
        }
        for (int k = 0; k < q->nr_corecte; k++) {
            if (q->corecte[k] == idx) {
                snprintf(eroare, n, "%s: indicele %d apare de doua ori in \"%s\"", unde, idx, camp);
                return -1;
            }
        }
        q->corecte[q->nr_corecte++] = idx;
    }
    return 0;
}

static int exercitiu_din_json(const cJSON *j, Exercitiu *e, const char *unde,
                              char *eroare, size_t n)
{
    if (!cJSON_IsObject(j)) {
        snprintf(eroare, n, "%s: exercitiul trebuie sa fie un obiect { ... }", unde);
        return -1;
    }
    const cJSON *nivel = cJSON_GetObjectItemCaseSensitive(j, "nivel");
    const char *s = cJSON_IsString(nivel) ? nivel->valuestring : NULL;
    if (s != NULL && egale_fara_majuscule(s, "usor"))             e->nivel = USOR;
    else if (s != NULL && egale_fara_majuscule(s, "mediu"))       e->nivel = MEDIU;
    else if (s != NULL && egale_fara_majuscule(s, "aprofundare")) e->nivel = APROFUNDARE;
    else {
        snprintf(eroare, n, "%s: \"nivel\" trebuie sa fie USOR, MEDIU sau APROFUNDARE", unde);
        return -1;
    }
    if ((e->enunt = text_obligatoriu(j, "enunt", unde, eroare, n)) == NULL) return -1;
    if ((e->teorie_necesara = text_optional(j, "teorie_necesara", unde, eroare, n)) == NULL) return -1;
    if ((e->indiciu = text_optional(j, "indiciu", unde, eroare, n)) == NULL) return -1;
    if ((e->sectiune_teorie = text_optional(j, "sectiune_teorie", unde, eroare, n)) == NULL) return -1;

    /* Soluția: o listă de pași (formatul nou) sau un singur text (formatul vechi). */
    const cJSON *sol = cJSON_GetObjectItemCaseSensitive(j, "solutie");
    if (cJSON_IsString(sol)) {
        char *pas = text_obligatoriu(j, "solutie", unde, eroare, n);
        if (pas == NULL) return -1;
        int r = lista_texte_adauga(&e->solutie, pas);
        free(pas);
        if (r != 0) { snprintf(eroare, n, "memorie insuficienta"); return -1; }
        return 0;
    }
    return lista_texte(j, "solutie", 1, 1, &e->solutie, unde, eroare, n);
}

/* ---------- fișa de teorie ---------- */

static int sectiune_din_json(const cJSON *j, SectiuneFisa *s, int nr_implicit,
                             const char *unde, char *eroare, size_t n)
{
    if (!cJSON_IsObject(j)) {
        snprintf(eroare, n, "%s: sectiunea trebuie sa fie un obiect { ... }", unde);
        return -1;
    }
    s->nr = nr_implicit;
    const cJSON *nr = cJSON_GetObjectItemCaseSensitive(j, "nr");
    if (nr != NULL && intreg(nr, &s->nr) != 0) {
        snprintf(eroare, n, "%s: \"nr\" trebuie sa fie un numar intreg", unde);
        return -1;
    }
    if ((s->titlu = text_obligatoriu(j, "titlu", unde, eroare, n)) == NULL) return -1;
    if ((s->definitie = text_obligatoriu(j, "definitie", unde, eroare, n)) == NULL) return -1;
    if ((s->cum_recunosc = text_optional(j, "cum_recunosc", unde, eroare, n)) == NULL) return -1;
    if (lista_texte(j, "cum_aplici", 0, 0, &s->cum_aplici, unde, eroare, n) != 0) return -1;
    if (lista_texte(j, "greseli", 0, 0, &s->greseli, unde, eroare, n) != 0) return -1;

    const cJSON *pagina = cJSON_GetObjectItemCaseSensitive(j, "pagina_curs");
    if (pagina != NULL && (intreg(pagina, &s->pagina_curs) != 0 || s->pagina_curs < 0)) {
        snprintf(eroare, n, "%s: \"pagina_curs\" trebuie sa fie un numar intreg >= 0", unde);
        return -1;
    }

    /* "exemplu" poate lipsi sau fi null; altfel are "enunt" și "pasi". */
    const cJSON *ex = cJSON_GetObjectItemCaseSensitive(j, "exemplu");
    if (ex != NULL && !cJSON_IsNull(ex)) {
        char unde_ex[200];
        snprintf(unde_ex, sizeof unde_ex, "%s, exemplu", unde);
        if (!cJSON_IsObject(ex)) {
            snprintf(eroare, n, "%s: trebuie sa fie un obiect sau null", unde_ex);
            return -1;
        }
        if ((s->exemplu_enunt = text_obligatoriu(ex, "enunt", unde_ex, eroare, n)) == NULL) return -1;
        if (lista_texte(ex, "pasi", 1, 1, &s->exemplu_pasi, unde_ex, eroare, n) != 0) return -1;
    }
    return 0;
}

static int fisa_din_json(const cJSON *j, Fisa *f, const char *unde, char *eroare, size_t n)
{
    if (!cJSON_IsObject(j)) {
        snprintf(eroare, n, "%s: \"fisa\" trebuie sa fie un obiect { ... }", unde);
        return -1;
    }
    int greseala;
    const cJSON *sectiuni = lista(j, "sectiuni", 1, unde, eroare, n, &greseala);
    if (greseala) return -1;
    int nr = cJSON_GetArraySize(sectiuni);
    if (nr == 0) {
        snprintf(eroare, n, "%s: fisa nu are nicio sectiune", unde);
        return -1;
    }
    f->sectiuni = calloc((size_t)nr, sizeof *f->sectiuni);
    if (f->sectiuni == NULL) { snprintf(eroare, n, "memorie insuficienta"); return -1; }
    f->nr_sectiuni = nr;
    for (int i = 0; i < nr; i++) {
        char unde_s[200];
        snprintf(unde_s, sizeof unde_s, "%s, sectiunea %d", unde, i + 1);
        if (sectiune_din_json(cJSON_GetArrayItem(sectiuni, i), &f->sectiuni[i], i + 1,
                              unde_s, eroare, n) != 0)
            return -1;
    }

    const cJSON *retete = lista(j, "retete_rapide", 0, unde, eroare, n, &greseala);
    if (greseala) return -1;
    nr = cJSON_GetArraySize(retete);
    if (nr > 0) {
        f->retete = calloc((size_t)nr, sizeof *f->retete);
        if (f->retete == NULL) { snprintf(eroare, n, "memorie insuficienta"); return -1; }
        f->nr_retete = nr;
    }
    for (int i = 0; i < nr; i++) {
        const cJSON *r = cJSON_GetArrayItem(retete, i);
        char unde_r[200];
        snprintf(unde_r, sizeof unde_r, "%s, reteta rapida %d", unde, i + 1);
        if (!cJSON_IsObject(r)) {
            snprintf(eroare, n, "%s: trebuie sa fie un obiect { ... }", unde_r);
            return -1;
        }
        if ((f->retete[i].daca_mi_se_cere = text_obligatoriu(r, "daca_mi_se_cere", unde_r, eroare, n)) == NULL)
            return -1;
        if ((f->retete[i].fac = text_obligatoriu(r, "fac", unde_r, eroare, n)) == NULL)
            return -1;
    }
    return 0;
}

/* ---------- lecție ---------- */

static int lectie_din_json(const cJSON *j, Lectie *l, int nr_lectie,
                           char *eroare, size_t n)
{
    char unde[128];
    snprintf(unde, sizeof unde, "lectia %d", nr_lectie);

    if (!cJSON_IsObject(j)) {
        snprintf(eroare, n, "%s: trebuie sa fie un obiect { ... }", unde);
        return -1;
    }
    if ((l->titlu = text_obligatoriu(j, "titlu", unde, eroare, n)) == NULL) return -1;

    const cJSON *arbore = cJSON_GetObjectItemCaseSensitive(j, "arbore");
    if (arbore == NULL) {
        snprintf(eroare, n, "%s: lipseste \"arbore\"", unde);
        return -1;
    }
    char unde_arbore[160];
    snprintf(unde_arbore, sizeof unde_arbore, "%s, arbore", unde);
    if ((l->radacina = nod_din_json(arbore, 1, unde_arbore, eroare, n)) == NULL) return -1;
    if (lista_texte(j, "ordine_pasi", 0, 0, &l->ordine_pasi, unde, eroare, n) != 0) return -1;

    /* Întrebările: alocăm tot vectorul cu calloc (totul pe 0) și setăm nr
       imediat. Așa, dacă ne oprim la jumătate, lectie_elibereaza poate
       elibera în siguranță și elementele încă necompletate. */
    int greseala;
    const cJSON *intrebari = lista(j, "intrebari", 1, unde, eroare, n, &greseala);
    if (greseala) return -1;
    int nr = cJSON_GetArraySize(intrebari);
    if (nr > 0) {
        l->intrebari = calloc((size_t)nr, sizeof *l->intrebari);
        if (l->intrebari == NULL) { snprintf(eroare, n, "memorie insuficienta"); return -1; }
        l->nr_intrebari = nr;
    }
    for (int i = 0; i < nr; i++) {
        char unde_q[160];
        snprintf(unde_q, sizeof unde_q, "%s, intrebarea %d", unde, i + 1);
        if (intrebare_din_json(cJSON_GetArrayItem(intrebari, i), &l->intrebari[i],
                               unde_q, eroare, n) != 0)
            return -1;
        /* id-ul trebuie să fie unic: Weak Spots ține minte întrebările după id */
        for (int k = 0; k < i; k++) {
            if (strcmp(l->intrebari[k].id, l->intrebari[i].id) == 0) {
                snprintf(eroare, n, "%s: id-ul \"%s\" se repeta", unde_q, l->intrebari[i].id);
                return -1;
            }
        }
    }

    const cJSON *exercitii = lista(j, "exercitii", 0, unde, eroare, n, &greseala);
    if (greseala) return -1;
    nr = cJSON_GetArraySize(exercitii);     /* 0 dacă lista lipsește */
    if (nr > 0) {
        l->exercitii = calloc((size_t)nr, sizeof *l->exercitii);
        if (l->exercitii == NULL) { snprintf(eroare, n, "memorie insuficienta"); return -1; }
        l->nr_exercitii = nr;
    }
    for (int i = 0; i < nr; i++) {
        char unde_e[160];
        snprintf(unde_e, sizeof unde_e, "%s, exercitiul %d", unde, i + 1);
        if (exercitiu_din_json(cJSON_GetArrayItem(exercitii, i), &l->exercitii[i],
                               unde_e, eroare, n) != 0)
            return -1;
    }

    const cJSON *fisa = cJSON_GetObjectItemCaseSensitive(j, "fisa");     /* opțională */
    if (fisa != NULL) {
        char unde_f[160];
        snprintf(unde_f, sizeof unde_f, "%s, fisa", unde);
        if (fisa_din_json(fisa, &l->fisa, unde_f, eroare, n) != 0) return -1;
    }
    return 0;
}

/* ---------- funcția publică ---------- */

/* Numărul liniei pe care se află `poz` în `text` (pentru mesaje de eroare). */
static int linia(const char *text, const char *poz)
{
    int nr = 1;
    for (const char *p = text; p < poz && *p != '\0'; p++)
        if (*p == '\n') nr++;
    return nr;
}

int materie_din_json(const char *text, Materie *rez, char *eroare, size_t n)
{
    if (rez == NULL) return -1;
    memset(rez, 0, sizeof *rez);

    if (text == NULL || text[0] == '\0') {
        snprintf(eroare, n, "textul JSON este gol");
        return -1;
    }

    const char *unde_s_a_oprit = NULL;
    cJSON *radacina = cJSON_ParseWithOpts(text, &unde_s_a_oprit, 1);
    if (radacina == NULL) {
        if (unde_s_a_oprit != NULL)
            snprintf(eroare, n, "JSON stricat, aproape de linia %d", linia(text, unde_s_a_oprit));
        else
            snprintf(eroare, n, "JSON stricat");
        return -1;
    }

    int r = -1;
    if (!cJSON_IsObject(radacina)) {
        snprintf(eroare, n, "fisierul trebuie sa inceapa cu un obiect { ... }");
        goto final;
    }
    if ((rez->nume = text_obligatoriu(radacina, "materie", "materia", eroare, n)) == NULL)
        goto final;

    int greseala;
    const cJSON *lectii = lista(radacina, "lectii", 1, "materia", eroare, n, &greseala);
    if (greseala) goto final;
    int nr = cJSON_GetArraySize(lectii);
    if (nr == 0) {
        snprintf(eroare, n, "materia: lista \"lectii\" este goala");
        goto final;
    }
    rez->lectii = calloc((size_t)nr, sizeof *rez->lectii);
    if (rez->lectii == NULL) {
        snprintf(eroare, n, "memorie insuficienta");
        goto final;
    }
    rez->nr_lectii = nr;
    for (int i = 0; i < nr; i++)
        if (lectie_din_json(cJSON_GetArrayItem(lectii, i), &rez->lectii[i], i + 1,
                            eroare, n) != 0)
            goto final;
    r = 0;

final:
    cJSON_Delete(radacina);            /* arborele cJSON nu mai trebuie */
    if (r != 0) materie_elibereaza(rez);
    return r;
}
