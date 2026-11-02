#include <stdio.h>
int main()
{
    // Bir sayı istiycez
    // 1- Sayı pozitif olmalı eğer sayi<=0 olursa tekrar sayi istenecek
    // 2- Basamak Sayısı bulunacak
    // 3- Sayı Tersine Çevrilecek
    // 4- Palindrom mu kontrol edilecek
    int sayi;
    do
    {
        printf("Pozitif Bir Sayi Girin : ");
        scanf("%d", &sayi);
    } while (sayi <= 0);

    int orijinal = sayi;
    int basamak_sayisi = 0, toplam = 0, ters = 0;

    while (sayi > 0)
    {
        int rakam = sayi % 10;
        basamak_sayisi++;
        toplam += rakam;
        ters = ters * 10 + rakam;
        sayi /= 10;
    }

    printf("Basamak sayisi: %d\n", basamak_sayisi);
    printf("Rakamlar toplami: %d\n", toplam);
    printf("Tersi: %d\n", ters);

    if (orijinal == ters)
        printf("Palindrom.\n");
    else
        printf("Palindrom degil.\n");

    return 0;
}