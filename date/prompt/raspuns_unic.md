
=== RĂSPUNSUL FINAL ===
Fă toate cele 4 părți de mai sus, dar răspunde O SINGURĂ DATĂ, cu un singur obiect JSON care le unește. Schemele din fiecare parte îți spun ce câmpuri au bucățile; aici vezi unde se pune fiecare. Nu trimite 4 răspunsuri separate și nu scurta nicio parte.

SCHEMA RĂSPUNSULUI:
{
  "materie": "{{MATERIE}}",
  "lectii": [
    {
      "titlu": "{{TITLU_LECTIE}}",
      "arbore": { obiectul "radacina" din partea 1 },
      "ordine_pasi": [ lista "ordine_pasi" din partea 1 ],
      "fisa": {
        "sectiuni": [ lista "sectiuni" din partea 2 ],
        "retete_rapide": [ lista "retete_rapide" din partea 2 ]
      },
      "intrebari": [ lista "intrebari" din partea 3 ],
      "exercitii": [ lista "exercitii" din partea 4 ]
    }
  ]
}
