#include <stdio.h>
#include <string.h>

struct Araba
{
    char marka[30];
    int yil;
};

int main()
{
    struct Araba araba1 = {"bmw", 1212};
    // strcpy(araba1.marka, "bmw");
    // araba1.yil = 2012;

    struct Araba araba2;
    strcpy(araba2.marka, "fiat");
    araba2.yil = 2025;

    printf("%s\n%d", araba1.marka, araba1.yil);
    printf("\n\n%s\n%d", araba2.marka, araba2.yil);

    return 0;
}