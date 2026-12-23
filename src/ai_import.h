/* src/ai_import.h — importul automat al unei lecții cu ajutorul unui AI.
 *
 * Doar main.c (și testele) includ acest fișier. Restul aplicației lucrează
 * numai cu fișiere .json și nu știe că există AI.
 *
 * Fluxul: notițe .txt  ->  4 cereri la AI (arbore, fișă, quiz, exerciții),
 *         fiecare cu promptul ei din date/prompt/  ->  cele 4 răspunsuri se unesc
 *         într-o lecție  ->  json_validator  ->  date/materii/<materie>/<lectie>.json
 */
#ifndef AI_IMPORT_H
#define AI_IMPORT_H

#include <stddef.h>

#define AI_CALE_ENV          ".env"
#define AI_DOSAR_PROMPT      "date/prompt"
#define AI_RASPUNS_BRUT      "date/ultimul_raspuns_ai.txt"    /* ultimul răspuns greșit */

/* Valorile puse în prompturi în locul {{...}} */
#define AI_NR_INTREBARI      "12"
#define AI_NR_EXERCITII      "9"
#define AI_LIM_SCURT         "250"
#define AI_LIM_MAXIM         "10000"   /* caractere; ~20.000 octeți cu diacritice */

#define AI_FURNIZOR_IMPLICIT "gemini"
#define AI_MODEL_IMPLICIT    "gemini-3.5-flash-lite"

#define AI_TIMP_CONECTARE    15    /* secunde: dacă nici nu se conectează */
#define AI_TIMP_BAZA         180   /* 3 minute pentru orice cerere */
#define AI_TIMP_PE_10KB      60    /* + 1 minut pentru fiecare 10 KB de notițe */
#define AI_TIMP_MAXIM        1200  /* cel mult 20 de minute */

/* Câte încercări facem pentru o parte a lecției. AI-ul gratuit e des aglomerat,
   deci un singur refuz nu înseamnă nimic. */
#define AI_INCERCARI         16
#define AI_RASPUNSURI_GRESITE 3    /* de câte ori acceptăm un răspuns care nu e valid */

/* Ce întoarce un furnizor, pe lângă 0 = succes și -1 = eroare fără rost de repetat
   (de exemplu cheie greșită). La celelalte două mai încercăm. */
#define AI_OCUPAT            1     /* server aglomerat, limită atinsă, model oprit */
#define AI_GRESIT            2     /* a răspuns, dar nu se poate folosi */

/* Setările citite din .env. Cheia nu se afișează niciodată. */
typedef struct {
    char furnizor[32];          /* "gemini" (mai târziu și "claude") */
    char model[128];
    char cheie[256];
    int  timp_secunde;          /* 0 = se calculează după mărimea notițelor */
} ConfigAI;

/* Forma comună a oricărui furnizor: trimite instrucțiunile și promptul,
   întoarce textul răspunsului (alocat; îl eliberează apelantul).
   0 = succes, -1, AI_OCUPAT sau AI_GRESIT = eroare (mesajul în `eroare`, fără
   cheie în el). */
typedef int (*FunctieFurnizor)(const ConfigAI *cfg, const char *instructiuni,
                               const char *prompt, int timp_secunde,
                               char **raspuns, char *eroare, size_t n);

/* ---- Funcția principală, folosită de meniu ---- */

/* Citește notițele, cere pe rând cele 4 părți, verifică fiecare răspuns și
   salvează lecția. Când AI-ul e aglomerat sau greșește, încearcă din nou singur,
   cu alt model. Ultimul răspuns greșit rămâne în AI_RASPUNS_BRUT. */
int ai_importa_lectie(const char *cale_env, const char *radacina,
                      const char *materie, const char *lectie,
                      const char *cale_notite, char *eroare, size_t n);

/* ---- Piese mici, testate separat (fără internet) ---- */

/* Caută `nume` în textul unui fișier .env și copiază valoarea în `rez`.
   0 = găsit, -1 = lipsește sau valoarea e prea lungă. */
int ai_env_valoare(const char *text_env, const char *nume, char *rez, size_t n_rez);

/* Citește .env-ul și completează `cfg` (cu valori implicite unde lipsesc). */
int ai_citeste_config(const char *cale_env, ConfigAI *cfg, char *eroare, size_t n);

/* Șterge cheia din memorie (o suprascrie cu zerouri). */
void ai_config_sterge(ConfigAI *cfg);

/* Câte secunde așteptăm răspunsul pentru notițe de `octeti` octeți. */
int ai_timp_asteptare(size_t octeti);

/* Câte secunde așteptăm după încercarea nr. `incercare` (de la 1), când avem
   `nr_modele` modele: 1 s cât trecem de la un model la altul, apoi tot mai mult
   (10, 20, 40, cel mult 60) după ce le-am încercat pe toate. */
int ai_pauza(int incercare, int nr_modele);

/* Trece `cfg` la următorul model al furnizorului (după ultimul vine primul). */
void ai_alt_model(ConfigAI *cfg);

/* Cele 4 părți ale unei lecții; fiecare are promptul ei în date/prompt/. */
typedef enum { PARTE_ARBORE, PARTE_FISA, PARTE_QUIZ, PARTE_EXERCITII, NR_PARTI } ParteLectie;

/* Înlocuiește fiecare {{CHEIE}} din `sablon` cu valoarea ei. Cheile
   necunoscute rămân neschimbate. Textul pus în loc NU mai e căutat din nou
   (notițele pot conține „{{” fără să strice nimic). Alocat sau NULL. */
char *ai_completeaza_sablon(const char *sablon, const char *const chei[],
                            const char *const valori[], int nr);

/* Un singur prompt cu toate cele 4 părți, pentru cine nu are cheie API: pagina
   web îl completează, iar tu îl lipești într-un AI din browser. Lasă în el
   {{MATERIE}}, {{TITLU_LECTIE}} și {{TEXT_LECTIE}}. Alocat sau NULL. */
char *ai_prompt_manual(char *eroare, size_t n);

/* Unește cele 4 răspunsuri (în ordinea din ParteLectie) într-o lecție JSON
   în formatul din SPEC.md. Alocat sau NULL (cu mesaj în `eroare`). */
char *ai_uneste_parti(const char *materie, const char *titlu,
                      char *const raspunsuri[NR_PARTI], char *eroare, size_t n);

/* Verifică răspunsul pentru o singură parte, cu același validator ca la lecția
   întreagă. 1 = bun, 0 = greșit (motivul în `eroare`). */
int ai_parte_buna(ParteLectie parte, const char *raspuns, char *eroare, size_t n);

/* Scoate obiectul JSON din răspuns: de la primul '{' la ultimul '}'
   (sare peste ```json și peste text în plus). Alocat sau NULL. */
char *ai_extrage_json(const char *raspuns);

/* ---- Furnizori ---- */

/* Modelele Gemini cu nivel gratuit, în ordinea în care le încercăm. */
extern const char *const GEMINI_MODELE[];
extern const int GEMINI_NR_MODELE;

int gemini_trimite(const ConfigAI *cfg, const char *instructiuni, const char *prompt,
                   int timp_secunde, char **raspuns, char *eroare, size_t n);

/* Scoate textul din răspunsul HTTP al Gemini (folosit de gemini_trimite). */
int gemini_extrage_text(const char *corp, char **text, char *eroare, size_t n);

#endif
