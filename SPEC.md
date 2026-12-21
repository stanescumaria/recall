# SPEC — Recall

> Scris înainte de cod (Tichetul #1). Îl actualizez dacă se schimbă planul.

## 1. Problema
Cursurile și notițele lungi sunt greu de recapitulat. Recall le transformă în
materiale scurte și interactive: arbore de concepte, quiz-uri, exerciții și
o listă cu greșelile mele (**Weak Spots**) pe care o repet până le stăpânesc.

## 2. Pentru cine
Studenți și elevi care vor să învețe dintr-o lecție deja scrisă, direct din
terminal sau dintr-o pagină web simplă.

## 3. Cum e construită aplicația

| Strat | Ce face | Unde |
|---|---|---|
| Date | Lecții în format JSON (`.json`) | `date/` |
| Import AI (opțional) | Trimite textul lecției la un AI prin API și primește JSON-ul înapoi | `src/ai_import.*`, `src/ai_gemini.c` |
| Motorul în C | Citește și verifică JSON-ul, rulează quiz-ul, exercițiile și Weak Spots, exportă `date.json` | `src/`, `tests/`, `Makefile` |
| Pagina web | Doar afișează `date.json` (HTML + CSS + JS simplu, fără server, fără AI) | `web/` |

Lecțiile ajung în `date/` pe una din două căi:
1. **Manual (merge mereu, fără cheie):** generatorul de prompt → AI gratuit în browser → copiez JSON-ul în `date/`.
2. **Automat (doar dacă am o cheie în `.env`):** `recall --import-ai lectie.txt` trimite textul la AI și salvează JSON-ul în `date/`.

În ambele cazuri JSON-ul trece prin aceeași verificare (`json_validator.c`) înainte să fie salvat.

Biblioteci externe permise: **cJSON** (v1.7.19, sursa oficială, în `external/cJSON/`) și **libcurl**
(doar pentru importul AI, Tichetul #11). Altele nu.

## 3b. Importul automat cu AI (decizie din 2026-12-21)

**Regula principală:** doar `main.c` știe că există AI. Restul modulelor
(`models.h`, `storage.c`, `json_validator.c`, arbore, quiz, Weak Spots, export)
lucrează numai cu fișiere `.json` și nu includ `ai_import.h`.

Fișiere:
- `src/ai_import.h / .c` — partea comună: citește `.env`, construiește promptul
  (același șablon ca generatorul din web), alege furnizorul, verifică răspunsul
  cu `json_validator`, salvează lecția în `date/`.
- `src/ai_gemini.c` — doar cererea HTTP către Gemini API.
- mai târziu `src/ai_claude.c` — doar cererea HTTP către Claude API.

Fiecare furnizor are aceeași formă, ca să-l pot schimba fără să ating restul:

```c
/* Trimite promptul și întoarce textul răspunsului (alocat, îl eliberează apelantul).
   Returnează 0 la succes, -1 la eroare (mesajul e în `eroare`). */
typedef int (*FunctieFurnizor)(const char *cheie, const char *model,
                               const char *prompt, char **raspuns,
                               char *eroare, size_t n);
```

Configurare în `.env` (exemplu fără valori în `.env.example`):

```
AI_PROVIDER=gemini            # gemini acum, claude mai târziu
AI_MODEL=gemini-3.5-flash-lite
GEMINI_API_KEY=...            # mai târziu: ANTHROPIC_API_KEY=...
```

Reguli de siguranță:
- cheia se citește doar din `.env`, la rulare; nu apare niciodată în cod, în Git, în mesaje de eroare sau în fișiere salvate;
- `.env` e în `.gitignore`; în repo intră doar `.env.example`, cu valori goale;
- dacă lipsește cheia sau nu e internet, programul spune clar asta și recomandă importul manual; nu se oprește brusc;
- testele automate nu apelează API-ul real (folosesc răspunsuri salvate în `tests/`);
- pagina web nu apelează niciodată un AI (cheia ar deveni publică pe GitHub Pages);
- nu trimit la AI date personale, doar textul lecției.

## 4. Funcționalități v1 (obligatorii)
1. Materii și lecții salvate în `date/`, gestionate din terminal.
2. Șablon de prompt + import `.json` cu verificare strictă în C (manual sau automat prin API, vezi 3b).
3. Arborele lecției: Capitol → Subpunct → Cuvinte-cheie (+ pagina din curs).
4. Quiz interactiv; răspunsurile greșite intră automat în Weak Spots.
5. Exerciții pe 3 niveluri (Ușor / Mediu / Aprofundare), cu indiciu și soluție la cerere.
6. Weak Spots salvat pe disc: o întrebare greșită revine mâine; după 3 răspunsuri corecte la rând e „stăpânită”.
7. Fișă de teorie `.html`, gata de printat ca PDF.
8. Export `date.json` + pagină statică pe GitHub Pages.

**Poate (după v1):** cronometru și statistici, flashcard-uri, simulare de test, căutare.
**Nu face în v1:** conturi și parole, sincronizare cloud, server/backend, AI apelat din pagina web, chei API în cod, OCR pe scris de mână.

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

Câmpuri obligatorii: `materie`, `lectii` (cel puțin o lecție); la lecție
`titlu`, `arbore`, `intrebari` (poate fi `[]`); la nod `titlu`; la întrebare
`id` (unic în lecție), `intrebare`, `variante`, `corect`, `explicatie`; la
exercițiu `nivel`, `enunt`, `solutie`. Restul sunt opționale.

Limite verificate de program:
- textele nu au o limită fixă: fiecare e un `char *` alocat exact cât îi trebuie
  (decizie din 2026-12-21); doar ca protecție contra răspunsurilor uriașe,
  un singur text poate avea cel mult 20.000 de octeți (`MAX_TEXT_SIGURANTA`);
- o întrebare are între 2 și 4 variante;
- `corect` trebuie să fie un număr întreg între 0 și numărul de variante − 1;
- arborele are cel mult 10 niveluri;
- un câmp lipsă sau greșit dă un mesaj clar, în română, iar programul nu se oprește brusc.

## 6. Cum verific că merge
- `make` compilează fără avertismente (`-Wall -Wextra -Werror`).
- `make test` rulează testele automate (din Tichetul #2 încolo).
- Teste speciale: fișier lipsă, JSON gol sau stricat, câmpuri lipsă, index greșit, text foarte lung, diacritice.
- Fără scurgeri de memorie (AddressSanitizer, din Tichetul #8).
- Import AI: cheie lipsă, cheie greșită, fără internet, răspuns care nu e JSON valid.

## 7. Tichete
#1 Fundația · #2 models.h + storage.c · #3 cJSON + json_validator.c ·
**#11 Import automat cu AI (ai_import.c, Gemini)** · #4 Arbore + Quiz ·
#5 Weak Spots · #6 Exerciții · #7 Cronometru + fișa HTML · #8 Teste + CI ·
#9 Export date.json + web · #10 Deploy + documentație.

#11 are numărul 11 pe GitHub, dar îl fac imediat după #3, pentru că are nevoie de validator.
