# SPEC — Recall

> Scris înainte de cod (Tichetul #1). Îl actualizez dacă se schimbă planul.

## 1. Problema
Cursurile și notițele lungi sunt greu de recapitulat. Recall le transformă în
materiale scurte și interactive: arbore de concepte, quiz-uri, exerciții și
o listă cu greșelile mele (**Weak Spots**) pe care o repet până le stăpânesc.

## 2. Pentru cine
Studenți și elevi care vor să învețe dintr-o lecție deja scrisă, direct din
terminal sau dintr-o pagină web simplă.

## 3. Cum e construită aplicația (3 straturi)

| Strat | Ce face | Unde |
|---|---|---|
| Date | Lecții în format JSON, obținute cu un AI gratuit și șablonul meu de prompt | `date/` |
| Motorul în C | Citește și verifică JSON-ul, rulează quiz-ul, exercițiile și Weak Spots, exportă `date.json` | `src/`, `tests/`, `Makefile` |
| Pagina web | Doar afișează `date.json` (HTML + CSS + JS simplu, fără server) | `web/` |

Reguli: fără API AI plătit, fără chei API în cod. Singura bibliotecă externă
permisă este **cJSON**, din sursa oficială (se adaugă la Tichetul #3).

## 4. Funcționalități v1 (obligatorii)
1. Materii și lecții salvate în `date/`, gestionate din terminal.
2. Șablon de prompt + import `.json` cu verificare strictă în C.
3. Arborele lecției: Capitol → Subpunct → Cuvinte-cheie (+ pagina din curs).
4. Quiz interactiv; răspunsurile greșite intră automat în Weak Spots.
5. Exerciții pe 3 niveluri (Ușor / Mediu / Aprofundare), cu indiciu și soluție la cerere.
6. Weak Spots salvat pe disc: o întrebare greșită revine mâine; după 3 răspunsuri corecte la rând e „stăpânită”.
7. Fișă de teorie `.html`, gata de printat ca PDF.
8. Export `date.json` + pagină statică pe GitHub Pages.

**Poate (după v1):** cronometru și statistici, flashcard-uri, simulare de test, căutare.
**Nu face în v1:** conturi și parole, sincronizare cloud, API AI plătit, OCR pe scris de mână.

## 5. Formatul unei lecții (JSON)
Exemplu complet: `date/demo_lectie.json`.

```
{
  "materie": text,
  "lectii": [ {
    "titlu": text,
    "arbore": { "titlu", "explicatie", "pagina_curs" (0 = necunoscută), "copii": [ noduri ] },
    "intrebari": [ { "id", "intrebare", "variante": [2..4 texte], "corect": index, "explicatie", "sectiune_teorie" } ],
    "exercitii": [ { "nivel": "usor"|"mediu"|"aprofundare", "enunt", "indiciu", "solutie", "sectiune_teorie" } ]
  } ]
}
```

Limite verificate de program:
- orice text are cel mult 255 de caractere (`MAX_TEXT` = 256);
- o întrebare are între 2 și 4 variante;
- `corect` trebuie să fie între 0 și numărul de variante − 1;
- un câmp lipsă sau greșit dă un mesaj clar, în română, iar programul nu se oprește brusc.

## 6. Cum verific că merge
- `make` compilează fără avertismente (`-Wall -Wextra -Werror`).
- `make test` rulează testele automate (din Tichetul #2 încolo).
- Teste speciale: fișier lipsă, JSON gol sau stricat, câmpuri lipsă, index greșit, text foarte lung, diacritice.
- Fără scurgeri de memorie (AddressSanitizer, din Tichetul #8).
