/* src/weak_spots.c — regula de repetare, salvarea pe disc și recapitularea. */
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "cJSON.h"
#include "storage.h"
#include "study_engine.h"
#include "weak_spots.h"

#define MAX_INTERVAL 365
#define MAX_DATA     1e11        /* limită pentru dată, contra fișierelor stricate */

/* ---------- regula ---------- */

/* Pe Mac, „Demo” și „demo” sunt același fișier, deci numele se compară fără
   să conteze literele mari. `lectie` = NULL se potrivește cu orice lecție. */
static int e_din(const WeakSpot *w, const char *materie, const char *lectie)
{
    return strcasecmp(w->materie, materie) == 0
        && (lectie == NULL || strcasecmp(w->lectie, lectie) == 0);
}

/* Miezul nopții de peste `zile` zile. Așa „mâine” înseamnă oricând mâine, nu
   peste exact 24 de ore. mktime rezolvă singur sfârșitul de lună și ora de vară. */
static time_t peste_zile(time_t acum, int zile)
{
    struct tm t = *localtime(&acum);
    t.tm_hour = t.tm_min = t.tm_sec = 0;
    t.tm_mday += zile;
    t.tm_isdst = -1;
    return mktime(&t);
}

/* Adaugă un element nou, cu contoarele pe 0. NULL = memorie insuficientă. */
static WeakSpot *adauga(ListaWeakSpots *l, const char *materie, const char *lectie,
                        int nr_lectie, const char *id)
{
    if (l->nr == l->cap) {
        int nou = l->cap ? l->cap * 2 : 8;
        WeakSpot *tmp = realloc(l->v, (size_t)nou * sizeof *tmp);
        if (tmp == NULL) return NULL;           /* l->v vechi rămâne valid */
        l->v = tmp;
        l->cap = nou;
    }
    WeakSpot w = {0};
    w.materie = text_copiaza(materie);
    w.lectie = text_copiaza(lectie);
    w.id_intrebare = text_copiaza(id);
    w.nr_lectie = nr_lectie;
    if (w.materie == NULL || w.lectie == NULL || w.id_intrebare == NULL) {
        weak_spot_elibereaza(&w);
        return NULL;
    }
    l->v[l->nr] = w;
    return &l->v[l->nr++];
}

int weak_spot_de_repetat(const WeakSpot *w, time_t acum)
{
    return !w->stapanita && acum >= w->urmatoarea_afisare;
}

int weak_spots_cate_de_repetat(const ListaWeakSpots *l, time_t acum)
{
    int total = 0;
    for (int i = 0; i < l->nr; i++)
        total += weak_spot_de_repetat(&l->v[i], acum);
    return total;
}

int weak_spots_cate_nestapanite(const ListaWeakSpots *l)
{
    int total = 0;
    for (int i = 0; i < l->nr; i++)
        total += !l->v[i].stapanita;
    return total;
}

int weak_spots_inregistreaza(ListaWeakSpots *l, const char *materie, const char *lectie,
                             int nr_lectie, const char *id, int corect, time_t acum)
{
    if (l == NULL || materie == NULL || lectie == NULL || id == NULL) return -1;

    WeakSpot *w = NULL;
    for (int i = 0; i < l->nr && w == NULL; i++)
        if (e_din(&l->v[i], materie, lectie) && l->v[i].nr_lectie == nr_lectie
            && strcmp(l->v[i].id_intrebare, id) == 0)
            w = &l->v[i];

    if (corect) {
        if (w == NULL || !weak_spot_de_repetat(w, acum)) return 0;
        w->corecte_consecutive++;
        if (w->corecte_consecutive >= CORECTE_PENTRU_STAPANIRE) {
            w->stapanita = 1;
            return 0;
        }
        w->interval_zile *= 2;
    } else {
        if (w == NULL) w = adauga(l, materie, lectie, nr_lectie, id);
        if (w == NULL) return -1;
        w->nr_greseli++;
        w->corecte_consecutive = 0;
        w->stapanita = 0;
        w->interval_zile = 1;
    }
    w->urmatoarea_afisare = peste_zile(acum, w->interval_zile);
    return 0;
}

int weak_spots_sterge(ListaWeakSpots *l, const char *materie, const char *lectie)
{
    int pastrate = 0, total = l->nr;
    for (int i = 0; i < total; i++) {
        if (e_din(&l->v[i], materie, lectie)) weak_spot_elibereaza(&l->v[i]);
        else l->v[pastrate++] = l->v[i];
    }
    l->nr = pastrate;
    return total - pastrate;
}

int weak_spots_redenumeste(ListaWeakSpots *l, const char *materie, const char *lectie,
                           const char *nou)
{
    for (int i = 0; i < l->nr; i++) {
        WeakSpot *w = &l->v[i];
        if (!e_din(w, materie, lectie)) continue;
        char *copie = text_copiaza(nou);
        if (copie == NULL) return -1;
        char **camp = (lectie == NULL) ? &w->materie : &w->lectie;
        free(*camp);
        *camp = copie;
    }
    return 0;
}

/* ---------- salvare ---------- */

static cJSON *weak_spot_in_json(const WeakSpot *w)
{
    cJSON *o = cJSON_CreateObject();
    if (o == NULL) return NULL;
    if (cJSON_AddStringToObject(o, "materie", w->materie) == NULL
        || cJSON_AddStringToObject(o, "lectie", w->lectie) == NULL
        || cJSON_AddNumberToObject(o, "nr_lectie", w->nr_lectie) == NULL
        || cJSON_AddStringToObject(o, "id", w->id_intrebare) == NULL
        || cJSON_AddNumberToObject(o, "greseli", w->nr_greseli) == NULL
        || cJSON_AddNumberToObject(o, "corecte_la_rand", w->corecte_consecutive) == NULL
        || cJSON_AddNumberToObject(o, "interval_zile", w->interval_zile) == NULL
        || cJSON_AddNumberToObject(o, "urmatoarea_afisare", (double)w->urmatoarea_afisare) == NULL
        || cJSON_AddBoolToObject(o, "stapanita", w->stapanita) == NULL) {
        cJSON_Delete(o);
        return NULL;
    }
    return o;
}

/* Toată lista ca text JSON alocat (se eliberează cu cJSON_free), sau NULL. */
static char *lista_in_text(const ListaWeakSpots *l)
{
    cJSON *rad = cJSON_CreateObject();
    cJSON *v = cJSON_AddArrayToObject(rad, "weak_spots");
    int ok = (v != NULL);
    for (int i = 0; ok && i < l->nr; i++) {
        cJSON *o = weak_spot_in_json(&l->v[i]);
        ok = (o != NULL && cJSON_AddItemToArray(v, o));
    }
    char *text = ok ? cJSON_Print(rad) : NULL;
    cJSON_Delete(rad);
    return text;
}

int weak_spots_salveaza(const ListaWeakSpots *l, const char *cale, char *eroare, size_t n)
{
    char *text = lista_in_text(l);
    if (text == NULL) {
        snprintf(eroare, n, "memorie insuficienta");
        return -1;
    }

    /* Scriem întâi într-un fișier alăturat și abia la final îi dăm numele bun:
       dacă programul se oprește la jumătate, lista veche rămâne întreagă. */
    char temporar[MAX_CALE];
    int lung = snprintf(temporar, sizeof temporar, "%s.tmp", cale);
    FILE *f = (lung > 0 && lung < (int)sizeof temporar) ? fopen(temporar, "wb") : NULL;
    int ok = 0;
    if (f != NULL) {
        ok = (fputs(text, f) != EOF);
        if (fclose(f) != 0) ok = 0;
        if (ok) ok = (rename(temporar, cale) == 0);
        if (!ok) remove(temporar);
    }
    cJSON_free(text);
    if (!ok) snprintf(eroare, n, "nu pot scrie fisierul \"%s\"", cale);
    return ok ? 0 : -1;
}

/* ---------- citire ---------- */

static const char *camp_text(const cJSON *o, const char *nume)
{
    const cJSON *c = cJSON_GetObjectItemCaseSensitive(o, nume);
    return (cJSON_IsString(c) && c->valuestring[0] != '\0') ? c->valuestring : NULL;
}

/* Număr întreg între `min` și `max`. 0 = succes. */
static int camp_numar(const cJSON *o, const char *nume, double min, double max, double *rez)
{
    const cJSON *c = cJSON_GetObjectItemCaseSensitive(o, nume);
    if (!cJSON_IsNumber(c)) return -1;
    double x = c->valuedouble;
    if (!(x >= min && x <= max) || x != (double)(long long)x) return -1;
    *rez = x;
    return 0;
}

static int weak_spot_din_json(const cJSON *o, ListaWeakSpots *l)
{
    const char *materie = camp_text(o, "materie");
    const char *lectie = camp_text(o, "lectie");
    const char *id = camp_text(o, "id");
    const cJSON *stapanita = cJSON_GetObjectItemCaseSensitive(o, "stapanita");
    double nr_lectie, greseli, corecte, interval, data;

    if (materie == NULL || lectie == NULL || id == NULL || !cJSON_IsBool(stapanita)
        || camp_numar(o, "nr_lectie", 0, 1000, &nr_lectie) != 0
        || camp_numar(o, "greseli", 1, 1e9, &greseli) != 0
        || camp_numar(o, "corecte_la_rand", 0, CORECTE_PENTRU_STAPANIRE, &corecte) != 0
        || camp_numar(o, "interval_zile", 1, MAX_INTERVAL, &interval) != 0
        || camp_numar(o, "urmatoarea_afisare", 0, MAX_DATA, &data) != 0)
        return -1;

    WeakSpot *w = adauga(l, materie, lectie, (int)nr_lectie, id);
    if (w == NULL) return -1;
    w->nr_greseli = (int)greseli;
    w->corecte_consecutive = (int)corecte;
    w->interval_zile = (int)interval;
    w->urmatoarea_afisare = (time_t)data;
    w->stapanita = cJSON_IsTrue(stapanita);
    return 0;
}

int weak_spots_citeste(ListaWeakSpots *l, const char *cale, char *eroare, size_t n)
{
    memset(l, 0, sizeof *l);

    FILE *f = fopen(cale, "rb");
    if (f == NULL && errno == ENOENT) return 0;      /* prima pornire: nicio greșeală */
    if (f != NULL) fclose(f);

    char *text = fisier_citeste(cale, eroare, n);
    if (text == NULL) return -1;
    cJSON *rad = cJSON_Parse(text);
    free(text);

    const cJSON *v = cJSON_GetObjectItemCaseSensitive(rad, "weak_spots");
    int ok = cJSON_IsArray(v), i = 0;
    if (!ok) snprintf(eroare, n, "\"%s\" nu e un fisier Weak Spots valid", cale);

    const cJSON *o;
    cJSON_ArrayForEach(o, v) {
        i++;
        if (ok && weak_spot_din_json(o, l) != 0) {
            snprintf(eroare, n, "\"%s\": elementul %d nu e valid", cale, i);
            ok = 0;
        }
    }
    cJSON_Delete(rad);
    if (!ok) lista_weak_spots_elibereaza(l);
    return ok ? 0 : -1;
}

/* ---------- afișare și recapitulare ---------- */

/* Găsește întrebarea în lecția încărcată. NULL dacă lecția s-a schimbat între timp. */
static const IntrebareQuiz *intrebare_gaseste(const Materie *m, const WeakSpot *w)
{
    if (w->nr_lectie >= m->nr_lectii) return NULL;
    const Lectie *l = &m->lectii[w->nr_lectie];
    for (int i = 0; i < l->nr_intrebari; i++)
        if (strcmp(l->intrebari[i].id, w->id_intrebare) == 0) return &l->intrebari[i];
    return NULL;
}

void weak_spots_afiseaza(const ListaWeakSpots *l, const char *radacina, time_t acum,
                         FILE *out)
{
    if (l->nr == 0) {
        fprintf(out, "  (nicio greseala inca)\n");
        return;
    }
    for (int i = 0; i < l->nr; i++) {
        const WeakSpot *w = &l->v[i];
        Materie m = {0};
        char eroare[256];
        const IntrebareQuiz *q = NULL;
        if (lectie_incarca(radacina, w->materie, w->lectie, &m, eroare, sizeof eroare) == 0)
            q = intrebare_gaseste(&m, w);

        fprintf(out, "%d. %s\n", i + 1, q != NULL ? q->intrebare : "(intrebarea nu mai exista)");
        fprintf(out, "   %s / %s, greseli: %d, ", w->materie, w->lectie, w->nr_greseli);
        if (w->stapanita) {
            fprintf(out, "stapanita\n");
        } else if (weak_spot_de_repetat(w, acum)) {
            fprintf(out, "de repetat azi\n");
        } else {
            char data[16];
            strftime(data, sizeof data, "%d.%m.%Y", localtime(&w->urmatoarea_afisare));
            fprintf(out, "revine pe %s\n", data);
        }
        materie_elibereaza(&m);
    }
}

int weak_spots_repeta(ListaWeakSpots *l, const char *radacina, int toate, int amestecat,
                      time_t acum, FILE *in, FILE *out)
{
    int total = toate ? weak_spots_cate_nestapanite(l) : weak_spots_cate_de_repetat(l, acum);
    int nr = 0, raspunse = 0, corecte = 0;
    if (total == 0) {
        fprintf(out, "Nimic de repetat.\n");
        return 0;
    }

    for (int i = 0; i < l->nr; i++) {
        WeakSpot *w = &l->v[i];
        if (toate ? w->stapanita : !weak_spot_de_repetat(w, acum)) continue;
        fprintf(out, "\n[%d/%d] %s / %s\n", ++nr, total, w->materie, w->lectie);

        Materie m = {0};
        char eroare[256] = "intrebarea nu mai exista in lectie";
        const IntrebareQuiz *q = NULL;
        if (lectie_incarca(radacina, w->materie, w->lectie, &m, eroare, sizeof eroare) == 0)
            q = intrebare_gaseste(&m, w);
        if (q == NULL) {
            fprintf(out, "Sar peste: %s\n", eroare);
            materie_elibereaza(&m);
            continue;
        }

        int r = quiz_intreaba(&m.lectii[w->nr_lectie], q, amestecat, in, out);
        materie_elibereaza(&m);
        if (r < 0) break;                       /* te-ai oprit cu q */
        raspunse++;
        corecte += r;
        if (weak_spots_inregistreaza(l, w->materie, w->lectie, w->nr_lectie,
                                     w->id_intrebare, r, acum) != 0) return -1;
        if (w->stapanita) fprintf(out, "Bravo, intrebarea e stapanita!\n");
    }
    fprintf(out, "\nAi stiut %d din %d.", corecte, raspunse);
    if (!toate) fprintf(out, " Mai ai %d de repetat azi.", weak_spots_cate_de_repetat(l, acum));
    fprintf(out, "\n");
    return 0;
}
