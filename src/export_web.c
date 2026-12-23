/* src/export_web.c — transformă structurile din models.h în JSON pentru pagină.
 *
 * Fiecare funcție `..._in_json` întoarce un obiect cJSON nou sau NULL dacă nu
 * mai e memorie. Cine îl primește îl pune în alt obiect sau îl eliberează.
 */
#include <stdlib.h>
#include <string.h>
#include "cJSON.h"
#include "export_web.h"
#include "storage.h"
#include "study_engine.h"
#include "weak_spots.h"

/* ---------- ajutoare ---------- */

/* Pune un text în obiect. Un câmp lipsă (NULL) devine text gol, ca pagina
   să nu verifice de fiecare dată. 1 = succes. */
static int pune_text(cJSON *o, const char *nume, const char *text)
{
    return cJSON_AddStringToObject(o, nume, text != NULL ? text : "") != NULL;
}

static int pune_numar(cJSON *o, const char *nume, int x)
{
    return cJSON_AddNumberToObject(o, nume, x) != NULL;
}

/* Mută `copil` în obiect, respectiv în listă. Dacă nu reușește, îl eliberează. */
static int pune_obiect(cJSON *o, const char *nume, cJSON *copil)
{
    if (copil != NULL && cJSON_AddItemToObject(o, nume, copil)) return 1;
    cJSON_Delete(copil);
    return 0;
}

static int pune_in_lista(cJSON *lista, cJSON *copil)
{
    if (copil != NULL && cJSON_AddItemToArray(lista, copil)) return 1;
    cJSON_Delete(copil);
    return 0;
}

/* Întoarce obiectul dacă totul a mers, altfel îl eliberează și întoarce NULL. */
static cJSON *gata(cJSON *o, int ok)
{
    if (ok) return o;
    cJSON_Delete(o);
    return NULL;
}

static cJSON *texte_in_json(const ListaTexte *l)
{
    cJSON *v = cJSON_CreateArray();
    int ok = (v != NULL);
    for (int i = 0; ok && i < l->nr; i++)
        ok = pune_in_lista(v, cJSON_CreateString(l->v[i]));
    return gata(v, ok);
}

/* ---------- părțile unei lecții ---------- */

static cJSON *nod_in_json(const NodArbore *nod)
{
    cJSON *o = cJSON_CreateObject();
    int ok = pune_text(o, "titlu", nod->titlu)
          && pune_text(o, "explicatie", nod->explicatie)
          && pune_numar(o, "pagina_curs", nod->pagina_curs);
    cJSON *copii = ok ? cJSON_AddArrayToObject(o, "copii") : NULL;
    ok = (copii != NULL);
    for (int i = 0; ok && i < nod->nr_copii; i++)
        ok = pune_in_lista(copii, nod_in_json(nod->copii[i]));
    return gata(o, ok);
}

static cJSON *intrebare_in_json(const Lectie *l, const IntrebareQuiz *q)
{
    cJSON *o = cJSON_CreateObject();
    cJSON *variante = cJSON_CreateArray();
    int ok = (variante != NULL);
    for (int i = 0; ok && i < q->nr_variante; i++)
        ok = pune_in_lista(variante, cJSON_CreateString(q->variante[i]));
    if (!ok) {
        cJSON_Delete(variante);
        variante = NULL;
    }
    ok = pune_obiect(o, "variante", variante)
      && pune_obiect(o, "corecte", cJSON_CreateIntArray(q->corecte, q->nr_corecte))
      && pune_text(o, "id", q->id)
      && pune_text(o, "intrebare", q->intrebare)
      && pune_text(o, "explicatie", q->explicatie)
      && pune_text(o, "sectiune_teorie", q->sectiune_teorie)
      /* căutarea teoriei rămâne în C; pagina primește direct textul */
      && pune_text(o, "teorie", teorie_gaseste(l, q->sectiune_teorie));
    return gata(o, ok);
}

static cJSON *exercitiu_in_json(const Exercitiu *e)
{
    static const char *NIVELURI[] = { "USOR", "MEDIU", "APROFUNDARE" };
    cJSON *o = cJSON_CreateObject();
    int ok = pune_text(o, "nivel", NIVELURI[e->nivel])
          && pune_text(o, "teorie_necesara", e->teorie_necesara)
          && pune_text(o, "enunt", e->enunt)
          && pune_text(o, "indiciu", e->indiciu)
          && pune_obiect(o, "solutie", texte_in_json(&e->solutie))
          && pune_text(o, "sectiune_teorie", e->sectiune_teorie);
    return gata(o, ok);
}

static cJSON *sectiune_in_json(const SectiuneFisa *s)
{
    cJSON *o = cJSON_CreateObject();
    int ok = pune_text(o, "titlu", s->titlu)
          && pune_text(o, "definitie", s->definitie)
          && pune_obiect(o, "cum_aplici", texte_in_json(&s->cum_aplici))
          && pune_text(o, "cum_recunosc", s->cum_recunosc)
          && pune_text(o, "exemplu_enunt", s->exemplu_enunt)
          && pune_obiect(o, "exemplu_pasi", texte_in_json(&s->exemplu_pasi))
          && pune_obiect(o, "greseli", texte_in_json(&s->greseli))
          && pune_numar(o, "pagina_curs", s->pagina_curs);
    return gata(o, ok);
}

static cJSON *reteta_in_json(const RetetaRapida *r)
{
    cJSON *o = cJSON_CreateObject();
    int ok = pune_text(o, "daca_mi_se_cere", r->daca_mi_se_cere)
          && pune_text(o, "fac", r->fac);
    return gata(o, ok);
}

/* `fisier` + `nr` spun de unde vine lecția; la fel sunt notate și greșelile. */
static cJSON *lectie_in_json(const Lectie *l, const char *fisier, int nr)
{
    cJSON *o = cJSON_CreateObject();
    int ok = pune_text(o, "fisier", fisier)
          && pune_numar(o, "nr", nr)
          && pune_text(o, "titlu", l->titlu)
          && pune_obiect(o, "arbore", nod_in_json(l->radacina))
          && pune_obiect(o, "ordine_pasi", texte_in_json(&l->ordine_pasi));

    cJSON *intrebari = ok ? cJSON_AddArrayToObject(o, "intrebari") : NULL;
    cJSON *exercitii = ok ? cJSON_AddArrayToObject(o, "exercitii") : NULL;
    cJSON *sectiuni  = ok ? cJSON_AddArrayToObject(o, "sectiuni") : NULL;
    cJSON *retete    = ok ? cJSON_AddArrayToObject(o, "retete") : NULL;
    ok = intrebari != NULL && exercitii != NULL && sectiuni != NULL && retete != NULL;

    for (int i = 0; ok && i < l->nr_intrebari; i++)
        ok = pune_in_lista(intrebari, intrebare_in_json(l, &l->intrebari[i]));
    for (int i = 0; ok && i < l->nr_exercitii; i++)
        ok = pune_in_lista(exercitii, exercitiu_in_json(&l->exercitii[i]));
    for (int i = 0; ok && i < l->fisa.nr_sectiuni; i++)
        ok = pune_in_lista(sectiuni, sectiune_in_json(&l->fisa.sectiuni[i]));
    for (int i = 0; ok && i < l->fisa.nr_retete; i++)
        ok = pune_in_lista(retete, reteta_in_json(&l->fisa.retete[i]));
    return gata(o, ok);
}

/* ---------- toate materiile ---------- */

/* Adaugă în `lectii` tot ce e într-un fișier de lecție.
   Întoarce câte a adăugat, 0 dacă fișierul e stricat, -1 = fără memorie. */
static int adauga_fisier(cJSON *lectii, const char *radacina, const char *materie,
                         const char *fisier, FILE *out)
{
    Materie m = {0};
    char eroare[300];
    if (lectie_incarca(radacina, materie, fisier, &m, eroare, sizeof eroare) != 0) {
        fprintf(out, "Am sarit peste lectia \"%s\" din %s: %s\n", fisier, materie, eroare);
        return 0;
    }
    int ok = 1;
    for (int i = 0; ok && i < m.nr_lectii; i++)
        ok = pune_in_lista(lectii, lectie_in_json(&m.lectii[i], fisier, i));
    int cate = m.nr_lectii;
    materie_elibereaza(&m);
    return ok ? cate : -1;
}

/* Adaugă o materie cu toate lecțiile ei. La fel: câte lecții sau -1. */
static int adauga_materie(cJSON *materii, const char *radacina, const char *nume,
                          FILE *out, char *eroare, size_t n)
{
    ListaTexte fisiere = {0};
    if (lectii_listeaza(radacina, nume, &fisiere, eroare, n) != 0) return -1;

    cJSON *o = cJSON_CreateObject();
    cJSON *lectii = pune_text(o, "nume", nume) ? cJSON_AddArrayToObject(o, "lectii") : NULL;
    int total = (lectii != NULL) ? 0 : -1;
    for (int i = 0; total >= 0 && i < fisiere.nr; i++) {
        int cate = adauga_fisier(lectii, radacina, nume, fisiere.v[i], out);
        total = (cate < 0) ? -1 : total + cate;
    }
    lista_texte_elibereaza(&fisiere);

    if (total < 0) cJSON_Delete(o);
    else if (!pune_in_lista(materii, o)) total = -1;
    if (total < 0) snprintf(eroare, n, "memorie insuficienta");
    return total;
}

int web_exporta(const char *radacina, const ListaWeakSpots *ws, const char *prompt,
                const char *ai, const char *cale, FILE *out, char *eroare, size_t n)
{
    ListaTexte nume = {0};
    if (materii_listeaza(radacina, &nume, eroare, n) != 0) return -1;

    snprintf(eroare, n, "memorie insuficienta");
    cJSON *rad = cJSON_CreateObject();
    cJSON *materii = cJSON_AddArrayToObject(rad, "materii");
    int total = (materii != NULL
                 && pune_obiect(rad, "weak_spots", weak_spots_in_json(ws))
                 && pune_text(rad, "prompt", prompt)
                 && pune_text(rad, "ai", ai)) ? 0 : -1;

    for (int i = 0; total >= 0 && i < nume.nr; i++) {
        int cate = adauga_materie(materii, radacina, nume.v[i], out, eroare, n);
        total = (cate < 0) ? -1 : total + cate;
    }
    lista_texte_elibereaza(&nume);

    if (total >= 0) {
        char *text = cJSON_Print(rad);
        if (text == NULL) snprintf(eroare, n, "memorie insuficienta");
        if (text == NULL || fisier_scrie(cale, text, eroare, n) != 0) total = -1;
        cJSON_free(text);
    }
    cJSON_Delete(rad);
    return total;
}
