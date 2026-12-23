# Jurnal AI — Recall

Aici notez sincer cum am folosit AI-ul în proiect.

## Unelte
- **Claude** (într-un proiect Claude, conectat la folderul meu de pe Mac): plan pe
  tichete, cod C, teste, explicații. Lucrez un tichet o dată: întâi planul, apoi
  codul, doar după ce aprob.
- **Gemini API** (`gemini-3.5-flash-lite`): în aplicație, pentru importul
  automat al lecțiilor (Tichetul #11). Cheia stă doar în `.env`.
- **AI pentru prompturi**: am scris prompturile din `date/prompt/` cu ajutorul unui AI.
- Unelte de verificare: `make test`, `make asan` (AddressSanitizer + UBSan),
  `leaks` pe macOS, `git status` / `git diff` înainte de commit.

## Ce a mers bine
- Lucrul pe tichete: AI-ul propune planul, eu aprob sau schimb, abia apoi scrie
  codul. Am putut opri lucruri care nu-mi plăceau înainte să existe cod.
- Testele automate: la fiecare tichet au crescut (111 → 168 → 273 de
  verificări) și au prins greșeli reale (vezi mai jos).
- Validatorul JSON dă mesaje clare, de ex. `lectia 1, intrebarea 1: "corect"=3
  este in afara variantelor`, deci știu exact ce să repar.

## Ce a greșit AI-ul
- **Tichetul #2, limita de 256 de caractere.** AI-ul a pus în structuri texte cu
  limită fixă de 256 de octeți (cu diacritice, chiar mai puțin). O explicație sau
  o soluție reală ar fi fost tăiată. Am ales ca fiecare text să fie `char *`
  alocat exact cât îi trebuie, cu o limită de siguranță de 20.000 de octeți.
- **Tichetul #2, `qsort` pe un vector gol.** Codul AI-ului chema `qsort` cu un
  pointer NULL când lista era goală. `make asan` (UBSan) a prins greșeala, iar
  AI-ul a reparat-o înainte să ajungă la mine.
- **Tichetul #3, un test lipsă.** Am aplicat regula de aur: am stricat
  intenționat verificarea lui `corect` (`>=` în `>`) și niciun test n-a picat.
  Lipsea cazul la limită (2 variante, `corect: 2`). S-a adăugat testul, iar
  acum pică atunci când trebuie.
- **Tichetul #11, limita de timp pentru Gemini (2026-12-21).** AI-ul a propus
  să oprească cererea către Gemini după 60 de secunde. Am observat că e prea
  puțin: pentru o lecție lungă, AI-ului îi poate lua mai mult să genereze
  arborele, quiz-ul și exercițiile, iar programul ar fi renunțat înainte de
  răspuns. Am cerut corectarea, iar apoi am propus ca timpul să depindă de
  mărimea notițelor: acum fiecare cerere așteaptă 3 minute + 1 minut pentru
  fiecare 10 KB de notițe, cel mult 20 de minute, și se poate schimba din
  `.env` (`AI_TIMEOUT_SECUNDE`). A rămas doar o limită scurtă de 15 secunde
  pentru conectare, ca să aflu repede dacă nu am internet.
- **Tichetul #5, meniul greu de folosit.** Două lucruri le-am observat abia când
  am folosit programul, testele nu le-au prins: opțiunea „Repeta greselile de
  azi” spunea că nu am nimic, deși tocmai greșisem (greșelile reveneau de mâine),
  iar meniul reapărea imediat peste rezultat. Acum pot repeta greșelile oricând,
  iar programul așteaptă Enter înainte de meniu.
- **Schița interfeței, designul uitat (2026-12-23).** La început i-am trimis
  AI-ului designul meu (alb-crem cu roz pastel, bară laterală cu materii). Când a
  făcut prima schiță a paginii web, l-a uitat și a venit cu alt design, luat după
  un quiz trimis mai târziu. Am observat și i-am cerut să revină la al meu. Acum
  designul e descris în `SPEC.md`, secțiunea 8, ca pagina finală să arate la fel.
- **Tichetul #9, adresa ocupată (2026-12-23).** `make web` nu a mers la mine:
  AI-ul alesese portul 8000, dar acolo rula deja portalul PCLP, așa că s-a
  deschis portalul în loc de Recall. AI-ul verificase doar pe calculatorul lui,
  unde portul era liber. Acum Recall folosește portul 8421, iar dacă e ocupat,
  îmi spune asta și nu mai deschide altă pagină.

- **Tichetul #9, ce am găsit când am folosit pagina (2026-12-23).** Nivelurile
  „Mediu” și „Aprofundare” erau blocate, pentru că lecția mea avea un singur
  exercițiu, iar pagina nu spunea asta. „Lecție nouă” îmi cerea să copiez un
  prompt într-un AI, deși hotărâsem să folosim API-ul. Acum pagina face lecția
  direct cu AI-ul, iar nivelurile se pot schimba mereu.
- **Tichetul #9, bara laterală (2026-12-23).** Am cerut să pot închide bara, ca
  în alte aplicații. AI-ul a pus un buton, fără să mă întrebe ce vreau exact. Eu
  voiam să o mut cu mouse-ul, trăgând de margine. A scos butoanele și acum bara
  se face mai lată, mai îngustă sau se închide când trag de ea.
- **O aplicație care mergea doar la AI (2026-12-23).** Am vrut să fac o
  materie și o lecție nouă și nu a mers. Serverul Gemini era aglomerat (eroarea
  503), iar programul renunța din prima și arunca tot. Apoi pagina m-a trimis pe un
  drum prea greu: prompt, alt AI, fișier descărcat, cale în terminal, iar la final
  nu s-a salvat nimic. AI-ul verificase totul doar cu un AI de probă, care răspundea
  mereu bine. I-am cerut să meargă pentru oricine, nu doar pentru cine a scris-o:
  acum programul încearcă singur din nou, iar materia și lecția se fac din pagină.

## Ce am învățat
- **JSON** e doar un format de text pentru date, asemănător cu `struct`-urile din
  C; C nu-l poate citi singur, de aceea folosim biblioteca cJSON.
- **Memoria în C**: fiecare `..._creeaza` are un `..._elibereaza`, iar o singură
  funcție e „proprietarul” fiecărei zone alocate.
- **Testele** trebuie verificate și ele: dacă stric codul și niciun test nu
  pică, înseamnă că lipsește un test.
- `leaks` pe Mac merge după `make test`, nu după `make asan`.
- Git ignoră doar ce e în `.gitignore` (cu punct); un fișier `gitignore` fără
  punct nu face nimic și ajunge în commit.
- **Un API de AI nu are memorie**: instrucțiunile și stilul se trimit la fiecare
  cerere (de aceea stau în `date/prompt/`).
- **Quiz-ul nu e făcut de AI în timp real**: AI-ul scrie întrebările o singură
  dată, la import; verificarea răspunsurilor o face programul meu în C.

## Jurnal pe tichete

| Data | Tichet | Ce am cerut AI-ului | Ce am verificat eu |
|---|---|---|---|
| 2026-12-20 | #1 Fundația | Structura repo-ului, SPEC, README, Makefile, lecție demo | `make run` merge; am redenumit `Makefile.txt`; commit + push |
| 2026-12-21 | #2 models.h + storage.c | Structuri, funcții de eliberare, meniu pentru materii și lecții | `make test` (111 verificări), am rulat `leaks --atExit -- ./test_runner` |
| 2026-12-21 | #3 cJSON + validator | Citirea și verificarea strictă a JSON-ului | `make test` (168 verificări); commit + push |
| 2026-12-21 | #11 Import cu Gemini | 4 cereri cu prompturile mele, răspunsuri multiple la quiz, fișa de teorie | `make test` (273); pe 23 decembrie am făcut din pagină, cu cheia mea, lecția „curs 2”: 12 întrebări și 9 exerciții |
| 2026-12-23 | #4 Arbore + quiz în terminal | Desenul arborelui, quiz cu întrebări și variante amestecate, scor și „De recitit” | am importat lecția demo (opțiunea 6) și am făcut quiz-ul (opțiunea 12) |
| 2026-12-23 | #5 Weak Spots | Greșelile din quiz se salvează și revin la intervale (mâine, 2 zile, 4 zile) | am greșit la quiz, am văzut greșelile cu 13 și le-am repetat cu 14; am cerut să le pot repeta și în aceeași zi |
| 2026-12-23 | #9 Interfața grafică | Exportul din C (`date.json`) și pagina web după designul meu: arbore, quiz cu click, mod test, exerciții, Weak Spots, fișă, lecție nouă cu AI, timer la care aleg timpul pe un cerc, ștergerea lecțiilor și materiilor | am deschis pagina cu `make web` și am încercat-o; am cerut să meargă nivelurile, bara care se mută și lecția făcută direct cu AI |
