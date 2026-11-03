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

int main()
{
    terminalHazirla();
    ekraniTemizle();
    printf("\x1b[1;97mDengeli Ağaç\x1b[0m\n");
    fflush(stdout);
    return 0;
}
