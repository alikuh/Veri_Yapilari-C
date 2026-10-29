/*
 * huffman.c - Sikistirma Makinesi
 *
 * Bir cumleyi gozunun onunde Huffman kodlamasiyla sikistirir, sonra geri acar.
 * Derle:  gcc -Wall -O2 huffman.c -o huffman.exe   (Linux'ta sona -lm ekle)
 * Calistir: .\huffman.exe                        (varsayilan tekerleme)
 *           .\huffman.exe "kendi cumleni yaz"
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

#define MAKS_METIN 2048

char metin[MAKS_METIN];
int metinUzunluk;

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
    printf("\x1b[2J\x1b[H");
}

void bolumBasligi(const char *metin)
{
    printf("\n\x1b[1;97m== %s ==\x1b[0m\n\n", metin);
    fflush(stdout);
    bekle(400);
}

/* Komut satirindaki kelimeleri tek metinde birlestir, yoksa tekerlemeyi kullan */
void metniAl(int argc, char *argv[])
{
    if (argc < 2)
    {
        strcpy(metin, "bir berber bir berbere gel beraber bir berber dukkani acalim demis");
    }
    else
    {
        metin[0] = '\0';
        for (int i = 1; i < argc; i++)
        {
            if (strlen(metin) + strlen(argv[i]) + 2 >= MAKS_METIN)
                break;
            if (i > 1)
                strcat(metin, " ");
            strcat(metin, argv[i]);
        }
    }
    metinUzunluk = (int)strlen(metin);
}

int main(int argc, char *argv[])
{
    terminalHazirla();
    metniAl(argc, argv);

    printf("\x1b[1;97mSikistirma Makinesi\x1b[0m  -  Huffman kodlamasi\n\n");
    printf("Metin: \"%s\" (%d karakter)\n", metin, metinUzunluk);

    printf("\x1b[0m\n");
    return 0;
}
