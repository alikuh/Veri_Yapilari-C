/*
 * labirent.c - Canli Labirent
 *
 * Terminalde gozunun onunde bir labirent kazilir ve cozulur.
 * Derle:  gcc -Wall -O2 labirent.c -o labirent.exe
 * Calistir: .\labirent.exe
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#include <windows.h>
#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif
#define bekle(ms) Sleep(ms)
#else
#include <unistd.h>
#include <sys/ioctl.h>
#define bekle(ms) usleep((ms) * 1000)
#endif

#define UST_BOSLUK 2 /* baslik icin ayrilan satir sayisi */
#define ALT_BOSLUK 5 /* istatistik paneli icin ayrilan satir sayisi */
#define MAKS_SATIR 61
#define MAKS_SUTUN 121

#define DUVAR 0
#define YOL 1

#define RENK_DUVAR 236
#define RENK_YOL 252
#define RENK_KAZICI 214

char harita[MAKS_SATIR][MAKS_SUTUN];
int satirSayisi, sutunSayisi; /* her ikisi de tek sayi: 2 * hucre + 1 */

typedef struct
{
    int r, c;
} Konum;

/* ---------- Yigin (Stack): dinamik dizi, gerekirse iki katina buyur ---------- */

typedef struct
{
    Konum *veri;
    int tepe; /* eleman sayisi; en ustteki eleman veri[tepe - 1] */
    int kapasite;
} Yigin;

void yiginOlustur(Yigin *y, int kapasite)
{
    y->veri = malloc(kapasite * sizeof(Konum));
    y->tepe = 0;
    y->kapasite = kapasite;
}

void yiginEkle(Yigin *y, Konum k) /* push */
{
    if (y->tepe == y->kapasite)
    {
        y->kapasite *= 2;
        y->veri = realloc(y->veri, y->kapasite * sizeof(Konum));
    }
    y->veri[y->tepe++] = k;
}

Konum yiginCikar(Yigin *y) /* pop */
{
    return y->veri[--y->tepe];
}

Konum yiginTepe(Yigin *y) /* peek */
{
    return y->veri[y->tepe - 1];
}

int yiginBosMu(Yigin *y)
{
    return y->tepe == 0;
}

void yiginYoket(Yigin *y)
{
    free(y->veri);
    y->veri = NULL;
    y->tepe = y->kapasite = 0;
}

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
    printf("\x1b[2J\x1b[H\x1b[?25l"); /* ekrani temizle, imleci gizle */
}

void terminalBirak()
{
    printf("\x1b[0m\x1b[?25h\n"); /* renkleri sifirla, imleci goster */
    fflush(stdout);
}

void baslikYaz(const char *metin)
{
    printf("\x1b[1;1H\x1b[0m\x1b[2K\x1b[1;97m%s\x1b[0m", metin);
    fflush(stdout);
}

/* Terminal penceresinin boyutunu ogren, olmazsa makul bir varsayilan dondur */
void terminalBoyutu(int *genislik, int *yukseklik)
{
    *genislik = 80;
    *yukseklik = 30;
#ifdef _WIN32
    CONSOLE_SCREEN_BUFFER_INFO bilgi;
    if (GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE), &bilgi))
    {
        *genislik = bilgi.srWindow.Right - bilgi.srWindow.Left + 1;
        *yukseklik = bilgi.srWindow.Bottom - bilgi.srWindow.Top + 1;
    }
#else
    struct winsize ws;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0)
    {
        *genislik = ws.ws_col;
        *yukseklik = ws.ws_row;
    }
#endif
}

/* ---------- Harita ---------- */

/* Her harita hucresi ekranda 2 karakter genisliginde bir renkli kare */
void hucreCiz(int r, int c, int renk)
{
    printf("\x1b[%d;%dH\x1b[48;5;%dm  ", r + UST_BOSLUK + 1, c * 2 + 1, renk);
}

void haritaHazirla()
{
    int genislik, yukseklik;
    terminalBoyutu(&genislik, &yukseklik);

    int hucreGenislik = (genislik / 2 - 1) / 2;
    int hucreYukseklik = (yukseklik - UST_BOSLUK - ALT_BOSLUK - 1) / 2;
    if (hucreGenislik > (MAKS_SUTUN - 1) / 2)
        hucreGenislik = (MAKS_SUTUN - 1) / 2;
    if (hucreYukseklik > (MAKS_SATIR - 1) / 2)
        hucreYukseklik = (MAKS_SATIR - 1) / 2;
    if (hucreGenislik < 5)
        hucreGenislik = 5;
    if (hucreYukseklik < 3)
        hucreYukseklik = 3;

    sutunSayisi = 2 * hucreGenislik + 1;
    satirSayisi = 2 * hucreYukseklik + 1;

    for (int r = 0; r < satirSayisi; r++)
    {
        for (int c = 0; c < sutunSayisi; c++)
        {
            harita[r][c] = DUVAR;
            hucreCiz(r, c, RENK_DUVAR);
        }
    }
    fflush(stdout);
}

int main()
{
    terminalHazirla();
    baslikYaz("Canli Labirent");
    haritaHazirla();
    bekle(1000);
    printf("\x1b[%d;1H", satirSayisi + UST_BOSLUK + 1);
    terminalBirak();
    return 0;
}
