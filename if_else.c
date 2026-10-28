#include <stdio.h>
int main()
{

    // Üçgen misin ? Hangi Üçgensin?

    int a, b, c;

    printf("Ucgeninizin kenarlarini girin : \n");
    printf("a:");
    scanf(" %d", &a);
    printf("b:");
    scanf(" %d", &b);
    printf("c:");
    scanf(" %d", &c);

    int buyuk, kucuk1, kucuk2;

    if (a > b && a > c)
    {
        buyuk = a;
        kucuk1 = b;
        kucuk2 = c;
    }
    else if (b > a && b > c)
    {
        buyuk = b;
        kucuk1 = a;
        kucuk2 = c;
    }
    else if (c > a && c > b)
    {
        buyuk = c;
        kucuk1 = a;
        kucuk2 = b;
    }
    if (a <= 0 || b <= 0 || c <= 0)
    {
        printf("Gecersiz Ucgen");
        return 0;
    }

    if (a + b <= c || a + c <= b || b + c <= a)
    {
        printf("Bundan ucgen olmaz");
        return 0;
    }

    if (a == b && b == c)
    {
        printf("Kenarlar : %d %d %d\n", a, b, c);
        printf("Ucgen Turu : Eskenar");
    }
    else if (a == b || a == c || b == c)
    {
        printf("Kenarlar : %d %d %d\n", a, b, c);
        printf("Ucgen Turu : ikizkenar");
    }
    else if (kucuk1 * kucuk1 + kucuk2 * kucuk2 == buyuk * buyuk)
    {
        printf("Kenarlar : %d %d %d\n", a, b, c);
        printf("Ucgen Turu : Dik Ucgen");
    }
    else
    {
        printf("Kenarlar : %d %d %d\n", a, b, c);
        printf("Ucgen Turu : Cesitkenar");
    }
    return 0;
}