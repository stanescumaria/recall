/* src/models.c — creare și eliberare pentru structurile din models.h */
#include <stdlib.h>
#include <string.h>
#include "models.h"

char *text_copiaza(const char *s)
{
    if (s == NULL) return NULL;
    size_t lung = strlen(s);
    if (lung > MAX_TEXT_SIGURANTA) return NULL;

    char *copie = malloc(lung + 1);        /* +1 pentru '\0' de la final */
    if (copie == NULL) return NULL;
    memcpy(copie, s, lung + 1);
    return copie;
}

NodArbore *nod_creeaza(const char *titlu, const char *explicatie, int pagina_curs)
{
    NodArbore *n = calloc(1, sizeof *n);   /* calloc: toate câmpurile pe 0/NULL */
    if (n == NULL) return NULL;

    n->titlu = text_copiaza(titlu);
    n->explicatie = text_copiaza(explicatie != NULL ? explicatie : "");
    if (n->titlu == NULL || n->explicatie == NULL) {
        nod_elibereaza(n);
        return NULL;
    }
    n->pagina_curs = pagina_curs;
    return n;
}

int nod_adauga_copil(NodArbore *parinte, NodArbore *copil)
{
    if (parinte == NULL || copil == NULL) return -1;

    if (parinte->nr_copii == parinte->cap_copii) {   /* vectorul e plin */
        int nou = parinte->cap_copii ? parinte->cap_copii * 2 : 4;
        NodArbore **tmp = realloc(parinte->copii, (size_t)nou * sizeof *tmp);
        if (tmp == NULL) return -1;                  /* vectorul vechi rămâne valid */
        parinte->copii = tmp;
        parinte->cap_copii = nou;
    }
    parinte->copii[parinte->nr_copii++] = copil;
    return 0;
}

void nod_elibereaza(NodArbore *n)
{
    if (n == NULL) return;
    for (int i = 0; i < n->nr_copii; i++)
        nod_elibereaza(n->copii[i]);       /* întâi copiii, apoi nodul */
    free(n->copii);
    free(n->titlu);
    free(n->explicatie);
    free(n);
}

void intrebare_elibereaza(IntrebareQuiz *q)
{
    if (q == NULL) return;
    free(q->id);
    free(q->intrebare);
    for (int i = 0; i < MAX_VARIANTE; i++)
        free(q->variante[i]);
    free(q->explicatie);
    free(q->sectiune_teorie);
    memset(q, 0, sizeof *q);
}

void exercitiu_elibereaza(Exercitiu *e)
{
    if (e == NULL) return;
    free(e->enunt);
    free(e->indiciu);
    free(e->solutie);
    free(e->sectiune_teorie);
    memset(e, 0, sizeof *e);
}

void lectie_elibereaza(Lectie *l)
{
    if (l == NULL) return;
    free(l->titlu);
    nod_elibereaza(l->radacina);
    for (int i = 0; i < l->nr_intrebari; i++)
        intrebare_elibereaza(&l->intrebari[i]);
    free(l->intrebari);
    for (int i = 0; i < l->nr_exercitii; i++)
        exercitiu_elibereaza(&l->exercitii[i]);
    free(l->exercitii);
    memset(l, 0, sizeof *l);
}

void materie_elibereaza(Materie *m)
{
    if (m == NULL) return;
    free(m->nume);
    for (int i = 0; i < m->nr_lectii; i++)
        lectie_elibereaza(&m->lectii[i]);
    free(m->lectii);
    memset(m, 0, sizeof *m);
}

void lista_weak_spots_elibereaza(ListaWeakSpots *l)
{
    if (l == NULL) return;
    for (int i = 0; i < l->nr; i++)
        free(l->v[i].id_intrebare);
    free(l->v);
    memset(l, 0, sizeof *l);
}

int lista_nume_adauga(ListaNume *l, const char *nume)
{
    if (l == NULL || nume == NULL) return -1;

    if (l->nr == l->cap) {
        int nou = l->cap ? l->cap * 2 : 8;
        char **tmp = realloc(l->v, (size_t)nou * sizeof *tmp);
        if (tmp == NULL) return -1;
        l->v = tmp;
        l->cap = nou;
    }
    char *copie = text_copiaza(nume);
    if (copie == NULL) return -1;
    l->v[l->nr++] = copie;
    return 0;
}

void lista_nume_elibereaza(ListaNume *l)
{
    if (l == NULL) return;
    for (int i = 0; i < l->nr; i++)
        free(l->v[i]);
    free(l->v);
    memset(l, 0, sizeof *l);
}
