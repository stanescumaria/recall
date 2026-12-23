/* tests/test_models.c — creare și eliberare pentru structuri.
   Scurgerile de memorie le prinde `make asan`. */
#include <stdlib.h>
#include <string.h>
#include "teste.h"
#include "models.h"

static void test_text_copiaza(void)
{
    char *s = text_copiaza("Pointeri în C");
    VERIFICA(s != NULL && strcmp(s, "Pointeri în C") == 0);
    free(s);

    s = text_copiaza("");
    VERIFICA(s != NULL && s[0] == '\0');
    free(s);

    VERIFICA(text_copiaza(NULL) == NULL);

    /* un text peste limita de siguranță e refuzat */
    char *lung = malloc(MAX_TEXT_SIGURANTA + 2);
    VERIFICA(lung != NULL);
    if (lung != NULL) {
        memset(lung, 'a', MAX_TEXT_SIGURANTA + 1);
        lung[MAX_TEXT_SIGURANTA + 1] = '\0';
        VERIFICA(text_copiaza(lung) == NULL);
        lung[MAX_TEXT_SIGURANTA] = '\0';           /* exact la limită: acceptat */
        char *ok = text_copiaza(lung);
        VERIFICA(ok != NULL);
        free(ok);
        free(lung);
    }
}

static void test_arbore(void)
{
    NodArbore *rad = nod_creeaza("Pointeri", "Adrese de variabile", 0);
    VERIFICA(rad != NULL);
    if (rad == NULL) return;

    /* 10 copii: vectorul trebuie să crească de câteva ori cu realloc */
    for (int i = 0; i < 10; i++) {
        NodArbore *copil = nod_creeaza("Subpunct", NULL, i);
        VERIFICA(copil != NULL);
        VERIFICA(nod_adauga_copil(rad, copil) == 0);
    }
    VERIFICA(rad->nr_copii == 10);
    VERIFICA(rad->copii[9]->pagina_curs == 9);
    VERIFICA(strcmp(rad->copii[0]->explicatie, "") == 0);

    /* nepot */
    NodArbore *nepot = nod_creeaza("operatorul *", "dereferentiere", 3);
    VERIFICA(nod_adauga_copil(rad->copii[0], nepot) == 0);
    VERIFICA(rad->copii[0]->nr_copii == 1);

    VERIFICA(nod_creeaza(NULL, "x", 0) == NULL);
    VERIFICA(nod_adauga_copil(NULL, NULL) == -1);

    nod_elibereaza(rad);       /* eliberează tot arborele */
    nod_elibereaza(NULL);      /* nu trebuie să crape */
}

static void test_lectie_si_materie(void)
{
    Materie m = {0};
    m.nume = text_copiaza("PCLP");
    m.lectii = calloc(1, sizeof *m.lectii);
    VERIFICA(m.nume != NULL && m.lectii != NULL);
    if (m.lectii == NULL) { materie_elibereaza(&m); return; }
    m.nr_lectii = 1;

    Lectie *l = &m.lectii[0];
    l->titlu = text_copiaza("Pointeri în C");
    l->radacina = nod_creeaza("Pointeri", "", 0);

    l->intrebari = calloc(1, sizeof *l->intrebari);
    VERIFICA(l->intrebari != NULL);
    if (l->intrebari != NULL) {
        l->nr_intrebari = 1;
        IntrebareQuiz *q = &l->intrebari[0];
        q->id = text_copiaza("q1");
        q->intrebare = text_copiaza("Ce face *p?");
        q->variante[0] = text_copiaza("citeste valoarea");
        q->variante[1] = text_copiaza("da adresa");
        q->nr_variante = 2;
        q->corecte[0] = 0;
        q->nr_corecte = 1;
        q->explicatie = text_copiaza("*p e valoarea de la adresa din p");
    }

    l->exercitii = calloc(1, sizeof *l->exercitii);
    VERIFICA(l->exercitii != NULL);
    if (l->exercitii != NULL) {
        l->nr_exercitii = 1;
        l->exercitii[0].nivel = MEDIU;
        l->exercitii[0].enunt = text_copiaza("Scrie o functie swap cu pointeri.");
        lista_texte_adauga(&l->exercitii[0].solutie, "Pasul 1");
        lista_texte_adauga(&l->exercitii[0].solutie, "Pasul 2");
    }

    lista_texte_adauga(&l->ordine_pasi, "Verific intai X.");

    /* fișa: o secțiune cu exemplu și o rețetă rapidă */
    l->fisa.sectiuni = calloc(1, sizeof *l->fisa.sectiuni);
    l->fisa.retete = calloc(1, sizeof *l->fisa.retete);
    VERIFICA(l->fisa.sectiuni != NULL && l->fisa.retete != NULL);
    if (l->fisa.sectiuni != NULL) {
        l->fisa.nr_sectiuni = 1;
        SectiuneFisa *s = &l->fisa.sectiuni[0];
        s->titlu = text_copiaza("Pointeri");
        s->definitie = text_copiaza("Tin adrese.");
        lista_texte_adauga(&s->cum_aplici, "declar");
        s->exemplu_enunt = text_copiaza("int *p = &x;");
        lista_texte_adauga(&s->exemplu_pasi, "p arata spre x");
        lista_texte_adauga(&s->greseli, "*p pe NULL");
    }
    if (l->fisa.retete != NULL) {
        l->fisa.nr_retete = 1;
        l->fisa.retete[0].daca_mi_se_cere = text_copiaza("X");
        l->fisa.retete[0].fac = text_copiaza("Y");
    }

    materie_elibereaza(&m);    /* eliberează materia, lecția și tot ce e în ea */
    VERIFICA(m.nume == NULL && m.lectii == NULL && m.nr_lectii == 0);
    materie_elibereaza(&m);    /* a doua oară: nu are ce elibera, nu crapă */
}

static void test_liste(void)
{
    ListaTexte l = {0};
    for (int i = 0; i < 20; i++)
        VERIFICA(lista_texte_adauga(&l, "nume") == 0);
    VERIFICA(l.nr == 20);
    VERIFICA(lista_texte_adauga(&l, NULL) == -1);
    lista_texte_elibereaza(&l);
    VERIFICA(l.v == NULL && l.nr == 0);

    ListaWeakSpots ws = {0};
    ws.v = calloc(2, sizeof *ws.v);
    VERIFICA(ws.v != NULL);
    if (ws.v != NULL) {
        ws.cap = 2;
        ws.v[0].materie = text_copiaza("PCLP");
        ws.v[0].lectie = text_copiaza("Pointeri");
        ws.v[0].id_intrebare = text_copiaza("q1");
        ws.nr = 1;
    }
    lista_weak_spots_elibereaza(&ws);
    VERIFICA(ws.v == NULL);
}

void teste_models(void)
{
    test_text_copiaza();
    test_arbore();
    test_lectie_si_materie();
    test_liste();
}
