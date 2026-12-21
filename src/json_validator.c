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

    const cJSON *corect = cJSON_GetObjectItemCaseSensitive(j, "corect");
    if (corect == NULL) {
        snprintf(eroare, n, "%s: lipseste \"corect\"", unde);
        return -1;
    }
    if (intreg(corect, &q->corect) != 0) {
        snprintf(eroare, n, "%s: \"corect\" trebuie sa fie un numar intreg", unde);
        return -1;
    }
    if (q->corect < 0 || q->corect >= nr) {
        snprintf(eroare, n, "%s: \"corect\"=%d este in afara variantelor (0..%d)",
                 unde, q->corect, nr - 1);
        return -1;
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
    if (s != NULL && strcmp(s, "usor") == 0)             e->nivel = USOR;
    else if (s != NULL && strcmp(s, "mediu") == 0)       e->nivel = MEDIU;
    else if (s != NULL && strcmp(s, "aprofundare") == 0) e->nivel = APROFUNDARE;
    else {
        snprintf(eroare, n, "%s: \"nivel\" trebuie sa fie \"usor\", \"mediu\" sau \"aprofundare\"", unde);
        return -1;
    }
    if ((e->enunt = text_obligatoriu(j, "enunt", unde, eroare, n)) == NULL) return -1;
    if ((e->solutie = text_obligatoriu(j, "solutie", unde, eroare, n)) == NULL) return -1;
    if ((e->indiciu = text_optional(j, "indiciu", unde, eroare, n)) == NULL) return -1;
    if ((e->sectiune_teorie = text_optional(j, "sectiune_teorie", unde, eroare, n)) == NULL) return -1;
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
