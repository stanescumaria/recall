/* src/models.h — toate structurile și constantele aplicației.
 *
 * Textele sunt `char *` alocate cu malloc, exact cât le trebuie (fără limită
 * fixă). Cine deține o structură o eliberează cu funcția ei `..._elibereaza`.
 */
#ifndef MODELS_H
#define MODELS_H

#include <stddef.h>
#include <time.h>

#define MAX_TEXT_SIGURANTA 20000 /* octeți: protecție contra textelor uriașe */
#define MAX_NUME           128   /* nume de materie sau lecție (devine nume de fișier) */
#define MIN_VARIANTE       2
#define MAX_VARIANTE       4

/* Un nod din arborele lecției: Capitol -> Subpunct -> Cuvânt-cheie. */
typedef struct NodArbore {
    char *titlu;
    char *explicatie;
    int   pagina_curs;               /* 0 = necunoscută */
    struct NodArbore **copii;        /* vector de pointeri, crește cu realloc */
    int   nr_copii;
    int   cap_copii;                 /* câte locuri are vectorul acum */
} NodArbore;

/* O listă de texte (nume de materii, pași de soluție, greșeli frecvente...). */
typedef struct {
    char **v;
    int nr, cap;
} ListaTexte;

typedef struct {
    char *id;
    char *intrebare;
    char *variante[MAX_VARIANTE];
    int   nr_variante;
    int   corecte[MAX_VARIANTE];     /* indicii variantelor corecte (0 .. nr_variante-1) */
    int   nr_corecte;                /* 1 = un singur răspuns; >1 = „alege toate” */
    char *explicatie;
    char *sectiune_teorie;
} IntrebareQuiz;

typedef enum { USOR, MEDIU, APROFUNDARE } Nivel;

typedef struct {
    Nivel      nivel;
    char      *teorie_necesara;      /* teoria pe scurt, de deasupra problemei */
    char      *enunt;
    char      *indiciu;
    ListaTexte solutie;              /* pașii soluției, în ordine */
    char      *sectiune_teorie;
} Exercitiu;

/* ---- Fișa de teorie (devine PDF la Tichetul #7) ---- */

typedef struct {
    int        nr;
    char      *titlu;
    char      *definitie;
    ListaTexte cum_aplici;           /* pașii „rețetei” */
    char      *cum_recunosc;
    char      *exemplu_enunt;        /* NULL = secțiunea nu are exemplu */
    ListaTexte exemplu_pasi;
    ListaTexte greseli;
    int        pagina_curs;
} SectiuneFisa;

typedef struct {
    char *daca_mi_se_cere;
    char *fac;
} RetetaRapida;

typedef struct {
    SectiuneFisa *sectiuni;  int nr_sectiuni;
    RetetaRapida *retete;    int nr_retete;
} Fisa;

typedef struct {
    char  *materie;                  /* fiecare lecție are un „q01”, deci id-ul   */
    char  *lectie;                   /* singur nu ajunge: ținem minte și de unde e */
    int    nr_lectie;                /* a câta lecție din fișier (de obicei 0)    */
    char  *id_intrebare;
    int    nr_greseli;
    int    corecte_consecutive;
    int    interval_zile;            /* după o greșeală revine la 1 */
    time_t urmatoarea_afisare;
    int    stapanita;                /* 1 = nu mai apare în recapitulare */
} WeakSpot;

typedef struct {
    WeakSpot *v;                     /* vector alocat dinamic */
    int nr, cap;
} ListaWeakSpots;

typedef struct {
    char          *titlu;
    NodArbore     *radacina;
    ListaTexte     ordine_pasi;    /* în ce ordine folosesc ideile (poate fi goală) */
    IntrebareQuiz *intrebari;  int nr_intrebari;
    Exercitiu     *exercitii;  int nr_exercitii;
    Fisa           fisa;           /* nr_sectiuni = 0 dacă lecția nu are fișă */
} Lectie;

typedef struct {
    char   *nume;
    Lectie *lectii;  int nr_lectii;
} Materie;

/* ---- Funcții ---- */

/* Copiază un text într-o zonă nouă (malloc). Întoarce NULL dacă `s` e NULL,
   e mai lung de MAX_TEXT_SIGURANTA sau nu mai e memorie. Apelantul dă free. */
char *text_copiaza(const char *s);

/* Creează un nod nou (alocat). Întoarce NULL la eroare. */
NodArbore *nod_creeaza(const char *titlu, const char *explicatie, int pagina_curs);

/* Adaugă `copil` la `parinte`. La succes (0), părintele devine proprietarul
   copilului. La eroare (-1), copilul rămâne al apelantului. */
int nod_adauga_copil(NodArbore *parinte, NodArbore *copil);

/* Eliberează nodul, textele lui și toți copiii (recursiv). Acceptă NULL. */
void nod_elibereaza(NodArbore *n);

/* Funcțiile de mai jos eliberează CE E ÎN INTERIORUL structurii și o lasă
   golită (toți pointerii NULL, contoarele 0). Structura însăși nu e eliberată,
   pentru că de obicei stă într-un vector sau pe stivă. Toate acceptă NULL. */
void intrebare_elibereaza(IntrebareQuiz *q);
void exercitiu_elibereaza(Exercitiu *e);
void sectiune_fisa_elibereaza(SectiuneFisa *s);
void fisa_elibereaza(Fisa *f);
void lectie_elibereaza(Lectie *l);
void materie_elibereaza(Materie *m);
void weak_spot_elibereaza(WeakSpot *w);
void lista_weak_spots_elibereaza(ListaWeakSpots *l);
void lista_texte_elibereaza(ListaTexte *l);

/* Adaugă o copie a lui `text` la listă. 0 = succes, -1 = eroare. */
int lista_texte_adauga(ListaTexte *l, const char *text);

#endif
