/*
 * fener.c - Karanlik Magara
 *
 * Rastgele bir magara olusur, kopuk odalari birbirine baglanir, sonra her yer
 * aydinlanana kadar en karanlik noktaya yeni bir fener konur.
 * Derle:  gcc -Wall -O2 fener.c -o fener.exe
 * Calistir: .\fener.exe        (her seferinde yeni magara)
 *           .\fener.exe 42     (42 tohumuyla hep ayni magara)
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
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
#define ALT_BOSLUK 6 /* ozet paneli icin ayrilan satir sayisi */
#define MAKS_Y 60
#define MAKS_X 100

int genislik, yukseklik; /* magaranin hucre cinsinden boyutu */
int ekran[MAKS_Y][MAKS_X]; /* ekrandaki renk; ayni rengi tekrar yazmamak icin */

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

void baslikYaz(const char *metin)
{
    printf("\x1b[1;1H\x1b[0m\x1b[2K\x1b[1;97m%s\x1b[0m", metin);
    fflush(stdout);
}

/* Magarayi terminal penceresine sigacak boyuta getir */
void boyutHesapla()
{
    int sutun = 110, satir = 36;
#ifdef _WIN32
    CONSOLE_SCREEN_BUFFER_INFO bilgi;
    if (GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE), &bilgi))
    {
        sutun = bilgi.srWindow.Right - bilgi.srWindow.Left + 1;
        satir = bilgi.srWindow.Bottom - bilgi.srWindow.Top + 1;
    }
#else
    struct winsize ws;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0)
    {
        sutun = ws.ws_col;
        satir = ws.ws_row;
    }
#endif
    genislik = sutun / 2 - 1;
    yukseklik = satir - UST_BOSLUK - ALT_BOSLUK;
    if (genislik > MAKS_X)
        genislik = MAKS_X;
    if (yukseklik > MAKS_Y)
        yukseklik = MAKS_Y;
    if (genislik < 30)
        genislik = 30;
    if (yukseklik < 14)
        yukseklik = 14;
}

/* Her hucre ekranda 2 karakterlik renkli bir kare; degismeyen hucre yazilmaz */
void hucreBoya(int y, int x, int r, int g, int b)
{
    int paket = (r << 16) | (g << 8) | b;
    if (ekran[y][x] == paket)
        return;
    ekran[y][x] = paket;
    printf("\x1b[%d;%dH\x1b[48;2;%d;%d;%dm  ", y + UST_BOSLUK + 1, x * 2 + 1, r, g, b);
}

void ekranHazirla()
{
    for (int y = 0; y < yukseklik; y++)
        for (int x = 0; x < genislik; x++)
        {
            ekran[y][x] = -1;
            hucreBoya(y, x, 0, 0, 0);
        }
    fflush(stdout);
}

/* ---------- Magara: hucresel otomat ---------- */

#define DUVAR 1
#define ZEMIN 0

char harita[MAKS_Y][MAKS_X];

void magaraCiz()
{
    for (int y = 0; y < yukseklik; y++)
        for (int x = 0; x < genislik; x++)
        {
            if (harita[y][x] == DUVAR)
                hucreBoya(y, x, 28, 28, 36);
            else
                hucreBoya(y, x, 110, 110, 125);
        }
    fflush(stdout);
}

/* Hucrenin kendisi ve 8 komsusu icindeki duvar sayisi; harita disi duvar sayilir */
int duvarSay(int y, int x)
{
    int sayi = 0;
    for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++)
        {
            int ny = y + dy, nx = x + dx;
            if (ny < 0 || ny >= yukseklik || nx < 0 || nx >= genislik || harita[ny][nx] == DUVAR)
                sayi++;
        }
    return sayi;
}

/* %45 rastgele duvarla basla. Her turda 9 hucrelik komsulukta cogunluk duvarsa
   hucre duvar olur; gurultu kendiliginden yumusak odalara donusur. */
void magaraUret()
{
    for (int y = 0; y < yukseklik; y++)
        for (int x = 0; x < genislik; x++)
        {
            int kenar = (y == 0 || y == yukseklik - 1 || x == 0 || x == genislik - 1);
            harita[y][x] = (kenar || rand() % 100 < 45) ? DUVAR : ZEMIN;
        }
    magaraCiz();
    bekle(500);

    static char yeni[MAKS_Y][MAKS_X];
    for (int tur = 0; tur < 5; tur++)
    {
        for (int y = 0; y < yukseklik; y++)
            for (int x = 0; x < genislik; x++)
            {
                int kenar = (y == 0 || y == yukseklik - 1 || x == 0 || x == genislik - 1);
                yeni[y][x] = (kenar || duvarSay(y, x) >= 5) ? DUVAR : ZEMIN;
            }
        memcpy(harita, yeni, sizeof(harita));
        magaraCiz();
        bekle(350);
    }
}

int main(int argc, char *argv[])
{
    unsigned tohum = (argc > 1) ? (unsigned)strtoul(argv[1], NULL, 10) : (unsigned)time(NULL);
    srand(tohum);

    signal(SIGINT, kesmeYakala);
    terminalHazirla();
    boyutHesapla();
    baslikYaz("Karanlik Magara  |  1/4  Gurultuden magara olusuyor...");
    ekranHazirla();
    magaraUret();
    bekle(800);

    printf("\x1b[%d;1H", yukseklik + UST_BOSLUK + 1);
    terminalBirak();
    return 0;
}
