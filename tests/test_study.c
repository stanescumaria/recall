/* tests/test_study.c — arborele și quiz-ul, cu „tastatura” și „ecranul”
   înlocuite de fișiere temporare (tmpfile). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "teste.h"
#include "json_validator.h"
#include "storage.h"
#include "study_engine.h"

static char eroare[256];

/* Citește tot ce s-a scris în `f`, ca text alocat. */
static char *continut(FILE *f)
{
    long l = ftell(f);
    char *s = calloc((size_t)l + 1, 1);
    if (s == NULL) return NULL;
    rewind(f);
    size_t citit = fread(s, 1, (size_t)l, f);
    s[citit] = '\0';
    return s;
}

static int incarca_demo(Materie *m)
{
    char *text = fisier_citeste("date/demo_lectie.json", eroare, sizeof eroare);
    int r = materie_din_json(text, m, eroare, sizeof eroare);
    free(text);
    return r;
}

/* Rulează quiz-ul cu răspunsurile din `tastat`; întoarce ce s-a afișat. */
static char *ruleaza(const Lectie *l, int amestecat, const char *tastat, RezultatQuiz *rez)
{
    FILE *in = tmpfile(), *out = tmpfile();
    char *text = NULL;
    VERIFICA(in != NULL && out != NULL);
    if (in != NULL && out != NULL) {
        fputs(tastat, in);
        rewind(in);
        VERIFICA(quiz_ruleaza(l, amestecat, in, out, rez) == 0);
        text = continut(out);
    }
    if (in != NULL) fclose(in);
    if (out != NULL) fclose(out);
    return text;
}

static void test_citeste_raspuns(void)
{
    int v[MAX_VARIANTE], n;
    VERIFICA(quiz_citeste_raspuns("b", 4, v, &n) == 0 && n == 1 && v[0] == 1);
    VERIFICA(quiz_citeste_raspuns("a,c", 4, v, &n) == 0 && n == 2 && v[0] == 0 && v[1] == 2);
    VERIFICA(quiz_citeste_raspuns(" D  A ", 4, v, &n) == 0 && n == 2 && v[0] == 3 && v[1] == 0);
    VERIFICA(quiz_citeste_raspuns("abcd", 4, v, &n) == 0 && n == 4);

    VERIFICA(quiz_citeste_raspuns("", 4, v, &n) == -1);
    VERIFICA(quiz_citeste_raspuns(" , ", 4, v, &n) == -1);
    VERIFICA(quiz_citeste_raspuns("e", 4, v, &n) == -1);       /* nu există */
    VERIFICA(quiz_citeste_raspuns("c", 2, v, &n) == -1);       /* doar 2 variante: a, b */
    VERIFICA(quiz_citeste_raspuns("a,a", 4, v, &n) == -1);     /* repetată */
    VERIFICA(quiz_citeste_raspuns("aaaaaaaa", 4, v, &n) == -1);
    VERIFICA(quiz_citeste_raspuns("1", 4, v, &n) == -1);
    VERIFICA(quiz_citeste_raspuns("ă", 4, v, &n) == -1);
    VERIFICA(quiz_citeste_raspuns(NULL, 4, v, &n) == -1);
}

static void test_verifica(void)
{
    IntrebareQuiz q = {0};
    q.nr_variante = 4;
    q.corecte[0] = 0;
    q.corecte[1] = 2;
    q.nr_corecte = 2;

    VERIFICA(quiz_verifica(&q, (int[]){0, 2}, 2) == 1);
    VERIFICA(quiz_verifica(&q, (int[]){2, 0}, 2) == 1);        /* ordinea nu contează */
    VERIFICA(quiz_verifica(&q, (int[]){0}, 1) == 0);           /* prea puține */
    VERIFICA(quiz_verifica(&q, (int[]){0, 1, 2}, 3) == 0);     /* una în plus */
    VERIFICA(quiz_verifica(&q, (int[]){0, 1}, 2) == 0);
    VERIFICA(quiz_verifica(&q, (int[]){0, 0}, 2) == 0);        /* repetată */
    VERIFICA(quiz_verifica(&q, (int[]){0}, 0) == 0);
}

static void test_amesteca(void)
{
    int v[20], vazut[20] = {0}, mutate = 0;
    for (int i = 0; i < 20; i++) v[i] = i;
    srand(1);
    amesteca(v, 20);
    for (int i = 0; i < 20; i++) {
        VERIFICA(v[i] >= 0 && v[i] < 20);
        if (v[i] >= 0 && v[i] < 20) vazut[v[i]]++;
        if (v[i] != i) mutate++;
    }
    for (int i = 0; i < 20; i++) VERIFICA(vazut[i] == 1);      /* nimic pierdut sau dublat */
    VERIFICA(mutate > 0);
    amesteca(v, 0);                                            /* vector gol: nu crapă */
}

static void test_arbore(const Lectie *l)
{
    FILE *out = tmpfile();
    VERIFICA(out != NULL);
    if (out == NULL) return;
    int pagina = l->radacina->copii[1]->pagina_curs;
    l->radacina->copii[1]->pagina_curs = 7;
    arbore_afiseaza(NULL, out);                                /* nu scrie nimic */
    arbore_afiseaza(l->radacina, out);
    l->radacina->copii[1]->pagina_curs = pagina;

    char *s = continut(out);
    VERIFICA(s != NULL && strcmp(s,
        "Pointeri\n"
        "├── Declarare și inițializare\n"
        "│   ├── operatorul &\n"
        "│   └── NULL\n"
        "└── Dereferențiere (p. 7)\n"
        "    └── operatorul *\n") == 0);
    free(s);
    fclose(out);
}

static void test_teorie(const Lectie *l)
{
    const char *t = teorie_gaseste(l, "Ce este un pointer");   /* din fișă */
    VERIFICA(t != NULL && strstr(t, "adresă din memorie") != NULL);
    t = teorie_gaseste(l, "operatorul &");                     /* din arbore */
    VERIFICA(t != NULL && strstr(t, "adresa unei variabile") != NULL);
    VERIFICA(teorie_gaseste(l, "nu exista") == NULL);
    VERIFICA(teorie_gaseste(l, "") == NULL);
}

static void test_quiz(const Lectie *l)
{
    RezultatQuiz rez;

    /* tot corect: q01 = b, q02 = a și c */
    char *s = ruleaza(l, 0, "b\nc,a\n", &rez);
    VERIFICA(rez.corecte == 2 && rez.raspunse == 2 && rez.greseli.nr == 0);
    VERIFICA(s != NULL && strstr(s, "Scor: 2 din 2") != NULL);
    VERIFICA(s != NULL && strstr(s, "alege toate") != NULL);
    VERIFICA(s != NULL && strstr(s, "De recitit") == NULL);
    free(s);
    rezultat_quiz_elibereaza(&rez);

    /* un răspuns neînțeles se cere din nou; la q02 aleg doar una din două */
    s = ruleaza(l, 0, "z\nb\na\n", &rez);
    VERIFICA(rez.corecte == 1 && rez.raspunse == 2);
    VERIFICA(rez.greseli.nr == 1 && strcmp(rez.greseli.v[0], "q02") == 0);
    VERIFICA(rez.stiute.nr == 1 && strcmp(rez.stiute.v[0], "q01") == 0);
    VERIFICA(s != NULL && strstr(s, "Scrie litere intre a si d") != NULL);
    VERIFICA(s != NULL && strstr(s, "De recitit:\n  - Care afirmații") != NULL);
    VERIFICA(s != NULL && strstr(s, "Teorie: Declarare și inițializare - int *p") != NULL);
    free(s);
    rezultat_quiz_elibereaza(&rez);

    /* mă opresc cu q; apoi intrare goală (Ctrl+D) */
    s = ruleaza(l, 0, "a\nq\n", &rez);
    VERIFICA(rez.raspunse == 1 && rez.greseli.nr == 1);
    free(s);
    rezultat_quiz_elibereaza(&rez);
    s = ruleaza(l, 0, "", &rez);
    VERIFICA(rez.raspunse == 0);
    free(s);
    rezultat_quiz_elibereaza(&rez);

    /* o linie foarte lungă e UN răspuns greșit scris, nu mai multe */
    char lunga[400];
    memset(lunga, 'z', 300);
    strcpy(lunga + 300, "b\nb\na,c\n");
    s = ruleaza(l, 0, lunga, &rez);
    VERIFICA(rez.corecte == 2);
    free(s);
    rezultat_quiz_elibereaza(&rez);

    Lectie goala = {0};
    s = ruleaza(&goala, 0, "", &rez);
    VERIFICA(s != NULL && strstr(s, "nu are intrebari") != NULL);
    free(s);
    rezultat_quiz_elibereaza(&rez);
}

/* Amestecat: textul variantei alese trebuie să rămână cel verificat. Pentru
   fiecare ordine posibilă, o literă e corectă exact când sub ea stă textul bun. */
static void test_quiz_amestecat(const Lectie *demo)
{
    Lectie l = *demo;           /* copie „de suprafață”: nu eliberăm nimic din ea */
    l.nr_intrebari = 1;         /* doar q01; varianta corectă are textul „7” */
    int litere_bune[4] = {0};

    for (unsigned seed = 0; seed < 40; seed++) {
        for (int k = 0; k < 4; k++) {
            char tastat[4] = { (char)('a' + k), '\n', '\0' }, linia[8];
            snprintf(linia, sizeof linia, "  %c) 7\n", 'a' + k);
            RezultatQuiz rez;
            srand(seed);
            char *s = ruleaza(&l, 1, tastat, &rez);
            /* caut varianta doar în întrebare, nu și în corectură */
            char *prompt = s != NULL ? strstr(s, "Raspuns (") : NULL;
            if (prompt != NULL) *prompt = '\0';
            int sub_litera = s != NULL && strstr(s, linia) != NULL;
            VERIFICA(rez.corecte == sub_litera);
            litere_bune[k] += sub_litera;
            free(s);
            rezultat_quiz_elibereaza(&rez);
        }
    }
    for (int k = 0; k < 4; k++) VERIFICA(litere_bune[k] > 0);  /* poziția chiar variază */
}

void teste_study(void)
{
    test_citeste_raspuns();
    test_verifica();
    test_amesteca();

    Materie m = {0};
    VERIFICA(incarca_demo(&m) == 0);
    if (m.nr_lectii == 1) {
        test_arbore(&m.lectii[0]);
        test_teorie(&m.lectii[0]);
        test_quiz(&m.lectii[0]);
        test_quiz_amestecat(&m.lectii[0]);
    }
    materie_elibereaza(&m);
}
