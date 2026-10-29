/*
 * rota.c - Yol Haritasi
 *
 * Turkiye haritasi terminalde plaka numaralariyla cizilir. Dijkstra iki il
 * arasindaki en kisa yolu gozunun onunde arar, sonra bir arac o yoldan gider.
 * Derle:  gcc -Wall -O2 rota.c -o rota.exe   (Linux'ta sona -lm ekle)
 * Calistir: .\rota.exe
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <signal.h>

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
#define ALT_BOSLUK 6 /* bilgi paneli icin ayrilan satir sayisi */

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
    printf("\x1b[0m\x1b[?25h\n");
    fflush(stdout);
}

/* Ctrl+C ile kesilirse imleci gorunmez, renkleri bozuk birakmayalim */
void kesmeYakala(int sinyal)
{
    (void)sinyal;
    printf("\x1b[0m\x1b[?25h\x1b[999;1H\nYarida kesildi.\n");
    fflush(stdout);
    exit(1);
}

void terminalBoyutu(int *genislik, int *yukseklik)
{
    *genislik = 120;
    *yukseklik = 40;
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

void baslikYaz(const char *metin)
{
    printf("\x1b[1;1H\x1b[0m\x1b[2K\x1b[1;97m%s\x1b[0m", metin);
    fflush(stdout);
}

int main()
{
    signal(SIGINT, kesmeYakala);
    terminalHazirla();
    baslikYaz("Yol Haritasi");
    bekle(1000);
    terminalBirak();
    return 0;
}
