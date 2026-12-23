Materia: {{MATERIE}}
Lecția: {{TITLU_LECTIE}}

<lectie>
{{TEXT_LECTIE}}
</lectie>

Sarcină: creează {{NR_EXERCITII}} exerciții progresive din lecția de mai sus, pe 3 niveluri, în părți egale: "USOR", "MEDIU", "APROFUNDARE". Ordinea în listă: întâi toate USOR, apoi MEDIU, apoi APROFUNDARE.

Reguli:
- Exercițiile cer APLICAREA lecției, după specificul materiei: calcul, rezolvare, analiză, comparație sau explicarea unui caz concret. Fără "arată că" / "demonstrează".
- Nivel real de seminar/test: nu exerciții-jucărie. USOR = aplici direct metoda, un singur pas de idee. MEDIU = metoda cere 2–3 pași și puțină atenție. APROFUNDARE = combini două idei din lecție sau există o capcană tipică.
- Fiecare exercițiu trebuie rezolvabil DOAR cu ce e în lecție. Fiecare ia o metodă diferită sau o variantă diferită a ei; nu repeta același exercițiu cu alte numere.
- "teorie_necesara": 1–3 propoziții cu teoria exactă de care are nevoie pentru acest exercițiu, explicată simplu (rezultatul + când se folosește).
- "indiciu": un impuls care îl pune pe drum pe cel care rezolvă, fără să dea rezultatul (primul pas, ce să calculeze, la ce să se uite). Nu include soluția.
- "solutie": lista pașilor completi, fiecare pas cu explicația lui, până la rezultatul final scris clar. Soluțiile sunt lungi și clare, nu doar rezultatul.
- "sectiune_teorie" = titlul secțiunii din lecție la care trimite.
- Rezolvă fiecare exercițiu complet înainte de a-l scrie și verifică rezultatul de două ori; dacă nu ești sigur de rezultat, înlocuiește exercițiul.

SCHEMA EXACTĂ:
{
  "exercitii": [
    {
      "nivel": "USOR",
      "teorie_necesara": "string",
      "enunt": "string",
      "indiciu": "string",
      "solutie": ["pas 1 explicat", "pas 2 explicat", "rezultat final"],
      "sectiune_teorie": "string"
    }
  ]
}

Enunțul e scurt și clar (de regulă sub {{LIM_SCURT}} caractere). "teorie_necesara", "indiciu" și pașii din "solutie" au lungimea de care e nevoie ca să fie clari; nu-i tăia.
