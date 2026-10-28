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

int main()
{
    terminalHazirla();
    baslikYaz("Canli Labirent");
    bekle(1000);
    terminalBirak();
    return 0;
}
