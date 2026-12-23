/* src/study_engine.c — desenul arborelui și quiz-ul interactiv din terminal. */
#include <stdlib.h>
#include <string.h>
#include "json_validator.h"
#include "storage.h"
#include "study_engine.h"

#define MAX_PREFIX  256
#define MAX_RASPUNS 64

/* ---------- lecție ---------- */

int lectie_incarca(const char *radacina, const char *materie, const char *lectie,
                   Materie *m, char *eroare, size_t n)
{
    char *text = lectie_citeste(radacina, materie, lectie, eroare, n);
    if (text == NULL) return -1;
    int r = materie_din_json(text, m, eroare, n);
    free(text);
    return r;
}

/* ---------- arbore ---------- */

static void afiseaza_titlu(const NodArbore *n, FILE *out)
{
    fprintf(out, "%s", n->titlu);
    if (n->pagina_curs > 0) fprintf(out, " (p. %d)", n->pagina_curs);
    fprintf(out, "\n");
}

/* `prefix` = liniile verticale moștenite de la nivelurile de deasupra. */
static void afiseaza_copii(const NodArbore *n, const char *prefix, FILE *out)
{
    for (int i = 0; i < n->nr_copii; i++) {
        int ultimul = (i == n->nr_copii - 1);
        fprintf(out, "%s%s", prefix, ultimul ? "└── " : "├── ");
        afiseaza_titlu(n->copii[i], out);

        char urmator[MAX_PREFIX];
        int r = snprintf(urmator, sizeof urmator, "%s%s", prefix, ultimul ? "    " : "│   ");
        if (r > 0 && r < (int)sizeof urmator)      /* prea adânc: nu mai coborâm */
            afiseaza_copii(n->copii[i], urmator, out);
    }
}

void arbore_afiseaza(const NodArbore *radacina, FILE *out)
{
    if (radacina == NULL) return;
    afiseaza_titlu(radacina, out);
    afiseaza_copii(radacina, "", out);
}

/* ---------- teorie ---------- */

static const NodArbore *nod_cauta(const NodArbore *n, const char *titlu)
{
    if (n == NULL) return NULL;
    if (strcmp(n->titlu, titlu) == 0) return n;
    for (int i = 0; i < n->nr_copii; i++) {
        const NodArbore *gasit = nod_cauta(n->copii[i], titlu);
        if (gasit != NULL) return gasit;
    }
    return NULL;
}

const char *teorie_gaseste(const Lectie *l, const char *titlu)
{
    if (l == NULL || titlu == NULL || titlu[0] == '\0') return NULL;

    for (int i = 0; i < l->fisa.nr_sectiuni; i++)
        if (strcmp(l->fisa.sectiuni[i].titlu, titlu) == 0)
            return l->fisa.sectiuni[i].definitie;

    const NodArbore *n = nod_cauta(l->radacina, titlu);
    return (n != NULL && n->explicatie[0] != '\0') ? n->explicatie : NULL;
}

/* ---------- răspunsuri ---------- */

int quiz_citeste_raspuns(const char *linie, int nr_variante,
                         int alese[MAX_VARIANTE], int *nr_alese)
{
    if (linie == NULL || alese == NULL || nr_alese == NULL) return -1;
    *nr_alese = 0;

    for (const char *p = linie; *p != '\0'; p++) {
        if (*p == ' ' || *p == ',' || *p == '\t' || *p == '\r' || *p == '\n') continue;

        int idx;
        if (*p >= 'a' && *p <= 'z')      idx = *p - 'a';
        else if (*p >= 'A' && *p <= 'Z') idx = *p - 'A';
        else return -1;
        if (idx >= nr_variante || idx >= MAX_VARIANTE) return -1;

        for (int i = 0; i < *nr_alese; i++)
            if (alese[i] == idx) return -1;        /* aceeași literă de două ori */
        alese[(*nr_alese)++] = idx;
    }
    return *nr_alese > 0 ? 0 : -1;
}

static int contine(const int v[], int n, int x)
{
    for (int i = 0; i < n; i++)
        if (v[i] == x) return 1;
    return 0;
}

int quiz_verifica(const IntrebareQuiz *q, const int alese[], int nr_alese)
{
    /* Tot atâtea alegeri câte variante corecte, iar fiecare corectă e printre ele. */
    if (q == NULL || alese == NULL || nr_alese != q->nr_corecte) return 0;
    for (int i = 0; i < q->nr_corecte; i++)
        if (!contine(alese, nr_alese, q->corecte[i])) return 0;
    return 1;
}

void amesteca(int v[], int n)
{
    for (int i = n - 1; i > 0; i--) {
        int j = rand() % (i + 1);
        int tmp = v[i];
        v[i] = v[j];
        v[j] = tmp;
    }
}

/* ---------- quiz ---------- */

void rezultat_quiz_elibereaza(RezultatQuiz *r)
{
    if (r == NULL) return;
    lista_texte_elibereaza(&r->stiute);
    lista_texte_elibereaza(&r->greseli);
    memset(r, 0, sizeof *r);
}

/* Citește o linie. Dacă e mai lungă decât `buf`, aruncă restul, ca să nu
   devină din greșeală răspunsul la întrebarea următoare. -1 = s-a terminat. */
static int citeste_linie(FILE *in, char *buf, size_t n)
{
    if (fgets(buf, (int)n, in) == NULL) return -1;
    if (strchr(buf, '\n') == NULL) {
        int c;
        while ((c = fgetc(in)) != EOF && c != '\n') { }
    }
    buf[strcspn(buf, "\r\n")] = '\0';
    return 0;
}

int quiz_intreaba(const Lectie *l, const IntrebareQuiz *q, int amestecat,
                  FILE *in, FILE *out)
{
    int ordine[MAX_VARIANTE];            /* ordine[k] = ce variantă apare la litera k */
    for (int k = 0; k < q->nr_variante; k++) ordine[k] = k;
    if (amestecat) amesteca(ordine, q->nr_variante);

    fprintf(out, "%s\n", q->intrebare);
    if (q->nr_corecte > 1) fprintf(out, "(alege toate variantele corecte, ex. a,c)\n");
    for (int k = 0; k < q->nr_variante; k++)
        fprintf(out, "  %c) %s\n", 'a' + k, q->variante[ordine[k]]);

    int alese[MAX_VARIANTE], nr_alese;
    for (;;) {
        char linie[MAX_RASPUNS];
        fprintf(out, "Raspuns (q = opresc): ");
        fflush(out);
        if (citeste_linie(in, linie, sizeof linie) != 0) return -1;
        if (strcmp(linie, "q") == 0 || strcmp(linie, "Q") == 0) return -1;
        if (quiz_citeste_raspuns(linie, q->nr_variante, alese, &nr_alese) == 0) break;
        fprintf(out, "Scrie litere intre a si %c, fara sa le repeti.\n",
                'a' + q->nr_variante - 1);
    }

    /* Din litera de pe ecran în indicele din fișier. */
    for (int i = 0; i < nr_alese; i++) alese[i] = ordine[alese[i]];

    int corect = quiz_verifica(q, alese, nr_alese);
    if (corect) {
        fprintf(out, "Corect!\n");
    } else {
        fprintf(out, "Gresit, corect era:\n");
        for (int k = 0; k < q->nr_variante; k++)
            if (contine(q->corecte, q->nr_corecte, ordine[k]))
                fprintf(out, "  %c) %s\n", 'a' + k, q->variante[ordine[k]]);
    }
    fprintf(out, "Explicatie: %s\n", q->explicatie);
    if (q->sectiune_teorie[0] != '\0') {
        const char *teorie = teorie_gaseste(l, q->sectiune_teorie);
        fprintf(out, "Teorie: %s%s%s\n", q->sectiune_teorie,
                teorie != NULL ? " - " : "", teorie != NULL ? teorie : "");
    }
    return corect;
}

static void afiseaza_final(const Lectie *l, const RezultatQuiz *rez, FILE *out)
{
    fprintf(out, "\nScor: %d din %d\n", rez->corecte, rez->raspunse);
    if (rez->greseli.nr == 0) return;
    fprintf(out, "De recitit:\n");
    for (int g = 0; g < rez->greseli.nr; g++)
        for (int i = 0; i < l->nr_intrebari; i++)
            if (strcmp(l->intrebari[i].id, rez->greseli.v[g]) == 0)
                fprintf(out, "  - %s\n", l->intrebari[i].intrebare);
}

int quiz_ruleaza(const Lectie *l, int amestecat, FILE *in, FILE *out, RezultatQuiz *rez)
{
    if (l == NULL || in == NULL || out == NULL || rez == NULL) return -1;
    memset(rez, 0, sizeof *rez);
    if (l->nr_intrebari == 0) {
        fprintf(out, "Lectia nu are intrebari.\n");
        return 0;
    }

    /* Nu mutăm întrebările: amestecăm doar un vector cu indicii lor. */
    int *ordine = malloc((size_t)l->nr_intrebari * sizeof *ordine);
    if (ordine == NULL) return -1;
    for (int i = 0; i < l->nr_intrebari; i++) ordine[i] = i;
    if (amestecat) amesteca(ordine, l->nr_intrebari);

    for (int i = 0; i < l->nr_intrebari; i++) {
        const IntrebareQuiz *q = &l->intrebari[ordine[i]];
        fprintf(out, "\n[%d/%d] ", i + 1, l->nr_intrebari);
        int r = quiz_intreaba(l, q, amestecat, in, out);
        if (r < 0) break;
        rez->raspunse++;
        rez->corecte += r;
        if (lista_texte_adauga(r ? &rez->stiute : &rez->greseli, q->id) != 0) {
            free(ordine);
            rezultat_quiz_elibereaza(rez);
            return -1;
        }
    }
    free(ordine);
    afiseaza_final(l, rez, out);
    return 0;
}
