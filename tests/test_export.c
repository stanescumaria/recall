/* tests/test_export.c — fișierul date.json pentru pagina web și promptul unic. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cJSON.h"
#include "teste.h"
#include "ai_import.h"
#include "export_web.h"
#include "storage.h"
#include "weak_spots.h"

#define RAD    "tests/tmp_date"
#define FISIER "tests/tmp_web.json"

static char eroare[512];

/* Exportă și citește înapoi fișierul. Întoarce JSON-ul (cJSON_Delete) sau NULL. */
static cJSON *exporta(const ListaWeakSpots *ws, const char *prompt, const char *ai,
                      int cate, FILE *out)
{
    VERIFICA(web_exporta(RAD, ws, prompt, ai, FISIER, out, eroare, sizeof eroare) == cate);
    char *text = fisier_citeste(FISIER, eroare, sizeof eroare);
    cJSON *rad = cJSON_Parse(text);
    free(text);
    VERIFICA(rad != NULL);
    return rad;
}

static const cJSON *camp(const cJSON *o, const char *nume)
{
    return cJSON_GetObjectItemCaseSensitive(o, nume);
}

static int text_egal(const cJSON *o, const char *nume, const char *asteptat)
{
    const cJSON *c = camp(o, nume);
    return cJSON_IsString(c) && strcmp(c->valuestring, asteptat) == 0;
}

static void test_fara_lectii(FILE *out)
{
    ListaWeakSpots ws = {0};
    cJSON *rad = exporta(&ws, NULL, NULL, 0, out);
    VERIFICA(cJSON_GetArraySize(camp(rad, "materii")) == 0);
    VERIFICA(cJSON_IsArray(camp(rad, "weak_spots")));
    VERIFICA(text_egal(rad, "prompt", ""));
    VERIFICA(text_egal(rad, "ai", ""));              /* fără cheie */
    cJSON_Delete(rad);
}

static void test_lectia_demo(FILE *out)
{
    ListaWeakSpots ws = {0};
    VERIFICA(materie_creeaza(RAD, "Istorie", eroare, sizeof eroare) == 0);
    VERIFICA(materie_creeaza(RAD, "PCLP", eroare, sizeof eroare) == 0);
    VERIFICA(lectie_importa(RAD, "PCLP", "Pointeri", "date/demo_lectie.json",
                            eroare, sizeof eroare) == 0);
    VERIFICA(weak_spots_inregistreaza(&ws, "PCLP", "Pointeri", 0, "q02", 0, 1000000) == 0);

    cJSON *rad = exporta(&ws, "salut {{MATERIE}}", "gemini", 1, out);
    VERIFICA(text_egal(rad, "prompt", "salut {{MATERIE}}"));
    VERIFICA(text_egal(rad, "ai", "gemini"));

    /* o materie fără lecții apare și ea, cu lista goală */
    const cJSON *materii = camp(rad, "materii");
    VERIFICA(cJSON_GetArraySize(materii) == 2);
    VERIFICA(text_egal(cJSON_GetArrayItem(materii, 0), "nume", "Istorie"));
    VERIFICA(cJSON_GetArraySize(camp(cJSON_GetArrayItem(materii, 0), "lectii")) == 0);

    const cJSON *l = cJSON_GetArrayItem(camp(cJSON_GetArrayItem(materii, 1), "lectii"), 0);
    VERIFICA(text_egal(l, "fisier", "Pointeri") && text_egal(l, "titlu", "Pointeri în C"));
    VERIFICA(cJSON_GetArraySize(camp(camp(l, "arbore"), "copii")) == 2);
    VERIFICA(cJSON_GetArraySize(camp(l, "ordine_pasi")) == 2);
    VERIFICA(cJSON_GetArraySize(camp(l, "intrebari")) == 2);
    VERIFICA(cJSON_GetArraySize(camp(l, "exercitii")) == 3);
    VERIFICA(cJSON_GetArraySize(camp(l, "sectiuni")) == 1);
    VERIFICA(cJSON_GetArraySize(camp(l, "retete")) == 1);

    /* întrebarea cu două răspunsuri corecte, cu teoria găsită de C */
    const cJSON *q = cJSON_GetArrayItem(camp(l, "intrebari"), 1);
    VERIFICA(text_egal(q, "id", "q02"));
    VERIFICA(cJSON_GetArraySize(camp(q, "variante")) == 4);
    VERIFICA(cJSON_GetArraySize(camp(q, "corecte")) == 2);
    const cJSON *a_doua = cJSON_GetArrayItem(camp(q, "corecte"), 1);
    VERIFICA(cJSON_IsNumber(a_doua) && a_doua->valueint == 2);
    VERIFICA(text_egal(q, "teorie", "int *p = &x; face ca p să arate spre x."));

    const cJSON *e = cJSON_GetArrayItem(camp(l, "exercitii"), 2);
    VERIFICA(text_egal(e, "nivel", "APROFUNDARE"));
    VERIFICA(cJSON_GetArraySize(camp(e, "solutie")) == 4);

    const cJSON *w = cJSON_GetArrayItem(camp(rad, "weak_spots"), 0);
    VERIFICA(text_egal(w, "id", "q02") && text_egal(w, "lectie", "Pointeri"));

    cJSON_Delete(rad);
    lista_weak_spots_elibereaza(&ws);
}

/* O lecție stricată nu le strică pe celelalte: e sărită, cu mesaj. */
static void test_lectie_stricata(FILE *out)
{
    ListaWeakSpots ws = {0};
    VERIFICA(lectie_salveaza(RAD, "Istorie", "Rea", "{ \"materie\": ", eroare, sizeof eroare) == 0);
    rewind(out);
    cJSON *rad = exporta(&ws, "", NULL, 1, out);
    cJSON_Delete(rad);

    char linie[600] = "";
    rewind(out);
    VERIFICA(fgets(linie, sizeof linie, out) != NULL);
    VERIFICA(strstr(linie, "\"Rea\"") != NULL && strstr(linie, "Istorie") != NULL);
}

static void test_nu_pot_scrie(FILE *out)
{
    ListaWeakSpots ws = {0};
    VERIFICA(web_exporta(RAD, &ws, "", NULL, "tests/nu_exista/date.json", out,
                         eroare, sizeof eroare) == -1);
    VERIFICA(strstr(eroare, "nu pot scrie") != NULL);
}

static int de_cate_ori(const char *text, const char *cautat)
{
    int nr = 0;
    for (const char *p = text; (p = strstr(p, cautat)) != NULL; p += strlen(cautat)) nr++;
    return nr;
}

static void test_prompt_manual(void)
{
    char *p = ai_prompt_manual(eroare, sizeof eroare);
    VERIFICA(p != NULL);
    if (p == NULL) return;
    VERIFICA(de_cate_ori(p, "{{TEXT_LECTIE}}") == 1);       /* lecția apare o dată */
    VERIFICA(de_cate_ori(p, "{{MATERIE}}") == 5);           /* 4 părți + răspunsul */
    VERIFICA(strstr(p, "{{NR_") == NULL && strstr(p, "{{LIM_") == NULL);
    VERIFICA(strstr(p, "un quiz de " AI_NR_INTREBARI " întrebări") != NULL);
    VERIFICA(strstr(p, "PARTEA 4 DIN 4") != NULL);
    VERIFICA(strstr(p, "RĂSPUNSUL FINAL") > strstr(p, "PARTEA 4 DIN 4"));
    free(p);
}

void teste_export(void)
{
    FILE *out = tmpfile();
    VERIFICA(out != NULL);
    if (out == NULL) return;
    VERIFICA(storage_pregateste(RAD, eroare, sizeof eroare) == 0);

    test_fara_lectii(out);
    test_lectia_demo(out);
    test_lectie_stricata(out);
    test_nu_pot_scrie(out);
    test_prompt_manual();

    materie_sterge(RAD, "PCLP", eroare, sizeof eroare);
    materie_sterge(RAD, "Istorie", eroare, sizeof eroare);
    remove(RAD);
    remove(FISIER);
    fclose(out);
}
