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
1. **Manual (merge mereu, fără cheie):** generatorul de prompt → AI gratuit în browser → salvez JSON-ul și îl import cu opțiunea 6 din meniu.
2. **Automat (doar dacă am o cheie în `.env`):** opțiunea 10 din meniu trimite notițele (`.txt`) la AI și salvează lecția în materie.

În ambele cazuri JSON-ul trece prin aceeași verificare (`json_validator.c`) înainte să fie salvat.

Biblioteci externe permise: **cJSON** (v1.7.19, sursa oficială, în `external/cJSON/`) și **libcurl**
(doar pentru importul AI, Tichetul #11). Altele nu.

## 3b. Importul automat cu AI (decizie din 2026-12-21)

**Regula principală:** doar `main.c` știe că există AI. Restul modulelor
(`models.h`, `storage.c`, `json_validator.c`, arbore, quiz, Weak Spots, export)
lucrează numai cu fișiere `.json` și nu includ `ai_import.h`.

Fișiere:
- `src/ai_import.h / .c` — partea comună: citește `.env`, completează
  prompturile, trimite cele 4 cereri, unește răspunsurile, verifică lecția cu
  `json_validator` și o salvează în `date/`.
- `src/ai_gemini.c` — doar cererea HTTP către Gemini API (libcurl).
- mai târziu `src/ai_claude.c` — doar cererea HTTP către Claude API.

**Prompturile** stau în `date/prompt/` și se pot schimba fără recompilare:
`system.md` (același la fiecare cerere) și câte unul pentru fiecare parte a
lecției: `arbore.md`, `fisa.md`, `quiz.md`, `exercitii.md`. Sunt universale
(orice materie, oricine învață). Programul înlocuiește `{{MATERIE}}`,
`{{TITLU_LECTIE}}`, `{{TEXT_LECTIE}}`, `{{NR_INTREBARI}}` (12),
`{{NR_EXERCITII}}` (9), `{{LIM_SCURT}}` (250) și `{{LIM_MAXIM}}` (10000).
Notițele merg doar între `<lectie>` și `</lectie>`, ca date.

Fiecare lecție = **4 cereri** (arbore, fișă, quiz, exerciții), cu temperatură
0.25 și răspuns JSON obligatoriu. Programul unește cele 4 răspunsuri într-o
lecție (formatul din secțiunea 5). Dacă AI-ul răspunde `{"eroare": "..."}`,
afișează motivul.

Fiecare furnizor are aceeași formă, ca să-l pot schimba fără să ating restul:

```c
typedef int (*FunctieFurnizor)(const ConfigAI *cfg, const char *instructiuni,
                               const char *prompt, int timp_secunde,
                               char **raspuns, char *eroare, size_t n);
```

Configurare în `.env` (model fără valori în `.env.example`):

```
AI_PROVIDER=gemini                # gemini acum, claude mai târziu
AI_MODEL=gemini-3.5-flash-lite
GEMINI_API_KEY=...                # mai târziu: ANTHROPIC_API_KEY=...
AI_TIMEOUT_SECUNDE=600            # opțional
```

Timpul de așteptare pentru fiecare cerere: 3 minute + 1 minut pentru fiecare
10 KB de notițe, cel mult 20 de minute (sau `AI_TIMEOUT_SECUNDE`). Conectarea
are separat 15 secunde.

Reguli de siguranță:
- cheia se citește doar din `.env`, la rulare; nu apare niciodată în cod, în Git, în mesaje de eroare sau în fișiere salvate; după folosire e ștearsă din memorie;
- cheia merge în antetul cererii (`x-goog-api-key`), nu în adresă;
- `.env` e în `.gitignore`; în repo intră doar `.env.example`, cu valori goale;
- dacă lipsește cheia sau nu e internet, programul spune clar asta și recomandă importul manual; nu se oprește brusc;
- un răspuns greșit nu ajunge în materie; e pus în `date/ultimul_raspuns_ai.*` ca să-l poți vedea;
- testele automate nu apelează API-ul real (folosesc răspunsuri scrise de mână);
- pagina web nu apelează niciodată un AI (cheia ar deveni publică pe GitHub Pages);
- nu trimit la AI date personale, doar textul lecției.

**Mai târziu:** lecțiile lungi trimise pe capitole (câte o cerere pe capitol),
`response_schema` la Gemini.

## 4. Funcționalități v1 (obligatorii)
1. Materii și lecții salvate în `date/`, gestionate din terminal.
2. Șablon de prompt + import `.json` cu verificare strictă în C (manual sau automat prin API, vezi 3b).
3. Arborele lecției: Capitol → Subpunct → Cuvinte-cheie (+ pagina din curs).
4. Quiz interactiv, cu un singur răspuns corect sau cu mai multe („alege toate variantele corecte”); răspunsurile greșite intră automat în Weak Spots.
5. Exerciții pe 3 niveluri (Ușor / Mediu / Aprofundare), cu teoria necesară, indiciu și soluție pas cu pas la cerere, plus avertismentul „Exercițiile și soluțiile sunt generate de AI și pot conține greșeli. Verifică-le cu cursul.”
6. Weak Spots salvat pe disc (`date/weak_spots.json`, doar local): o întrebare greșită revine mâine; dacă o știu, peste 2 zile, apoi peste 4; după 3 răspunsuri corecte la rând e „stăpânită”. Un răspuns corect dat înainte de termen nu se numără. Întrebarea se ține minte după materie + lecție + id.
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
    "arbore": nod = { "titlu", "explicatie", "pagina_curs" (0 = necunoscută), "copii": [ noduri ] },
    "ordine_pasi": [ texte ],                                   (opțional)
    "intrebari": [ { "id", "intrebare", "variante": [2..4 texte],
                     "corecte": [indici] (unul sau mai mulți), "explicatie", "sectiune_teorie" } ],
    "exercitii": [ { "nivel": "USOR"|"MEDIU"|"APROFUNDARE", "teorie_necesara", "enunt",
                     "indiciu", "solutie": [ pași ], "sectiune_teorie" } ],
    "fisa": {                                                   (opțional)
      "sectiuni": [ { "nr", "titlu", "definitie", "cum_aplici": [ pași ], "cum_recunosc",
                      "exemplu": { "enunt", "pasi": [ ] } sau null, "greseli": [ ], "pagina_curs" } ],
      "retete_rapide": [ { "daca_mi_se_cere", "fac" } ]
    }
  } ]
}
```

Câmpuri obligatorii: `materie`, `lectii` (cel puțin o lecție); la lecție
`titlu`, `arbore`, `intrebari` (poate fi `[]`); la nod `titlu`; la întrebare
`id` (unic în lecție), `intrebare`, `variante`, `corecte`, `explicatie`; la
exercițiu `nivel`, `enunt`, `solutie`; la secțiunea de fișă `titlu`,
`definitie`; la rețetă ambele câmpuri. Restul sunt opționale.

Compatibilitate: se acceptă și formatul vechi, `"corect": 0` (un singur
răspuns), `"solutie": "text"` (un singur pas) și nivelul cu litere mici.

Limite verificate de program:
- textele nu au o limită fixă: fiecare e un `char *` alocat exact cât îi trebuie
  (decizie din 2026-12-21); doar ca protecție contra răspunsurilor uriașe,
  un singur text poate avea cel mult 20.000 de octeți (`MAX_TEXT_SIGURANTA`);
- o întrebare are între 2 și 4 variante și cel puțin un răspuns corect;
- indicii din `corecte` sunt numere întregi diferite, între 0 și numărul de variante − 1;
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

## 8. Cum arată pagina web
Modelul este designul meu „StructuraMea”, trimis la începutul proiectului.
Pagina de la #9 îl urmează; o schimbare de design se face doar dacă o cer eu.

- **Culori:** fundal alb-crem `#fbf8f3`, bară laterală `#f6f1eb`, roz pastel
  `#f6c1d1` pentru butoane și elementul ales, roz pal `#fdf1f5` pentru indicii,
  `#ffe2e4` pentru greșeli, text aproape negru `#2f2e2a`.
- **Forme:** cartonașe albe cu colțuri rotunjite și umbră fină; font Inter.
- **Bara laterală:** logo, lista de materii (cea aleasă e albă), jos cartonașul
  „Sesiune de studiu” cu cronometru, Start și Pauză.
- **Arborele cunoștințelor:** noduri ca pastile, care se deschid și se închid,
  buton „Extinde tot”, iar în dreapta cartonașe cu definiții.
- **Exerciții progresive:** Ușor / Mediu / Aprofundare, bară de progres, pași
  bifați, mesaj roz la greșeală cu trimitere la teorie.
- **Fișă de studiu:** o foaie albă cu titluri roz și cuvinte marcate, în dreapta
  flashcard-uri (Știu / De repetat / Noi) și butonul „Printează fișa”.
- **Quiz:** în același stil, cu variante pe care se apasă, „Verifică”, explicație,
  scor și „De recitit”.
- Se vede bine pe laptop, iPad și telefon.
