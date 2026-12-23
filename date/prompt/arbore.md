Materia: {{MATERIE}}
Lecția: {{TITLU_LECTIE}}

<lectie>
{{TEXT_LECTIE}}
</lectie>

Sarcină: construiește schema lecției ca un arbore pe 3 niveluri: Capitol → Subpunct → Cuvânt-cheie. Schema trebuie să arate dintr-o privire ce conține lecția și ce trebuie reținut, explicat simplu.

Structură:
- Rădăcina = titlul lecției.
- Nivelul 1 (capitole): 3–6, în ordinea din curs.
- Nivelul 2 (subpuncte) sub fiecare capitol: 1–5. Fiecare subpunct are o "explicatie" de 1–2 propoziții, pe înțelesul oricui, cu ideea esențială (ex. condiția, formula, regula, cauza, data, definiția).
- Nivelul 3 (cuvinte-cheie) sub fiecare subpunct: 1–4 termeni scurți (1–3 cuvinte sau o formulă mică în Unicode), cu "explicatie" de cel mult o propoziție.
- Capitolele au "explicatie" de o propoziție care spune despre ce e capitolul.
- "pagina_curs" = pagina din curs unde se află, dacă textul o indică; altfel 0.
- La final, "ordine_pasi": 3–6 pași care spun în ce ordine se folosesc ideile din lecție când rezolvi o problemă sau răspunzi la o cerință (ex. "Verific întâi X; dacă nu, trec la Y").

Nu introduce noțiuni care nu sunt în lecție. Nu dubla aceeași idee în două noduri.

SCHEMA EXACTĂ (nodurile sunt recursive; frunzele au "copii": []):
{
  "titlu_lectie": "string",
  "radacina": {
    "titlu": "string",
    "explicatie": "string",
    "pagina_curs": 0,
    "copii": [
      {
        "titlu": "Capitol",
        "explicatie": "string",
        "pagina_curs": 0,
        "copii": [
          {
            "titlu": "Subpunct",
            "explicatie": "string",
            "pagina_curs": 0,
            "copii": [
              { "titlu": "cuvânt-cheie", "explicatie": "string", "pagina_curs": 0, "copii": [] }
            ]
          }
        ]
      }
    ]
  },
  "ordine_pasi": ["string", "string", "string"]
}

Titlurile și explicațiile din arbore sunt scurte (de regulă sub {{LIM_SCURT}} caractere): arborele trebuie citit dintr-o privire.
