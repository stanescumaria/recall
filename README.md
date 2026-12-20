# Recall

Aplicație de învățat pentru studenți și elevi: transformă o lecție într-un
arbore de concepte, quiz-uri și exerciții, și ține minte greșelile tale în
modulul **Weak Spots**, ca să le repeți până le știi.

Proiect pentru tema PCLP 2026–2027 „Construiți o aplicație cu AI”.
Motorul e scris în C; o pagină web simplă va afișa rezultatele.

> Stare: Tichetul #1 (fundația). Programul doar afișează un mesaj deocamdată.

## Cum compilez și rulez

Ai nevoie de `gcc` și `make` (pe macOS: `xcode-select --install`).

```
make        # compilează programul „recall”
make run    # compilează și pornește programul
make test   # rulează testele
make clean  # șterge fișierele compilate
```

## Ce găsești în repo

| Cale | Ce conține |
|---|---|
| `SPEC.md` | ce face aplicația, scris înainte de cod |
| `JURNAL_AI.md` | cum am lucrat cu AI-ul |
| `src/` | codul C |
| `tests/` | testele automate |
| `date/` | lecții demo în format JSON |
| `web/` | pagina web (vine mai târziu) |

## Surse și licențe

- **Codul:** licența MIT, vezi `LICENSE`.
- **Date demo** (`date/demo_lectie.json`): text original, scris pentru acest
  proiect, fără conținut copiat din cursuri sau manuale. Este publicat sub
  aceeași licență MIT ca restul repo-ului.
- **cJSON** (va fi adăugată la Tichetul #3): bibliotecă externă, licența MIT,
  sursa oficială https://github.com/DaveGamble/cJSON. Licența ei va rămâne în
  `external/cJSON/`.
