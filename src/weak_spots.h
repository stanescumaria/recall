/* src/weak_spots.h — întrebările greșite, repetate la intervale.
 *
 * Regula:
 *   greșit -> intră în listă și revine mâine;
 *   corect -> revine peste 2 zile, apoi peste 4;
 *   3 răspunsuri corecte la rând -> „stăpânită”, nu mai apare.
 * Un răspuns corect dat înainte de termen nu se numără: altfel ai „stăpâni”
 * o întrebare răspunzând de 3 ori în aceeași seară.
 *
 * Funcțiile primesc ora curentă ca parametru (`acum`), ca testele să poată
 * folosi o dată inventată.
 */
#ifndef WEAK_SPOTS_H
#define WEAK_SPOTS_H

#include <stdio.h>
#include <time.h>
#include "models.h"

#define FISIER_WEAK_SPOTS        "date/weak_spots.json"
#define CORECTE_PENTRU_STAPANIRE 3

/* Înregistrează un răspuns. O întrebare corectă care nu e în listă e ignorată.
   0 = succes, -1 = parametri invalizi sau memorie insuficientă. */
int weak_spots_inregistreaza(ListaWeakSpots *l, const char *materie, const char *lectie,
                             int nr_lectie, const char *id, int corect, time_t acum);

/* 1 dacă întrebarea trebuie repetată azi (sau a rămas din urmă). */
int weak_spot_de_repetat(const WeakSpot *w, time_t acum);
int weak_spots_cate_de_repetat(const ListaWeakSpots *l, time_t acum);

/* Când lecția e ștearsă sau redenumită. `lectie` = NULL înseamnă toată materia.
   weak_spots_sterge întoarce câte a scos; redenumeste: 0 = succes, -1 = memorie. */
int weak_spots_sterge(ListaWeakSpots *l, const char *materie, const char *lectie);
int weak_spots_redenumeste(ListaWeakSpots *l, const char *materie, const char *lectie,
                           const char *nou);

/* Salvare și citire. Dacă fișierul nu există încă, lista e goală (succes).
   0 = succes, -1 = eroare, cu mesajul în `eroare`. */
int weak_spots_salveaza(const ListaWeakSpots *l, const char *cale, char *eroare, size_t n);
int weak_spots_citeste(ListaWeakSpots *l, const char *cale, char *eroare, size_t n);

/* Lista ca JSON (cJSON_Delete o eliberează), sau NULL. O folosesc salvarea și
   exportul pentru pagina web. */
struct cJSON *weak_spots_in_json(const ListaWeakSpots *l);

/* Afișează lista, cu textul întrebărilor luat din lecții. */
void weak_spots_afiseaza(const ListaWeakSpots *l, const char *radacina, time_t acum,
                         FILE *out);

/* Câte întrebări sunt încă nestăpânite, chiar dacă nu le-a venit ziua. */
int weak_spots_cate_nestapanite(const ListaWeakSpots *l);

/* Pune pe rând întrebările și înregistrează răspunsurile. `toate` = 0: doar cele
   de repetat azi; 1: toate cele nestăpânite, ca exercițiu în plus.
   0 = succes, -1 = memorie insuficientă. */
int weak_spots_repeta(ListaWeakSpots *l, const char *radacina, int toate, int amestecat,
                      time_t acum, FILE *in, FILE *out);

#endif
