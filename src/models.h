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

typedef struct {
    char *id;
    char *intrebare;
    char *variante[MAX_VARIANTE];
    int   nr_variante;
    int   corect;                    /* index valid: 0 .. nr_variante-1 */
    char *explicatie;
    char *sectiune_teorie;
} IntrebareQuiz;

typedef enum { USOR, MEDIU, APROFUNDARE } Nivel;

typedef struct {
    Nivel nivel;
    char *enunt;
    char *indiciu;
    char *solutie;
    char *sectiune_teorie;
} Exercitiu;

typedef struct {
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
    IntrebareQuiz *intrebari;  int nr_intrebari;
    Exercitiu     *exercitii;  int nr_exercitii;
} Lectie;

typedef struct {
    char   *nume;
    Lectie *lectii;  int nr_lectii;
} Materie;

/* O listă de nume (materii sau lecții), întoarsă de storage. */
typedef struct {
    char **v;
    int nr, cap;
} ListaNume;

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
void lectie_elibereaza(Lectie *l);
void materie_elibereaza(Materie *m);
void lista_weak_spots_elibereaza(ListaWeakSpots *l);
void lista_nume_elibereaza(ListaNume *l);

/* Adaugă o copie a lui `nume` la listă. 0 = succes, -1 = eroare. */
int lista_nume_adauga(ListaNume *l, const char *nume);

#endif
