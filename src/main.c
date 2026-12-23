/* src/main.c — meniul din terminal al aplicației Recall. */
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <stdlib.h>
#include "ai_import.h"
#include "export_web.h"
#include "json_validator.h"
#include "models.h"
#include "storage.h"
#include "study_engine.h"
#include "weak_spots.h"

#define MAX_LINIE 1024

/* Afișează `mesaj`, citește o linie de la tastatură în `buf` (fără '\n').
   Întoarce -1 la sfârșitul intrării (Ctrl+D). */
static int citeste_linie(const char *mesaj, char *buf, size_t n)
{
    printf("%s", mesaj);
    fflush(stdout);
    if (fgets(buf, (int)n, stdin) == NULL) return -1;
    /* tăiem Enter-ul și spațiile puse din greșeală la capete */
    size_t inceput = strspn(buf, " \t"), l = strlen(buf);
    while (l > inceput && isspace((unsigned char)buf[l - 1])) l--;
    memmove(buf, buf + inceput, l - inceput);
    buf[l - inceput] = '\0';
    return 0;
}

/* La fel, pentru calea unui fișier: merge și cu ghilimele, și trasă din Finder. */
static int citeste_cale(const char *mesaj, char *buf, size_t n)
{
    if (citeste_linie(mesaj, buf, n) != 0) return -1;
    cale_curata(buf, n);
    return 0;
}

static int confirma(const char *intrebare)
{
    char r[16];
    printf("%s (d/n) ", intrebare);
    if (citeste_linie("", r, sizeof r) != 0) return 0;
    return r[0] == 'd' || r[0] == 'D';
}

static void afiseaza_lista(const ListaTexte *l, const char *daca_e_goala)
{
    if (l->nr == 0) {
        printf("  %s\n", daca_e_goala);
        return;
    }
    for (int i = 0; i < l->nr; i++)
        printf("  %d. %s\n", i + 1, l->v[i]);
}

/* Citește un fișier .json și îl verifică. La succes, `materie` e plină
   (o eliberezi tu), iar textul fișierului e întors (îl eliberezi tu). */
static char *citeste_si_verifica(const char *cale, Materie *materie,
                                 char *eroare, size_t n)
{
    char *text = fisier_citeste(cale, eroare, n);
    if (text == NULL) return NULL;
    if (materie_din_json(text, materie, eroare, n) != 0) {
        free(text);
        return NULL;
    }
    return text;
}

static int numara_noduri(const NodArbore *nod)
{
    if (nod == NULL) return 0;
    int total = 1;
    for (int i = 0; i < nod->nr_copii; i++)
        total += numara_noduri(nod->copii[i]);
    return total;
}

static void afiseaza_rezumat(const Materie *m)
{
    printf("JSON valid. Materia: %s\n", m->nume);
    for (int i = 0; i < m->nr_lectii; i++) {
        const Lectie *l = &m->lectii[i];
        printf("  Lectia %d: %s\n", i + 1, l->titlu);
        printf("    noduri in arbore: %d\n", numara_noduri(l->radacina));
        int multiple = 0;
        for (int k = 0; k < l->nr_intrebari; k++)
            if (l->intrebari[k].nr_corecte > 1) multiple++;
        printf("    pasi de ordine:   %d\n", l->ordine_pasi.nr);
        printf("    intrebari quiz:   %d (din care %d cu mai multe raspunsuri)\n",
               l->nr_intrebari, multiple);
        printf("    exercitii:        %d\n", l->nr_exercitii);
        printf("    fisa de teorie:   %d sectiuni, %d retete rapide\n",
               l->fisa.nr_sectiuni, l->fisa.nr_retete);
    }
}

/* Un fișier are de obicei o singură lecție, dar formatul permite mai multe. */
static void arata_arborele(const Materie *m)
{
    for (int i = 0; i < m->nr_lectii; i++) {
        printf("\n");
        arbore_afiseaza(m->lectii[i].radacina, stdout);
    }
}

/* Trece în Weak Spots răspunsurile de la lecția cu numărul `nr`. */
static int noteaza_raspunsuri(ListaWeakSpots *ws, const char *materie, const char *lectie,
                              int nr, const RezultatQuiz *rez)
{
    time_t acum = time(NULL);
    for (int i = 0; i < rez->stiute.nr; i++)
        if (weak_spots_inregistreaza(ws, materie, lectie, nr, rez->stiute.v[i], 1, acum) != 0)
            return -1;
    for (int i = 0; i < rez->greseli.nr; i++)
        if (weak_spots_inregistreaza(ws, materie, lectie, nr, rez->greseli.v[i], 0, acum) != 0)
            return -1;
    if (rez->greseli.nr > 0)
        printf("Intrebari trecute in Weak Spots: %d. Revin maine (optiunea 14).\n",
               rez->greseli.nr);
    return 0;
}

static int fa_quiz(const Materie *m, const char *materie, const char *lectie,
                   ListaWeakSpots *ws, char *eroare, size_t n)
{
    for (int i = 0; i < m->nr_lectii; i++) {
        RezultatQuiz rez;
        printf("\nQuiz: %s\n", m->lectii[i].titlu);
        if (quiz_ruleaza(&m->lectii[i], 1, stdin, stdout, &rez) != 0) {
            snprintf(eroare, n, "memorie insuficienta");
            return -1;
        }
        int r = noteaza_raspunsuri(ws, materie, lectie, i, &rez);
        rezultat_quiz_elibereaza(&rez);
        if (r != 0) {
            snprintf(eroare, n, "memorie insuficienta");
            return -1;
        }
    }
    return weak_spots_salveaza(ws, FISIER_WEAK_SPOTS, eroare, n);
}

/* O lecție ștearsă sau înlocuită nu mai are aceleași întrebări: uităm greșelile
   ei vechi. `lectie` = NULL înseamnă toată materia. */
static int uita_greselile(ListaWeakSpots *ws, const char *materie, const char *lectie,
                          char *eroare, size_t n)
{
    int scoase = weak_spots_sterge(ws, materie, lectie);
    if (scoase == 0) return 0;
    printf("Am scos din Weak Spots greselile ei vechi (%d).\n", scoase);
    return weak_spots_salveaza(ws, FISIER_WEAK_SPOTS, eroare, n);
}

/* Șterge o lecție sau, cu `lectie` = NULL, toată materia. */
static int sterge(ListaWeakSpots *ws, const char *rad, const char *materie, const char *lectie,
                  char *eroare, size_t n)
{
    int r = lectie == NULL ? materie_sterge(rad, materie, eroare, n)
                           : lectie_sterge(rad, materie, lectie, eroare, n);
    if (r != 0) return -1;
    if (lectie == NULL) printf("Materia \"%s\" a fost stearsa.\n", materie);
    else printf("Lectia \"%s\" a fost stearsa.\n", lectie);
    return uita_greselile(ws, materie, lectie, eroare, n);
}

static int muta_greselile(ListaWeakSpots *ws, const char *materie, const char *lectie,
                          const char *nou, char *eroare, size_t n)
{
    if (weak_spots_redenumeste(ws, materie, lectie, nou) != 0) {
        snprintf(eroare, n, "memorie insuficienta");
        return -1;
    }
    return weak_spots_salveaza(ws, FISIER_WEAK_SPOTS, eroare, n);
}

/* Întâi ce are termen azi. Dacă nu e nimic, poți exersa oricum. */
static int repeta_greselile(ListaWeakSpots *ws, const char *rad, char *eroare, size_t n)
{
    time_t acum = time(NULL);
    int toate = 0;
    if (weak_spots_cate_de_repetat(ws, acum) == 0) {
        int raman = weak_spots_cate_nestapanite(ws);
        if (raman == 0) {
            printf("Nu ai greseli de repetat.\n");
            return 0;
        }
        printf("Nimic programat pentru azi. Ai %d care revin in zilele urmatoare "
               "(vezi datele cu 13).\n", raman);
        if (!confirma("Vrei sa le exersezi oricum acum?")) return 0;
        toate = 1;
    }
    if (weak_spots_repeta(ws, rad, toate, 1, acum, stdin, stdout) != 0) {
        snprintf(eroare, n, "memorie insuficienta");
        return -1;
    }
    if (toate) printf("Raspunsurile corecte de acum nu se numara: le verificam la data lor.\n");
    return weak_spots_salveaza(ws, FISIER_WEAK_SPOTS, eroare, n);
}

static void afiseaza_meniu(void)
{
    printf("\n=== Recall ===\n"
           "1. Listeaza materiile\n"
           "2. Creeaza o materie\n"
           "3. Redenumeste o materie\n"
           "4. Sterge o materie\n"
           "5. Listeaza lectiile unei materii\n"
           "6. Importa o lectie (.json) intr-o materie\n"
           "7. Redenumeste o lectie\n"
           "8. Sterge o lectie\n"
           "9. Verifica un fisier .json\n"
           "10. Importa automat cu AI (din notite .txt)\n"
           "11. Arata arborele unei lectii\n"
           "12. Fa quiz-ul unei lectii\n"
           "13. Vezi Weak Spots (greselile tale)\n"
           "14. Repeta greselile\n"
           "0. Iesire\n");
}

/* ./recall --export-web: pregătește datele pentru pagina din web/ și iese. */
static int exporta_pentru_web(const char *rad, const ListaWeakSpots *ws)
{
    char eroare[512];
    char *prompt = ai_prompt_manual(eroare, sizeof eroare);
    if (prompt == NULL)
        printf("Atentie: %s. Pagina nu va avea promptul pentru lectii noi.\n", eroare);

    /* Paginii îi spunem doar CĂ avem un AI, niciodată cheia. */
    ConfigAI cfg;
    char fara_ai[256];
    int am_ai = (ai_citeste_config(AI_CALE_ENV, &cfg, fara_ai, sizeof fara_ai) == 0);

    int cate = web_exporta(rad, ws, prompt, am_ai ? cfg.furnizor : NULL, FISIER_WEB,
                           stdout, eroare, sizeof eroare);
    ai_config_sterge(&cfg);
    free(prompt);
    if (cate < 0) {
        printf("Eroare: %s\n", eroare);
        return 1;
    }
    printf("Am pregatit datele pentru pagina web (lectii: %d) in %s.\n", cate, FISIER_WEB);
    return 0;
}

/* Copiază un fișier .json în materie, dacă trece verificarea. */
static int importa_json(const char *rad, const char *materie, const char *titlu,
                        const char *cale, char *eroare, size_t n)
{
    Materie m = {0};
    char *text = citeste_si_verifica(cale, &m, eroare, n);
    if (text == NULL) return -1;                 /* un fișier stricat nu ajunge pe disc */
    int r = lectie_salveaza(rad, materie, titlu, text, eroare, n);
    free(text);
    materie_elibereaza(&m);
    return r;
}

/* Adaugă o lecție dintr-un .json (`cu_ai` = 0) sau din notițe, cu AI (`cu_ai` = 1).
   Dacă materia nu există, o creează; dacă lecția nu iese, nu lasă o materie goală. */
static int adauga_lectie(const char *rad, const char *materie, const char *titlu,
                         const char *cale, int cu_ai, char *eroare, size_t n)
{
    int materie_noua = !materie_exista(rad, materie);
    if (materie_noua && materie_creeaza(rad, materie, eroare, n) != 0) return -1;

    int r = cu_ai ? ai_importa_lectie(AI_CALE_ENV, rad, materie, titlu, cale, eroare, n)
                  : importa_json(rad, materie, titlu, cale, eroare, n);
    if (r != 0 && materie_noua) {
        char altceva[256];
        materie_sterge(rad, materie, altceva, sizeof altceva);
    }
    if (r == 0) printf("Lectia \"%s\" e verificata si salvata in materia \"%s\"%s.\n",
                       titlu, materie, materie_noua ? " (materie noua)" : "");
    return r;
}

/* Comenzile date de pagină, prin server.py. 0 = reușit, -1 = eroare. */
static int comanda_din_pagina(ListaWeakSpots *ws, const char *rad, int argc, char **argv,
                              char *eroare, size_t n)
{
    if (strcmp(argv[1], "--export-web") == 0) return 0;     /* exportul îl face main */
    if (strcmp(argv[1], "--materie-noua") == 0)
        return materie_creeaza(rad, argv[2], eroare, n);
    if (strcmp(argv[1], "--sterge-materia") == 0)
        return sterge(ws, rad, argv[2], NULL, eroare, n);
    if (strcmp(argv[1], "--sterge-lectia") == 0)
        return sterge(ws, rad, argv[2], argv[3], eroare, n);

    /* --lectie-ai și --lectie-json: o lecție care există deja nu se înlocuiește */
    if (argc == 5 && lectie_exista(rad, argv[2], argv[3])) {
        snprintf(eroare, n, "exista deja o lectie \"%s\"; alege alt titlu", argv[3]);
        return -1;
    }
    return adauga_lectie(rad, argv[2], argv[3], argv[4],
                         strcmp(argv[1], "--lectie-ai") == 0, eroare, n);
}

/* Opțiunile din meniu după care pagina web trebuie adusă la zi. */
static int schimba_datele(long alegere)
{
    return (alegere >= 2 && alegere <= 8 && alegere != 5) || alegere == 10
        || alegere == 12 || alegere == 14;
}

int main(int argc, char **argv)
{
    const char *rad = DOSAR_MATERII;
    char eroare[512];
    char optiune[16], a[MAX_LINIE], b[MAX_LINIE], c[MAX_LINIE];

    int din_pagina = (argc == 2 && strcmp(argv[1], "--export-web") == 0)
                  || (argc == 3 && (strcmp(argv[1], "--materie-noua") == 0
                                    || strcmp(argv[1], "--sterge-materia") == 0))
                  || (argc == 4 && strcmp(argv[1], "--sterge-lectia") == 0)
                  || (argc == 5 && (strcmp(argv[1], "--lectie-ai") == 0
                                    || strcmp(argv[1], "--lectie-json") == 0));
    if (argc > 1 && !din_pagina) {
        printf("Folosire: ./recall\n"
               "          ./recall --export-web\n"
               "          ./recall --materie-noua <nume>\n"
               "          ./recall --lectie-ai <materie> <titlu> <notite.txt>\n"
               "          ./recall --lectie-json <materie> <titlu> <lectie.json>\n"
               "          ./recall --sterge-lectia <materie> <lectie>\n"
               "          ./recall --sterge-materia <materie>\n");
        return 1;
    }
    srand((unsigned)time(NULL));     /* altă ordine la quiz la fiecare pornire */
    if (argc == 1) printf("Recall v0.9 - recapitulare cu Weak Spots\n");
    if (storage_pregateste(rad, eroare, sizeof eroare) != 0) {
        printf("Eroare: %s\n", eroare);
        return 1;
    }

    ListaWeakSpots ws;
    if (weak_spots_citeste(&ws, FISIER_WEAK_SPOTS, eroare, sizeof eroare) != 0) {
        /* Nu continuăm: prima salvare ar scrie peste greșelile tale. */
        printf("Eroare: %s\nRepara fisierul sau muta-l in alta parte, apoi porneste din nou.\n",
               eroare);
        return 1;
    }
    if (din_pagina) {
        int r = comanda_din_pagina(&ws, rad, argc, argv, eroare, sizeof eroare);
        if (r != 0) printf("Eroare: %s\n", eroare);
        else r = exporta_pentru_web(rad, &ws);
        lista_weak_spots_elibereaza(&ws);
        return r == 0 ? 0 : 1;
    }

    int de_repetat = weak_spots_cate_de_repetat(&ws, time(NULL));
    if (de_repetat > 0)
        printf("Intrebari de repetat azi: %d (optiunea 14).\n", de_repetat);

    for (;;) {
        afiseaza_meniu();
        if (citeste_linie("Alege: ", optiune, sizeof optiune) != 0) break;

        int r = 0;          /* rezultatul operației: 0 = ok, -1 = eroare */
        ListaTexte lista = {0};

        char *capat;
        long alegere = strtol(optiune, &capat, 10);
        if (capat == optiune || *capat != '\0') alegere = -1;   /* nu e un număr */

        switch (alegere) {
        case 1:
            r = materii_listeaza(rad, &lista, eroare, sizeof eroare);
            if (r == 0) afiseaza_lista(&lista, "(nicio materie inca)");
            break;
        case 2:
            if (citeste_linie("Numele materiei: ", a, sizeof a) != 0) break;
            r = materie_creeaza(rad, a, eroare, sizeof eroare);
            if (r == 0) printf("Materia \"%s\" a fost creata.\n", a);
            break;
        case 3:
            if (citeste_linie("Materia de redenumit: ", a, sizeof a) != 0) break;
            if (citeste_linie("Numele nou: ", b, sizeof b) != 0) break;
            r = materie_redenumeste(rad, a, b, eroare, sizeof eroare);
            if (r == 0) r = muta_greselile(&ws, a, NULL, b, eroare, sizeof eroare);
            if (r == 0) printf("Gata.\n");
            break;
        case 4:
            if (citeste_linie("Materia de sters: ", a, sizeof a) != 0) break;
            if (!confirma("Sigur stergi materia si toate lectiile ei?")) break;
            r = sterge(&ws, rad, a, NULL, eroare, sizeof eroare);
            break;
        case 5:
            if (citeste_linie("Materia: ", a, sizeof a) != 0) break;
            r = lectii_listeaza(rad, a, &lista, eroare, sizeof eroare);
            if (r == 0) afiseaza_lista(&lista, "(nicio lectie inca)");
            break;
        case 6:
            if (citeste_linie("Materia: ", a, sizeof a) != 0) break;
            if (citeste_linie("Numele lectiei: ", b, sizeof b) != 0) break;
            if (citeste_cale("Fisierul .json (il poti trage aici din Finder): ",
                             c, sizeof c) != 0) break;
            r = adauga_lectie(rad, a, b, c, 0, eroare, sizeof eroare);
            if (r == 0) r = uita_greselile(&ws, a, b, eroare, sizeof eroare);
            break;
        case 7:
            if (citeste_linie("Materia: ", a, sizeof a) != 0) break;
            if (citeste_linie("Lectia de redenumit: ", b, sizeof b) != 0) break;
            if (citeste_linie("Numele nou: ", c, sizeof c) != 0) break;
            r = lectie_redenumeste(rad, a, b, c, eroare, sizeof eroare);
            if (r == 0) r = muta_greselile(&ws, a, b, c, eroare, sizeof eroare);
            if (r == 0) printf("Gata.\n");
            break;
        case 8:
            if (citeste_linie("Materia: ", a, sizeof a) != 0) break;
            if (citeste_linie("Lectia de sters: ", b, sizeof b) != 0) break;
            if (!confirma("Sigur stergi lectia?")) break;
            r = sterge(&ws, rad, a, b, eroare, sizeof eroare);
            break;
        case 9:
            if (citeste_cale("Fisierul .json (il poti trage aici din Finder): ",
                             c, sizeof c) != 0) break;
            {
                Materie m = {0};
                char *text = citeste_si_verifica(c, &m, eroare, sizeof eroare);
                if (text == NULL) {
                    r = -1;
                    break;
                }
                afiseaza_rezumat(&m);
                free(text);
                materie_elibereaza(&m);
            }
            break;
        case 10:
            if (citeste_linie("Materia: ", a, sizeof a) != 0) break;
            if (citeste_linie("Numele lectiei noi: ", b, sizeof b) != 0) break;
            if (citeste_cale("Notitele .txt (le poti trage aici din Finder): ",
                             c, sizeof c) != 0) break;
            r = adauga_lectie(rad, a, b, c, 1, eroare, sizeof eroare);
            if (r == 0) r = uita_greselile(&ws, a, b, eroare, sizeof eroare);
            break;
        case 11:
        case 12:
            if (citeste_linie("Materia: ", a, sizeof a) != 0) break;
            r = lectii_listeaza(rad, a, &lista, eroare, sizeof eroare);
            if (r != 0) break;
            afiseaza_lista(&lista, "(nicio lectie inca: adauga una cu 6 sau 10)");
            if (lista.nr == 0) break;
            if (citeste_linie("Lectia: ", b, sizeof b) != 0) break;
            {
                Materie m = {0};
                r = lectie_incarca(rad, a, b, &m, eroare, sizeof eroare);
                if (r == 0 && alegere == 11) arata_arborele(&m);
                if (r == 0 && alegere == 12)
                    r = fa_quiz(&m, a, b, &ws, eroare, sizeof eroare);
                materie_elibereaza(&m);
            }
            break;
        case 13:
            weak_spots_afiseaza(&ws, rad, time(NULL), stdout);
            break;
        case 14:
            r = repeta_greselile(&ws, rad, eroare, sizeof eroare);
            break;
        case 0:
            printf("La revedere!\n");
            lista_weak_spots_elibereaza(&ws);
            return 0;
        default:
            printf("Optiune necunoscuta.\n");
        }

        if (r != 0) printf("Eroare: %s\n", eroare);
        else if (schimba_datele(alegere)) exporta_pentru_web(rad, &ws);
        lista_texte_elibereaza(&lista);

        /* Fără pauză, meniul ar acoperi imediat rezultatul comenzii. */
        if (citeste_linie("\nApasa Enter ca sa revii la meniu... ", optiune,
                          sizeof optiune) != 0) break;
    }
    lista_weak_spots_elibereaza(&ws);
    return 0;
}
