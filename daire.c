#include <stdio.h>
int main()
{
    // Dairenin Çevresi ve Alanı
    int yaricap;
    float pi = 3;
    float daire_cevresi;
    float daire_alani;

    printf("Dairenin Yari capini gir : ");
    scanf("%d", &yaricap);
    daire_alani = pi * yaricap * yaricap;
    daire_cevresi = 2 * pi * yaricap;
    printf("Dairenin yaricapi %d \n Alani : %f \n Cevresi : %f", yaricap, daire_alani, daire_cevresi);

    return 0;
}