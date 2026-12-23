/* tests/test_weak.c — regula Weak Spots, salvarea și recapitularea.
   Data e inventată (`la_ora`), ca să nu așteptăm până mâine. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "teste.h"
#include "storage.h"
#include "weak_spots.h"

#define RAD    "tests/tmp_date"
#define FISIER "tests/tmp_weak.json"

static char eroare[256];

/* 27 martie 2027 + `zi` zile, la ora dată. În noaptea de 27 spre 28 se schimbă
   ora în România, deci verificăm și ziua care are doar 23 de ore. */
static time_t la_ora(int zi, int ora)
{
    struct tm t = {0};
    t.tm_year = 2027 - 1900;
    t.tm_mon = 2;
    t.tm_mday = 27 + zi;
    t.tm_hour = ora;
    t.tm_isdst = -1;
    return mktime(&t);
}

static int noteaza(ListaWeakSpots *l, const char *id, int corect, time_t acum)
{
    return weak_spots_inregistreaza(l, "PCLP", "Pointeri", 0, id, corect, acum);
}

static void test_regula(void)
{
    ListaWeakSpots l = {0};

    /* corectă din prima: nu are ce căuta în listă */
    VERIFICA(noteaza(&l, "q01", 1, la_ora(0, 20)) == 0 && l.nr == 0);

    /* greșită seara: revine de mâine dimineață, nu în aceeași seară */
    VERIFICA(noteaza(&l, "q01", 0, la_ora(0, 20)) == 0 && l.nr == 1);
    VERIFICA(l.v[0].nr_greseli == 1 && l.v[0].interval_zile == 1);
    VERIFICA(!weak_spot_de_repetat(&l.v[0], la_ora(0, 23)));
    VERIFICA(weak_spot_de_repetat(&l.v[0], la_ora(1, 0)));
    VERIFICA(weak_spots_cate_de_repetat(&l, la_ora(1, 8)) == 1);

    /* corect înainte de termen: nu se numără */
    noteaza(&l, "q01", 1, la_ora(0, 21));
    VERIFICA(l.v[0].corecte_consecutive == 0 && l.v[0].interval_zile == 1);

    /* mâine corect -> peste 2 zile; apoi -> peste 4; apoi stăpânită */
    noteaza(&l, "q01", 1, la_ora(1, 8));
    VERIFICA(l.v[0].corecte_consecutive == 1 && l.v[0].interval_zile == 2);
    VERIFICA(!weak_spot_de_repetat(&l.v[0], la_ora(2, 23)));
    VERIFICA(weak_spot_de_repetat(&l.v[0], la_ora(3, 0)));
    noteaza(&l, "q01", 1, la_ora(3, 8));
    VERIFICA(l.v[0].interval_zile == 4 && !l.v[0].stapanita);
    VERIFICA(!weak_spot_de_repetat(&l.v[0], la_ora(6, 23)));
    noteaza(&l, "q01", 1, la_ora(7, 8));
    VERIFICA(l.v[0].stapanita == 1);
    VERIFICA(!weak_spot_de_repetat(&l.v[0], la_ora(300, 8)));

    /* greșită după ce era stăpânită: o ia de la capăt */
    noteaza(&l, "q01", 0, la_ora(10, 8));
    VERIFICA(l.nr == 1 && !l.v[0].stapanita && l.v[0].nr_greseli == 2);
    VERIFICA(l.v[0].corecte_consecutive == 0 && l.v[0].interval_zile == 1);

    /* o greșeală la mijloc strică șirul de răspunsuri corecte */
    noteaza(&l, "q01", 1, la_ora(11, 8));
    noteaza(&l, "q01", 0, la_ora(13, 8));
    VERIFICA(l.v[0].corecte_consecutive == 0 && l.v[0].interval_zile == 1);

    VERIFICA(weak_spots_inregistreaza(NULL, "a", "b", 0, "q", 0, 0) == -1);
    VERIFICA(weak_spots_inregistreaza(&l, "a", "b", 0, NULL, 0, 0) == -1);
    lista_weak_spots_elibereaza(&l);
}

static void test_chei(void)
{
    ListaWeakSpots l = {0};
    time_t t = la_ora(0, 10);

    /* același id în lecții diferite = întrebări diferite */
    weak_spots_inregistreaza(&l, "PCLP", "Pointeri", 0, "q01", 0, t);
    weak_spots_inregistreaza(&l, "PCLP", "Vectori", 0, "q01", 0, t);
    weak_spots_inregistreaza(&l, "PCLP", "Vectori", 1, "q01", 0, t);
    weak_spots_inregistreaza(&l, "USO", "Pointeri", 0, "q01", 0, t);
    VERIFICA(l.nr == 4);
    /* pe Mac, „pointeri” e același fișier cu „Pointeri” */
    weak_spots_inregistreaza(&l, "pclp", "pointeri", 0, "q01", 0, t);
    VERIFICA(l.nr == 4 && l.v[0].nr_greseli == 2);

    VERIFICA(weak_spots_redenumeste(&l, "PCLP", "Pointeri", "Adrese") == 0);
    VERIFICA(strcmp(l.v[0].lectie, "Adrese") == 0 && strcmp(l.v[3].lectie, "Pointeri") == 0);
    VERIFICA(weak_spots_redenumeste(&l, "PCLP", NULL, "Programare") == 0);
    VERIFICA(strcmp(l.v[1].materie, "Programare") == 0 && strcmp(l.v[3].materie, "USO") == 0);

    VERIFICA(weak_spots_sterge(&l, "Programare", "Vectori") == 2);
    VERIFICA(l.nr == 2 && strcmp(l.v[1].materie, "USO") == 0);
    VERIFICA(weak_spots_sterge(&l, "USO", NULL) == 1);
    VERIFICA(weak_spots_sterge(&l, "nu exista", NULL) == 0 && l.nr == 1);
    lista_weak_spots_elibereaza(&l);
}

static int citeste_text(const char *text)
{
    FILE *f = fopen(FISIER, "wb");
    if (f == NULL) return -2;
    fputs(text, f);
    fclose(f);
    ListaWeakSpots l;
    int r = weak_spots_citeste(&l, FISIER, eroare, sizeof eroare);
    if (r != 0) VERIFICA(l.nr == 0 && l.v == NULL);
    lista_weak_spots_elibereaza(&l);
    return r;
}

static void test_salvare(void)
{
    ListaWeakSpots l = {0}, c;
    remove(FISIER);
    VERIFICA(weak_spots_citeste(&c, FISIER, eroare, sizeof eroare) == 0 && c.nr == 0);

    for (int i = 0; i < 20; i++) {
        char id[8];
        snprintf(id, sizeof id, "q%02d", i);
        weak_spots_inregistreaza(&l, "Analiză", "Șiruri \"mici\"", i % 2, id, 0, la_ora(0, 9));
    }
    weak_spots_inregistreaza(&l, "Analiză", "Șiruri \"mici\"", 0, "q00", 1, la_ora(1, 9));
    l.v[3].stapanita = 1;

    VERIFICA(weak_spots_salveaza(&l, FISIER, eroare, sizeof eroare) == 0);
    VERIFICA(weak_spots_salveaza(&l, FISIER, eroare, sizeof eroare) == 0);  /* peste cel vechi */
    VERIFICA(weak_spots_citeste(&c, FISIER, eroare, sizeof eroare) == 0);
    VERIFICA(c.nr == l.nr);
    for (int i = 0; i < c.nr && i < l.nr; i++) {
        const WeakSpot *x = &l.v[i], *y = &c.v[i];
        VERIFICA(strcmp(x->materie, y->materie) == 0 && strcmp(x->lectie, y->lectie) == 0);
        VERIFICA(strcmp(x->id_intrebare, y->id_intrebare) == 0 && x->nr_lectie == y->nr_lectie);
        VERIFICA(x->nr_greseli == y->nr_greseli && x->interval_zile == y->interval_zile);
        VERIFICA(x->corecte_consecutive == y->corecte_consecutive);
        VERIFICA(x->urmatoarea_afisare == y->urmatoarea_afisare);
        VERIFICA(x->stapanita == y->stapanita);
    }
    lista_weak_spots_elibereaza(&c);
    lista_weak_spots_elibereaza(&l);
    VERIFICA(weak_spots_salveaza(&l, "nu/exista/x.json", eroare, sizeof eroare) == -1);

#define UN_ELEMENT(greseli, interval) \
    "{\"weak_spots\":[{\"materie\":\"a\",\"lectie\":\"b\",\"nr_lectie\":0,\"id\":\"q\"," \
    "\"greseli\":" greseli ",\"corecte_la_rand\":0,\"interval_zile\":" interval "," \
    "\"urmatoarea_afisare\":5,\"stapanita\":false}]}"
    VERIFICA(citeste_text(UN_ELEMENT("1", "1")) == 0);
    VERIFICA(citeste_text(UN_ELEMENT("0", "1")) == -1);
    VERIFICA(citeste_text(UN_ELEMENT("1", "0")) == -1);
    VERIFICA(citeste_text(UN_ELEMENT("1", "1e300")) == -1);
    VERIFICA(citeste_text(UN_ELEMENT("1.5", "1")) == -1);
    VERIFICA(citeste_text(UN_ELEMENT("\"1\"", "1")) == -1);
    VERIFICA(citeste_text("{\"weak_spots\":[]}") == 0);
    VERIFICA(citeste_text("{\"weak_spots\":[{}]}") == -1);
    VERIFICA(citeste_text("{\"weak_spots\":3}") == -1);
    VERIFICA(citeste_text("[]") == -1);
    VERIFICA(citeste_text("{stricat") == -1);
    VERIFICA(citeste_text("") == -1);
    remove(FISIER);
}

/* Recapitulare cu răspunsuri scrise dinainte; întoarce ce s-a afișat. */
static char *repeta(ListaWeakSpots *l, int toate, const char *tastat, time_t acum)
{
    FILE *in = tmpfile(), *out = tmpfile();
    char *s = calloc(8192, 1);
    VERIFICA(in != NULL && out != NULL && s != NULL);
    if (in != NULL && out != NULL && s != NULL) {
        fputs(tastat, in);
        rewind(in);
        VERIFICA(weak_spots_repeta(l, RAD, toate, 0, acum, in, out) == 0);
        weak_spots_afiseaza(l, RAD, acum, out);
        rewind(out);
        s[fread(s, 1, 8191, out)] = '\0';
    }
    if (in != NULL) fclose(in);
    if (out != NULL) fclose(out);
    return s;
}

#define APARE(s, text) VERIFICA((s) != NULL && strstr((s), (text)) != NULL)

static void test_repeta(void)
{
    ListaWeakSpots l = {0};
    VERIFICA(storage_pregateste(RAD, eroare, sizeof eroare) == 0);
    materie_creeaza(RAD, "PCLP", eroare, sizeof eroare);
    VERIFICA(lectie_importa(RAD, "PCLP", "Pointeri", "date/demo_lectie.json",
                            eroare, sizeof eroare) == 0);

    char *s = repeta(&l, 0, "", la_ora(0, 9));
    APARE(s, "Nimic de repetat");
    APARE(s, "nicio greseala inca");
    free(s);

    noteaza(&l, "q01", 0, la_ora(0, 9));
    noteaza(&l, "q02", 0, la_ora(0, 9));
    noteaza(&l, "q99", 0, la_ora(0, 9));                       /* nu există în lecție */
    weak_spots_inregistreaza(&l, "PCLP", "Lipsa", 0, "q01", 0, la_ora(0, 9));
    weak_spots_inregistreaza(&l, "PCLP", "Pointeri", 5, "q01", 0, la_ora(0, 9));

    /* q01 corect (b), q02 greșit, restul sărite */
    s = repeta(&l, 0, "b\nb\n", la_ora(1, 9));
    APARE(s, "[1/5] PCLP / Pointeri");
    APARE(s, "Sar peste: intrebarea nu mai exista in lectie");
    APARE(s, "Sar peste: fisierul");
    APARE(s, "Ai stiut 1 din 2. Mai ai 3 de repetat azi.");
    APARE(s, "revine pe 30.03.2027");                           /* q01: 28 + 2 zile */
    APARE(s, "revine pe 29.03.2027");                           /* q02: mâine */
    APARE(s, "(intrebarea nu mai exista)");
    free(s);
    VERIFICA(l.v[0].corecte_consecutive == 1 && l.v[1].nr_greseli == 2);

    /* mă opresc cu q: întrebarea rămâne de repetat */
    s = repeta(&l, 0, "q\n", la_ora(3, 9));
    APARE(s, "Ai stiut 0 din 0. Mai ai 5 de repetat azi.");
    free(s);

    /* a treia oară corect: stăpânită */
    l.v[0].corecte_consecutive = 2;
    s = repeta(&l, 0, "b\na,c\n", la_ora(3, 9));
    APARE(s, "Bravo, intrebarea e stapanita!");
    APARE(s, "greseli: 1, stapanita");
    free(s);

    /* exercițiu în plus, în aceeași zi: q01 e stăpânită, deci apare doar q02;
       răspunsul corect nu se numără, cel greșit da */
    VERIFICA(weak_spots_sterge(&l, "PCLP", "Lipsa") == 1);
    VERIFICA(weak_spots_cate_nestapanite(&l) == 3);
    time_t termen = l.v[1].urmatoarea_afisare;
    int greseli = l.v[1].nr_greseli, la_rand = l.v[1].corecte_consecutive;
    VERIFICA(!weak_spot_de_repetat(&l.v[1], la_ora(3, 9)));
    s = repeta(&l, 1, "a,c\n", la_ora(3, 9));
    APARE(s, "[1/3] PCLP / Pointeri\nCare afirmații");
    APARE(s, "Ai stiut 1 din 1.");
    free(s);
    VERIFICA(l.v[1].urmatoarea_afisare == termen && l.v[1].corecte_consecutive == la_rand);
    s = repeta(&l, 1, "b\n", la_ora(3, 9));
    free(s);
    VERIFICA(l.v[1].nr_greseli == greseli + 1 && l.v[1].corecte_consecutive == 0);

    lista_weak_spots_elibereaza(&l);
    materie_sterge(RAD, "PCLP", eroare, sizeof eroare);
    remove(RAD);
}

void teste_weak(void)
{
    test_regula();
    test_chei();
    test_salvare();
    test_repeta();
}
