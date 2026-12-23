/* tests/teste.h — un mini-sistem de teste, fără biblioteci externe. */
#ifndef TESTE_H
#define TESTE_H

#include <stdio.h>

extern int teste_rulate;
extern int teste_picate;

/* Dacă `conditie` e falsă, afișează fișierul, linia și condiția. */
#define VERIFICA(conditie)                                              \
    do {                                                                \
        teste_rulate++;                                                 \
        if (!(conditie)) {                                              \
            teste_picate++;                                             \
            printf("  PICAT  %s:%d  %s\n", __FILE__, __LINE__, #conditie); \
        }                                                               \
    } while (0)

void teste_models(void);
void teste_storage(void);
void teste_validator(void);
void teste_ai(void);
void teste_study(void);
void teste_weak(void);
void teste_export(void);

#endif
