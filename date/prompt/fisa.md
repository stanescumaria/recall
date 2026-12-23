Materia: {{MATERIE}}
Lecția: {{TITLU_LECTIE}}

<lectie>
{{TEXT_LECTIE}}
</lectie>

Sarcină: transformă lecția într-o fișă de teorie explicată, ușor de învățat, care se va tipări ca PDF.

PASUL 1. Împarte lecția în 4–8 secțiuni, în ordinea logică din curs. O secțiune = o singură idee (o noțiune, o teoremă, un criteriu, o metodă, o comandă). Nu lăsa pe dinafară nimic important din lecție.

PASUL 2. Pentru fiecare secțiune completează:
- "definitie": ce este, în cuvinte simple, scurt (2–3 propoziții), cu formula esențială în Unicode.
- "cum_aplici": 3–5 pași exacți, simpli, numerotați implicit prin ordinea din listă, ca o rețetă ("calculez…", "scriu…", "compar…"). Fără complicații și fără cazuri rare. La materiile fără calcule, pașii spun cum folosești ideea (cum analizezi, compari, argumentezi).
- "cum_recunosc": 1–2 propoziții: ce semne din enunț arată că trebuie folosită această idee sau metodă.
- "exemplu": un exemplu rezolvat pas cu pas (enunț + pași), complet și corect, cu numere simple. Dacă secțiunea nu se pretează la exemplu, pune null.
- "greseli": 0–3 greșeli frecvente (listă; poate fi goală).
- "pagina_curs": pagina din curs unde apare, dacă e indicată în text; altfel 0.

PASUL 3. "retete_rapide": 4–8 rânduri de forma "dacă mi se cere X → fac Y", care strâng toate metodele din lecție.

SCHEMA EXACTĂ:
{
  "titlu_lectie": "string",
  "sectiuni": [
    {
      "nr": 1,
      "titlu": "string (scurt)",
      "definitie": "string",
      "cum_aplici": ["string", "string", "string"],
      "cum_recunosc": "string",
      "exemplu": { "enunt": "string", "pasi": ["string", "string"] },
      "greseli": ["string"],
      "pagina_curs": 0
    }
  ],
  "retete_rapide": [ { "daca_mi_se_cere": "string", "fac": "string" } ]
}

Reguli: fără demonstrații; doar metodele din lecție; fiecare exemplu verificat prin recalculare.
