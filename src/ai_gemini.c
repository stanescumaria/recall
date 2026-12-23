/* src/ai_gemini.c — furnizorul Gemini: doar cererea HTTP, prin libcurl.
 *
 * Documentație: https://ai.google.dev/gemini-api/docs/generate-content/text-generation
 * Cheia merge în antetul „x-goog-api-key”, nu în adresă, ca să nu apară în jurnale.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <curl/curl.h>
#include "cJSON.h"
#include "ai_import.h"

#define GEMINI_URL  "https://generativelanguage.googleapis.com/v1beta/models/%s:generateContent"
#define MAX_RASPUNS (8 * 1024 * 1024)   /* cel mult 8 MB de răspuns */

/* Toate au nivel gratuit: https://ai.google.dev/gemini-api/docs/pricing */
const char *const GEMINI_MODELE[] = {
    "gemini-3.5-flash-lite", "gemini-3.1-flash-lite", "gemini-3.6-flash", "gemini-3.8-flash",
};
const int GEMINI_NR_MODELE = (int)(sizeof GEMINI_MODELE / sizeof GEMINI_MODELE[0]);

/* ---------- primirea răspunsului bucată cu bucată ---------- */

typedef struct {
    char  *date;
    size_t lung;
} Buffer;

/* libcurl cheamă funcția asta de mai multe ori, cu câte o bucată din răspuns. */
static size_t primeste(char *bucata, size_t marime, size_t nr, void *utilizator)
{
    Buffer *b = utilizator;
    size_t l = marime * nr;
    if (b->lung + l > MAX_RASPUNS) return 0;           /* 0 = oprește transferul */

    char *tmp = realloc(b->date, b->lung + l + 1);
    if (tmp == NULL) return 0;
    b->date = tmp;
    memcpy(b->date + b->lung, bucata, l);
    b->lung += l;
    b->date[b->lung] = '\0';
    return l;
}

/* ---------- corpul cererii (îl construim cu cJSON, care pune singur ghilimelele) ---------- */

static cJSON *obiect_cu_text(const char *text)
{
    /* { "parts": [ { "text": text } ] } */
    cJSON *o = cJSON_CreateObject();
    cJSON *parti = cJSON_AddArrayToObject(o, "parts");
    cJSON *parte = cJSON_CreateObject();
    cJSON_AddItemToArray(parti, parte);
    if (cJSON_AddStringToObject(parte, "text", text) == NULL) {
        cJSON_Delete(o);
        return NULL;
    }
    return o;
}

static char *corp_cerere(const char *instructiuni, const char *prompt)
{
    cJSON *rad = cJSON_CreateObject();
    cJSON *sistem = obiect_cu_text(instructiuni);
    cJSON *mesaj = obiect_cu_text(prompt);
    cJSON *continut = cJSON_CreateArray();
    cJSON *config = cJSON_CreateObject();
    char *rez = NULL;

    if (rad == NULL || sistem == NULL || mesaj == NULL || continut == NULL || config == NULL) {
        cJSON_Delete(sistem);
        cJSON_Delete(mesaj);
        cJSON_Delete(continut);
        cJSON_Delete(config);
        cJSON_Delete(rad);
        return NULL;
    }
    cJSON_AddStringToObject(mesaj, "role", "user");
    cJSON_AddItemToArray(continut, mesaj);
    cJSON_AddStringToObject(config, "responseMimeType", "application/json");

    cJSON_AddItemToObject(rad, "system_instruction", sistem);
    cJSON_AddItemToObject(rad, "contents", continut);
    cJSON_AddItemToObject(rad, "generationConfig", config);

    rez = cJSON_PrintUnformatted(rad);
    cJSON_Delete(rad);
    return rez;
}

/* ---------- citirea răspunsului ---------- */

int gemini_extrage_text(const char *corp, char **text, char *eroare, size_t n)
{
    if (text == NULL) return -1;
    *text = NULL;
    cJSON *rad = (corp != NULL) ? cJSON_Parse(corp) : NULL;
    if (rad == NULL) {
        snprintf(eroare, n, "raspunsul Gemini nu poate fi citit");
        return -1;
    }
    int r = -1;

    const cJSON *err = cJSON_GetObjectItemCaseSensitive(rad, "error");
    if (err != NULL) {
        const cJSON *mesaj = cJSON_GetObjectItemCaseSensitive(err, "message");
        snprintf(eroare, n, "Gemini: %s",
                 cJSON_IsString(mesaj) ? mesaj->valuestring : "eroare necunoscuta");
        goto final;
    }

    const cJSON *candidat = cJSON_GetArrayItem(
        cJSON_GetObjectItemCaseSensitive(rad, "candidates"), 0);
    if (candidat == NULL) {
        const cJSON *motiv = cJSON_GetObjectItemCaseSensitive(
            cJSON_GetObjectItemCaseSensitive(rad, "promptFeedback"), "blockReason");
        if (cJSON_IsString(motiv))
            snprintf(eroare, n, "Gemini a blocat cererea (%s)", motiv->valuestring);
        else
            snprintf(eroare, n, "Gemini nu a trimis niciun raspuns");
        goto final;
    }

    const cJSON *sfarsit = cJSON_GetObjectItemCaseSensitive(candidat, "finishReason");
    if (cJSON_IsString(sfarsit) && strcmp(sfarsit->valuestring, "MAX_TOKENS") == 0) {
        snprintf(eroare, n, "raspunsul AI a fost taiat (prea lung); imparte notitele "
                 "in bucati mai mici");
        goto final;
    }

    /* Lipim toate bucățile de text, fără cele de „gândire” (thought: true). */
    const cJSON *parti = cJSON_GetObjectItemCaseSensitive(
        cJSON_GetObjectItemCaseSensitive(candidat, "content"), "parts");
    size_t total = 0;
    const cJSON *p;
    cJSON_ArrayForEach(p, parti) {
        const cJSON *t = cJSON_GetObjectItemCaseSensitive(p, "text");
        if (cJSON_IsString(t) && !cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(p, "thought")))
            total += strlen(t->valuestring);
    }
    if (total == 0) {
        snprintf(eroare, n, "Gemini a trimis un raspuns gol (motiv: %s)",
                 cJSON_IsString(sfarsit) ? sfarsit->valuestring : "necunoscut");
        goto final;
    }

    *text = malloc(total + 1);
    if (*text == NULL) {
        snprintf(eroare, n, "memorie insuficienta");
        goto final;
    }
    size_t poz = 0;
    cJSON_ArrayForEach(p, parti) {
        const cJSON *t = cJSON_GetObjectItemCaseSensitive(p, "text");
        if (cJSON_IsString(t) && !cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(p, "thought"))) {
            size_t l = strlen(t->valuestring);
            memcpy(*text + poz, t->valuestring, l);
            poz += l;
        }
    }
    (*text)[poz] = '\0';
    r = 0;

final:
    cJSON_Delete(rad);
    return r;
}

/* ---------- cererea ---------- */

/* Dacă, din greșeală, cheia ar apărea într-un mesaj, o acoperim cu stele. */
static void ascunde_cheia(char *mesaj, const char *cheie)
{
    size_t l = strlen(cheie);
    if (l == 0) return;
    char *p;
    while ((p = strstr(mesaj, cheie)) != NULL)
        memset(p, '*', l);
}

int gemini_trimite(const ConfigAI *cfg, const char *instructiuni, const char *prompt,
                   int timp_secunde, char **raspuns, char *eroare, size_t n)
{
    if (cfg == NULL || instructiuni == NULL || prompt == NULL || raspuns == NULL) return -1;
    *raspuns = NULL;

    char url[512];
    int s = snprintf(url, sizeof url, GEMINI_URL, cfg->model);
    if (s < 0 || s >= (int)sizeof url) {
        snprintf(eroare, n, "numele modelului e prea lung");
        return -1;
    }
    char antet_cheie[320];
    snprintf(antet_cheie, sizeof antet_cheie, "x-goog-api-key: %s", cfg->cheie);

    char *corp = corp_cerere(instructiuni, prompt);
    CURL *c = curl_easy_init();
    struct curl_slist *antete = NULL;
    antete = curl_slist_append(antete, "Content-Type: application/json");
    if (antete != NULL) {
        struct curl_slist *tmp = curl_slist_append(antete, antet_cheie);
        if (tmp == NULL) { curl_slist_free_all(antete); antete = NULL; }
        else antete = tmp;
    }
    memset(antet_cheie, 0, sizeof antet_cheie);     /* libcurl și-a făcut copia */

    Buffer b = { NULL, 0 };
    int r = -1;
    if (corp == NULL || c == NULL || antete == NULL) {
        snprintf(eroare, n, "nu pot pregati cererea catre Gemini");
        goto final;
    }

    curl_easy_setopt(c, CURLOPT_URL, url);
    curl_easy_setopt(c, CURLOPT_HTTPHEADER, antete);
    curl_easy_setopt(c, CURLOPT_POSTFIELDS, corp);
    curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, (long)AI_TIMP_CONECTARE);
    curl_easy_setopt(c, CURLOPT_TIMEOUT, (long)timp_secunde);
    curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, primeste);
    curl_easy_setopt(c, CURLOPT_WRITEDATA, &b);

    CURLcode rez = curl_easy_perform(c);
    long cod = 0;
    curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &cod);

    if (rez == CURLE_OPERATION_TIMEDOUT) {
        if (cod == 0 && b.lung == 0 && timp_secunde > AI_TIMP_CONECTARE)
            snprintf(eroare, n, "AI-ul nu a raspuns in %d min %d s; incearca din nou "
                     "sau mareste AI_TIMEOUT_SECUNDE in .env", timp_secunde / 60, timp_secunde % 60);
        else
            snprintf(eroare, n, "timpul de asteptare a expirat");
        goto final;
    }
    if (rez == CURLE_COULDNT_RESOLVE_HOST || rez == CURLE_COULDNT_CONNECT) {
        snprintf(eroare, n, "nu ma pot conecta la Gemini; verifica internetul");
        goto final;
    }
    if (rez != CURLE_OK) {
        snprintf(eroare, n, "cererea catre Gemini a esuat: %s", curl_easy_strerror(rez));
        r = AI_OCUPAT;
        goto final;
    }

    if (cod != 200) {
        char detalii[200] = "";
        char *nimic = NULL;
        if (gemini_extrage_text(b.date, &nimic, detalii, sizeof detalii) == 0) free(nimic);

        if (cod == 401 || cod == 403)
            snprintf(eroare, n, "cheia API nu e acceptata; verifica GEMINI_API_KEY din .env (%s)", detalii);
        else if (cod == 404)
            snprintf(eroare, n, "modelul %s nu exista", cfg->model);
        else if (cod == 429)
            snprintf(eroare, n, "limita gratuita e atinsa la %s (429)", cfg->model);
        else if (cod == 408 || cod >= 500)
            snprintf(eroare, n, "Gemini e aglomerat (%ld)", cod);
        else
            snprintf(eroare, n, "Gemini a respins cererea (%ld): %s", cod, detalii);
        if (cod == 404 || cod == 408 || cod == 429 || cod >= 500) r = AI_OCUPAT;
        goto final;
    }

    r = gemini_extrage_text(b.date, raspuns, eroare, n) == 0 ? 0 : AI_GRESIT;

final:
    if (r != 0) ascunde_cheia(eroare, cfg->cheie);
    curl_slist_free_all(antete);
    if (c != NULL) curl_easy_cleanup(c);
    cJSON_free(corp);
    free(b.date);
    return r;
}
