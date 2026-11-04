/*
 * dans.c - Dans Eden Baglar (Knuth'un Dancing Links / Algoritma X'i)
 *
 * Tek bir veri yapisi: dort yonlu, dairesel, cift bagli bir seyrek matris.
 * Bir dugum listeden cikarildiginda kendi bag degerlerini unutmaz; geri
 * takmak icin iki atama yeter. Geri izleme boylece "dans" eder.
 * Ayni motor Sudoku'yu, N-vezir problemini ve pentomino bulmacalarini cozer:
 * hepsi "tam ortu" (exact cover) problemine cevrilir.
 *
 * Derle:  gcc -Wall -O2 dans.c -o dans.exe
 * Calistir: .\dans.exe                     kisa tanitim
 *           .\dans.exe sudoku              dunyanin en zor sudokusu
 *           .\dans.exe sudoku uret         yeni, tek cozumlu bulmaca
 *           .\dans.exe vezir 10            10 vezir, tum cozumler
 *           .\dans.exe pentomino 6x10 say  2339 farkli dosemeyi say
 *           .\dans.exe izle                aramayi canli izle
 *           .\dans.exe test                dogruluk testi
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
#define bekle(ms) usleep((ms) * 1000)
#endif

int animasyon = 1; /* cikti dosyaya ya da boruya gidiyorsa beklenmez, imlec oynatilmaz */

/* ---------- Terminal ve zaman ---------- */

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

double simdiMs()
{
#ifdef _WIN32
    LARGE_INTEGER f, t;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t);
    return (double)t.QuadPart * 1000.0 / (double)f.QuadPart;
#else
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000.0 + t.tv_nsec / 1e6;
#endif
}

/* Binlik ayiricili sayi: 1234567 -> "1.234.567" */
const char *binlik(long long x)
{
    static char tampon[4][32];
    static int sira = 0;
    char *s = tampon[sira = (sira + 1) % 4], ters[32];
    int n = 0, basamak = 0;
    int eksi = x < 0;
    unsigned long long u = eksi ? -(unsigned long long)x : (unsigned long long)x;
    do
    {
        if (basamak && basamak % 3 == 0)
            ters[n++] = '.';
        ters[n++] = '0' + u % 10;
        u /= 10;
        basamak++;
    } while (u);
    int k = 0;
    if (eksi)
        s[k++] = '-';
    while (n)
        s[k++] = ters[--n];
    s[k] = '\0';
    return s;
}

/* ---------- Komutlar ---------- */

void kullanimYaz()
{
    printf("\n\x1b[1mDans Eden Bağlar\x1b[0m – tek veri yapısı, üç bulmaca\n\n");
    printf("  dans sudoku [81 karakter]     sudoku çöz (boş hücre: . veya 0)\n");
    printf("  dans sudoku uret [tohum]      tek çözümlü yeni sudoku üret\n");
    printf("  dans vezir [n]                n vezir: tüm çözümleri say\n");
    printf("  dans pentomino [tahta] [say]  tahtalar: 6x10 5x12 4x15 3x20 8x8\n");
    printf("  dans izle [tahta|sudoku]      aramayı canlı izle\n");
    printf("  dans test                     doğruluk testi\n\n");
}

int main(int argc, char **argv)
{
    terminalHazirla();
    (void)argc;
    (void)argv;
    kullanimYaz();
    return 0;
}
