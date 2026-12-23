/* web/app.js — pagina web Recall.
 *
 * Citește date.json, făcut de programul C cu ./recall --export-web, și îl
 * afișează. Pentru o lecție nouă îi cere lui server.py să pornească programul C,
 * iar acela vorbește cu AI-ul. Cheia API nu ajunge niciodată aici.
 *
 * Cum e gândit: datele stau în câteva variabile, iar deseneaza() reface pagina
 * din ele. La fiecare click schimbăm variabilele, apoi desenăm din nou.
 */
"use strict";

/* ==================== starea paginii ==================== */

let date = null;            /* conținutul lui date.json */
let eDemo = false;          /* nu există date.json, arătăm lecția demo */
let materie = null;         /* materia și lecția alese acum */
let lectie = null;
let ecran = "Arbore";

let nodAles = null;         /* arbore: nodul a cărui definiție se vede */
let inchise = new Set();    /* arbore: nodurile strânse */
let quiz = null;
let ex = null;              /* exercițiul curent */
let cartonas = { k: 0, intors: false };
let lucru = null;           /* lecția pe care o face AI-ul, așa cum o descrie server.py */
let manual = false;         /* lecție nouă fără cheie API, cu promptul copiat de mână */
let server = false;         /* pagina e deschisă prin server.py, deci poate salva lecții */

const NIVELURI = { USOR: "Ușor", MEDIU: "Mediu", APROFUNDARE: "Aprofundare" };
const INTREBARI_TEST = 4;   /* modul test: 4 întrebări, câte un minut fiecare */

/* ==================== ajutoare ==================== */

const el = id => document.getElementById(id);

/* Textul lecțiilor vine din afară (AI, fișiere), deci nu îl punem niciodată
   direct în pagină: „<” devine „&lt;”, ca să nu fie luat drept cod HTML. */
const COD_HTML = { "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" };
const sigur = text => String(text).replace(/[&<>"']/g, c => COD_HTML[c]);

const text = (eticheta, continut) => `<${eticheta} class="text">${sigur(continut)}</${eticheta}>`;
const lista = (eticheta, texte) =>
  `<${eticheta}>${texte.map(t => `<li>${sigur(t)}</li>`).join("")}</${eticheta}>`;
const buton = (nume, fa, clasa = "", activ = true) =>
  `<button class="buton ${clasa}" data-fa="${fa}" ${activ ? "" : "disabled"}>${nume}</button>`;

/* Fisher-Yates, la fel ca funcția amesteca() din study_engine.c. */
function amesteca(v) {
  for (let i = v.length - 1; i > 0; i--) {
    const j = Math.floor(Math.random() * (i + 1));
    [v[i], v[j]] = [v[j], v[i]];
  }
  return v;
}

const minuteSecunde = s =>
  String(Math.floor(s / 60)).padStart(2, "0") + ":" + String(s % 60).padStart(2, "0");

/* Memoria browserului: rămâne și după ce închizi pagina. */
function citesteLocal(nume) {
  try { return JSON.parse(localStorage.getItem(nume)) || {}; } catch { return {}; }
}
function scrieLocal(nume, valoare) {
  try { localStorage.setItem(nume, JSON.stringify(valoare)); } catch { /* memorie blocată */ }
}
const greseliAici = citesteLocal("recall-greseli");     /* cheia întrebării -> câte greșeli */
const cartonase = citesteLocal("recall-cartonase");     /* cheia nodului -> "stiu" / "repet" */

/* Ce ai scris la „Lecție nouă” nu se pierde dacă reîncarci pagina. */
const formular = { materie: "", titlu: "", text: "", raspuns: "", ...citesteLocal("recall-formular") };

/* ==================== întrebări și greșeli ==================== */

/* Fiecare lecție are un „q01”, deci cheia cuprinde și materia, și lecția.
   Litere mici, pentru că pe Mac „Demo” și „demo” sunt același fișier. */
const cheie = (numeMaterie, fisier, nr, id) =>
  JSON.stringify([numeMaterie.toLowerCase(), fisier.toLowerCase(), nr, id]);

const intrebarile = (m, l) =>
  l.intrebari.map(q => ({ m, l, q, cheie: cheie(m.nume, l.fisier, l.nr, q.id) }));

/* Greșelile din programul C și cele făcute aici, la un loc. */
function listaGreseli() {
  const dinC = new Map(date.weak_spots.filter(w => !w.stapanita)
    .map(w => [cheie(w.materie, w.lectie, w.nr_lectie, w.id), w]));
  return date.materii
    .flatMap(m => m.lectii.flatMap(l => intrebarile(m, l)))
    .filter(i => dinC.has(i.cheie) || greseliAici[i.cheie])
    .map(i => ({ ...i, w: dinC.get(i.cheie), aici: greseliAici[i.cheie] || 0 }));
}

const eCorect = (q, alese) =>
  alese.length === q.corecte.length && q.corecte.every(v => alese.includes(v));

function noteaza(i, corect) {
  if (corect) delete greseliAici[i.cheie];
  else greseliAici[i.cheie] = (greseliAici[i.cheie] || 0) + 1;
  scrieLocal("recall-greseli", greseliAici);
}

function stareGreseala(g) {
  const bucati = [];
  if (g.w) {
    const cand = new Date(g.w.urmatoarea_afisare * 1000);
    const zi = cand.toLocaleDateString("ro-RO", { day: "numeric", month: "long" });
    const puncte = [0, 1, 2]
      .map(i => `<i class="${i < g.w.corecte_la_rand ? "plin" : ""}"></i>`).join("");
    bucati.push(`în programul C: ${g.w.greseli === 1 ? "o greșeală" : g.w.greseli + " greșeli"}`,
      cand <= new Date() ? "de repetat azi" : `revine pe ${zi}`,
      `<span class="puncte" role="img" aria-label="${g.w.corecte_la_rand} din 3 răspunsuri corecte la rând">${puncte}</span>`);
  }
  if (g.aici) bucati.push(`în browser: ${g.aici === 1 ? "o greșeală" : g.aici + " greșeli"}`);
  return `<div class="stare">${bucati.map(b => `<span>${b}</span>`).join("")}</div>`;
}

/* ==================== ecranul Arbore ==================== */

const eDeschis = nod => !inchise.has(nod);

/* Parcurge arborele și întoarce toate nodurile într-o listă. */
const noduri = nod => [nod, ...nod.copii.flatMap(noduri)];

function ramura(nod) {
  const areCopii = nod.copii.length > 0;
  const clase = ["nod", nod === lectie.arbore ? "radacina" : areCopii ? "capitol" : "",
                 nod === nodAles ? "ales" : ""].join(" ");
  const k = noduri(lectie.arbore).indexOf(nod);
  return `<li>
    <button class="${clase}" data-fa="nod" data-v="${k}" ${areCopii ? `aria-expanded="${eDeschis(nod)}"` : ""}>
      ${sigur(nod.titlu)}${areCopii ? `<span aria-hidden="true">${eDeschis(nod) ? "−" : "+"}</span>` : ""}
    </button>
    ${areCopii && eDeschis(nod) ? `<ul>${nod.copii.map(ramura).join("")}</ul>` : ""}
  </li>`;
}

function cartonasDefinitie(nod, ales) {
  return `<section class="card definitie ${ales ? "aleasa" : ""}">
    <p class="eticheta ${ales ? "roz" : ""}">Definiție</p>
    <h3>${sigur(nod.titlu)}</h3>
    ${text("p", nod.explicatie || "Fără explicație în lecție.")}
    ${nod.pagina_curs ? `<p class="slab">pagina ${nod.pagina_curs} din curs</p>` : ""}
  </section>`;
}

function ecranArbore() {
  /* lângă nodul ales arătăm și doi copii sau vecini de-ai lui */
  const parinte = noduri(lectie.arbore).find(n => n.copii.includes(nodAles));
  const langa = [...nodAles.copii, ...(parinte ? parinte.copii.filter(n => n !== nodAles) : [])];
  return `<div class="coloane">
    <section class="card arbore"><ul>${ramura(lectie.arbore)}</ul></section>
    <div class="coloana">
      ${cartonasDefinitie(nodAles, true)}
      ${langa.slice(0, 2).map(n => cartonasDefinitie(n, false)).join("")}
      ${lectie.ordine_pasi.length ? `<section class="card">
        <p class="eticheta">În ce ordine folosești ideile</p>${lista("ol", lectie.ordine_pasi)}</section>` : ""}
    </div>
  </div>`;
}

/* ==================== ecranul Quiz ==================== */

function quizNou(intrebari, test = false) {
  let alese = amesteca([...intrebari]);
  if (test) alese = alese.slice(0, INTREBARI_TEST);
  quiz = {
    test,
    lista: alese.map(i => ({ ...i, ordine: amesteca(i.q.variante.map((_, v) => v)), raspuns: null })),
    k: 0,                   /* a câta întrebare */
    alese: [],              /* variantele pe care ai apăsat */
    verificat: false,
    expira: test ? Date.now() + alese.length * 60000 : 0,
    timpExpirat: false
  };
}

const quizTerminat = () => quiz.k >= quiz.lista.length;
const secundeTest = () => Math.max(0, Math.ceil((quiz.expira - Date.now()) / 1000));

/* Notează răspunsul la întrebarea curentă. */
function raspunde() {
  const i = quiz.lista[quiz.k];
  i.raspuns = quiz.alese;
  noteaza(i, eCorect(i.q, i.raspuns));
}

function urmatoarea() {
  quiz.k++;
  quiz.alese = [];
  quiz.verificat = false;
}

function varianta(q, v, litera) {
  const aleasa = quiz.alese.includes(v), corecta = q.corecte.includes(v);
  let clasa = aleasa ? "aleasa" : "", nota = "";
  if (quiz.verificat) {
    clasa = corecta ? "corecta" : aleasa ? "gresita" : "";
    nota = corecta ? (aleasa ? "corect" : "era corect") : aleasa ? "greșit" : "";
  }
  return `<button class="varianta ${clasa}" data-fa="varianta" data-v="${v}" aria-pressed="${aleasa}" ${quiz.verificat ? "disabled" : ""}>
    <span class="cerc">${quiz.verificat && corecta ? "✓" : litera}</span>${text("span", q.variante[v])}${nota ? `<em>${nota}</em>` : ""}
  </button>`;
}

const teoria = q => q.sectiune_teorie
  ? `<p class="text"><b>Teorie:</b> ${sigur(q.sectiune_teorie)}${q.teorie ? ". " + sigur(q.teorie) : ""}</p>` : "";

function cartonasScor() {
  const raspunse = quiz.lista.filter(i => i.raspuns);
  const stiute = raspunse.filter(i => eCorect(i.q, i.raspuns)).length, n = quiz.lista.length;
  return `<section class="card">
    <h3>Scorul tău</h3>
    <div class="numar">${stiute} <small>din ${n} corecte</small></div>
    <div class="bara"><i style="width:${stiute / n * 100}%"></i></div>
    <div class="casute">
      <div><b>${stiute}</b>Știu</div>
      <div><b>${raspunse.length - stiute}</b>De repetat</div>
      <div><b>${n - raspunse.length}</b>Rămase</div>
    </div>
  </section>`;
}

function cartonasGreseli() {
  const g = listaGreseli();
  return `<section class="card">
    <p class="eticheta roz">Weak Spots</p>
    ${g.length ? `<p>${g.length === 1 ? "O întrebare" : g.length + " întrebări"} de repetat, din toate lecțiile.</p>${buton("Vezi greșelile", "greseli")}`
               : "<p>Nicio greșeală. Ce greșești apare aici.</p>"}
  </section>`;
}

function quizRezultat() {
  const deRecitit = quiz.lista.filter(i => !i.raspuns || !eCorect(i.q, i.raspuns));
  return `<div class="coloane">
    <div class="coloana">
      <section class="card">
        <p class="eticheta roz">${quiz.timpExpirat ? "Timpul a expirat" : quiz.test ? "Test terminat" : "Quiz terminat"}</p>
        <h2>${deRecitit.length ? "De recitit" : "Le-ai știut pe toate."}</h2>
      </section>
      ${deRecitit.map(i => `<section class="card">
        ${text("h3", i.q.intrebare)}
        <p><b>Corect era:</b></p>${lista("ul", i.q.corecte.map(v => i.q.variante[v]))}
        ${text("p", i.q.explicatie)}${teoria(i.q)}
      </section>`).join("")}
      <div class="butoane">
        ${deRecitit.length ? buton("Repetă doar greșelile", "quizGresite") : ""}
        ${buton("Ia de la capăt", "quizIar", "roz")}
      </div>
    </div>
    <div class="coloana">${cartonasScor()}${cartonasGreseli()}</div>
  </div>`;
}

function ecranQuiz() {
  if (quiz.lista.length === 0) return `<section class="card"><p>Lecția asta nu are întrebări.</p></section>`;
  if (quizTerminat()) return quizRezultat();

  const i = quiz.lista[quiz.k], q = i.q, n = quiz.lista.length;
  const facute = quiz.k + (quiz.verificat ? 1 : 0), ultima = quiz.k + 1 === n;
  const corect = quiz.verificat && eCorect(q, i.raspuns);
  const altaLectie = i.l !== lectie ? `, ${sigur(i.m.nume)} / ${sigur(i.l.titlu)}` : "";

  const butonJos = quiz.test
    ? buton(ultima ? "Termină testul" : "Următoarea", "quizTestMaiDeparte", "roz", quiz.alese.length > 0)
    : quiz.verificat ? buton(ultima ? "Vezi rezultatul" : "Continuă", "quizContinua", "roz")
                     : buton("Verifică", "quizVerifica", "roz", quiz.alese.length > 0);

  return `<div class="coloane">
    <div class="coloana">
      <div class="segmente">${quiz.lista.map((_, k) => `<i class="${k < facute ? "plin" : ""}"></i>`).join("")}</div>
      <section class="card">
        <p class="eticheta roz">Întrebarea ${quiz.k + 1} din ${n}${altaLectie}</p>
        ${text("h2", q.intrebare)}
        <p class="slab">${q.corecte.length > 1 ? "Alege toate variantele corecte." : "Alege o variantă."}</p>
      </section>
      <div class="variante">${i.ordine.map((v, k) => varianta(q, v, "abcd"[k])).join("")}</div>
      ${quiz.verificat ? `<div class="mesaj ${corect ? "" : "rau"}">
        <h3>${corect ? "Corect!" : "Nu chiar. A intrat în Weak Spots."}</h3>
        ${text("p", q.explicatie)}${teoria(q)}</div>` : ""}
      <div class="butoane">${butonJos}</div>
    </div>
    <div class="coloana">
      ${quiz.test ? `<section class="card"><h3>Mod test</h3><p>Explicațiile apar la final, ca la un test adevărat.</p>${buton("Renunță la test", "quizIar")}</section>`
                  : cartonasScor() + cartonasGreseli()}
    </div>
  </div>`;
}

/* ==================== ecranul Exerciții ==================== */

const exercitiile = nivel => lectie.exercitii.filter(e => e.nivel === nivel);

function exNou(nivel, k = 0) {
  ex = { nivel, k, indiciu: false, pasi: 0, raspuns: "" };
}

function ecranExercitii() {
  if (lectie.exercitii.length === 0) return `<section class="card"><p>Lecția asta nu are exerciții.</p></section>`;

  const niveluri = Object.keys(NIVELURI).map(n =>
    `<button data-fa="nivel" data-v="${n}" aria-pressed="${n === ex.nivel}">${NIVELURI[n]}</button>`);
  const deNivel = exercitiile(ex.nivel);
  if (deNivel.length === 0)
    return `<div class="coloana ingust">
      <div class="comutator">${niveluri.join("")}</div>
      <section class="card"><p>Lecția asta nu are exerciții de nivel ${NIVELURI[ex.nivel].toLowerCase()}.
        Lecțiile făcute cu AI au exerciții la toate cele trei niveluri.</p></section>
    </div>`;

  const e = deNivel[ex.k], total = e.solutie.length;
  const urmator = ex.k + 1 < deNivel.length ? buton("Exercițiul următor", "exUrmator", "roz") : "";

  let jos;
  if (ex.pasi < total)
    jos = `<div class="butoane">
      ${e.indiciu ? buton("Arată indiciul", "exIndiciu", "", !ex.indiciu) : ""}
      ${buton(ex.pasi ? "Arată pasul următor" : "Arată primul pas", "exPas", "roz")}</div>`;
  else if (!ex.raspuns)
    jos = `<p><b>Ți-a ieșit la fel?</b></p>
      <div class="butoane">${buton("Încă nu", "exNu")}${buton("Da", "exDa", "roz")}</div>`;
  else
    jos = `<div class="mesaj ${ex.raspuns === "da" ? "" : "rau"}">
        <h3>${ex.raspuns === "da" ? "Bravo!" : "Mai încearcă o dată, fără să te uiți la pași."}</h3>
        ${ex.raspuns === "nu" && e.sectiune_teorie ? `<p>Unde să te uiți în teorie: ${sigur(e.sectiune_teorie)}</p>` : ""}</div>
      <div class="butoane">${buton("Reîncearcă", "exIar")}${urmator}</div>`;

  return `<div class="coloana ingust">
    <div class="comutator">${niveluri.join("")}</div>
    <div class="segmente">${e.solutie.map((_, i) => `<i class="${i < ex.pasi ? "plin" : ""}"></i>`).join("")}</div>
    <section class="card">
      <p class="eticheta roz">Problema ${ex.k + 1} din ${deNivel.length}, nivel ${NIVELURI[ex.nivel].toLowerCase()}</p>
      ${text("h2", e.enunt)}
      ${e.teorie_necesara ? `<p class="text slab">Teoria de care ai nevoie: ${sigur(e.teorie_necesara)}</p>` : ""}
    </section>
    ${ex.indiciu ? `<div class="mesaj"><h3>Indiciu</h3>${text("p", e.indiciu)}</div>` : ""}
    ${e.solutie.slice(0, ex.pasi).map((p, i) =>
      `<div class="pas"><span class="cerc">✓</span><span class="text">Pasul ${i + 1}: ${sigur(p)}</span></div>`).join("")}
    ${jos}
    <p class="slab">Exercițiile și soluțiile sunt generate de AI și pot conține greșeli. Verifică-le cu cursul.</p>
  </div>`;
}

/* ==================== ecranul Weak Spots ==================== */

function ecranGreseli() {
  const g = listaGreseli();
  if (g.length === 0)
    return `<section class="card ingust"><h2>Nicio greșeală de repetat</h2><p>Ce greșești la quiz apare aici.</p></section>`;
  return `<div class="coloana ingust">
    <p class="slab">Greșelile din browser dispar când răspunzi corect aici. Cele din programul C
      se schimbă când le repeți acolo, cu opțiunea 14; cele trei puncte arată câte răspunsuri
      corecte la rând ai.</p>
    <div class="butoane">${buton("Repetă greșelile acum", "repetaGreseli", "roz")}</div>
    ${g.map(i => `<section class="card">
      <p class="eticheta roz">${sigur(i.m.nume)} / ${sigur(i.l.titlu)}</p>
      ${text("h2", i.q.intrebare)}${stareGreseala(i)}
    </section>`).join("")}
  </div>`;
}

/* ==================== ecranul Fișă ==================== */

/* Marchează cu roz cuvintele-cheie (frunzele arborelui) dintr-un text. */
function marcheaza(continut) {
  const chei = noduri(lectie.arbore).filter(n => n.copii.length === 0 && n.titlu.length > 2)
    .map(n => n.titlu.replace(/[.*+?^${}()|[\]\\\/]/g, "\\$&"))
    .sort((a, b) => b.length - a.length);
  if (chei.length === 0) return sigur(continut);
  /* doar cuvinte întregi: litera sau cifra de lângă ar însemna alt cuvânt */
  const cauta = new RegExp(`(?<![\\p{L}\\p{N}])(${chei.join("|")})(?![\\p{L}\\p{N}])`, "giu");
  return continut.split(cauta)
    .map((bucata, i) => i % 2 ? `<mark>${sigur(bucata)}</mark>` : sigur(bucata)).join("");
}

function sectiuneFisa(s, i) {
  return `<section>
    <h3>${i + 1}. ${sigur(s.titlu)}${s.pagina_curs ? ` <span class="slab">(p. ${s.pagina_curs})</span>` : ""}</h3>
    <p class="text">${marcheaza(s.definitie)}</p>
    ${s.cum_aplici.length ? `<p><b>Cum aplici</b></p>${lista("ol", s.cum_aplici)}` : ""}
    ${s.cum_recunosc ? `<p class="text"><b>Cum recunoști:</b> ${sigur(s.cum_recunosc)}</p>` : ""}
    ${s.exemplu_enunt ? `<div class="mesaj"><p class="text"><b>Exemplu:</b> ${sigur(s.exemplu_enunt)}</p>${lista("ol", s.exemplu_pasi)}</div>` : ""}
    ${s.greseli.length ? `<p><b>Greșeli frecvente</b></p>${lista("ul", s.greseli)}` : ""}
  </section>`;
}

const cheieCartonas = nod => JSON.stringify([materie.nume, lectie.fisier, lectie.nr, nod.titlu]);

function flashcarduri() {
  const carti = noduri(lectie.arbore).slice(1);           /* fără rădăcină */
  if (carti.length === 0) return "";
  const cate = stare => carti.filter(n => cartonase[cheieCartonas(n)] === stare).length;
  const stiute = cate("stiu"), repet = cate("repet");
  const k = cartonas.k % carti.length, nod = carti[k];
  return `<section class="card">
      <h3>Flashcard-uri</h3>
      <div class="numar">${stiute} <small>din ${carti.length} învățate</small></div>
      <div class="bara"><i style="width:${stiute / carti.length * 100}%"></i></div>
      <div class="casute">
        <div><b>${stiute}</b>Știu</div>
        <div><b>${repet}</b>De repetat</div>
        <div><b>${carti.length - stiute - repet}</b>Noi</div>
      </div>
    </section>
    <section class="card">
      <p class="eticheta roz">Cartonaș ${k + 1} din ${carti.length}</p>
      <button class="cartonas" data-fa="intoarce">
        <h3>${sigur(nod.titlu)}</h3>
        <span class="text slab">${cartonas.intors ? sigur(nod.explicatie || "Fără explicație în lecție.") : "Apasă pentru a vedea răspunsul"}</span>
      </button>
      <div class="doua">${buton("Încă nu", "cartonasNu")}${buton("Știu", "cartonasDa", "roz")}</div>
    </section>`;
}

function ecranFisa() {
  const cuvinte = noduri(lectie.arbore).filter(n => n.copii.length === 0);
  return `<div class="coloane">
    <article class="card foaie">
      <h2>${sigur(lectie.titlu)}, recapitulare</h2>
      <p class="slab">${sigur(materie.nume)}</p>
      <hr>
      ${lectie.sectiuni.length ? lectie.sectiuni.map(sectiuneFisa).join("") : "<p>Lecția asta nu are fișă de teorie.</p>"}
      ${lectie.retete.length ? `<h3>Rețete rapide</h3><ul>${lectie.retete.map(r =>
        `<li>Dacă mi se cere ${sigur(r.daca_mi_se_cere)}: ${sigur(r.fac)}</li>`).join("")}</ul>` : ""}
      <h3>Cuvinte-cheie</h3>
      <div class="cuvinte">${cuvinte.map(n => `<span>${sigur(n.titlu)}</span>`).join("")}</div>
    </article>
    <div class="coloana fara-print">
      ${buton("Printează fișa sau salveaz-o ca PDF", "printeaza", "roz")}
      ${flashcarduri()}
    </div>
  </div>`;
}

/* ==================== ecranul Lecție nouă ==================== */

const PASI_AI = ["arborele", "fișa de teorie", "quiz-ul", "exercițiile"];    /* ordinea din ai_import.c */

const campuriLectie = () => {
  const camp = (nume, titlu, extra = "") =>
    `<label>${titlu}<input data-camp="${nume}" ${extra} value="${sigur(formular[nume])}"></label>`;
  return `${camp("materie", "Materia (alege una sau scrie una nouă)", `list="lista-materii"`)}
    <datalist id="lista-materii">${date.materii.map(m => `<option value="${sigur(m.nume)}">`).join("")}</datalist>
    ${camp("titlu", "Titlul lecției")}
    <label>Textul lecției, copiat din curs sau din notițe
      <textarea data-camp="text">${sigur(formular.text)}</textarea></label>`;
};

function ecranLectieNoua() {
  if (lucru && lucru.lucreaza) return aiLucreaza();
  if (!date.ai || manual) return lectieManuala();
  const eroare = lucru && lucru.eroare;
  return `<div class="coloana ingust">
    ${eroare ? `<div class="mesaj rau"><h3>Lecția nu a ieșit încă</h3>${text("p", eroare)}
      <p>Ce ai scris a rămas mai jos. Poți încerca din nou.</p></div>` : ""}
    <section class="card">
      <p class="slab">Pune textul lecției, iar AI-ul face arborele, fișa, quiz-ul și exercițiile.</p>
      ${campuriLectie()}
      ${buton(eroare ? "Încearcă din nou" : "Fă lecția cu AI", "faLectia", "roz")}
      <p id="mesaj-ai" role="status"></p>
    </section>
    ${eroare ? `<div class="butoane">${buton("Fă-o cu alt AI, din browser", "treciPeManual")}</div>` : ""}
  </div>`;
}

function aiLucreaza() {
  return `<div class="coloana ingust">
    <div class="segmente">${PASI_AI.map((_, i) => `<i class="${i < lucru.pas ? "plin" : ""}"></i>`).join("")}</div>
    <section class="card" role="status">
      <p class="eticheta roz">${sigur(lucru.materie)} / ${sigur(lucru.titlu)}</p>
      <h2>${lucru.pas < PASI_AI.length ? `AI-ul face ${PASI_AI[lucru.pas]} (${lucru.pas + 1} din ${PASI_AI.length})` : "Verific lecția și o salvez"}</h2>
      ${lucru.mesaj ? text("p", lucru.mesaj) : ""}
      <p class="slab">Poate dura câteva minute. Poți folosi restul paginii, dar lasă Terminalul deschis.</p>
    </section>
  </div>`;
}

function formularComplet(mesaj) {
  const complet = formular.materie.trim() && formular.titlu.trim() && formular.text.trim();
  if (!complet) mesaj.textContent = "Completează materia, titlul și textul lecției.";
  return complet;
}

/* Numele devin fișiere pe disc, unde „/” nu e voie: „Curs 6/7” devine „Curs 6-7”. */
const numeBun = nume => nume.trim().replace(/[\\/]/g, "-").replace(/^\.+/, "");

/* Trimite ceva lui server.py, care pornește programul C. Întoarce { ok, eroare, ...stare }. */
async function cere(adresa, ce) {
  try {
    const raspuns = await fetch(adresa, {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify(ce)
    });
    if (raspuns.status === 404)
      return { ok: false, eroare: "programul pornit e mai vechi decât pagina. Oprește-l cu Ctrl+C în Terminal și pornește din nou make web" };
    return { ...await raspuns.json(), ok: raspuns.ok };
  } catch {
    return { ok: false, eroare: "programul nu răspunde. Pornește din nou make web în Terminal" };
  }
}

async function faLectia() {
  const mesaj = el("mesaj-ai");
  if (!formularComplet(mesaj)) return;
  const primit = await cere("api/lectie",
    { materie: numeBun(formular.materie), titlu: numeBun(formular.titlu), text: formular.text });
  if (!primit.ok) { mesaj.textContent = "Nu am putut porni: " + primit.eroare + "."; return; }
  lucru = primit;
  deseneaza();
  urmareste();
}

/* Întreabă în fiecare secundă unde a ajuns AI-ul; redesenează doar la schimbare. */
async function urmareste() {
  while (lucru && lucru.lucreaza) {
    await new Promise(gata => setTimeout(gata, 1000));
    const { pas, mesaj } = lucru;
    try {
      lucru = await (await fetch("api/stare", { cache: "no-store" })).json();
    } catch {
      lucru = { ...lucru, lucreaza: false, eroare: "Programul s-a oprit. Pornește din nou make web în Terminal." };
    }
    if (lucru.lucreaza && lucru.pas === pas && lucru.mesaj === mesaj) continue;
    if (ecran === "Lecție nouă") {
      if (!lucru.lucreaza && !lucru.eroare) await deschideNoua();
      else deseneaza();
    } else deseneazaMaterii();            /* ești în altă parte: anunțăm doar în bară */
  }
}

/* Lecția e gata: citim din nou date.json și o deschidem. */
async function deschideNoua() {
  const { materie: m, titlu: t } = lucru;
  if (!await citesteDate()) return;
  const gasita = date.materii.find(x => laFel(x.nume, m)) || date.materii[0];
  alegeLectia(gasita, gasita.lectii.find(l => laFel(l.fisier, t)) || gasita.lectii[0]);
  lucru = null;
  manual = false;
  Object.assign(formular, { titlu: "", text: "", raspuns: "" });
  scrieLocal("recall-formular", formular);
  ecran = "Arbore";
  deseneaza();
}

/* ---------- ștergerea ---------- */

let deSters = null;          /* ce ștergem dacă apeși „Șterge” */

function intreaba(titlu, explicatie, adresa, ce) {
  deSters = { adresa, ce };
  el("intreaba-titlu").textContent = titlu;
  el("intreaba-text").textContent = explicatie;
  el("intreaba-eroare").hidden = true;
  el("intreaba").showModal();
}

function stergeLectia() {
  const frati = materie.lectii.filter(l => l.fisier === lectie.fisier).length;
  intreaba(frati === 1 ? `Ștergi lecția „${lectie.titlu}”?` : `Ștergi cele ${frati} lecții din „${lectie.fisier}”?`,
    (frati === 1 ? "" : "Sunt în același fișier, deci se șterg împreună. ")
    + "Se șterg și quiz-ul, exercițiile și greșelile ei din Weak Spots. Nu le mai poți recupera.",
    "api/sterge-lectia", { materie: materie.nume, lectie: lectie.fisier });
}

function stergeMateria() {
  const n = materie.lectii.length;
  intreaba(`Ștergi materia „${materie.nume}”?`,
    n === 0 ? "Materia nu are nicio lecție."
      : `Se ${n === 1 ? "șterge și lecția" : `șterg și cele ${n} lecții`} din ea, cu tot cu greșelile din Weak Spots. Nu le mai poți recupera.`,
    "api/sterge-materia", { materie: materie.nume });
}

/* Scoate din memoria browserului ce ține de lecția sau materia ștearsă. Altfel,
   o lecție nouă cu același nume ar porni cu greșelile celei vechi. */
function uitaDinBrowser(numeMaterie, fisier) {
  for (const [nume, obiect] of [["recall-greseli", greseliAici], ["recall-cartonase", cartonase]]) {
    for (const k of Object.keys(obiect)) {
      const [m, f] = JSON.parse(k);
      if (laFel(m, numeMaterie) && (fisier === undefined || laFel(f, fisier))) delete obiect[k];
    }
    scrieLocal(nume, obiect);
  }
}

async function stergeAcum() {
  const { adresa, ce } = deSters;
  const primit = await cere(adresa, ce);
  if (!primit.ok) {
    el("intreaba-eroare").textContent = "Nu am putut șterge: " + primit.eroare + ".";
    el("intreaba-eroare").hidden = false;
    return;
  }
  uitaDinBrowser(ce.materie, ce.lectie);
  el("intreaba").close();
  if (!await citesteDate()) return;
  /* rămâi în aceeași materie, dacă mai există */
  const m = date.materii.find(x => laFel(x.nume, ce.materie))
    || date.materii.find(x => x.lectii.length) || date.materii[0] || null;
  alegeLectia(m, m && m.lectii[0]);
  if (!ADAUGARE.includes(ecran)) ecran = "Arbore";
  deseneaza();
}

/* ---------- materie nouă ---------- */

function ecranMaterieNoua() {
  return `<div class="coloana ingust"><section class="card">
    <label>Numele materiei<input data-camp="materieNoua" value="${sigur(formular.materieNoua || "")}"></label>
    ${buton("Creează materia", "creeazaMateria", "roz", server)}
    <p id="mesaj-materie" role="status">${server ? "" : "Materiile se pot crea doar pe laptop, cu make web pornit."}</p>
  </section></div>`;
}

async function creeazaMateria() {
  const nume = numeBun(formular.materieNoua || "");
  if (!nume) { el("mesaj-materie").textContent = "Scrie numele materiei."; return; }
  const primit = await cere("api/materie", { nume });
  if (!primit.ok) { el("mesaj-materie").textContent = "Nu am putut-o crea: " + primit.eroare + "."; return; }
  await citesteDate();
  alegeLectia(date.materii.find(m => laFel(m.nume, nume)), null);
  Object.assign(formular, { materie: nume, materieNoua: "" });
  scrieLocal("recall-formular", formular);
  ecran = "Lecție nouă";                  /* pasul firesc: prima lecție din ea */
  deseneaza();
}

/* ---------- lecție făcută cu un AI din browser ---------- */

function lectieManuala() {
  if (!date.prompt)
    return `<section class="card"><p>Lipsește șablonul de prompt. Rulează din nou <code>make web</code>.</p></section>`;
  return `<div class="coloana ingust">
    ${date.ai ? `<div class="butoane">${buton("Înapoi la „Fă lecția cu AI”", "treciPeAutomat")}</div>` : ""}
    <section class="card">
      <p class="eticheta roz">Pasul 1: lecția ta</p>
      ${campuriLectie()}
      ${buton("Copiază promptul", "copiazaPrompt", "roz")}
      <p id="mesaj-prompt" role="status"></p>
    </section>
    <section class="card">
      <p class="eticheta roz">Pasul 2: răspunsul AI-ului</p>
      <p>Lipește promptul într-un AI din browser și așteaptă răspunsul întreg. Copiază-l și pune-l aici.
        Dacă AI-ul ți-a dat un fișier, alege fișierul.</p>
      <label>Răspunsul AI-ului<textarea data-camp="raspuns">${sigur(formular.raspuns)}</textarea></label>
      <label>sau fișierul primit<input type="file" id="fisier-raspuns" accept=".json,.txt,application/json,text/plain"></label>
      ${buton(server ? "Adaugă lecția" : "Descarcă lecția", "adaugaLectia", "roz")}
      <p id="mesaj-lectie" role="status"></p>
    </section>
    ${server ? "" : `<section class="card">
      <p class="eticheta roz">Pasul 3: pe laptop</p>
      <p>Pagina e deschisă fără programul C, deci nu poate salva lecția. Pe laptop, rulează <code>make run</code>,
        alege <code>6</code> și trage fișierul descărcat în Terminal.</p>
    </section>`}
  </div>`;
}

function promptCompletat() {
  const valori = { MATERIE: formular.materie, TITLU_LECTIE: formular.titlu, TEXT_LECTIE: formular.text };
  return date.prompt.replace(/\{\{(\w+)\}\}/g, (tot, nume) => valori[nume] ?? tot);
}

async function copiazaPrompt() {
  const mesaj = el("mesaj-prompt");
  if (!formularComplet(mesaj)) return;
  try {
    await navigator.clipboard.writeText(promptCompletat());
    mesaj.textContent = "Copiat. Lipește-l acum în AI, cu Cmd+V.";
  } catch {
    mesaj.innerHTML = `Nu l-am putut copia singur. Selectează-l de aici:<textarea readonly>${sigur(promptCompletat())}</textarea>`;
  }
}

/* Scoate lecția din răspunsul AI-ului. Întoarce { obiect } sau { eroare }. */
function citesteRaspuns(r) {
  let obiect;
  try {
    /* AI-ul pune uneori ```json în jur: luăm de la primul { la ultimul } */
    obiect = JSON.parse(r.slice(r.indexOf("{"), r.lastIndexOf("}") + 1));
  } catch {
    return { eroare: "Răspunsul nu e întreg. Cere-i AI-ului să îl trimită din nou, complet, și lipește-l aici." };
  }
  if (typeof obiect.eroare === "string") return { eroare: "AI-ul spune: " + obiect.eroare };
  if (obiect.arbore) obiect = { lectii: [obiect] };           /* a trimis doar lecția, fără materie */
  if (!Array.isArray(obiect.lectii) || obiect.lectii.length === 0)
    return { eroare: "Răspunsul nu conține o lecție. Copiază promptul din nou și trimite-l întreg." };
  obiect.materie = formular.materie.trim();
  if (obiect.lectii.length === 1) obiect.lectii[0].titlu = formular.titlu.trim();   /* numele ales de tine */
  return { obiect };
}

async function adaugaLectia() {
  const mesaj = el("mesaj-lectie"), titlu = numeBun(formular.titlu), m = numeBun(formular.materie);
  if (!m || !titlu) { mesaj.textContent = "Completează sus materia și titlul lecției."; return; }
  if (!formular.raspuns.trim()) { mesaj.textContent = "Lipește răspunsul AI-ului sau alege fișierul primit."; return; }
  const { obiect, eroare } = citesteRaspuns(formular.raspuns);
  if (eroare) { mesaj.textContent = eroare; return; }
  if (!server) { descarca(obiect, titlu, mesaj); return; }

  const primit = await cere("api/raspuns", { materie: m, titlu, json: JSON.stringify(obiect, null, 2) });
  if (!primit.ok) {
    mesaj.textContent = `Lecția nu a fost salvată: ${primit.eroare}. Dacă e o greșeală în răspuns, trimite-i AI-ului mesajul acesta și lipește răspunsul nou.`;
    return;
  }
  lucru = { materie: m, titlu };
  await deschideNoua();
}

function descarca(obiect, titlu, mesaj) {
  const nume = (titlu.normalize("NFD").replace(/[\u0300-\u036f]/g, "").toLowerCase()
    .replace(/[^a-z0-9]+/g, "_").replace(/^_|_$/g, "") || "lectie") + ".json";
  const link = document.createElement("a");
  link.href = URL.createObjectURL(new Blob([JSON.stringify(obiect, null, 2)], { type: "application/json" }));
  link.download = nume;
  link.click();
  URL.revokeObjectURL(link.href);
  mesaj.textContent = `Am descărcat ${nume}. Mai e pasul 3.`;
}

/* ==================== desenarea paginii ==================== */

const ECRANE = {
  "Arbore":      { titlu: "Arborele cunoștințelor", arata: ecranArbore },
  "Quiz":        { titlu: "Quiz", arata: ecranQuiz },
  "Exerciții":   { titlu: "Exerciții progresive", arata: ecranExercitii },
  "Weak Spots":  { titlu: "Weak Spots", arata: ecranGreseli },
  "Fișă":        { titlu: "Fișă de studiu", arata: ecranFisa },
  "Lecție nouă": { titlu: "Lecție nouă", arata: ecranLectieNoua },
  "Materie nouă": { titlu: "Materie nouă", arata: ecranMaterieNoua }
};
const ADAUGARE = ["Lecție nouă", "Materie nouă"];
const FARA_LECTIE = ["Weak Spots", ...ADAUGARE];          /* nu țin de lecția aleasă */

const DOSAR = `<svg width="20" height="20" viewBox="0 0 20 20" fill="none" stroke="currentColor"
  stroke-width="1.7" stroke-linejoin="round" aria-hidden="true"><path d="M2.5 5.5A1.5 1.5 0 0 1 4 4h3.6l1.8 2H16
  a1.5 1.5 0 0 1 1.5 1.5v7A1.5 1.5 0 0 1 16 16H4a1.5 1.5 0 0 1-1.5-1.5z"/></svg>`;

const COS = `<svg width="18" height="18" viewBox="0 0 20 20" fill="none" stroke="currentColor" stroke-width="1.6"
  stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M3.5 5.5h13M8 5.5V3.5h4v2M5 5.5l.8 11h8.4l.8-11M8.3 8.5v5M11.7 8.5v5"/></svg>`;

/* Ce scrie pe butonul „+ Lecție nouă” cât lucrează AI-ul. */
function numeLectieNoua() {
  if (lucru === null) return "+ Lecție nouă";
  if (lucru.lucreaza) return `Se face lecția: ${lucru.pas} din ${PASI_AI.length} gata`;
  return lucru.eroare ? "Lecția nu a ieșit" : "Lecția e gata, deschide-o";
}

/* Lecția demo nu e pe disc, iar fără server.py nu avem cui să-i cerem ștergerea. */
const cos = (fa, nume) => !server || eDemo ? ""
  : `<button class="sterge" data-fa="${fa}" aria-label="Șterge ${sigur(nume)}" title="Șterge">${COS}</button>`;

function deseneazaMaterii() {
  el("materii").innerHTML = date.materii.map((m, i) => `
    <div class="rand"><button class="${m === materie ? "aleasa" : ""}" data-fa="materie" data-v="${i}" aria-pressed="${m === materie}">${DOSAR}${sigur(m.nume)}</button>
      ${m === materie ? cos("stergeMateria", m.nume) : ""}</div>
    ${m === materie ? m.lectii.map((l, k) =>
      `<div class="rand"><button class="lectie" data-fa="lectie" data-v="${k}" aria-pressed="${l === lectie}">${sigur(l.titlu)}</button>
        ${l === lectie ? cos("stergeLectia", l.titlu) : ""}</div>`).join("") : ""}
  `).join("") + `<button data-fa="ecran" data-v="Lecție nouă" aria-pressed="${ecran === "Lecție nouă"}">${numeLectieNoua()}</button>
    <button data-fa="ecran" data-v="Materie nouă" aria-pressed="${ecran === "Materie nouă"}">+ Materie nouă</button>`;
}

/* ==================== marginile care se trag ==================== */

/* Tragi de margine cu mouse-ul sau cu degetul: panoul se face mai lat sau mai îngust.
   Dacă îl împingi mai mic de jumătate din „min”, se închide; îl tragi la loc de acolo. */
const PANOURI = {
  stanga:  { nume: "bara cu materii", min: 220, max: 420, obisnuit: 260 },
  dreapta: { nume: "coloana din dreapta", min: 240, max: 640, obisnuit: 380 }
};
const latimi = citesteLocal("recall-latimi");           /* în pixeli; 0 = panou închis */
let tras = null;                                        /* marginea pe care o trag acum */

/* Marginea coloanei din dreapta: una singură, mutată pe ecranul care are coloane. */
const manerDreapta = document.querySelector(".maner").cloneNode();
manerDreapta.dataset.parte = "dreapta";

function aplicaLatimile() {
  const coloane = document.querySelector("#ecran .coloane");
  if (coloane && manerDreapta.parentElement !== coloane) coloane.append(manerDreapta);
  for (const m of [document.querySelector(".maner"), manerDreapta]) {
    const parte = m.dataset.parte, px = latimi[parte];
    document.body.classList.toggle("fara-" + parte, px === 0);
    if (px) document.documentElement.style.setProperty("--" + parte, px + "px");
    m.setAttribute("aria-label", "Mută " + PANOURI[parte].nume);
    m.setAttribute("aria-valuenow", px ?? PANOURI[parte].obisnuit);
    m.title = px === 0 ? "Trage ca să deschizi " + PANOURI[parte].nume : "";
  }
}

function puneLatimea(parte, px) {
  const { min, max } = PANOURI[parte];
  latimi[parte] = px < min / 2 ? 0 : Math.round(Math.min(max, Math.max(min, px)));
  aplicaLatimile();
}

function pornesteTras(e) {
  const maner = e.target.closest?.(".maner");
  if (!maner || e.button !== 0) return;
  e.preventDefault();
  tras = { maner, parte: maner.dataset.parte, x: e.clientX, mutat: false };
  maner.classList.add("tras");
  document.body.classList.add("trage");
}

function trage(e) {
  if (tras === null) return;
  if (Math.abs(e.clientX - tras.x) > 3) tras.mutat = true;
  if (!tras.mutat) return;
  puneLatimea(tras.parte, tras.parte === "stanga" ? e.clientX
    : tras.maner.parentElement.getBoundingClientRect().right - e.clientX - 9);   /* 9 = jumătate din spațiul dintre coloane */
}

function opresteTras() {
  if (tras === null) return;
  /* un simplu click pe marginea unui panou închis îl deschide */
  if (!tras.mutat && latimi[tras.parte] === 0) puneLatimea(tras.parte, PANOURI[tras.parte].obisnuit);
  tras.maner.classList.remove("tras");
  document.body.classList.remove("trage");
  tras = null;
  scrieLocal("recall-latimi", latimi);
}

/* Același lucru din tastatură: săgețile stânga și dreapta. */
function trageCuSageti(e) {
  const parte = e.target.dataset?.parte;
  if (!parte || (e.key !== "ArrowLeft" && e.key !== "ArrowRight")) return;
  e.preventDefault();
  const { min, obisnuit } = PANOURI[parte];
  const creste = (e.key === "ArrowRight") === (parte === "stanga");
  const nou = (latimi[parte] ?? obisnuit) + (creste ? 20 : -20);
  puneLatimea(parte, creste ? Math.max(nou, min) : nou < min ? 0 : nou);
  scrieLocal("recall-latimi", latimi);
}

document.addEventListener("pointerdown", pornesteTras);
document.addEventListener("pointermove", trage);
document.addEventListener("pointerup", opresteTras);
document.addEventListener("pointercancel", opresteTras);
document.addEventListener("keydown", trageCuSageti);

function deseneaza() {
  deseneazaMaterii();
  el("meniu").innerHTML = lectie === null ? "" : Object.keys(ECRANE).slice(0, 5).map(n =>
    `<button data-fa="ecran" data-v="${n}" aria-pressed="${n === ecran}">${n}</button>`).join("");

  if (lectie === null && !ADAUGARE.includes(ecran)) {
    el("ecran").innerHTML = `<div class="sus"><h1>${materie ? sigur(materie.nume) : "Bun venit"}</h1></div>
      <section class="card"><p>${materie ? "Materia asta nu are încă nicio lecție." : "Nu ai încă nicio lecție."}</p>
        <button class="buton roz" data-fa="ecran" data-v="Lecție nouă">Fă prima lecție</button></section>`;
    aplicaLatimile();
    return;
  }

  let dreapta = "";
  if (ecran === "Arbore")
    dreapta = buton(inchise.size ? "Extinde tot" : "Restrânge tot", "extinde");
  if (ecran === "Quiz" && quiz.lista.length > 0) {
    const n = Math.min(INTREBARI_TEST, lectie.intrebari.length);
    dreapta = quiz.test && !quizTerminat() ? `<span class="timp" id="timp" role="timer"></span>`
      : n > 0 ? buton(`Mod test: ${n} întrebări în ${n} minute`, "quizTest") : "";
  }
  const unde = FARA_LECTIE.includes(ecran) ? "" : `<p>${sigur(materie.nume)} / ${sigur(lectie.titlu)}</p>`;
  el("ecran").innerHTML = `
    <div class="sus"><div>${unde}<h1>${ECRANE[ecran].titlu}</h1></div>${dreapta}</div>
    ${ECRANE[ecran].arata()}
    ${eDemo ? `<p class="slab fara-print" style="margin-top:26px">Aceasta este lecția demo. Lecțiile tale apar după <code>make web</code>.</p>` : ""}`;
  aplicaLatimile();
  arataTimpul();
}

/* ==================== ce se întâmplă la click ==================== */

function alegeLectia(m, l) {
  materie = m;
  lectie = l || null;
  if (lectie === null) return;
  nodAles = lectie.arbore.copii[0] || lectie.arbore;
  inchise = new Set();
  cartonas = { k: 0, intors: false };
  quizNou(intrebarile(materie, lectie));
  exNou(Object.keys(NIVELURI).find(n => exercitiile(n).length) || "USOR");
}

function notaCartonas(stare) {
  const carti = noduri(lectie.arbore).slice(1);
  cartonase[cheieCartonas(carti[cartonas.k % carti.length])] = stare;
  scrieLocal("recall-cartonase", cartonase);
  cartonas = { k: cartonas.k + 1, intors: false };
}

/* Fiecare buton are data-fa="numele acțiunii" și uneori data-v="valoarea". */
const ACTIUNI = {
  materie(v) { const m = date.materii[v]; alegeLectia(m, m.lectii[0]); if (ADAUGARE.includes(ecran)) ecran = "Arbore"; },
  lectie(v) { alegeLectia(materie, materie.lectii[v]); if (FARA_LECTIE.includes(ecran)) ecran = "Arbore"; },
  ecran(v) {
    ecran = v;
    /* cât timp nu ai scris textul, materia e cea pe care ești acum */
    if (v === "Lecție nouă" && materie && !formular.text) formular.materie = materie.nume;
  },
  treciPeManual() { manual = true; },
  treciPeAutomat() { manual = false; },
  greseli() { ecran = "Weak Spots"; },

  nod(v) {
    const nod = noduri(lectie.arbore)[v];
    /* primul click alege nodul, următorul îl strânge sau îl deschide */
    if (!eDeschis(nod)) inchise.delete(nod);
    else if (nod === nodAles && nod.copii.length) inchise.add(nod);
    nodAles = nod;
  },
  extinde() {
    inchise = inchise.size ? new Set()
      : new Set(noduri(lectie.arbore).slice(1).filter(n => n.copii.length));
  },

  varianta(v) {
    const nr = Number(v), multe = quiz.lista[quiz.k].q.corecte.length > 1;
    if (quiz.alese.includes(nr)) quiz.alese = quiz.alese.filter(x => x !== nr);
    else quiz.alese = multe ? [...quiz.alese, nr] : [nr];
  },
  quizVerifica() { raspunde(); quiz.verificat = true; },
  quizContinua: urmatoarea,
  quizTestMaiDeparte() { raspunde(); urmatoarea(); },
  quizTest() { quizNou(intrebarile(materie, lectie), true); },
  quizIar() { quizNou(intrebarile(materie, lectie)); },
  quizGresite() { quizNou(quiz.lista.filter(i => !i.raspuns || !eCorect(i.q, i.raspuns))); },
  repetaGreseli() { quizNou(listaGreseli()); ecran = "Quiz"; },

  nivel(v) { exNou(v); },
  exIndiciu() { ex.indiciu = true; },
  exPas() { ex.pasi++; },
  exDa() { ex.raspuns = "da"; },
  exNu() { ex.raspuns = "nu"; },
  exIar() { exNou(ex.nivel, ex.k); },
  exUrmator() { exNou(ex.nivel, ex.k + 1); },

  intoarce() { cartonas.intors = !cartonas.intors; },
  cartonasDa() { notaCartonas("stiu"); },
  cartonasNu() { notaCartonas("repet"); }
};

/* Acțiuni care nu schimbă ce se vede, deci nu redesenează pagina. */
const FARA_DESEN = { ceasStart, ceasPauza, stergeLectia, stergeMateria, stergeAcum,
  renunta() { el("intreaba").close(); }, copiazaPrompt, faLectia, adaugaLectia, creeazaMateria, printeaza() { window.print(); } };

document.addEventListener("click", eveniment => {
  const b = eveniment.target.closest("[data-fa]");
  if (b === null || b.disabled) return;
  const { fa, v } = b.dataset;
  if (FARA_DESEN[fa]) { FARA_DESEN[fa](); return; }

  ACTIUNI[fa](v);
  /* lecția făcută cât erai în alt ecran se deschide de pe butonul ei */
  if (ecran === "Lecție nouă" && lucru && !lucru.lucreaza && !lucru.eroare) { deschideNoua(); return; }
  deseneaza();
  /* pagina s-a refăcut: punem cursorul la loc, pentru cine folosește tastatura */
  const acelasi = v === undefined ? `[data-fa="${fa}"]` : `[data-fa="${fa}"][data-v="${v}"]`;
  const tinta = document.querySelector(acelasi + ":enabled") || document.querySelector("#ecran .buton.roz:enabled");
  if (tinta) tinta.focus({ preventScroll: true });
});

document.addEventListener("input", eveniment => {
  const camp = eveniment.target.dataset.camp;
  if (!camp) return;
  formular[camp] = eveniment.target.value;
  scrieLocal("recall-formular", formular);
});

/* Fișierul primit de la AI: îi punem textul în căsuța „Răspunsul AI-ului”. */
document.addEventListener("change", async eveniment => {
  if (eveniment.target.id !== "fisier-raspuns" || !eveniment.target.files.length) return;
  formular.raspuns = await eveniment.target.files[0].text();
  document.querySelector("[data-camp=raspuns]").value = formular.raspuns;
  scrieLocal("recall-formular", formular);
});

/* ==================== timerul de învățat ==================== */

const MINUTE_MAX = 300;
/* Ținut minte în browser, ca să numere mai departe și dacă reîncarci pagina.
   Toți timpii sunt în secunde; „pana” e momentul (ms) la care se termină, 0 = nu numără. */
const ceas = { ales: 25 * 60, ramas: 25 * 60, pana: 0, zi: "", azi: 0, ...citesteLocal("recall-ceas") };
let ceasGata = false;       /* tocmai s-a terminat */
let sunet = null;

const ziua = ms => new Date(ms).toLocaleDateString("sv-SE");        /* 2026-12-23, ora locală */
const ceasInceput = () => ceas.pana > 0 || ceas.ramas < ceas.ales;
const scrieCeasul = () => scrieLocal("recall-ceas", ceas);
const oreMinute = m => m < 60 ? `${m} min` : `${Math.floor(m / 60)} h ${m % 60} min`;

/* Adaugă la „azi” secundele numărate de la ultima socoteală. */
function numara(ramas, moment) {
  if (ceas.zi !== ziua(moment)) { ceas.zi = ziua(moment); ceas.azi = 0; }
  ceas.azi += ceas.ramas - ramas;
  ceas.ramas = ramas;
}

const secundeRamase = () => ceas.pana ? Math.max(0, Math.ceil((ceas.pana - Date.now()) / 1000)) : ceas.ramas;

function ceasStart() {
  if (ceas.pana) return;
  ceasGata = false;
  ceas.pana = Date.now() + ceas.ramas * 1000;
  try { sunet = sunet || new AudioContext(); } catch { /* fără sunet */ }
  scrieCeasul();
  arataTimpul();
}

/* Cât numără: pauză. Cât e pe pauză: termină, iar timerul revine la timpul ales. */
function ceasPauza() {
  if (ceas.pana) {
    numara(secundeRamase(), Date.now());
    ceas.pana = 0;
  } else {
    ceas.ramas = ceas.ales;
  }
  scrieCeasul();
  arataTimpul();
}

function ceasTermina() {
  numara(0, ceas.pana);
  ceas.pana = 0;
  ceas.ramas = ceas.ales;
  ceasGata = true;
  scrieCeasul();
  if (sunet === null) return;
  [660, 880].forEach((nota, i) => {                    /* două note scurte, încet */
    const o = sunet.createOscillator(), tare = sunet.createGain(), t = sunet.currentTime + i * 0.25;
    o.frequency.value = nota;
    tare.gain.setValueAtTime(0.15, t);
    tare.gain.exponentialRampToValueAtTime(0.001, t + 0.6);
    o.connect(tare).connect(sunet.destination);
    o.start(t);
    o.stop(t + 0.6);
  });
}

function alegeTimpul(minute) {
  if (ceasInceput()) return;
  ceas.ales = ceas.ramas = Math.min(MINUTE_MAX, Math.max(1, minute)) * 60;
  ceasGata = false;
  scrieCeasul();
  arataTimpul();
}
/* ---------- cercul ---------- */

const TURA = 120;           /* un cerc întreg = 120 de minute */
const PAS = 5;
let tragCercul = false;

function dinCerc(e) {
  const r = el("cerc").getBoundingClientRect();
  const x = e.clientX - r.left - r.width / 2, y = e.clientY - r.top - r.height / 2;
  const unghi = (Math.atan2(x, -y) / (2 * Math.PI) + 1) % 1;       /* 0 = sus, creste ca la ceas */
  return { minute: Math.round(unghi * TURA / PAS) * PAS, departe: Math.hypot(x, y) / (r.width / 2) };
}

function trageCercul(e) {
  if (!tragCercul) return;
  const acum = Math.min(TURA, ceas.ales / 60);
  let { minute } = dinCerc(e);
  /* când treci de vârf, rămâi la capăt: nu sari de la 120 la 5 sau invers */
  if (acum > TURA * 0.75 && minute < TURA * 0.25) minute = TURA;
  else if (acum < TURA * 0.25 && minute > TURA * 0.75) minute = PAS;
  alegeTimpul(Math.max(PAS, minute));
}

el("cerc").addEventListener("pointerdown", e => {
  if (ceasInceput() || e.button !== 0) return;
  const { minute, departe } = dinCerc(e);
  if (departe < 0.65) { el("ceas").focus(); e.preventDefault(); return; }       /* în mijloc scrii */
  tragCercul = true;
  el("cerc").setPointerCapture(e.pointerId);
  alegeTimpul(minute || TURA);
});
el("cerc").addEventListener("pointermove", trageCercul);
for (const gata of ["pointerup", "pointercancel"])
  el("cerc").addEventListener(gata, () => { tragCercul = false; });
el("cerc").addEventListener("keydown", e => {
  const semn = { ArrowUp: 1, ArrowRight: 1, ArrowDown: -1, ArrowLeft: -1 }[e.key];
  if (!semn) return;
  e.preventDefault();
  const minute = ceas.ales / 60;       /* din 5 în 5: de la 25 la 30, de la 27 tot la 30 */
  alegeTimpul(semn > 0 ? Math.floor(minute / PAS) * PAS + PAS : Math.max(PAS, Math.ceil(minute / PAS) * PAS - PAS));
});

/* Cât alegi, cercul arată minutele; cât numără, se golește până la zero. */
function deseneazaCercul(ramas) {
  const parte = ceasInceput() ? ramas / ceas.ales : Math.min(1, ramas / 60 / TURA);
  el("ceas-arc").style.strokeDasharray = `${parte * 100} 200`;
  el("ceas-arc").style.visibility = parte > 0 ? "" : "hidden";
  el("ceas-buton").setAttribute("transform", `rotate(${parte * 360} 100 100)`);
  el("cerc").setAttribute("aria-valuenow", Math.ceil(ramas / 60));
  el("cerc").setAttribute("aria-valuetext", `${Math.ceil(ramas / 60)} minute`);
  el("cerc").setAttribute("aria-disabled", ceasInceput());
}

/* Scrii minutele direct în timer: „40” sau „40:00”. */
el("ceas").addEventListener("focus", () => { if (!ceasInceput()) el("ceas").select(); });
el("ceas").addEventListener("keydown", e => { if (e.key === "Enter") el("ceas").blur(); });
el("ceas").addEventListener("blur", () => {
  const minute = parseInt(el("ceas").value, 10);
  if (minute > 0) alegeTimpul(minute);
  arataTimpul();
});
/* pagina deschisă în două file: amândouă arată același timer */
window.addEventListener("storage", e => {
  if (e.key === "recall-ceas") Object.assign(ceas, citesteLocal("recall-ceas"));
});

function arataTimpul() {
  if (ceas.pana && secundeRamase() === 0) ceasTermina();
  const ramas = secundeRamase(), merge = ceas.pana > 0, camp = el("ceas");
  camp.readOnly = ceasInceput();
  if (document.activeElement !== camp || camp.readOnly) camp.value = minuteSecunde(ramas);
  camp.closest("section").classList.toggle("merge", ceasInceput());
  deseneazaCercul(ramas);
  el("ceas-start").textContent = !merge && ceasInceput() ? "Continuă" : "Start";
  el("ceas-start").disabled = merge;
  el("ceas-pauza").textContent = !merge && ceasInceput() ? "Termină" : "Pauză";
  el("ceas-pauza").disabled = !ceasInceput();

  const azi = Math.floor(((ceas.zi === ziua(Date.now()) ? ceas.azi : 0) + (merge ? ceas.ramas - ramas : 0)) / 60);
  const mesaj = azi === 0 && !ceasInceput() ? "Trage de cerc sau scrie câte minute înveți."
    : (ceasGata ? "Gata! " : "") + `Azi ai învățat ${oreMinute(azi)}`;
  if (el("ceas-azi").textContent !== mesaj) el("ceas-azi").textContent = mesaj;
  document.title = merge ? minuteSecunde(ramas) + " · Recall" : ceasGata ? "Gata! · Recall" : "Recall";

  const timp = el("timp");                             /* celălalt cronometru: modul test */
  if (timp) {
    timp.textContent = minuteSecunde(secundeTest());
    timp.classList.toggle("putin", secundeTest() <= 30);
  }
}

setInterval(() => {
  if (quiz && quiz.test && !quizTerminat() && secundeTest() === 0) {
    if (quiz.alese.length) raspunde();       /* ce ai ales deja se pune la socoteală */
    quiz.k = quiz.lista.length;
    quiz.timpExpirat = true;
    deseneaza();
  }
  arataTimpul();
}, 250);

/* ==================== pornirea ==================== */

const laFel = (a, b) => a.trim().toLowerCase() === b.trim().toLowerCase();

/* Aduce date.json. Întoarce { continut, demo } sau null. */
async function aduceDate() {
  for (const fisier of ["date.json", "date_demo.json"]) {
    try {
      const raspuns = await fetch(fisier, { cache: "no-store" });
      if (!raspuns.ok) continue;
      const continut = await raspuns.json();
      if (!server) continut.ai = "";      /* fără server.py nu avem cui să-i cerem lecția */
      return { continut, demo: fisier !== "date.json" };
    } catch { /* încercăm fișierul următor */ }
  }
  return null;
}

async function citesteDate() {
  const noi = await aduceDate();
  if (noi === null) return false;
  date = noi.continut;
  eDemo = noi.demo;
  return true;
}

/* Când revii la pagină, luăm și ce ai schimbat între timp din Terminal. Dacă
   lecția deschisă e aceeași, rămâi exact unde erai, chiar și în mijlocul quiz-ului. */
async function improspateaza() {
  if (date === null || document.hidden) return;
  const m0 = materie, l0 = lectie, noi = await aduceDate();
  if (noi === null || materie !== m0 || lectie !== l0) return;
  if (JSON.stringify(noi.continut) === JSON.stringify(date)) return;

  date = noi.continut;
  eDemo = noi.demo;
  const m = m0 && date.materii.find(x => laFel(x.nume, m0.nume));
  const k = m && l0 ? m.lectii.findIndex(l => l.fisier === l0.fisier && l.nr === l0.nr) : -1;
  if (k >= 0 && JSON.stringify(m.lectii[k]) === JSON.stringify(l0)) {
    m.lectii[k] = l0;
    materie = m;
  } else {
    const alta = m || date.materii.find(x => x.lectii.length) || date.materii[0] || null;
    alegeLectia(alta, alta && (alta.lectii[k] || alta.lectii[0]));
  }
  deseneaza();
}
document.addEventListener("visibilitychange", improspateaza);
window.addEventListener("focus", improspateaza);

async function incarca() {
  let stare = null;
  try {
    stare = await (await fetch("api/stare", { cache: "no-store" })).json();
    server = true;
  } catch { /* pagina e deschisă fără server.py, de exemplu de pe telefon */ }

  if (!await citesteDate()) {
    el("ecran").innerHTML = `<section class="card"><p>Nu pot citi lecțiile. Deschide pagina cu
      <code>make web</code>, nu direct din Finder.</p></section>`;
    return;
  }
  const prima = date.materii.find(m => m.lectii.length) || date.materii[0] || null;
  alegeLectia(prima, prima && prima.lectii[0]);

  /* Dacă ai reîncărcat pagina cât lucra AI-ul, îl urmărim mai departe. */
  if (stare && (stare.lucreaza || (stare.eroare && formular.text))) { lucru = stare; urmareste(); }
  deseneaza();
}

incarca();
