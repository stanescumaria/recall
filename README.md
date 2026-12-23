# Recall

Aplicație de învățat pentru studenți și elevi: transformă o lecție într-un
arbore de concepte, quiz-uri și exerciții, și ține minte greșelile tale în
modulul **Weak Spots**, ca să le repeți până le știi.

Proiect pentru tema PCLP 2026–2027 „Construiți o aplicație cu AI”.
Motorul e scris în C; o pagină web simplă va afișa rezultatele.

> Stare: în lucru. Programul are un meniu în terminal pentru materii și lecții,
> verifică strict fișierele `.json`, desenează arborele lecției (opțiunea 11) și
> rulează quiz-ul (opțiunea 12). Greșelile intră în Weak Spots (opțiunea 13) și
> revin la intervale, până le știi (opțiunea 14).

## Cum compilez și rulez

Ai nevoie de `gcc` și `make` (pe macOS: `xcode-select --install`).

```
make        # compilează programul „recall”
make run    # compilează și pornește programul
make test   # rulează testele
make clean  # șterge fișierele compilate
```

## Import automat cu AI (opțional)

Fără cheie, aplicația merge normal: lecțiile se importă din fișiere `.json`
(opțiunea 6). Cu o cheie Gemini, opțiunea 10 face lecția din notițe `.txt`:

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
| `web/` | pagina web (vine mai târziu) |
| `external/cJSON/` | biblioteca cJSON (nu e scrisă de mine) |

## Surse și licențe

- **Codul:** licența MIT, vezi `LICENSE`.
- **Date demo** (`date/demo_lectie.json`): text original, scris pentru acest
  proiect, fără conținut copiat din cursuri sau manuale. Este publicat sub
  aceeași licență MIT ca restul repo-ului.
- **cJSON** v1.7.19: bibliotecă externă pentru citirea JSON, licența MIT,
  copiată neschimbată din sursa oficială https://github.com/DaveGamble/cJSON.
  Licența și detaliile sursei sunt în `external/cJSON/` (`LICENSE`, `SURSA.md`).
- **libcurl**: bibliotecă de sistem pentru cererile HTTP către AI (nu e copiată
  în repo), licența curl (asemănătoare MIT), https://curl.se/docs/copyright.html.
- **Gemini API** (Google): folosit doar dacă ai cheia ta în `.env`. Textul lecției
  e trimis la Google; nu trimite date personale.
