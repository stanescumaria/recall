/* tests/test_main.c — rulează toate testele și afișează rezultatul. */
#include "teste.h"

int teste_rulate = 0;
int teste_picate = 0;

int main(void)
{
    printf("Teste models...\n");
    teste_models();
    printf("Teste storage...\n");
    teste_storage();
    printf("Teste validator JSON...\n");
    teste_validator();
    printf("Teste import AI (fara internet)...\n");
    teste_ai();
    printf("Teste arbore si quiz...\n");
    teste_study();
    printf("Teste Weak Spots...\n");
    teste_weak();
    printf("Teste export pentru pagina web...\n");
    teste_export();

    printf("\n%d verificari, %d picate\n", teste_rulate, teste_picate);
    return teste_picate == 0 ? 0 : 1;   /* 1 = make test raportează eșec */
}
