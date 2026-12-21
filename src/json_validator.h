/* src/json_validator.h — citește textul JSON al unei materii, îl verifică
 * strict și umple structurile din models.h.
 */
#ifndef JSON_VALIDATOR_H
#define JSON_VALIDATOR_H

#include <stddef.h>
#include "models.h"

#define MAX_ADANCIME_ARBORE 10   /* Capitol -> Subpunct -> ... cel mult 10 niveluri */

/* Transformă `text` (formatul din SPEC.md, secțiunea 5) într-o Materie.
 *
 * Succes: întoarce 0, iar `rez` devine proprietarul datelor
 *         (le eliberezi cu materie_elibereaza).
 * Eroare: întoarce -1, scrie în `eroare` ce și unde e greșit,
 *         iar `rez` rămâne gol (nu ai nimic de eliberat).
 */
int materie_din_json(const char *text, Materie *rez, char *eroare, size_t n);

#endif
