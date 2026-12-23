/* src/storage.h — materii și lecții salvate pe disc.
 *
 * Pe disc:  <radacina>/<materie>/<lectie>.json
 * Programul folosește radacina DOSAR_MATERII; testele folosesc alt dosar.
 *
 * Toate funcțiile care întorc int: 0 = succes, -1 = eroare, iar mesajul
 * de eroare se scrie în `eroare` (un buffer de `n` octeți dat de apelant).
 */
#ifndef STORAGE_H
#define STORAGE_H

#include <stddef.h>
#include "models.h"

#define DOSAR_MATERII  "date/materii"
#define MAX_CALE       1024          /* lungimea maximă a unei căi de fișier */
#define MAX_FISIER     (1024 * 1024) /* un fișier de lecție: cel mult 1 MB */

/* Creează dosarul rădăcină (și părinții lui), dacă lipsesc. */
int storage_pregateste(const char *radacina, char *eroare, size_t n);

/* Verifică un nume de materie sau lecție: nu e gol, nu e prea lung,
   nu conține '/' sau '\', nu începe cu '.'. */
int nume_valid(const char *nume, char *eroare, size_t n);

/* Materii (fiecare e un dosar). */
int materie_exista(const char *radacina, const char *nume);      /* 1 = da, 0 = nu */
int materie_creeaza(const char *radacina, const char *nume, char *eroare, size_t n);
int materie_redenumeste(const char *radacina, const char *vechi, const char *nou,
                        char *eroare, size_t n);
/* Șterge materia împreună cu lecțiile din ea. */
int materie_sterge(const char *radacina, const char *nume, char *eroare, size_t n);
/* Pune numele materiilor, în ordine alfabetică, în `rez` (golită la început).
   Apelantul eliberează lista cu lista_texte_elibereaza. */
int materii_listeaza(const char *radacina, ListaTexte *rez, char *eroare, size_t n);

/* Lecții (fiecare e un fișier <nume>.json în dosarul materiei). */
int lectie_exista(const char *radacina, const char *materie, const char *lectie);
int lectie_salveaza(const char *radacina, const char *materie, const char *lectie,
                    const char *continut, char *eroare, size_t n);
/* Copiază un fișier .json de oriunde în materie, sub numele `lectie`. */
int lectie_importa(const char *radacina, const char *materie, const char *lectie,
                   const char *cale_sursa, char *eroare, size_t n);
int lectie_redenumeste(const char *radacina, const char *materie,
                       const char *vechi, const char *nou, char *eroare, size_t n);
int lectie_sterge(const char *radacina, const char *materie, const char *lectie,
                  char *eroare, size_t n);
/* Numele lecțiilor (fără „.json”), în ordine alfabetică. */
int lectii_listeaza(const char *radacina, const char *materie, ListaTexte *rez,
                    char *eroare, size_t n);
/* Conținutul unei lecții, ca text alocat. NULL la eroare. Apelantul dă free. */
char *lectie_citeste(const char *radacina, const char *materie, const char *lectie,
                     char *eroare, size_t n);

/* Curăță o cale lipită sau trasă în Terminal: spații la capete, ghilimele,
   „\ ” în loc de spațiu, „~/” în loc de dosarul tău. Schimbă textul pe loc;
   `n` = mărimea lui `cale`. */
void cale_curata(char *cale, size_t n);

/* Citește un fișier întreg într-un text alocat (terminat cu '\0').
   NULL dacă lipsește, e gol sau e mai mare de MAX_FISIER. Apelantul dă free. */
char *fisier_citeste(const char *cale, char *eroare, size_t n);

/* Scrie un fișier întreg. Întâi într-un fișier alăturat (<cale>.tmp), apoi îi
   dă numele bun: dacă programul se oprește la jumătate, cel vechi rămâne întreg. */
int fisier_scrie(const char *cale, const char *text, char *eroare, size_t n);

#endif
