# Recall

Aplicație de învățat pentru studenți și elevi: transformă o lecție într-un
arbore de concepte, quiz-uri și exerciții, și ține minte greșelile tale în
modulul **Weak Spots**, ca să le repeți până le știi.

Proiect pentru tema PCLP 2026–2027 „Construiți o aplicație cu AI”.
Motorul e scris în C; o pagină web simplă va afișa rezultatele.

> Stare: în lucru. Programul are un meniu în terminal pentru materii și lecții
> și verifică strict fișierele `.json` ale lecțiilor.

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
| `external/cJSON/` | biblioteca cJSON (nu e scrisă de mine) |

## Surse și licențe

- **Codul:** licența MIT, vezi `LICENSE`.
- **Date demo** (`date/demo_lectie.json`): text original, scris pentru acest
  proiect, fără conținut copiat din cursuri sau manuale. Este publicat sub
  aceeași licență MIT ca restul repo-ului.
- **cJSON** v1.7.19: bibliotecă externă pentru citirea JSON, licența MIT,
  copiată neschimbată din sursa oficială https://github.com/DaveGamble/cJSON.
  Licența și detaliile sursei sunt în `external/cJSON/` (`LICENSE`, `SURSA.md`).
