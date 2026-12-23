Materia: {{MATERIE}}
Lecția: {{TITLU_LECTIE}}

<lectie>
{{TEXT_LECTIE}}
</lectie>

Sarcină: creează un quiz de {{NR_INTREBARI}} întrebări tip grilă, doar din lecția de mai sus, pentru recapitulare.

Reguli pentru întrebări:
- Acoperă toate secțiunile lecției, proporțional cu importanța lor.
- Amestecă: aproximativ jumătate întrebări de înțelegere ("ce înseamnă…", "când se aplică…") și jumătate de aplicare ("ce rezultă…", "ce afișează…", "cât este…", "ce se întâmplă dacă…") pe exemple concrete și mici (numere, cazuri, situații), la nivel de grilă reală, nu banale.
- Fiecare întrebare are exact 4 variante.
- Cam 3 din 4 întrebări au EXACT un răspuns corect. Restul (cam 1 din 4) au 2 sau 3 răspunsuri corecte; la acestea, aplicația îi spune celui care învață să aleagă toate variantele corecte.
- Variantele greșite sunt greșeli reale pe care le fac cei care învață (confuzii între noțiuni, condiții inversate, pași uitați), NU variante absurde.
- Evită "toate de mai sus", "niciuna" și "A și B". Variantele au lungimi apropiate, iar cele corecte nu sunt mai lungi decât celelalte.
- Poziția răspunsurilor corecte variază între întrebări (nu mereu aceeași).
- Fără întrebări de demonstrație.
- "explicatie" (1–3 propoziții, simplu) spune DE CE sunt corecte variantele corecte și, unde ajută, de ce cea mai tentantă greșeală e greșită.
- "sectiune_teorie" = titlul secțiunii din lecție unde se explică ideea.
- "id" = "q01", "q02", …
- Verifică de două ori fiecare variantă: cele din "corecte" sunt adevărate, toate celelalte sunt false (recalculează dacă e vorba de calcule).

SCHEMA EXACTĂ ("corecte" = lista indicilor variantelor corecte, numărați de la 0 la 3; o singură valoare dacă e un singur răspuns corect):
{
  "intrebari": [
    {
      "id": "q01",
      "intrebare": "string",
      "variante": ["string", "string", "string", "string"],
      "corecte": [0],
      "explicatie": "string",
      "sectiune_teorie": "string"
    }
  ]
}

Întrebarea și variantele sunt scurte (de regulă sub {{LIM_SCURT}} caractere); explicația poate fi mai lungă dacă e nevoie ca să fie clară.
