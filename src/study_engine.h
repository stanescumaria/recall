/* src/study_engine.h — motorul de învățare: arborele lecției și quiz-ul.
 *
 * Funcțiile primesc `FILE *in` și `FILE *out` în loc să folosească direct
 * tastatura și ecranul. În program le dăm stdin/stdout, iar în teste fișiere
 * temporare, deci putem testa un quiz întreg fără să tastăm nimic.
 */
#ifndef STUDY_ENGINE_H
#define STUDY_ENGINE_H

#include <stdio.h>
#include "models.h"

/* ---- Lecție ---- */

/* Citește de pe disc o lecție salvată și o verifică. 0 = succes (apelantul
   eliberează `m` cu materie_elibereaza), -1 = eroare, cu mesajul în `eroare`. */
int lectie_incarca(const char *radacina, const char *materie, const char *lectie,
                   Materie *m, char *eroare, size_t n);

/* ---- Arbore ---- */

/* Desenează arborele cu linii (├── └──). Acceptă NULL (nu afișează nimic). */
void arbore_afiseaza(const NodArbore *radacina, FILE *out);

/* ---- Teorie ---- */

/* Caută teoria unei secțiuni după titlu: întâi definiția din fișă, apoi
   explicația din arbore. NULL dacă nu există. Textul aparține lecției:
   NU se eliberează. */
const char *teorie_gaseste(const Lectie *l, const char *titlu);

/* ---- Quiz ---- */

/* Înțelege răspunsul tastat: „b”, „a,c” sau „A C” -> indici (a = 0, b = 1...).
   0 = ok, -1 = gol, literă care nu există sau literă repetată. */
int quiz_citeste_raspuns(const char *linie, int nr_variante,
                         int alese[MAX_VARIANTE], int *nr_alese);

/* 1 dacă au fost alese EXACT variantele corecte (ordinea nu contează), altfel 0. */
int quiz_verifica(const IntrebareQuiz *q, const int alese[], int nr_alese);

/* Amestecă vectorul (algoritmul Fisher-Yates). Folosește rand(). */
void amesteca(int v[], int n);

typedef struct {
    int        corecte;
    int        raspunse;     /* câte întrebări au primit răspuns */
    ListaTexte stiute;       /* id-urile întrebărilor la care ai răspuns corect */
    ListaTexte greseli;      /* id-urile întrebărilor greșite */
} RezultatQuiz;

void rezultat_quiz_elibereaza(RezultatQuiz *r);

/* Pune o singură întrebare și arată explicația. `amestecat` = 1 schimbă ordinea
   variantelor. 1 = corect, 0 = greșit, -1 = te-ai oprit (q sau sfârșit). */
int quiz_intreaba(const Lectie *l, const IntrebareQuiz *q, int amestecat,
                  FILE *in, FILE *out);

/* Rulează quiz-ul lecției. `amestecat` = 1 schimbă ordinea întrebărilor și a
   variantelor. Se oprește mai devreme dacă tastezi „q” sau se termină intrarea.
   0 = succes (apelantul eliberează `rez`), -1 = memorie insuficientă (`rez` gol). */
int quiz_ruleaza(const Lectie *l, int amestecat, FILE *in, FILE *out, RezultatQuiz *rez);

#endif
