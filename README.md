# Recall

Aplicație de învățat pentru studenți și elevi: transformă o lecție într-un
arbore de concepte, quiz-uri și exerciții, și ține minte greșelile tale în
modulul **Weak Spots**, ca să le repeți până le știi.

Proiect pentru tema PCLP 2026–2027 „Construiți o aplicație cu AI”.
Motorul e scris în C; o pagină web simplă afișează lecțiile și quiz-ul.

> Stare: în lucru. Programul are un meniu în terminal pentru materii și lecții,
> verifică strict fișierele `.json`, desenează arborele lecției (opțiunea 11) și
> rulează quiz-ul (opțiunea 12). Greșelile intră în Weak Spots (opțiunea 13) și
> revin la intervale, până le știi (opțiunea 14). Interfața grafică pornește cu
> `make web`.

## Cum compilez și rulez

Ai nevoie de `gcc` și `make` (pe macOS: `xcode-select --install`).

```
make        # compilează programul „recall”
make run    # compilează și pornește programul din terminal
make web    # deschide interfața grafică la http://localhost:8421 (oprire: Ctrl+C)
make test   # rulează testele
make clean  # șterge fișierele compilate
```

## Interfața grafică

Pagina nu poate citi singură folderele de pe laptop. De aceea `make web` face
întâi `./recall --export-web`: programul C adună lecțiile și greșelile în
`web/date.json`, iar pagina le afișează. Ce adaugi apoi, din pagină sau din
terminal, apare singur.

**Prima lecție:** `make web` → „+ Materie nouă” → scrii numele → pui titlul și
textul lecției → „Fă lecția cu AI”. Când e gata, lecția se deschide singură.

- `date.json` conține lecțiile tale, deci nu intră în Git. Dacă lipsește, pagina
  arată lecția demo din `web/date_demo.json`.
- Timerul din bara laterală: tragi de cerc (sau scrii minutele în mijloc) și apeși
  Start. Sub el vezi cât ai învățat azi.
- Coșul de gunoi de lângă o lecție sau o materie o șterge, după ce te întreabă.
- Ce greșești în pagină se ține minte în browser. Greșelile din programul C se
  văd și ele, dar se schimbă doar din program (opțiunea 14).
- „Lecție nouă”: pui textul și apeși „Fă lecția cu AI”. `server.py` pornește
  programul C, care citește cheia din `.env`, face lecția și o adaugă în pagină.
- Dacă AI-ul e aglomerat, programul așteaptă și încearcă singur din nou, și cu
  alte modele gratuite. Dacă tot nu merge, textul tău rămâne în pagină.
- Fără cheie, pagina îți dă promptul pentru un AI din browser. Lipești răspunsul
  înapoi (sau alegi fișierul primit), iar lecția se salvează direct în materie.
- `server.py` merge doar pe laptopul tău. Cheia nu ajunge niciodată în pagină.

## Import automat cu AI (opțional)

Fără cheie, aplicația merge normal: lecțiile se importă din fișiere `.json`
(opțiunea 6). Cu o cheie Gemini, opțiunea 10 face lecția din notițe `.txt`.
Ambele creează singure materia, dacă nu există, iar fișierul îl poți trage din
Finder în terminal:

```
cp .env.example .env     # apoi pune cheia în .env (fișierul nu intră în Git)
make run                 # alege 10
```

Prompturile trimise la AI sunt în `date/prompt/` și se pot modifica fără
recompilare. Pe Linux ai nevoie de `libcurl` pentru compilare
(`sudo apt install libcurl4-openssl-dev`); pe macOS e deja instalat.

## Ce găsești în repo

| Cale | Ce conține |
|---|---|
| `SPEC.md` | ce face aplicația, scris înainte de cod |
| `JURNAL_AI.md` | cum am lucrat cu AI-ul |
| `src/` | codul C |
| `tests/` | testele automate |
| `date/` | lecții demo în format JSON |
| `date/prompt/` | prompturile pentru importul cu AI |
| `.env.example` | model pentru `.env` (cheia API, fără valoare) |
| `web/` | interfața grafică: `index.html` (scheletul), `style.css` (aspectul), `app.js` (ce se întâmplă la click), `logo.svg`, `favicon.svg` |
| `server.py` | leagă pagina de programul C (doar pe laptop) |
| `external/cJSON/` | biblioteca cJSON (nu e scrisă de mine) |

## Surse și licențe

- **Codul:** licența MIT, vezi `LICENSE`.
- **Date demo** (`date/demo_lectie.json`): text original, scris pentru acest
  proiect, fără conținut copiat din cursuri sau manuale. Este publicat sub
  aceeași licență MIT ca restul repo-ului.
- **cJSON** v1.7.19: bibliotecă externă pentru citirea JSON, licența MIT,
  copiată neschimbată din sursa oficială https://github.com/DaveGamble/cJSON.
  Licența și detaliile sursei sunt în `external/cJSON/` (`LICENSE`, `SURSA.md`).
- **Fontul Inter** (pagina web): licența SIL Open Font 1.1, încărcat de la Google
  Fonts. Logo-ul e ales de mine.
- **libcurl**: bibliotecă de sistem pentru cererile HTTP către AI (nu e copiată
  în repo), licența curl (asemănătoare MIT), https://curl.se/docs/copyright.html.
- **Gemini API** (Google): folosit doar dacă ai cheia ta în `.env`. Textul lecției
  e trimis la Google; nu trimite date personale.
