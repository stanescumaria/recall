/* tests/test_storage.c — materii și lecții pe disc.
   Lucrează într-un dosar temporar, ca să nu atingă date/materii. */
#include <stdlib.h>
#include <string.h>
#include "teste.h"
#include "storage.h"

#define RAD "tests/tmp_date"

static char eroare[256];

/* Șterge tot ce a rămas de la o rulare anterioară. */
static void curata(void)
{
    ListaTexte l = {0};
    if (materii_listeaza(RAD, &l, eroare, sizeof eroare) == 0)
        for (int i = 0; i < l.nr; i++)
            materie_sterge(RAD, l.v[i], eroare, sizeof eroare);
    lista_texte_elibereaza(&l);
    remove(RAD);                /* remove() șterge și un dosar gol */
}

static void test_nume(void)
{
    VERIFICA(nume_valid("PCLP", eroare, sizeof eroare) == 0);
    VERIFICA(nume_valid("Analiză matematică", eroare, sizeof eroare) == 0);
    VERIFICA(nume_valid("", eroare, sizeof eroare) == -1);
    VERIFICA(nume_valid(NULL, eroare, sizeof eroare) == -1);
    VERIFICA(nume_valid("a/b", eroare, sizeof eroare) == -1);
    VERIFICA(nume_valid("..", eroare, sizeof eroare) == -1);
    VERIFICA(nume_valid(".ascuns", eroare, sizeof eroare) == -1);

    char lung[MAX_NUME + 1];
    memset(lung, 'x', MAX_NUME);
    lung[MAX_NUME] = '\0';
    VERIFICA(nume_valid(lung, eroare, sizeof eroare) == -1);
}

static void test_materii(void)
{
    ListaTexte l = {0};

    VERIFICA(materie_exista(RAD, "PCLP") == 0);
    VERIFICA(materie_creeaza(RAD, "PCLP", eroare, sizeof eroare) == 0);
    VERIFICA(materie_creeaza(RAD, "PCLP", eroare, sizeof eroare) == -1); /* există deja */
    VERIFICA(materie_exista(RAD, "PCLP") == 1);
    VERIFICA(materie_creeaza(RAD, "a/b", eroare, sizeof eroare) == -1);
    VERIFICA(materie_creeaza(RAD, "Analiză", eroare, sizeof eroare) == 0);

    VERIFICA(materii_listeaza(RAD, &l, eroare, sizeof eroare) == 0);
    VERIFICA(l.nr == 2);
    if (l.nr == 2) {                                   /* ordine alfabetică */
        VERIFICA(strcmp(l.v[0], "Analiză") == 0);
        VERIFICA(strcmp(l.v[1], "PCLP") == 0);
    }

    VERIFICA(materie_redenumeste(RAD, "PCLP", "Programare", eroare, sizeof eroare) == 0);
    VERIFICA(materie_redenumeste(RAD, "PCLP", "X", eroare, sizeof eroare) == -1);       /* nu mai există */
    VERIFICA(materie_redenumeste(RAD, "Programare", "Analiză", eroare, sizeof eroare) == -1); /* ocupat */

    VERIFICA(materie_sterge(RAD, "Analiză", eroare, sizeof eroare) == 0);
    VERIFICA(materie_sterge(RAD, "Analiză", eroare, sizeof eroare) == -1);

    VERIFICA(materii_listeaza(RAD, &l, eroare, sizeof eroare) == 0);
    VERIFICA(l.nr == 1 && strcmp(l.v[0], "Programare") == 0);
    lista_texte_elibereaza(&l);
}

static void test_lectii(void)
{
    ListaTexte l = {0};
    const char *continut = "{ \"titlu\": \"Pointeri în C\" }";

    VERIFICA(lectie_salveaza(RAD, "Programare", "Pointeri", continut,
                             eroare, sizeof eroare) == 0);
    VERIFICA(lectie_salveaza(RAD, "NuExista", "Pointeri", continut,
                             eroare, sizeof eroare) == -1);
    VERIFICA(lectie_salveaza(RAD, "Programare", "Gol", "", eroare, sizeof eroare) == -1);

    char *citit = lectie_citeste(RAD, "Programare", "Pointeri", eroare, sizeof eroare);
    VERIFICA(citit != NULL && strcmp(citit, continut) == 0);   /* diacriticele rămân */
    free(citit);

    VERIFICA(lectie_importa(RAD, "Programare", "Demo", "date/demo_lectie.json",
                            eroare, sizeof eroare) == 0);

    VERIFICA(lectii_listeaza(RAD, "Programare", &l, eroare, sizeof eroare) == 0);
    VERIFICA(l.nr == 2);
    if (l.nr == 2) {
        VERIFICA(strcmp(l.v[0], "Demo") == 0);
        VERIFICA(strcmp(l.v[1], "Pointeri") == 0);
    }

    VERIFICA(lectie_redenumeste(RAD, "Programare", "Pointeri", "Pointeri 2",
                                eroare, sizeof eroare) == 0);
    VERIFICA(lectie_redenumeste(RAD, "Programare", "Pointeri", "X",
                                eroare, sizeof eroare) == -1);
    VERIFICA(lectie_exista(RAD, "Programare", "Pointeri 2") == 1);
    VERIFICA(lectie_sterge(RAD, "Programare", "Pointeri 2", eroare, sizeof eroare) == 0);
    VERIFICA(lectie_exista(RAD, "Programare", "Pointeri 2") == 0);
    VERIFICA(lectie_exista(RAD, "Nu e", "Pointeri 2") == 0);
    VERIFICA(lectie_exista(RAD, "Programare", "../x") == 0);
    VERIFICA(lectie_sterge(RAD, "Programare", "Pointeri 2", eroare, sizeof eroare) == -1);

    /* materie cu o lecție înăuntru: se șterge cu tot cu lecție */
    /* fișierul ascuns pus de Finder nu împiedică ștergerea */
    VERIFICA(fisier_scrie(RAD "/Programare/.DS_Store", "x", eroare, sizeof eroare) == 0);
    VERIFICA(materie_sterge(RAD, "Programare", eroare, sizeof eroare) == 0);
    VERIFICA(!materie_exista(RAD, "Programare"));
    VERIFICA(materii_listeaza(RAD, &l, eroare, sizeof eroare) == 0);
    VERIFICA(l.nr == 0);
    lista_texte_elibereaza(&l);
}

static void test_fisiere_problema(void)
{
    eroare[0] = '\0';
    VERIFICA(fisier_citeste(RAD "/nu_exista.json", eroare, sizeof eroare) == NULL);
    VERIFICA(strstr(eroare, "nu exista") != NULL);           /* mesaj clar */

    FILE *f = fopen(RAD "/gol.json", "w");                   /* fișier gol */
    VERIFICA(f != NULL);
    if (f != NULL) fclose(f);
    VERIFICA(fisier_citeste(RAD "/gol.json", eroare, sizeof eroare) == NULL);
    VERIFICA(strstr(eroare, "gol") != NULL);
    remove(RAD "/gol.json");

    VERIFICA(fisier_citeste(RAD, eroare, sizeof eroare) == NULL);  /* e dosar */
    VERIFICA(fisier_citeste(NULL, eroare, sizeof eroare) == NULL);
}

/* Căi așa cum ajung ele în Terminal: trase din Finder sau copiate. */
static int cale_ok(const char *lipit, const char *asteptat)
{
    char cale[200];
    snprintf(cale, sizeof cale, "%s", lipit);
    cale_curata(cale, sizeof cale);
    return strcmp(cale, asteptat) == 0;
}

static void test_cale_curata(void)
{
    VERIFICA(cale_ok("date/demo_lectie.json", "date/demo_lectie.json"));
    VERIFICA(cale_ok("  /Users/eu/lectie.json  ", "/Users/eu/lectie.json"));
    VERIFICA(cale_ok("'/Users/eu/lectia mea.json' ", "/Users/eu/lectia mea.json"));
    VERIFICA(cale_ok("\"/Users/eu/lectia mea.json\"", "/Users/eu/lectia mea.json"));
    VERIFICA(cale_ok("/Users/eu/lectia\\ mea\\ \\(1\\).json ", "/Users/eu/lectia mea (1).json"));
    VERIFICA(cale_ok("", "") && cale_ok("   ", "") && cale_ok("'", "'") && cale_ok("''", ""));

    const char *acasa = getenv("HOME");
    char asteptat[300];
    snprintf(asteptat, sizeof asteptat, "%s/Downloads/x.json", acasa != NULL ? acasa : "~");
    VERIFICA(cale_ok("~/Downloads/x.json", asteptat));
    char mic[5] = "~/ab";                              /* nu încape: rămâne cum era */
    cale_curata(mic, sizeof mic);
    VERIFICA(acasa == NULL || strlen(acasa) < 2 || strcmp(mic, "~/ab") == 0);
}

void teste_storage(void)
{
    curata();
    VERIFICA(storage_pregateste(RAD, eroare, sizeof eroare) == 0);
    VERIFICA(storage_pregateste(RAD, eroare, sizeof eroare) == 0);  /* a doua oară: tot ok */

    test_nume();
    test_materii();
    test_lectii();
    test_fisiere_problema();

    curata();
    test_cale_curata();
}
