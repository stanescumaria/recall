/* tests/test_ai.c — importul cu AI, testat FĂRĂ internet și fără cheia reală.
   Folosim un .env de probă și răspunsuri Gemini scrise de mână. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "teste.h"
#include "ai_import.h"
#include "json_validator.h"
#include "storage.h"

#define ENV_PROBA "tests/tmp_env_proba"
#define CHEIE_FALSA "CHEIE-DE-TEST-123"

static char eroare[512];

static void scrie(const char *cale, const char *text)
{
    FILE *f = fopen(cale, "w");
    if (f == NULL) return;
    fputs(text, f);
    fclose(f);
}

static void test_env_valoare(void)
{
    const char *env =
        "# comentariu\n"
        "\n"
        "AI_PROVIDER = gemini\n"
        "export AI_MODEL=\"gemini-3.5-flash-lite\"\n"
        "GEMINI_API_KEY_VECHE=nu-asta\n"
        "GEMINI_API_KEY=abc123  # comentariu dupa valoare\r\n"
        "GOL=\n";
    char v[64];

    VERIFICA(ai_env_valoare(env, "AI_PROVIDER", v, sizeof v) == 0 && strcmp(v, "gemini") == 0);
    VERIFICA(ai_env_valoare(env, "AI_MODEL", v, sizeof v) == 0 && strcmp(v, "gemini-3.5-flash-lite") == 0);
    VERIFICA(ai_env_valoare(env, "GEMINI_API_KEY", v, sizeof v) == 0 && strcmp(v, "abc123") == 0);
    VERIFICA(ai_env_valoare(env, "GOL", v, sizeof v) == 0 && v[0] == '\0');
    VERIFICA(ai_env_valoare(env, "LIPSESTE", v, sizeof v) == -1);
    VERIFICA(ai_env_valoare(env, "AI", v, sizeof v) == -1);             /* doar început de nume */

    char mic[4];
    VERIFICA(ai_env_valoare(env, "AI_PROVIDER", mic, sizeof mic) == -1); /* nu încape */
}

static void test_config(void)
{
    ConfigAI cfg;

    /* doar cheia: restul vin din valorile implicite */
    scrie(ENV_PROBA, "GEMINI_API_KEY=" CHEIE_FALSA "\n");
    VERIFICA(ai_citeste_config(ENV_PROBA, &cfg, eroare, sizeof eroare) == 0);
    VERIFICA(strcmp(cfg.furnizor, "gemini") == 0);
    VERIFICA(strcmp(cfg.model, AI_MODEL_IMPLICIT) == 0);
    VERIFICA(strcmp(cfg.cheie, CHEIE_FALSA) == 0);
    VERIFICA(cfg.timp_secunde == 0);
    ai_config_sterge(&cfg);
    VERIFICA(cfg.cheie[0] == '\0');                     /* cheia a fost ștearsă */

    scrie(ENV_PROBA, "GEMINI_API_KEY=" CHEIE_FALSA "\nAI_TIMEOUT_SECUNDE=900\n");
    VERIFICA(ai_citeste_config(ENV_PROBA, &cfg, eroare, sizeof eroare) == 0);
    VERIFICA(cfg.timp_secunde == 900);

    /* greșeli: cheie lipsă, furnizor necunoscut, timp greșit, model ciudat */
    scrie(ENV_PROBA, "AI_PROVIDER=gemini\n");
    VERIFICA(ai_citeste_config(ENV_PROBA, &cfg, eroare, sizeof eroare) == -1);
    VERIFICA(strstr(eroare, "GEMINI_API_KEY") != NULL);

    scrie(ENV_PROBA, "AI_PROVIDER=altceva\nGEMINI_API_KEY=" CHEIE_FALSA "\n");
    VERIFICA(ai_citeste_config(ENV_PROBA, &cfg, eroare, sizeof eroare) == -1);
    VERIFICA(strstr(eroare, CHEIE_FALSA) == NULL);      /* cheia nu apare în mesaj */

    scrie(ENV_PROBA, "GEMINI_API_KEY=" CHEIE_FALSA "\nAI_TIMEOUT_SECUNDE=multe\n");
    VERIFICA(ai_citeste_config(ENV_PROBA, &cfg, eroare, sizeof eroare) == -1);

    scrie(ENV_PROBA, "GEMINI_API_KEY=" CHEIE_FALSA "\nAI_MODEL=../altceva?x=1\n");
    VERIFICA(ai_citeste_config(ENV_PROBA, &cfg, eroare, sizeof eroare) == -1);
    VERIFICA(cfg.cheie[0] == '\0');                     /* la eroare, cheia e ștearsă */

    remove(ENV_PROBA);
    VERIFICA(ai_citeste_config(ENV_PROBA, &cfg, eroare, sizeof eroare) == -1);
    VERIFICA(strstr(eroare, "optiunea 6") != NULL);     /* trimite la importul manual */
}

static void test_timp(void)
{
    VERIFICA(ai_timp_asteptare(0) == 180);                 /* 3 minute */
    VERIFICA(ai_timp_asteptare(5 * 1024) == 180);
    VERIFICA(ai_timp_asteptare(50 * 1024) == 480);         /* 8 minute */
    VERIFICA(ai_timp_asteptare(200 * 1024) == 1200);       /* plafonul: 20 minute */
    VERIFICA(ai_timp_asteptare((size_t)-1) == 1200);       /* număr uriaș: tot 20 */
}

static void test_sablon(void)
{
    const char *chei[] = { "MATERIE", "TEXT_LECTIE" };
    const char *valori[] = { "PCLP", "Notițe cu {{MATERIE}} în ele" };

    char *r = ai_completeaza_sablon("Materia: {{MATERIE}}\n<lectie>{{TEXT_LECTIE}}</lectie> {{ALTCEVA}}",
                                    chei, valori, 2);
    VERIFICA(r != NULL);
    if (r != NULL) {
        /* textul pus în loc nu e înlocuit din nou; cheile necunoscute rămân */
        VERIFICA(strcmp(r, "Materia: PCLP\n<lectie>Notițe cu {{MATERIE}} în ele</lectie> {{ALTCEVA}}") == 0);
        free(r);
    }
    r = ai_completeaza_sablon("fara variabile {{ neinchis", chei, valori, 2);
    VERIFICA(r != NULL && strcmp(r, "fara variabile {{ neinchis") == 0);
    free(r);
    VERIFICA(ai_completeaza_sablon(NULL, chei, valori, 2) == NULL);
}

/* Prompturile reale din date/prompt/ se completează fără să rămână {{...}}. */
static void test_prompturi_reale(void)
{
    const char *fisiere[] = { "system.md", "arbore.md", "fisa.md", "quiz.md", "exercitii.md" };
    const char *chei[] = { "MATERIE", "TITLU_LECTIE", "TEXT_LECTIE", "NR_INTREBARI",
                           "NR_EXERCITII", "LIM_SCURT", "LIM_MAXIM" };
    const char *valori[] = { "M", "T", "X", "12", "9", "250", "10000" };

    for (int i = 0; i < 5; i++) {
        char cale[128];
        snprintf(cale, sizeof cale, "date/prompt/%s", fisiere[i]);
        char *sablon = fisier_citeste(cale, eroare, sizeof eroare);
        VERIFICA(sablon != NULL);
        if (sablon == NULL) continue;
        char *r = ai_completeaza_sablon(sablon, chei, valori, 7);
        VERIFICA(r != NULL && strstr(r, "{{") == NULL);
        if (i > 0) VERIFICA(r != NULL && strstr(r, "<lectie>\nX\n</lectie>") != NULL);
        free(r);
        free(sablon);
    }
}

static void test_extrage_json(void)
{
    char *j = ai_extrage_json("```json\n{\"a\": {\"b\": 1}}\n```");
    VERIFICA(j != NULL && strcmp(j, "{\"a\": {\"b\": 1}}") == 0);
    free(j);

    j = ai_extrage_json("Sigur! Iata lectia: {\"a\":1} Spor la invatat!");
    VERIFICA(j != NULL && strcmp(j, "{\"a\":1}") == 0);
    free(j);

    VERIFICA(ai_extrage_json("nu am inteles intrebarea") == NULL);
    VERIFICA(ai_extrage_json("} invers {") == NULL);
    VERIFICA(ai_extrage_json(NULL) == NULL);
}

static void test_raspunsuri_gemini(void)
{
    char *text = NULL;

    /* răspuns normal, în două bucăți, plus o bucată de „gândire” care se ignoră */
    const char *bun =
        "{\"candidates\":[{\"content\":{\"role\":\"model\",\"parts\":["
        "{\"text\":\"ma gandesc...\",\"thought\":true},"
        "{\"text\":\"{\\\"materie\\\":\"},{\"text\":\"\\\"PCLP\\\"}\"}]},"
        "\"finishReason\":\"STOP\"}]}";
    VERIFICA(gemini_extrage_text(bun, &text, eroare, sizeof eroare) == 0);
    VERIFICA(text != NULL && strcmp(text, "{\"materie\":\"PCLP\"}") == 0);
    free(text);

    const char *gresit = "{\"error\":{\"code\":400,\"message\":\"API key not valid.\"}}";
    VERIFICA(gemini_extrage_text(gresit, &text, eroare, sizeof eroare) == -1);
    VERIFICA(text == NULL && strstr(eroare, "API key not valid") != NULL);

    const char *blocat = "{\"promptFeedback\":{\"blockReason\":\"SAFETY\"}}";
    VERIFICA(gemini_extrage_text(blocat, &text, eroare, sizeof eroare) == -1);
    VERIFICA(strstr(eroare, "SAFETY") != NULL);

    const char *taiat = "{\"candidates\":[{\"content\":{\"parts\":[{\"text\":\"{\\\"a\\\":\"}]},"
                        "\"finishReason\":\"MAX_TOKENS\"}]}";
    VERIFICA(gemini_extrage_text(taiat, &text, eroare, sizeof eroare) == -1);
    VERIFICA(strstr(eroare, "taiat") != NULL);

    VERIFICA(gemini_extrage_text("<html>eroare</html>", &text, eroare, sizeof eroare) == -1);
    VERIFICA(gemini_extrage_text(NULL, &text, eroare, sizeof eroare) == -1);
    VERIFICA(gemini_extrage_text("{\"candidates\":[{\"content\":{\"parts\":[]}}]}",
                                 &text, eroare, sizeof eroare) == -1);
}

/* Cele 4 răspunsuri (cum le-ar trimite AI-ul) se unesc într-o lecție validă. */
static void test_uneste_parti(void)
{
    char arbore[] = "```json\n{\"titlu_lectie\":\"Vectori în C\",\"radacina\":{\"titlu\":\"Vectori\","
                    "\"explicatie\":\"Șir de elemente\",\"pagina_curs\":0,\"copii\":[]},"
                    "\"ordine_pasi\":[\"Stabilesc mărimea.\",\"Parcurg cu for.\"]}\n```";
    char fisa[] = "{\"titlu_lectie\":\"Vectori\",\"sectiuni\":[{\"nr\":1,\"titlu\":\"Ce e un vector\","
                  "\"definitie\":\"Elemente la rând.\",\"cum_aplici\":[\"declar\",\"parcurg\"],"
                  "\"cum_recunosc\":\"liste de valori\",\"exemplu\":null,\"greseli\":[],\"pagina_curs\":0}],"
                  "\"retete_rapide\":[{\"daca_mi_se_cere\":\"suma\",\"fac\":\"for + acumulator\"}]}";
    char quiz[] = "{\"intrebari\":[{\"id\":\"q01\",\"intrebare\":\"Primul index?\","
                  "\"variante\":[\"0\",\"1\",\"-1\",\"n\"],\"corecte\":[0],\"explicatie\":\"De la 0.\","
                  "\"sectiune_teorie\":\"Ce e un vector\"}]}";
    char exercitii[] = "{\"exercitii\":[{\"nivel\":\"USOR\",\"teorie_necesara\":\"for\",\"enunt\":\"Suma a 5 numere.\","
                       "\"indiciu\":\"acumulator\",\"solutie\":[\"s = 0\",\"adun\",\"afișez s\"],"
                       "\"sectiune_teorie\":\"Ce e un vector\"}]}";
    char *raspunsuri[NR_PARTI] = { arbore, fisa, quiz, exercitii };

    char *json = ai_uneste_parti("PCLP", "vectori", raspunsuri, eroare, sizeof eroare);
    VERIFICA(json != NULL);
    if (json != NULL) {
        Materie m = {0};
        VERIFICA(materie_din_json(json, &m, eroare, sizeof eroare) == 0);
        if (m.nr_lectii == 1) {
            Lectie *l = &m.lectii[0];
            VERIFICA(strcmp(l->titlu, "vectori") == 0);   /* numele ales de tine, nu cel dat de AI */
            VERIFICA(l->ordine_pasi.nr == 2);
            VERIFICA(l->nr_intrebari == 1 && l->nr_exercitii == 1);
            VERIFICA(l->fisa.nr_sectiuni == 1 && l->fisa.nr_retete == 1);
        }
        materie_elibereaza(&m);
        free(json);
    }

    /* AI-ul refuză o parte: mesajul lui ajunge la tine */
    char refuz[] = "{\"eroare\": \"textul e prea scurt\"}";
    raspunsuri[PARTE_QUIZ] = refuz;
    VERIFICA(ai_uneste_parti("PCLP", "v", raspunsuri, eroare, sizeof eroare) == NULL);
    VERIFICA(strstr(eroare, "quiz") != NULL && strstr(eroare, "prea scurt") != NULL);

    /* lipsește câmpul principal al unei părți */
    char fara[] = "{\"altceva\": []}";
    raspunsuri[PARTE_QUIZ] = quiz;
    raspunsuri[PARTE_EXERCITII] = fara;
    VERIFICA(ai_uneste_parti("PCLP", "v", raspunsuri, eroare, sizeof eroare) == NULL);
    VERIFICA(strstr(eroare, "\"exercitii\"") != NULL);

    /* un răspuns care nu e JSON */
    char text[] = "Nu pot ajuta cu asta.";
    raspunsuri[PARTE_EXERCITII] = exercitii;
    raspunsuri[PARTE_FISA] = text;
    VERIFICA(ai_uneste_parti("PCLP", "v", raspunsuri, eroare, sizeof eroare) == NULL);
    VERIFICA(strstr(eroare, "fisa") != NULL);
}

/* Când AI-ul e aglomerat: cât așteptăm și pe cine întrebăm în loc. */
static void test_incercari(void)
{
    VERIFICA(ai_pauza(1, 4) == 1 && ai_pauza(3, 4) == 1);
    VERIFICA(ai_pauza(4, 4) == 10 && ai_pauza(8, 4) == 20 && ai_pauza(12, 4) == 40);
    VERIFICA(ai_pauza(16, 4) == 60 && ai_pauza(400, 4) == 60);
    VERIFICA(ai_pauza(1, 1) == 10 && ai_pauza(0, 4) == 1 && ai_pauza(3, 0) == 1);

    ConfigAI cfg = { .furnizor = "gemini", .model = "modelul-meu" };
    for (int tura = 0; tura < 2; tura++)               /* le ia pe rând, apoi de la capăt */
        for (int i = 0; i < GEMINI_NR_MODELE; i++) {
            ai_alt_model(&cfg);
            VERIFICA(strcmp(cfg.model, GEMINI_MODELE[i]) == 0);
        }
}

/* Fiecare răspuns e verificat imediat ce vine, nu abia la final. */
static void test_parte_buna(void)
{
    VERIFICA(ai_parte_buna(PARTE_ARBORE, "{\"radacina\":{\"titlu\":\"Vectori\"}}", eroare, sizeof eroare));
    VERIFICA(ai_parte_buna(PARTE_EXERCITII, "```json\n{\"exercitii\":[]}\n```", eroare, sizeof eroare));
    VERIFICA(!ai_parte_buna(PARTE_ARBORE, "{\"radacina\":{}}", eroare, sizeof eroare));
    VERIFICA(!ai_parte_buna(PARTE_FISA, "{\"sectiuni\":[{\"titlu\":\"fara definitie\"}]}", eroare, sizeof eroare));
    VERIFICA(strstr(eroare, "definitie") != NULL);
    VERIFICA(!ai_parte_buna(PARTE_QUIZ, "{\"intrebari\":[{\"id\":\"q01\",\"intrebare\":\"?\","
                            "\"variante\":[\"a\",\"b\"],\"corecte\":[7],\"explicatie\":\"e\"}]}",
                            eroare, sizeof eroare));
    VERIFICA(!ai_parte_buna(PARTE_QUIZ, "{\"intrebari\": [", eroare, sizeof eroare));   /* tăiat */
    VERIFICA(!ai_parte_buna(PARTE_QUIZ, NULL, eroare, sizeof eroare));

    /* un răspuns lung (peste limita unui singur text) nu e o greșeală */
    static char lung[60000] = "{\"radacina\":{\"titlu\":\"T\",\"copii\":[";
    for (int i = 0; i < 1500; i++) strcat(lung, i == 0 ? "{\"titlu\":\"un nod oarecare\"}"
                                                      : ",{\"titlu\":\"un nod oarecare\"}");
    strcat(lung, "]}}");
    VERIFICA(ai_parte_buna(PARTE_ARBORE, lung, eroare, sizeof eroare));
}

void teste_ai(void)
{
    test_env_valoare();
    test_config();
    test_timp();
    test_sablon();
    test_prompturi_reale();
    test_extrage_json();
    test_raspunsuri_gemini();
    test_uneste_parti();
    test_incercari();
    test_parte_buna();
}
