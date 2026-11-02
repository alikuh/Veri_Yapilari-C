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

int main()
{
    terminalHazirla();
    printf("\x1b[1;97mAkıl Okuyucu\x1b[0m\n\nAdın ne? ");

    char ad[MAKS_SATIR];
    if (satirOku(ad, sizeof(ad)))
        printf("Merhaba %s!\n", ad);

    fflush(stdout);
    return 0;
}
