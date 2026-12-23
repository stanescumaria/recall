/* src/export_web.h — pregătește fișierul pe care îl citește pagina web.
 *
 * Pagina din web/ nu poate umbla prin folderele de pe laptop. De aceea
 * programul C adună toate lecțiile și greșelile într-un singur fișier,
 * web/date.json, iar pagina doar îl afișează.
 */
#ifndef EXPORT_WEB_H
#define EXPORT_WEB_H

#include <stdio.h>
#include "models.h"

#define FISIER_WEB "web/date.json"

/* Scrie în `cale` lecțiile din `radacina`, greșelile din `ws` și `prompt`
   (șablonul pentru „Lecție nouă”; NULL = pagina nu îl arată). `ai` = numele
   furnizorului AI, ca pagina să știe că poate cere lecții (NULL = nu am cheie).
   O lecție stricată e sărită, cu un mesaj în `out`; celelalte se exportă.
   Întoarce câte lecții a scris sau -1 la eroare (mesajul în `eroare`). */
int web_exporta(const char *radacina, const ListaWeakSpots *ws, const char *prompt,
                const char *ai, const char *cale, FILE *out, char *eroare, size_t n);

#endif
