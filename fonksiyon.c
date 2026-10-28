#include <stdio.h>
#include <stdbool.h>

int notGecerliMi(int not)
{
    if (not >= 0 && not <= 100)
    {
        return 1;
    }
    else
    {
        return 0;
    }
}

float ortalamaHesapla(int vize, int final)
{
    float ortalama;
    ortalama = vize * 0.4 + final * 0.6;
    return ortalama;
}

char HarfNotu(float ortalama)
{
    char Harf;
    if (ortalama >= 85)
    {
        Harf = 'A';
    }
    else if (ortalama >= 70)
    {
        Harf = 'B';
    }
    else if (ortalama >= 55)
    {
        Harf = 'C';
    }
    else if (ortalama >= 45)
    {
        Harf = 'D';
    }
    else
    {
        Harf = 'F';
    }
    return Harf;
}

bool GectiMi(int final, float ortalama)
{
    return final >= 50 && ortalama >= 45;
}

int main()
{
    int vize, final;
    float ortalama;
    char Harf;
    bool veri;
    printf("Vize ve Final Notunu gir :\n");
    printf("Vize: ");
    scanf("%d", &vize);
    printf("Final: ");
    scanf("%d", &final);

    if (notGecerliMi(vize) == 0 || notGecerliMi(final) == 0)
    {
        printf("Notlar Gecersiz...");
        return 0;
    }
    ortalama = ortalamaHesapla(vize, final);
    Harf = HarfNotu(ortalama);
    const char *Durum;

    if (GectiMi(final, ortalama))
        Durum = "Gecti";
    else
        Durum = "Kaldi";

    printf("Vize : %d \n Final : %d \n Ortalama : %f \n Harf Notu : %c \n Durum : %s", vize, final, ortalama, Harf, Durum);

    return 0;
}