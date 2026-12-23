/* src/storage.c — materii și lecții pe disc.
 *
 * mkdir, opendir, stat și rmdir nu fac parte din C standard, ci din POSIX
 * (macOS și Linux le au). Linia de mai jos le face vizibile cu -std=c11.
 */
#define _POSIX_C_SOURCE 200809L

#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "storage.h"

#define EXTENSIE ".json"

/* ---------- ajutoare interne (static = vizibile doar în acest fișier) ---------- */

/* Construiește o cale „a/b” sau „a/b/c.json” în `cale`. -1 dacă nu încape. */
static int cale_materie(char *cale, const char *radacina, const char *materie,
                        char *eroare, size_t n)
{
    int r = snprintf(cale, MAX_CALE, "%s/%s", radacina, materie);
    if (r < 0 || r >= MAX_CALE) {
        snprintf(eroare, n, "calea este prea lunga");
        return -1;
    }
    return 0;
}

static int cale_lectie(char *cale, const char *radacina, const char *materie,
                       const char *lectie, char *eroare, size_t n)
{
    int r = snprintf(cale, MAX_CALE, "%s/%s/%s%s", radacina, materie, lectie, EXTENSIE);
    if (r < 0 || r >= MAX_CALE) {
        snprintf(eroare, n, "calea este prea lunga");
        return -1;
    }
    return 0;
}

static int este_dosar(const char *cale)
{
    struct stat st;
    return stat(cale, &st) == 0 && S_ISDIR(st.st_mode);
}

static int exista(const char *cale)
{
    struct stat st;
    return stat(cale, &st) == 0;
}

static int se_termina_cu(const char *s, const char *final)
{
    size_t ls = strlen(s), lf = strlen(final);
    return ls >= lf && strcmp(s + ls - lf, final) == 0;
}

static int compara_texte(const void *a, const void *b)
{
    return strcmp(*(char *const *)a, *(char *const *)b);
}

/* mkdir care nu se plânge dacă dosarul există deja. */
static int creeaza_dosar(const char *cale)
{
    if (mkdir(cale, 0755) == 0) return 0;
    return (errno == EEXIST && este_dosar(cale)) ? 0 : -1;
}

/* Verifică o materie: nume valid și dosarul ei există. Pune calea în `cale`. */
static int materie_existenta(char *cale, const char *radacina, const char *materie,
                             char *eroare, size_t n)
{
    if (nume_valid(materie, eroare, n) != 0) return -1;
    if (cale_materie(cale, radacina, materie, eroare, n) != 0) return -1;
    if (!este_dosar(cale)) {
        snprintf(eroare, n, "materia \"%s\" nu exista", materie);
        return -1;
    }
    return 0;
}

/* ---------- funcții publice ---------- */

int storage_pregateste(const char *radacina, char *eroare, size_t n)
{
    if (radacina == NULL || radacina[0] == '\0' || strlen(radacina) >= MAX_CALE) {
        snprintf(eroare, n, "dosar radacina invalid");
        return -1;
    }
    char cale[MAX_CALE];
    strcpy(cale, radacina);                /* încape: am verificat lungimea */

    /* Creăm pe rând fiecare nivel: „date”, apoi „date/materii”. */
    for (char *p = cale + 1; *p != '\0'; p++) {
        if (*p == '/') {
            *p = '\0';
            if (creeaza_dosar(cale) != 0) {
                snprintf(eroare, n, "nu pot crea dosarul \"%s\"", cale);
                return -1;
            }
            *p = '/';
        }
    }
    if (creeaza_dosar(cale) != 0) {
        snprintf(eroare, n, "nu pot crea dosarul \"%s\"", cale);
        return -1;
    }
    return 0;
}

int nume_valid(const char *nume, char *eroare, size_t n)
{
    if (nume == NULL || nume[0] == '\0') {
        snprintf(eroare, n, "numele nu poate fi gol");
        return -1;
    }
    if (strlen(nume) >= MAX_NUME) {
        snprintf(eroare, n, "numele are peste %d caractere", MAX_NUME - 1);
        return -1;
    }
    if (nume[0] == '.') {
        snprintf(eroare, n, "numele nu poate incepe cu '.'");
        return -1;
    }
    for (const unsigned char *p = (const unsigned char *)nume; *p != '\0'; p++) {
        if (*p == '/' || *p == '\\' || *p < 32) {
            snprintf(eroare, n, "numele nu poate contine %s",
                     *p < 32 ? "Enter sau Tab" : "/ sau \\");
            return -1;
        }
    }
    return 0;
}

int materie_exista(const char *radacina, const char *nume)
{
    char cale[MAX_CALE], eroare[256];
    return materie_existenta(cale, radacina, nume, eroare, sizeof eroare) == 0;
}

int materie_creeaza(const char *radacina, const char *nume, char *eroare, size_t n)
{
    char cale[MAX_CALE];
    if (nume_valid(nume, eroare, n) != 0) return -1;
    if (cale_materie(cale, radacina, nume, eroare, n) != 0) return -1;

    if (exista(cale)) {
        snprintf(eroare, n, "materia \"%s\" exista deja", nume);
        return -1;
    }
    if (mkdir(cale, 0755) != 0) {
        snprintf(eroare, n, "nu pot crea materia \"%s\"", nume);
        return -1;
    }
    return 0;
}

int materie_redenumeste(const char *radacina, const char *vechi, const char *nou,
                        char *eroare, size_t n)
{
    char cale_veche[MAX_CALE], cale_noua[MAX_CALE];
    if (materie_existenta(cale_veche, radacina, vechi, eroare, n) != 0) return -1;
    if (nume_valid(nou, eroare, n) != 0) return -1;
    if (cale_materie(cale_noua, radacina, nou, eroare, n) != 0) return -1;

    if (exista(cale_noua)) {
        snprintf(eroare, n, "materia \"%s\" exista deja", nou);
        return -1;
    }
    if (rename(cale_veche, cale_noua) != 0) {
        snprintf(eroare, n, "nu pot redenumi materia \"%s\"", vechi);
        return -1;
    }
    return 0;
}

int materie_sterge(const char *radacina, const char *nume, char *eroare, size_t n)
{
    char cale[MAX_CALE];
    if (materie_existenta(cale, radacina, nume, eroare, n) != 0) return -1;

    /* Întâi ștergem lecțiile din dosar, apoi dosarul gol. */
    ListaTexte lectii = {0};
    if (lectii_listeaza(radacina, nume, &lectii, eroare, n) != 0) return -1;

    int rezultat = 0;
    for (int i = 0; i < lectii.nr && rezultat == 0; i++)
        rezultat = lectie_sterge(radacina, nume, lectii.v[i], eroare, n);
    lista_texte_elibereaza(&lectii);
    if (rezultat != 0) return -1;

    /* Finder lasă un .DS_Store în orice dosar deschis, iar rmdir vrea un dosar gol. */
    char ascuns[MAX_CALE + 16];
    snprintf(ascuns, sizeof ascuns, "%s/.DS_Store", cale);
    remove(ascuns);

    if (rmdir(cale) != 0) {
        snprintf(eroare, n, "nu pot sterge materia \"%s\" (mai are alte fisiere?)", nume);
        return -1;
    }
    return 0;
}

/* Citește intrările dintr-un dosar. `doar_dosare` = 1 pentru materii,
   0 pentru lecții (fișiere .json, cărora le tăiem extensia). */
static int listeaza(const char *cale, int doar_dosare, ListaTexte *rez,
                    char *eroare, size_t n)
{
    DIR *d = opendir(cale);
    if (d == NULL) {
        snprintf(eroare, n, "nu pot deschide dosarul \"%s\"", cale);
        return -1;
    }

    struct dirent *intrare;
    while ((intrare = readdir(d)) != NULL) {
        const char *nume = intrare->d_name;
        if (nume[0] == '.') continue;      /* sărim peste ., .. și fișiere ascunse */

        char complet[MAX_CALE];
        int r = snprintf(complet, sizeof complet, "%s/%s", cale, nume);
        if (r < 0 || r >= (int)sizeof complet) continue;

        if (doar_dosare) {
            if (!este_dosar(complet)) continue;
            if (lista_texte_adauga(rez, nume) != 0) goto fara_memorie;
        } else {
            if (este_dosar(complet) || !se_termina_cu(nume, EXTENSIE)) continue;
            char fara_ext[MAX_CALE];
            size_t lung = strlen(nume) - strlen(EXTENSIE);
            memcpy(fara_ext, nume, lung);
            fara_ext[lung] = '\0';
            if (lista_texte_adauga(rez, fara_ext) != 0) goto fara_memorie;
        }
    }
    closedir(d);
    if (rez->nr > 1)                       /* qsort nu acceptă un vector NULL */
        qsort(rez->v, (size_t)rez->nr, sizeof *rez->v, compara_texte);
    return 0;

fara_memorie:
    closedir(d);
    lista_texte_elibereaza(rez);
    snprintf(eroare, n, "memorie insuficienta");
    return -1;
}

int materii_listeaza(const char *radacina, ListaTexte *rez, char *eroare, size_t n)
{
    if (rez == NULL) return -1;
    lista_texte_elibereaza(rez);
    return listeaza(radacina, 1, rez, eroare, n);
}

int lectii_listeaza(const char *radacina, const char *materie, ListaTexte *rez,
                    char *eroare, size_t n)
{
    char cale[MAX_CALE];
    if (rez == NULL) return -1;
    lista_texte_elibereaza(rez);
    if (materie_existenta(cale, radacina, materie, eroare, n) != 0) return -1;
    return listeaza(cale, 0, rez, eroare, n);
}

int lectie_exista(const char *radacina, const char *materie, const char *lectie)
{
    char cale[MAX_CALE], eroare[256];
    return materie_existenta(cale, radacina, materie, eroare, sizeof eroare) == 0
        && nume_valid(lectie, eroare, sizeof eroare) == 0
        && cale_lectie(cale, radacina, materie, lectie, eroare, sizeof eroare) == 0
        && exista(cale);
}

int lectie_salveaza(const char *radacina, const char *materie, const char *lectie,
                    const char *continut, char *eroare, size_t n)
{
    char cale[MAX_CALE];
    if (materie_existenta(cale, radacina, materie, eroare, n) != 0) return -1;
    if (nume_valid(lectie, eroare, n) != 0) return -1;
    if (cale_lectie(cale, radacina, materie, lectie, eroare, n) != 0) return -1;
    if (continut == NULL || continut[0] == '\0') {
        snprintf(eroare, n, "lectia \"%s\" nu are continut", lectie);
        return -1;
    }

    FILE *f = fopen(cale, "wb");
    if (f == NULL) {
        snprintf(eroare, n, "nu pot scrie fisierul \"%s\"", cale);
        return -1;
    }
    size_t lung = strlen(continut);
    size_t scris = fwrite(continut, 1, lung, f);
    if (fclose(f) != 0 || scris != lung) {
        snprintf(eroare, n, "scrierea fisierului \"%s\" a esuat", cale);
        return -1;
    }
    return 0;
}

int lectie_importa(const char *radacina, const char *materie, const char *lectie,
                   const char *cale_sursa, char *eroare, size_t n)
{
    char *continut = fisier_citeste(cale_sursa, eroare, n);
    if (continut == NULL) return -1;
    int r = lectie_salveaza(radacina, materie, lectie, continut, eroare, n);
    free(continut);
    return r;
}

int lectie_redenumeste(const char *radacina, const char *materie,
                       const char *vechi, const char *nou, char *eroare, size_t n)
{
    char cale_veche[MAX_CALE], cale_noua[MAX_CALE];
    if (materie_existenta(cale_veche, radacina, materie, eroare, n) != 0) return -1;
    if (nume_valid(vechi, eroare, n) != 0 || nume_valid(nou, eroare, n) != 0) return -1;
    if (cale_lectie(cale_veche, radacina, materie, vechi, eroare, n) != 0) return -1;
    if (cale_lectie(cale_noua, radacina, materie, nou, eroare, n) != 0) return -1;

    if (!exista(cale_veche)) {
        snprintf(eroare, n, "lectia \"%s\" nu exista", vechi);
        return -1;
    }
    if (exista(cale_noua)) {
        snprintf(eroare, n, "lectia \"%s\" exista deja", nou);
        return -1;
    }
    if (rename(cale_veche, cale_noua) != 0) {
        snprintf(eroare, n, "nu pot redenumi lectia \"%s\"", vechi);
        return -1;
    }
    return 0;
}

int lectie_sterge(const char *radacina, const char *materie, const char *lectie,
                  char *eroare, size_t n)
{
    char cale[MAX_CALE];
    if (materie_existenta(cale, radacina, materie, eroare, n) != 0) return -1;
    if (nume_valid(lectie, eroare, n) != 0) return -1;
    if (cale_lectie(cale, radacina, materie, lectie, eroare, n) != 0) return -1;

    if (remove(cale) != 0) {
        snprintf(eroare, n, "lectia \"%s\" nu exista", lectie);
        return -1;
    }
    return 0;
}

char *lectie_citeste(const char *radacina, const char *materie, const char *lectie,
                     char *eroare, size_t n)
{
    char cale[MAX_CALE];
    if (materie_existenta(cale, radacina, materie, eroare, n) != 0) return NULL;
    if (nume_valid(lectie, eroare, n) != 0) return NULL;
    if (cale_lectie(cale, radacina, materie, lectie, eroare, n) != 0) return NULL;
    return fisier_citeste(cale, eroare, n);
}

void cale_curata(char *cale, size_t n)
{
    /* spațiile de la capete */
    size_t inceput = strspn(cale, " \t"), l = strlen(cale);
    while (l > inceput && (cale[l - 1] == ' ' || cale[l - 1] == '\t')
           && !(l - 1 > inceput && cale[l - 2] == '\\')) l--;
    l -= inceput;
    memmove(cale, cale + inceput, l);
    cale[l] = '\0';

    if (l >= 2 && (cale[0] == '\'' || cale[0] == '"') && cale[l - 1] == cale[0]) {
        memmove(cale, cale + 1, l - 2);            /* 'cale' sau "cale" */
        cale[l - 2] = '\0';
    } else {
        char *scriu = cale;                        /* „\ ” devine spațiu */
        for (const char *p = cale; *p != '\0'; p++) {
            if (*p == '\\' && p[1] != '\0') p++;
            *scriu++ = *p;
        }
        *scriu = '\0';
    }

    const char *acasa = getenv("HOME");
    if (cale[0] == '~' && cale[1] == '/' && acasa != NULL) {
        size_t la = strlen(acasa), lc = strlen(cale + 1);
        if (la + lc + 1 <= n) {
            memmove(cale + la, cale + 1, lc + 1);
            memcpy(cale, acasa, la);
        }
    }
}

char *fisier_citeste(const char *cale, char *eroare, size_t n)
{
    if (cale == NULL || cale[0] == '\0') {
        snprintf(eroare, n, "nu ai dat un fisier");
        return NULL;
    }
    if (este_dosar(cale)) {
        snprintf(eroare, n, "\"%s\" este un dosar, nu un fisier", cale);
        return NULL;
    }
    FILE *f = fopen(cale, "rb");
    if (f == NULL) {
        snprintf(eroare, n, "fisierul \"%s\" nu exista sau nu poate fi deschis", cale);
        return NULL;
    }

    /* Aflăm mărimea: mergem la final și citim poziția. */
    long marime = -1;
    if (fseek(f, 0, SEEK_END) == 0) marime = ftell(f);
    if (marime < 0 || fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        snprintf(eroare, n, "nu pot citi fisierul \"%s\"", cale);
        return NULL;
    }
    if (marime == 0) {
        fclose(f);
        snprintf(eroare, n, "fisierul \"%s\" este gol", cale);
        return NULL;
    }
    if (marime > MAX_FISIER) {
        fclose(f);
        snprintf(eroare, n, "fisierul \"%s\" e mai mare de 1 MB", cale);
        return NULL;
    }

    char *text = malloc((size_t)marime + 1);
    if (text == NULL) {
        fclose(f);
        snprintf(eroare, n, "memorie insuficienta");
        return NULL;
    }
    size_t citit = fread(text, 1, (size_t)marime, f);
    fclose(f);
    if (citit != (size_t)marime) {
        free(text);
        snprintf(eroare, n, "nu pot citi fisierul \"%s\"", cale);
        return NULL;
    }
    text[marime] = '\0';
    return text;
}

int fisier_scrie(const char *cale, const char *text, char *eroare, size_t n)
{
    char temporar[MAX_CALE];
    int lung = snprintf(temporar, sizeof temporar, "%s.tmp", cale);
    FILE *f = (lung > 0 && lung < (int)sizeof temporar) ? fopen(temporar, "wb") : NULL;
    int ok = 0;
    if (f != NULL) {
        ok = (fputs(text, f) != EOF);
        if (fclose(f) != 0) ok = 0;
        if (ok) ok = (rename(temporar, cale) == 0);
        if (!ok) remove(temporar);
    }
    if (!ok) snprintf(eroare, n, "nu pot scrie fisierul \"%s\"", cale);
    return ok ? 0 : -1;
}
