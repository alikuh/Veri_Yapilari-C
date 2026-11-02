/*
 * akil.c - Akil Okuyucu
 *
 * Aklindan bir hayvan tut; program evet/hayir sorulariyla tahmin eder.
 * Yanilirsa senden ogrenir ve ogrendigini unutmaz.
 * Derle:  gcc -Wall -O2 akil.c -o akil.exe
 * Calistir: .\akil.exe
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif
#endif

#define MAKS_SATIR 256

/* ---------- Terminal ---------- */

void terminalHazirla()
{
#ifdef _WIN32
    HANDLE cikis = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mod;
    if (GetConsoleMode(cikis, &mod))
    {
        SetConsoleMode(cikis, mod | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    }
    SetConsoleOutputCP(CP_UTF8);
#endif
    setvbuf(stdout, NULL, _IOFBF, 1 << 16);
}

/* Satir sonu ve bastaki/sondaki bosluklari at */
void kirp(char *s)
{
    int n = (int)strlen(s);
    while (n > 0 && (s[n - 1] == '\n' || s[n - 1] == '\r' || s[n - 1] == ' ' || s[n - 1] == '\t'))
        s[--n] = '\0';
    int bas = 0;
    while (s[bas] == ' ' || s[bas] == '\t')
        bas++;
    if (bas > 0)
        memmove(s, s + bas, n - bas + 1);
}

/* Bir satir oku, UTF-8 olarak dondur. Giris bittiyse 0 doner.
   Windows konsolunda fgets Turkce harfleri bozabildigi icin ReadConsoleW kullanilir. */
int satirOku(char *tampon, int boyut)
{
    fflush(stdout);
#ifdef _WIN32
    HANDLE giris = GetStdHandle(STD_INPUT_HANDLE);
    DWORD mod;
    if (GetConsoleMode(giris, &mod))
    {
        wchar_t genis[512];
        DWORD okunan = 0;
        if (!ReadConsoleW(giris, genis, 511, &okunan, NULL) || okunan == 0 || genis[0] == 0x1A)
            return 0; /* 0x1A: Ctrl+Z */
        int n = WideCharToMultiByte(CP_UTF8, 0, genis, (int)okunan, tampon, boyut - 1, NULL, NULL);
        tampon[n] = '\0';
        kirp(tampon);
        return 1;
    }
#endif
    if (fgets(tampon, boyut, stdin) == NULL)
        return 0;
    if (strchr(tampon, '\n') == NULL)
    {
        int c; /* sigmayan kismi at ki sonraki soruya cevap sanilmasin */
        while ((c = getchar()) != '\n' && c != EOF)
            ;
    }
    kirp(tampon);
    return 1;
}

/* ---------- Karar agaci ----------
 * Ic dugum bir sorudur, yaprak bir hayvandir.
 * Her soru dugumunun iki cocugu vardir: evet ve hayir.
 */

typedef struct Dugum
{
    char *metin;
    struct Dugum *evet, *hayir;
} Dugum;

Dugum *dugumOlustur(const char *metin, Dugum *evet, Dugum *hayir)
{
    Dugum *d = malloc(sizeof(Dugum));
    d->metin = malloc(strlen(metin) + 1);
    strcpy(d->metin, metin);
    d->evet = evet;
    d->hayir = hayir;
    return d;
}

int yaprakMi(Dugum *d)
{
    return d->evet == NULL;
}

/* Postorder: once cocuklari, sonra kendisini serbest birak */
void agacSil(Dugum *d)
{
    if (d == NULL)
        return;
    agacSil(d->evet);
    agacSil(d->hayir);
    free(d->metin);
    free(d);
}

/* ---------- Agacin okunmasi: preorder ----------
 * Her satir "S|soru" ya da "C|cevap". Bir soruyu once evet dali, sonra hayir
 * dali izler. Yapraklar ayrica isaretli oldugu icin bu sira agaci tam belirler.
 */

const char *baslangicBilgisi[] = {
    "S|Suda mı yaşar?",
    "S|Memeli mi?",
    "C|Yunus",
    "S|Kıskaçları var mı?",
    "C|Yengeç",
    "C|Hamsi",
    "S|Uçabilir mi?",
    "S|Geceleri mi avlanır?",
    "C|Baykuş",
    "S|Bal yapar mı?",
    "C|Arı",
    "C|Serçe",
    "S|Evcil hayvan mı?",
    "S|Havlar mı?",
    "C|Köpek",
    "S|Miyavlar mı?",
    "C|Kedi",
    "C|Koyun",
    "S|Et yer mi?",
    "S|Çizgili mi?",
    "C|Kaplan",
    "C|Aslan",
    "S|Hortumu var mı?",
    "C|Fil",
    "C|Zürafa",
    NULL,
};

/* Satirlar ya hazir diziden ya da dosyadan gelir; okuyucu farki bilmez */
typedef struct
{
    const char **dizi;
    int sira;
    FILE *dosya;
} Kaynak;

int sonrakiSatir(Kaynak *k, char *tampon, int boyut)
{
    if (k->dizi != NULL)
    {
        if (k->dizi[k->sira] == NULL)
            return 0;
        snprintf(tampon, boyut, "%s", k->dizi[k->sira++]);
        return 1;
    }
    if (fgets(tampon, boyut, k->dosya) == NULL)
        return 0;
    kirp(tampon);
    return 1;
}

/* Bozuk ya da eksik veride NULL doner */
Dugum *agacOku(Kaynak *k)
{
    char satir[MAKS_SATIR + 8];
    if (!sonrakiSatir(k, satir, sizeof(satir)))
        return NULL;
    if (strlen(satir) < 3 || satir[1] != '|')
        return NULL;

    if (satir[0] == 'C')
        return dugumOlustur(satir + 2, NULL, NULL);
    if (satir[0] != 'S')
        return NULL;

    Dugum *evet = agacOku(k);
    if (evet == NULL)
        return NULL;
    Dugum *hayir = agacOku(k);
    if (hayir == NULL)
    {
        agacSil(evet);
        return NULL;
    }
    return dugumOlustur(satir + 2, evet, hayir);
}

int yaprakSay(Dugum *d)
{
    if (yaprakMi(d))
        return 1;
    return yaprakSay(d->evet) + yaprakSay(d->hayir);
}

int main()
{
    terminalHazirla();
    printf("\x1b[1;97mAkıl Okuyucu\x1b[0m\n\n");

    Kaynak kaynak = {baslangicBilgisi, 0, NULL};
    Dugum *kok = agacOku(&kaynak);
    printf("%d hayvan biliyorum.\n", yaprakSay(kok));

    agacSil(kok);
    fflush(stdout);
    return 0;
}
