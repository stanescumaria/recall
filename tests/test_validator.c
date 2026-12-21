/* tests/test_validator.c — JSON valid, gol, stricat, incomplet, cu greșeli. */
#include <stdlib.h>
#include <string.h>
#include "teste.h"
#include "json_validator.h"
#include "storage.h"

static char eroare[256];

/* O materie cu o lecție; întrebările și exercițiile se pun în %s. */
#define SABLON "{\"materie\":\"PCLP\",\"lectii\":[{\"titlu\":\"L\"," \
               "\"arbore\":{\"titlu\":\"R\"},\"intrebari\":[%s],\"exercitii\":[%s]}]}"

#define Q_BUNA "{\"id\":\"q1\",\"intrebare\":\"Ce?\",\"variante\":[\"a\",\"b\"]," \
               "\"corect\":0,\"explicatie\":\"Pentru ca.\"}"

/* Construiește un JSON din șablon și îl verifică. Întoarce rezultatul
   lui materie_din_json; dacă e valid, eliberează imediat materia. */
static int verifica(const char *intrebari, const char *exercitii)
{
    size_t lung = strlen(SABLON) + strlen(intrebari) + strlen(exercitii) + 1;
    char *text = malloc(lung);
    if (text == NULL) return -2;
    snprintf(text, lung, SABLON, intrebari, exercitii);

    Materie m = {0};
    eroare[0] = '\0';
    int r = materie_din_json(text, &m, eroare, sizeof eroare);
    if (r != 0 && m.nume != NULL) r = -3;     /* la eroare, m trebuie să rămână gol */
    materie_elibereaza(&m);
    free(text);
    return r;
}

static void test_fisier_demo(void)
{
    char *text = fisier_citeste("date/demo_lectie.json", eroare, sizeof eroare);
    VERIFICA(text != NULL);
    if (text == NULL) return;

    Materie m = {0};
    VERIFICA(materie_din_json(text, &m, eroare, sizeof eroare) == 0);
    VERIFICA(m.nume != NULL && strcmp(m.nume, "PCLP") == 0);
    VERIFICA(m.nr_lectii == 1);
    if (m.nr_lectii == 1) {
        Lectie *l = &m.lectii[0];
        VERIFICA(strcmp(l->titlu, "Pointeri în C") == 0);       /* diacritice */
        VERIFICA(l->radacina != NULL && l->radacina->nr_copii == 2);
        VERIFICA(l->nr_intrebari == 2);
        VERIFICA(l->nr_exercitii == 0);
        if (l->nr_intrebari == 2) {
            VERIFICA(l->intrebari[0].nr_variante == 4);
            VERIFICA(l->intrebari[0].corect == 1);
            VERIFICA(strcmp(l->intrebari[1].sectiune_teorie, "Declarare și inițializare") == 0);
        }
    }
    materie_elibereaza(&m);
    free(text);
}

static void test_gol_si_stricat(void)
{
    Materie m = {0};
    VERIFICA(materie_din_json(NULL, &m, eroare, sizeof eroare) == -1);
    VERIFICA(materie_din_json("", &m, eroare, sizeof eroare) == -1);
    VERIFICA(strstr(eroare, "gol") != NULL);

    VERIFICA(materie_din_json("{ \"materie\": \"PCLP\",\n \"lectii\": [ ", &m,
                              eroare, sizeof eroare) == -1);
    VERIFICA(strstr(eroare, "stricat") != NULL);

    VERIFICA(materie_din_json("[1, 2]", &m, eroare, sizeof eroare) == -1);       /* nu e obiect */
    VERIFICA(materie_din_json("{\"lectii\":[]}", &m, eroare, sizeof eroare) == -1);
    VERIFICA(strstr(eroare, "materie") != NULL);                                 /* spune ce lipsește */
    VERIFICA(materie_din_json("{\"materie\":\"X\",\"lectii\":[]}", &m, eroare, sizeof eroare) == -1);
    VERIFICA(materie_din_json("{\"materie\":\"X\",\"lectii\":5}", &m, eroare, sizeof eroare) == -1);
    VERIFICA(materie_din_json("{\"materie\":\"X\"} gunoi", &m, eroare, sizeof eroare) == -1);
    VERIFICA(m.nume == NULL && m.lectii == NULL);
}

static void test_intrebari(void)
{
    VERIFICA(verifica(Q_BUNA, "") == 0);
    VERIFICA(verifica("", "") == 0);                       /* 0 întrebări e permis */

    /* corect: lipsă, în afara listei, negativ, cu zecimale, text */
    VERIFICA(verifica("{\"id\":\"q\",\"intrebare\":\"?\",\"variante\":[\"a\",\"b\"],\"explicatie\":\"e\"}", "") == -1);
    VERIFICA(strstr(eroare, "corect") != NULL);
    VERIFICA(verifica("{\"id\":\"q\",\"intrebare\":\"?\",\"variante\":[\"a\",\"b\"],\"corect\":5,\"explicatie\":\"e\"}", "") == -1);
    VERIFICA(strstr(eroare, "intrebarea 1") != NULL);       /* spune unde */
    /* la limită: 2 variante înseamnă indici 0 și 1, deci 2 e deja greșit */
    VERIFICA(verifica("{\"id\":\"q\",\"intrebare\":\"?\",\"variante\":[\"a\",\"b\"],\"corect\":1,\"explicatie\":\"e\"}", "") == 0);
    VERIFICA(verifica("{\"id\":\"q\",\"intrebare\":\"?\",\"variante\":[\"a\",\"b\"],\"corect\":2,\"explicatie\":\"e\"}", "") == -1);
    VERIFICA(verifica("{\"id\":\"q\",\"intrebare\":\"?\",\"variante\":[\"a\",\"b\"],\"corect\":-1,\"explicatie\":\"e\"}", "") == -1);
    VERIFICA(verifica("{\"id\":\"q\",\"intrebare\":\"?\",\"variante\":[\"a\",\"b\"],\"corect\":0.5,\"explicatie\":\"e\"}", "") == -1);
    VERIFICA(verifica("{\"id\":\"q\",\"intrebare\":\"?\",\"variante\":[\"a\",\"b\"],\"corect\":\"0\",\"explicatie\":\"e\"}", "") == -1);

    /* variante: prea puține, prea multe, nu sunt text */
    VERIFICA(verifica("{\"id\":\"q\",\"intrebare\":\"?\",\"variante\":[\"a\"],\"corect\":0,\"explicatie\":\"e\"}", "") == -1);
    VERIFICA(verifica("{\"id\":\"q\",\"intrebare\":\"?\",\"variante\":[\"a\",\"b\",\"c\",\"d\",\"e\"],\"corect\":0,\"explicatie\":\"e\"}", "") == -1);
    VERIFICA(verifica("{\"id\":\"q\",\"intrebare\":\"?\",\"variante\":[\"a\",2],\"corect\":0,\"explicatie\":\"e\"}", "") == -1);

    /* câmpuri text: gol, lipsă, tip greșit */
    VERIFICA(verifica("{\"id\":\"q\",\"intrebare\":\"\",\"variante\":[\"a\",\"b\"],\"corect\":0,\"explicatie\":\"e\"}", "") == -1);
    VERIFICA(verifica("{\"id\":\"q\",\"variante\":[\"a\",\"b\"],\"corect\":0,\"explicatie\":\"e\"}", "") == -1);
    VERIFICA(verifica("{\"id\":7,\"intrebare\":\"?\",\"variante\":[\"a\",\"b\"],\"corect\":0,\"explicatie\":\"e\"}", "") == -1);

    /* același id de două ori */
    VERIFICA(verifica(Q_BUNA "," Q_BUNA, "") == -1);
    VERIFICA(strstr(eroare, "se repeta") != NULL);
}

static void test_text_prea_lung(void)
{
    /* o întrebare de 20.001 caractere: refuzată, fără depășire de buffer */
    size_t lung = MAX_TEXT_SIGURANTA + 1;
    const char *inceput = "{\"id\":\"q\",\"intrebare\":\"";
    const char *final = "\",\"variante\":[\"a\",\"b\"],\"corect\":0,\"explicatie\":\"e\"}";
    char *q = malloc(strlen(inceput) + lung + strlen(final) + 1);
    VERIFICA(q != NULL);
    if (q == NULL) return;
    strcpy(q, inceput);
    memset(q + strlen(inceput), 'a', lung);
    strcpy(q + strlen(inceput) + lung, final);

    VERIFICA(verifica(q, "") == -1);
    VERIFICA(strstr(eroare, "prea lung") != NULL);
    free(q);
}

static void test_exercitii_si_arbore(void)
{
    VERIFICA(verifica("", "{\"nivel\":\"mediu\",\"enunt\":\"Scrie swap.\",\"solutie\":\"...\"}") == 0);
    VERIFICA(verifica("", "{\"nivel\":\"greu\",\"enunt\":\"E\",\"solutie\":\"S\"}") == -1);
    VERIFICA(strstr(eroare, "nivel") != NULL);
    VERIFICA(verifica("", "{\"nivel\":\"usor\",\"solutie\":\"S\"}") == -1);       /* fără enunț */

    Materie m = {0};
    /* arbore lipsă */
    VERIFICA(materie_din_json("{\"materie\":\"X\",\"lectii\":[{\"titlu\":\"L\",\"intrebari\":[]}]}",
                              &m, eroare, sizeof eroare) == -1);
    VERIFICA(strstr(eroare, "arbore") != NULL);
    /* nod fără titlu, adânc în arbore */
    VERIFICA(materie_din_json("{\"materie\":\"X\",\"lectii\":[{\"titlu\":\"L\",\"intrebari\":[],"
                              "\"arbore\":{\"titlu\":\"R\",\"copii\":[{\"titlu\":\"A\",\"copii\":[{\"explicatie\":\"x\"}]}]}}]}",
                              &m, eroare, sizeof eroare) == -1);
    VERIFICA(strstr(eroare, "R > A") != NULL);                 /* drumul până la nod */
    /* pagină negativă */
    VERIFICA(materie_din_json("{\"materie\":\"X\",\"lectii\":[{\"titlu\":\"L\",\"intrebari\":[],"
                              "\"arbore\":{\"titlu\":\"R\",\"pagina_curs\":-3}}]}",
                              &m, eroare, sizeof eroare) == -1);

    /* arbore prea adânc: 11 niveluri */
    char adanc[1024] = "{\"materie\":\"X\",\"lectii\":[{\"titlu\":\"L\",\"intrebari\":[],\"arbore\":";
    for (int i = 0; i < MAX_ADANCIME_ARBORE + 1; i++)
        strcat(adanc, "{\"titlu\":\"n\",\"copii\":[");
    for (int i = 0; i < MAX_ADANCIME_ARBORE + 1; i++)
        strcat(adanc, "]}");
    strcat(adanc, "}]}");
    VERIFICA(materie_din_json(adanc, &m, eroare, sizeof eroare) == -1);
    VERIFICA(strstr(eroare, "niveluri") != NULL);
    VERIFICA(m.nume == NULL);
}

void teste_validator(void)
{
    test_fisier_demo();
    test_gol_si_stricat();
    test_intrebari();
    test_text_prea_lung();
    test_exercitii_si_arbore();
}
