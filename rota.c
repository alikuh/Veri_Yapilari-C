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

/* ---------- Sehirler ---------- */

struct Kenar; /* komsuluk listesi elemani, asagida tanimli */

typedef struct
{
    const char *ad;      /* ekranda gorunen ad */
    const char *anahtar; /* aramada kullanilan, Turkce karaktersiz ad */
    int plaka;
    double enlem, boylam;
    int x, y; /* haritadaki yeri, sonradan hesaplanir */
    struct Kenar *komsular;
} Sehir;

/* Koordinatlar il merkezlerinin yaklasik degerleridir */
Sehir sehirler[] = {
    {"Adana", "adana", 1, 37.00, 35.32},
    {"Afyonkarahisar", "afyonkarahisar", 3, 38.76, 30.54},
    {"Ağrı", "agri", 4, 39.72, 43.05},
    {"Ankara", "ankara", 6, 39.93, 32.86},
    {"Antalya", "antalya", 7, 36.89, 30.71},
    {"Aydın", "aydin", 9, 37.85, 27.85},
    {"Balıkesir", "balikesir", 10, 39.65, 27.88},
    {"Bitlis", "bitlis", 13, 38.40, 42.11},
    {"Bolu", "bolu", 14, 40.74, 31.61},
    {"Burdur", "burdur", 15, 37.72, 30.29},
    {"Bursa", "bursa", 16, 40.19, 29.06},
    {"Çanakkale", "canakkale", 17, 40.15, 26.41},
    {"Çorum", "corum", 19, 40.55, 34.95},
    {"Denizli", "denizli", 20, 37.78, 29.09},
    {"Diyarbakır", "diyarbakir", 21, 37.91, 40.24},
    {"Edirne", "edirne", 22, 41.68, 26.56},
    {"Elazığ", "elazig", 23, 38.68, 39.22},
    {"Erzincan", "erzincan", 24, 39.75, 39.49},
    {"Erzurum", "erzurum", 25, 39.90, 41.27},
    {"Eskişehir", "eskisehir", 26, 39.78, 30.52},
    {"Gaziantep", "gaziantep", 27, 37.07, 37.38},
    {"Hatay", "hatay", 31, 36.20, 36.16},
    {"Isparta", "isparta", 32, 37.76, 30.55},
    {"Mersin", "mersin", 33, 36.80, 34.64},
    {"İstanbul", "istanbul", 34, 41.01, 28.98},
    {"İzmir", "izmir", 35, 38.42, 27.14},
    {"Kars", "kars", 36, 40.60, 43.10},
    {"Kastamonu", "kastamonu", 37, 41.38, 33.78},
    {"Kayseri", "kayseri", 38, 38.73, 35.48},
    {"Kocaeli", "kocaeli", 41, 40.77, 29.92},
    {"Konya", "konya", 42, 37.87, 32.48},
    {"Kütahya", "kutahya", 43, 39.42, 29.98},
    {"Malatya", "malatya", 44, 38.35, 38.31},
    {"Manisa", "manisa", 45, 38.61, 27.43},
    {"Kahramanmaraş", "kahramanmaras", 46, 37.58, 36.94},
    {"Mardin", "mardin", 47, 37.31, 40.74},
    {"Muğla", "mugla", 48, 37.22, 28.36},
    {"Nevşehir", "nevsehir", 50, 38.62, 34.71},
    {"Niğde", "nigde", 51, 37.97, 34.68},
    {"Ordu", "ordu", 52, 40.98, 37.88},
    {"Rize", "rize", 53, 41.02, 40.52},
    {"Sakarya", "sakarya", 54, 40.78, 30.40},
    {"Samsun", "samsun", 55, 41.29, 36.33},
    {"Sinop", "sinop", 57, 42.03, 35.15},
    {"Sivas", "sivas", 58, 39.75, 37.02},
    {"Tekirdağ", "tekirdag", 59, 40.98, 27.51},
    {"Tokat", "tokat", 60, 40.31, 36.55},
    {"Trabzon", "trabzon", 61, 41.00, 39.72},
    {"Şanlıurfa", "sanliurfa", 63, 37.16, 38.79},
    {"Uşak", "usak", 64, 38.68, 29.41},
    {"Van", "van", 65, 38.49, 43.38},
    {"Yozgat", "yozgat", 66, 39.82, 34.81},
    {"Zonguldak", "zonguldak", 67, 41.45, 31.79},
    {"Aksaray", "aksaray", 68, 38.37, 34.03},
    {"Karaman", "karaman", 70, 37.18, 33.22},
    {"Kırıkkale", "kirikkale", 71, 39.85, 33.51},
    {"Batman", "batman", 72, 37.89, 41.13},
};
#define SEHIR_SAYISI (int)(sizeof(sehirler) / sizeof(sehirler[0]))

int plakadanIndeks(int plaka)
{
    for (int i = 0; i < SEHIR_SAYISI; i++)
        if (sehirler[i].plaka == plaka)
            return i;
    return -1;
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
