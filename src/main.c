/* src/main.c — meniul din terminal al aplicației Recall. */
#include <stdio.h>
#include <string.h>
#include "models.h"
#include "storage.h"

#define MAX_LINIE 1024

/* Afișează `mesaj`, citește o linie de la tastatură în `buf` (fără '\n').
   Întoarce -1 la sfârșitul intrării (Ctrl+D). */
static int citeste_linie(const char *mesaj, char *buf, size_t n)
{
    printf("%s", mesaj);
    fflush(stdout);
    if (fgets(buf, (int)n, stdin) == NULL) return -1;
    buf[strcspn(buf, "\n")] = '\0';         /* tăiem Enter-ul de la final */
    return 0;
}

static int confirma(const char *intrebare)
{
    char r[16];
    printf("%s (d/n) ", intrebare);
    if (citeste_linie("", r, sizeof r) != 0) return 0;
    return r[0] == 'd' || r[0] == 'D';
}

static void afiseaza_lista(const ListaNume *l, const char *daca_e_goala)
{
    if (l->nr == 0) {
        printf("  %s\n", daca_e_goala);
        return;
    }
    for (int i = 0; i < l->nr; i++)
        printf("  %d. %s\n", i + 1, l->v[i]);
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
           "0. Iesire\n");
}

int main(void)
{
    const char *rad = DOSAR_MATERII;
    char eroare[256];
    char optiune[16], a[MAX_LINIE], b[MAX_LINIE], c[MAX_LINIE];

    printf("Recall v0.2 - recapitulare cu Weak Spots\n");
    if (storage_pregateste(rad, eroare, sizeof eroare) != 0) {
        printf("Eroare: %s\n", eroare);
        return 1;
    }

    for (;;) {
        afiseaza_meniu();
        if (citeste_linie("Alege: ", optiune, sizeof optiune) != 0) break;

        int r = 0;          /* rezultatul operației: 0 = ok, -1 = eroare */
        ListaNume lista = {0};

        switch (optiune[0]) {
        case '1':
            r = materii_listeaza(rad, &lista, eroare, sizeof eroare);
            if (r == 0) afiseaza_lista(&lista, "(nicio materie inca)");
            break;
        case '2':
            if (citeste_linie("Numele materiei: ", a, sizeof a) != 0) break;
            r = materie_creeaza(rad, a, eroare, sizeof eroare);
            if (r == 0) printf("Materia \"%s\" a fost creata.\n", a);
            break;
        case '3':
            if (citeste_linie("Materia de redenumit: ", a, sizeof a) != 0) break;
            if (citeste_linie("Numele nou: ", b, sizeof b) != 0) break;
            r = materie_redenumeste(rad, a, b, eroare, sizeof eroare);
            if (r == 0) printf("Gata.\n");
            break;
        case '4':
            if (citeste_linie("Materia de sters: ", a, sizeof a) != 0) break;
            if (!confirma("Sigur stergi materia si toate lectiile ei?")) break;
            r = materie_sterge(rad, a, eroare, sizeof eroare);
            if (r == 0) printf("Materia \"%s\" a fost stearsa.\n", a);
            break;
        case '5':
            if (citeste_linie("Materia: ", a, sizeof a) != 0) break;
            r = lectii_listeaza(rad, a, &lista, eroare, sizeof eroare);
            if (r == 0) afiseaza_lista(&lista, "(nicio lectie inca)");
            break;
        case '6':
            if (citeste_linie("Materia: ", a, sizeof a) != 0) break;
            if (citeste_linie("Numele lectiei: ", b, sizeof b) != 0) break;
            if (citeste_linie("Calea fisierului .json (ex. date/demo_lectie.json): ",
                              c, sizeof c) != 0) break;
            r = lectie_importa(rad, a, b, c, eroare, sizeof eroare);
            if (r == 0) printf("Lectia \"%s\" a fost importata.\n", b);
            break;
        case '7':
            if (citeste_linie("Materia: ", a, sizeof a) != 0) break;
            if (citeste_linie("Lectia de redenumit: ", b, sizeof b) != 0) break;
            if (citeste_linie("Numele nou: ", c, sizeof c) != 0) break;
            r = lectie_redenumeste(rad, a, b, c, eroare, sizeof eroare);
            if (r == 0) printf("Gata.\n");
            break;
        case '8':
            if (citeste_linie("Materia: ", a, sizeof a) != 0) break;
            if (citeste_linie("Lectia de sters: ", b, sizeof b) != 0) break;
            if (!confirma("Sigur stergi lectia?")) break;
            r = lectie_sterge(rad, a, b, eroare, sizeof eroare);
            if (r == 0) printf("Lectia \"%s\" a fost stearsa.\n", b);
            break;
        case '0':
            printf("La revedere!\n");
            return 0;
        default:
            printf("Optiune necunoscuta.\n");
        }

        if (r != 0) printf("Eroare: %s\n", eroare);
        lista_nume_elibereaza(&lista);
    }
    return 0;
}
