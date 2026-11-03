/*
 * avl.c - Dengeli Agac
 *
 * Sirali sayilar normal ikili arama agacini bagli listeye cevirir. AVL agaci
 * her eklemede kendini dondurerek dengeler. Ikisi gozunun onunde yarisir.
 * Derle:  gcc -Wall -O2 avl.c -o avl.exe
 * Calistir: .\avl.exe
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif
#define bekle(ms) Sleep(ms)
#else
#include <unistd.h>
#define bekle(ms) usleep((ms) * 1000)
#endif

int animasyon = 1; /* cikti dosyaya ya da boruya gidiyorsa ekran temizlenmez, beklenmez */

/* ---------- Terminal ---------- */

void terminalHazirla()
{
#ifdef _WIN32
    HANDLE cikis = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mod;
    if (GetConsoleMode(cikis, &mod))
        SetConsoleMode(cikis, mod | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    else
        animasyon = 0;
    SetConsoleOutputCP(CP_UTF8);
#else
    animasyon = isatty(STDOUT_FILENO);
#endif
    setvbuf(stdout, NULL, _IOFBF, 1 << 16);
}

void duraklat(int ms)
{
    fflush(stdout);
    if (animasyon)
        bekle(ms);
}

void ekraniTemizle()
{
    if (animasyon)
        printf("\x1b[2J\x1b[H");
    else
        printf("\n");
}

/* ---------- Dugum ---------- */

typedef struct Dugum
{
    int deger;
    int yukseklik; /* yaprak 1, bos agac 0 */
    struct Dugum *sol, *sag;
} Dugum;

Dugum *dugumOlustur(int deger)
{
    Dugum *d = malloc(sizeof(Dugum));
    d->deger = deger;
    d->yukseklik = 1;
    d->sol = d->sag = NULL;
    return d;
}

int yukseklik(Dugum *d)
{
    return d == NULL ? 0 : d->yukseklik;
}

void yukseklikGuncelle(Dugum *d)
{
    int sol = yukseklik(d->sol), sag = yukseklik(d->sag);
    d->yukseklik = 1 + (sol > sag ? sol : sag);
}

/* Denge faktoru: sol yukseklik - sag yukseklik. AVL'de hep -1, 0 ya da 1 */
int denge(Dugum *d)
{
    return d == NULL ? 0 : yukseklik(d->sol) - yukseklik(d->sag);
}

/* ---------- Dondurmeler ----------
 *
 *   Saga dondurme:        y              x
 *                        / \            / \
 *                       x   C   ->     A   y
 *                      / \                / \
 *                     A   B              B   C
 *
 * Siralama (A < x < B < y < C) degismez, sadece yukseklik dengelenir.
 */

Dugum *sagaDondur(Dugum *y)
{
    Dugum *x = y->sol;
    y->sol = x->sag;
    x->sag = y;
    yukseklikGuncelle(y);
    yukseklikGuncelle(x);
    return x;
}

Dugum *solaDondur(Dugum *x)
{
    Dugum *y = x->sag;
    x->sag = y->sol;
    y->sol = x;
    yukseklikGuncelle(x);
    yukseklikGuncelle(y);
    return y;
}

/* ---------- Agac ---------- */

#define MAKS_DERINLIK 64 /* AVL yuksekligi 1.44 log2(n)'i gecmez: 64, 2^40 dugume yeter */

enum
{
    DONME_LL,
    DONME_RR,
    DONME_LR,
    DONME_RL
};

typedef struct
{
    Dugum *kok;
    int boyut;
    int dengeli;          /* 0 ise siradan ikili arama agaci: dondurme yapmaz,
                             dugumlerin yukseklik alani da guncellenmez */
    long long karsilastirma;
    long donme[4];
} Agac;

void agacBaslat(Agac *a, int dengeli)
{
    memset(a, 0, sizeof(*a));
    a->dengeli = dengeli;
}

/* bag: dengesiz dugumu gosteren isaretci (ebeveynin sol/sag alani ya da kok).
   Dondurulen alt agacin yeni koku dogrudan bu baglantiya yazilir. */
void dengele(Agac *a, Dugum **bag)
{
    Dugum *d = *bag;
    int b = denge(d);
    if (b > 1)
    {
        if (denge(d->sol) < 0)
        {
            d->sol = solaDondur(d->sol); /* sol-sag: once sola, sonra saga */
            a->donme[DONME_LR]++;
        }
        else
        {
            a->donme[DONME_LL]++;
        }
        *bag = sagaDondur(d);
    }
    else if (b < -1)
    {
        if (denge(d->sag) > 0)
        {
            d->sag = sagaDondur(d->sag); /* sag-sol: once saga, sonra sola */
            a->donme[DONME_RL]++;
        }
        else
        {
            a->donme[DONME_RR]++;
        }
        *bag = solaDondur(d);
    }
}

/* Inerken gecilen baglantilar yigina atilir; ekledikten sonra yigindan cekerek
   yukari cikilir, yukseklikler guncellenir, gerekirse dondurulur.
   Ozyineleme yok: dengesiz agacta da yigin tasmaz. Deger zaten varsa 0 doner. */
int agacaEkle(Agac *a, int deger)
{
    Dugum **sabitYigin[MAKS_DERINLIK];
    Dugum ***yigin = sabitYigin;
    int tepe = 0, kapasite = MAKS_DERINLIK;

    Dugum **bag = &a->kok;
    while (*bag != NULL)
    {
        a->karsilastirma++;
        if (deger == (*bag)->deger)
        {
            if (yigin != sabitYigin)
                free(yigin);
            return 0;
        }
        if (a->dengeli)
        {
            if (tepe == kapasite)
            {
                /* Dengeli agacta olmaz; yine de sinir koymayalim */
                Dugum ***yeni = malloc(2 * kapasite * sizeof(Dugum **));
                memcpy(yeni, yigin, tepe * sizeof(Dugum **));
                if (yigin != sabitYigin)
                    free(yigin);
                yigin = yeni;
                kapasite *= 2;
            }
            yigin[tepe++] = bag; /* push */
        }
        bag = deger < (*bag)->deger ? &(*bag)->sol : &(*bag)->sag;
    }
    *bag = dugumOlustur(deger);
    a->boyut++;

    while (tepe > 0)
    {
        Dugum **b = yigin[--tepe]; /* pop */
        yukseklikGuncelle(*b);
        if (denge(*b) > 1 || denge(*b) < -1)
            dengele(a, b);
    }
    if (yigin != sabitYigin)
        free(yigin);
    return 1;
}

int main()
{
    terminalHazirla();
    ekraniTemizle();
    printf("\x1b[1;97mDengeli Ağaç\x1b[0m\n");
    fflush(stdout);
    return 0;
}
