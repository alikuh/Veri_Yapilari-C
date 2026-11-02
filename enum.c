#include <stdio.h>
#include <string.h>

enum aylar
{
    Ocak = 1,
    Subat = 2,
    Mart = 3,
    Nisan = 4,
    Mayis = 5,
    Haziran = 6,
    Temmuz = 7,
    Agustos = 8,
    Eylul = 9,
    Ekim = 10,
    Kasım = 11,
    Aralik = 12
};

int main()
{
    enum aylar buAy;
    buAy = Agustos;

    if (buAy >= 5 && buAy < 8)
    {
        printf("Yaz Tatili");
    }
    else
    {
        printf("Okul Donemi");
    }

    return 0;
}