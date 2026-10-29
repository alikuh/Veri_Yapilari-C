/*
 * rota.c - Yol Haritasi
 *
 * Turkiye haritasi terminalde plaka numaralariyla cizilir. Dijkstra iki il
 * arasindaki en kisa yolu gozunun onunde arar, sonra bir arac o yoldan gider.
 * Derle:  gcc -Wall -O2 rota.c -o rota.exe   (Linux'ta sona -lm ekle)
 * Calistir: .\rota.exe                 (Mugla -> Kars)
 *           .\rota.exe trabzon         (Mugla -> Trabzon)
 *           .\rota.exe izmir 61        (Izmir -> Trabzon; plaka da olur)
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

typedef struct
{
    const char *ad;      /* ekranda gorunen ad */
    const char *anahtar; /* aramada kullanilan, Turkce karaktersiz ad */
    int plaka;
    double enlem, boylam;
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

/* ---------- Graf: komsuluk listesi (her sehrin bagli listesi) ---------- */

typedef struct Kenar
{
    int hedef; /* komsu sehrin indeksi */
    int km;
    struct Kenar *sonraki;
} Kenar;

Kenar *komsular[SEHIR_SAYISI]; /* her sehrin komsu listesinin basi */
int yolSayisi = 0;

/* Iki il arasindaki baslica karayolu baglantilari (plaka ciftleri) */
int yollar[][2] = {
    {22, 59}, {22, 17}, {59, 17}, {59, 34}, {34, 41}, {41, 54}, {41, 16}, {17, 10}, {16, 10},
    {16, 26}, {16, 43}, {54, 14}, {54, 26}, {14, 6}, {14, 67}, {67, 37}, {37, 57}, {37, 19},
    {37, 6}, {57, 55}, {55, 19}, {55, 60}, {55, 52}, {52, 61}, {61, 53}, {53, 25}, {61, 25},
    {10, 45}, {10, 35}, {45, 35}, {35, 9}, {45, 64}, {9, 48}, {9, 20}, {48, 20}, {48, 7},
    {20, 64}, {20, 15}, {64, 3}, {43, 3}, {43, 26}, {26, 6}, {26, 3}, {3, 32}, {32, 15},
    {15, 7}, {32, 7}, {3, 42}, {7, 33}, {42, 70}, {42, 68}, {42, 6}, {70, 33}, {68, 50},
    {68, 6}, {68, 51}, {51, 33}, {51, 50}, {51, 1}, {50, 38}, {33, 1}, {1, 31}, {1, 46},
    {1, 27}, {1, 38}, {31, 27}, {27, 46}, {27, 63}, {46, 44}, {46, 38}, {38, 66}, {38, 58},
    {38, 44}, {66, 71}, {66, 58}, {71, 6}, {71, 19}, {66, 19}, {19, 60}, {60, 58}, {58, 24},
    {58, 44}, {44, 23}, {44, 63}, {23, 21}, {21, 63}, {21, 47}, {47, 63}, {21, 72}, {72, 13},
    {47, 72}, {13, 65}, {23, 24}, {24, 25}, {25, 4}, {25, 36}, {4, 65}, {4, 36},
};
#define YOL_LISTESI_UZUNLUK (int)(sizeof(yollar) / sizeof(yollar[0]))

#define PI 3.14159265358979323846

/* Iki koordinat arasi kus ucusu mesafe (haversine formulu), km */
double kusUcusu(Sehir *a, Sehir *b)
{
    double r = 6371.0, k = PI / 180.0;
    double dEnlem = (b->enlem - a->enlem) * k;
    double dBoylam = (b->boylam - a->boylam) * k;
    double h = sin(dEnlem / 2) * sin(dEnlem / 2) +
               cos(a->enlem * k) * cos(b->enlem * k) * sin(dBoylam / 2) * sin(dBoylam / 2);
    return 2 * r * asin(sqrt(h));
}

/* Yeni kenari listenin basina ekle: O(1) */
void kenarEkle(int kaynak, int hedef, int km)
{
    Kenar *k = malloc(sizeof(Kenar));
    k->hedef = hedef;
    k->km = km;
    k->sonraki = komsular[kaynak];
    komsular[kaynak] = k;
}

/* Karayolu kus ucusundan uzundur; 1.2 kati kabaca gercege yakin bir tahmin verir */
void grafKur()
{
    for (int i = 0; i < YOL_LISTESI_UZUNLUK; i++)
    {
        int a = plakadanIndeks(yollar[i][0]);
        int b = plakadanIndeks(yollar[i][1]);
        int km = (int)(kusUcusu(&sehirler[a], &sehirler[b]) * 1.2 + 0.5);
        kenarEkle(a, b, km);
        kenarEkle(b, a, km);
        yolSayisi++;
    }
}

void grafSil()
{
    for (int i = 0; i < SEHIR_SAYISI; i++)
    {
        Kenar *k = komsular[i];
        while (k != NULL)
        {
            Kenar *sonraki = k->sonraki;
            free(k);
            k = sonraki;
        }
        komsular[i] = NULL;
    }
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

/* ---------- Min-heap (oncelik kuyrugu) ----------
 * Elemanlar (mesafe, sehir) ciftleri. Bir sehrin mesafesi kisalinca eskisini
 * silmek yerine yenisini ekleriz; eskisi cikinca "bayat" diye atlanir
 * (lazy deletion). Boylece heap'te arama yapmaya gerek kalmaz.
 */

typedef struct
{
    int km;
    int sehir;
} HeapElemani;

typedef struct
{
    HeapElemani *dizi;
    int boyut;
    int kapasite;
} MinHeap;

void heapOlustur(MinHeap *h, int kapasite)
{
    h->dizi = malloc(kapasite * sizeof(HeapElemani));
    h->boyut = 0;
    h->kapasite = kapasite;
}

void heapEkle(MinHeap *h, int km, int sehir)
{
    if (h->boyut == h->kapasite)
    {
        h->kapasite *= 2;
        h->dizi = realloc(h->dizi, h->kapasite * sizeof(HeapElemani));
    }
    int i = h->boyut++;
    h->dizi[i] = (HeapElemani){km, sehir};
    while (i > 0 && h->dizi[i].km < h->dizi[(i - 1) / 2].km)
    {
        HeapElemani gecici = h->dizi[i];
        h->dizi[i] = h->dizi[(i - 1) / 2];
        h->dizi[(i - 1) / 2] = gecici;
        i = (i - 1) / 2;
    }
}

HeapElemani heapCikar(MinHeap *h)
{
    HeapElemani kok = h->dizi[0];
    h->dizi[0] = h->dizi[--h->boyut];

    int i = 0;
    while (1)
    {
        int sol = 2 * i + 1, sag = 2 * i + 2, enKucuk = i;
        if (sol < h->boyut && h->dizi[sol].km < h->dizi[enKucuk].km)
            enKucuk = sol;
        if (sag < h->boyut && h->dizi[sag].km < h->dizi[enKucuk].km)
            enKucuk = sag;
        if (enKucuk == i)
            break;
        HeapElemani gecici = h->dizi[i];
        h->dizi[i] = h->dizi[enKucuk];
        h->dizi[enKucuk] = gecici;
        i = enKucuk;
    }
    return kok;
}

void heapYoket(MinHeap *h)
{
    free(h->dizi);
    h->dizi = NULL;
    h->boyut = h->kapasite = 0;
}

/* ---------- Harita ---------- */

#define MAKS_GEN 160
#define MAKS_YUK 50
#define MIN_BOYLAM 25.9
#define MAKS_BOYLAM 44.9
#define MIN_ENLEM 35.9
#define MAKS_ENLEM 42.3

#define RENK_SEHIR 238

int haritaGen, haritaYuk;
int sehirX[SEHIR_SAYISI], sehirY[SEHIR_SAYISI];
int hucreSahibi[MAKS_YUK][MAKS_GEN]; /* o hucrede rozeti olan sehir + 1, yoksa 0 */

void imlecGit(int x, int y)
{
    printf("\x1b[%d;%dH", y + UST_BOSLUK + 1, x + 2);
}

/* Her il 2 karakterlik bir plaka rozeti: arka plan rengi durumunu gosterir */
void sehirCiz(int i, int arkaPlan, int yazi)
{
    imlecGit(sehirX[i], sehirY[i]);
    printf("\x1b[48;5;%dm\x1b[38;5;%dm%02d\x1b[0m", arkaPlan, yazi, sehirler[i].plaka);
}

int cakisiyorMu(int i)
{
    for (int j = 0; j < i; j++)
        if (sehirY[j] == sehirY[i] && abs(sehirX[j] - sehirX[i]) < 3)
            return 1;
    return 0;
}

void haritaHazirla()
{
    int genislik, yukseklik;
    terminalBoyutu(&genislik, &yukseklik);

    /* Turkiye dogu-bati yonunde ~4.5 kat genis; karakterler de ~2 kat uzun */
    haritaGen = genislik - 4;
    if (haritaGen > MAKS_GEN)
        haritaGen = MAKS_GEN;
    if (haritaGen < 60)
        haritaGen = 60; /* daha darinda iller ust uste biner */
    haritaYuk = haritaGen * 2 / 9;
    if (haritaYuk > yukseklik - UST_BOSLUK - ALT_BOSLUK)
        haritaYuk = yukseklik - UST_BOSLUK - ALT_BOSLUK;
    if (haritaYuk > MAKS_YUK)
        haritaYuk = MAKS_YUK;
    if (haritaYuk < 12)
        haritaYuk = 12;

    for (int i = 0; i < SEHIR_SAYISI; i++)
    {
        double bx = (sehirler[i].boylam - MIN_BOYLAM) / (MAKS_BOYLAM - MIN_BOYLAM);
        double ey = (MAKS_ENLEM - sehirler[i].enlem) / (MAKS_ENLEM - MIN_ENLEM);
        sehirX[i] = (int)(bx * (haritaGen - 3) + 0.5);
        int asilY = (int)(ey * (haritaYuk - 1) + 0.5);

        /* Baska bir rozetle cakisirsa sirayla 1 yukari, 1 asagi, 2 yukari... dene */
        for (int deneme = 0;; deneme++)
        {
            int kayma = (deneme % 2 == 0) ? -(deneme / 2) : (deneme / 2 + 1);
            sehirY[i] = asilY + kayma;
            if (sehirY[i] < 0 || sehirY[i] >= haritaYuk)
                continue;
            if (!cakisiyorMu(i))
                break;
        }
        hucreSahibi[sehirY[i]][sehirX[i]] = i + 1;
        hucreSahibi[sehirY[i]][sehirX[i] + 1] = i + 1;
    }
}

/* ---------- Yollar: Bresenham cizgi algoritmasi ---------- */

#define RENK_YOL 240

typedef struct
{
    int x, y;
} Nokta;

/* a ile b sehri arasindaki cizginin noktalarini doldurur (rozetlerin ustu haric) */
int yolNoktalari(int a, int b, Nokta *noktalar)
{
    int x0 = sehirX[a], y0 = sehirY[a], x1 = sehirX[b], y1 = sehirY[b];
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int hata = dx + dy, n = 0;

    while (1)
    {
        if (hucreSahibi[y0][x0] == 0)
            noktalar[n++] = (Nokta){x0, y0};
        if (x0 == x1 && y0 == y1)
            break;
        int h2 = 2 * hata;
        if (h2 >= dy)
        {
            hata += dy;
            x0 += sx;
        }
        if (h2 <= dx)
        {
            hata += dx;
            y0 += sy;
        }
    }
    return n;
}

void yolCiz(int a, int b, int renk, const char *isaret)
{
    Nokta noktalar[MAKS_GEN + MAKS_YUK];
    int n = yolNoktalari(a, b, noktalar);
    printf("\x1b[38;5;%dm", renk);
    for (int i = 0; i < n; i++)
    {
        imlecGit(noktalar[i].x, noktalar[i].y);
        printf("%s", isaret);
    }
    printf("\x1b[0m");
}

void yollariCiz()
{
    for (int i = 0; i < YOL_LISTESI_UZUNLUK; i++)
    {
        yolCiz(plakadanIndeks(yollar[i][0]), plakadanIndeks(yollar[i][1]), RENK_YOL, "\xC2\xB7"); /* · */
        fflush(stdout);
        bekle(15);
    }
}

void sehirleriCiz()
{
    for (int i = 0; i < SEHIR_SAYISI; i++)
    {
        sehirCiz(i, RENK_SEHIR, 250);
        fflush(stdout);
        bekle(25);
    }
}

/* ---------- Dijkstra ---------- */

#define SONSUZ 1000000000
#define RENK_KESIF 37

int mesafe[SEHIR_SAYISI]; /* baslangictan en kisa bilinen mesafe */
int onceki[SEHIR_SAYISI]; /* en kisa yolda bu sehre hangi sehirden gelindi */
int kesin[SEHIR_SAYISI];  /* mesafesi artik degismeyecek mi */
int kesinSayisi = 0, heapEklemeSayisi = 0;

int mesafeRengi[] = {46, 82, 118, 154, 190, 226, 220, 214, 208, 202, 196};
#define MESAFE_RENGI_SAYISI (int)(sizeof(mesafeRengi) / sizeof(mesafeRengi[0]))

void durumYaz(const char *metin)
{
    imlecGit(0, haritaYuk + 1);
    printf("\x1b[0m\x1b[2K%s", metin);
}

/* Heap'ten her seferinde en yakin, henuz kesinlesmemis sehri al; onun
   uzerinden komsulara daha kisa yol varsa guncelle. Hedef cikinca dur. */
int dijkstra(int baslangic, int hedef)
{
    for (int i = 0; i < SEHIR_SAYISI; i++)
    {
        mesafe[i] = SONSUZ;
        onceki[i] = -1;
        kesin[i] = 0;
    }

    MinHeap heap;
    heapOlustur(&heap, 16);
    mesafe[baslangic] = 0;
    heapEkle(&heap, 0, baslangic);
    heapEklemeSayisi = 1;

    while (heap.boyut > 0)
    {
        HeapElemani e = heapCikar(&heap);
        int u = e.sehir;
        if (kesin[u] || e.km > mesafe[u])
            continue; /* bayat kayit */
        kesin[u] = 1;
        kesinSayisi++;

        int renkIndeksi = mesafe[u] * (MESAFE_RENGI_SAYISI - 1) / 2000;
        if (renkIndeksi >= MESAFE_RENGI_SAYISI)
            renkIndeksi = MESAFE_RENGI_SAYISI - 1;
        sehirCiz(u, mesafeRengi[renkIndeksi], 16);

        char durum[160];
        snprintf(durum, sizeof(durum),
                 "\x1b[2mKesinlesen\x1b[0m %d/%d   \x1b[2mKuyrukta\x1b[0m %d   \x1b[2mSon\x1b[0m %02d %s, %d km",
                 kesinSayisi, SEHIR_SAYISI, heap.boyut, sehirler[u].plaka, sehirler[u].ad, mesafe[u]);
        durumYaz(durum);

        if (u == hedef)
            break;

        for (Kenar *k = komsular[u]; k != NULL; k = k->sonraki)
        {
            int v = k->hedef;
            if (!kesin[v] && mesafe[u] + k->km < mesafe[v])
            {
                mesafe[v] = mesafe[u] + k->km;
                onceki[v] = u;
                heapEkle(&heap, mesafe[v], v);
                heapEklemeSayisi++;
                yolCiz(u, v, RENK_KESIF, "\xC2\xB7");
            }
        }
        fflush(stdout);
        bekle(110);
    }

    fflush(stdout);
    heapYoket(&heap);
    return kesin[hedef];
}

/* ---------- Rota: onceki[] zincirini yiginla ters cevir, araci yurut ---------- */

#define RENK_ROTA 51

int rota[SEHIR_SAYISI]; /* baslangictan hedefe sehirler */
int rotaUzunluk = 0;

/* onceki[] hedeften geriye dogru gider. Hepsini yigina atip geri cekince
   sira baslangictan hedefe olur. */
void rotaCikar(int hedef)
{
    int yigin[SEHIR_SAYISI], tepe = 0;
    for (int s = hedef; s != -1; s = onceki[s])
        yigin[tepe++] = s; /* push */

    rotaUzunluk = 0;
    while (tepe > 0)
        rota[rotaUzunluk++] = yigin[--tepe]; /* pop */
}

void araciYurut()
{
    for (int i = 0; i + 1 < rotaUzunluk; i++)
    {
        int a = rota[i], b = rota[i + 1];
        Nokta noktalar[MAKS_GEN + MAKS_YUK];
        int n = yolNoktalari(a, b, noktalar);

        sehirCiz(a, RENK_ROTA, 16);
        for (int k = 0; k < n; k++)
        {
            imlecGit(noktalar[k].x, noktalar[k].y);
            printf("\x1b[1;38;5;226m\xE2\x97\x8F\x1b[0m"); /* ● arac */
            fflush(stdout);
            bekle(28);
            imlecGit(noktalar[k].x, noktalar[k].y);
            printf("\x1b[1;38;5;%dm\xE2\x80\xA2\x1b[0m", RENK_ROTA); /* • iz */
        }
        sehirCiz(b, RENK_ROTA, 16);
        fflush(stdout);
    }
}

/* ---------- Ozet paneli ---------- */

int kenarUzunlugu(int a, int b)
{
    for (Kenar *k = komsular[a]; k != NULL; k = k->sonraki)
        if (k->hedef == b)
            return k->km;
    return 0;
}

void ozetYaz()
{
    durumYaz("");
    imlecGit(0, haritaYuk + 1);

    /* Rota: her ilin rozeti ve aradaki etap uzunlugu */
    for (int i = 0; i < rotaUzunluk; i++)
    {
        int s = rota[i];
        if (i > 0)
            printf(" \x1b[2m-%d-\x1b[0m ", kenarUzunlugu(rota[i - 1], s));
        printf("\x1b[48;5;%dm\x1b[38;5;16m%02d\x1b[0m %s", RENK_ROTA, sehirler[s].plaka, sehirler[s].ad);
    }
    printf("\n\n");

    printf("  \x1b[1;97mToplam: ~%d km\x1b[0m, %d il, %d etap\n",
           mesafe[rota[rotaUzunluk - 1]], rotaUzunluk, rotaUzunluk - 1);
    printf("  \x1b[2mDijkstra %d ili kesinlestirdi, heap'e %d kez ekleme yapti. "
           "Mesafeler kus ucusu x 1.2 tahminidir.\x1b[0m\n",
           kesinSayisi, heapEklemeSayisi);
    fflush(stdout);
}

/* ---------- Komut satiri: il adi ya da plaka ---------- */

/* Turkce harfleri ASCII karsiligina cevirip kucuk harfe indirir.
   Hem UTF-8 (2 bayt) hem Windows-1254 (1 bayt) girisi taniyabilir. */
void anahtaraCevir(const char *girdi, char *cikti, int boyut)
{
    static const struct
    {
        unsigned char b1, b2;
        char harf;
    } utf8[] = {
        {0xC3, 0xA7, 'c'}, {0xC3, 0x87, 'c'}, {0xC3, 0xB6, 'o'}, {0xC3, 0x96, 'o'},
        {0xC3, 0xBC, 'u'}, {0xC3, 0x9C, 'u'}, {0xC4, 0x9F, 'g'}, {0xC4, 0x9E, 'g'},
        {0xC4, 0xB1, 'i'}, {0xC4, 0xB0, 'i'}, {0xC5, 0x9F, 's'}, {0xC5, 0x9E, 's'},
    };
    static const char *cp1254 = "\xE7\xC7\xF6\xD6\xFC\xDC\xF0\xD0\xFD\xDD\xFE\xDE";
    static const char *karsilik = "ccoouuggiiss"; /* cp1254 dizisiyle birebir ayni sirada */

    const unsigned char *p = (const unsigned char *)girdi;
    int n = 0;
    while (*p && n < boyut - 1)
    {
        int bulundu = 0;
        for (int i = 0; i < (int)(sizeof(utf8) / sizeof(utf8[0])); i++)
        {
            if (p[0] == utf8[i].b1 && p[1] == utf8[i].b2)
            {
                cikti[n++] = utf8[i].harf;
                p += 2;
                bulundu = 1;
                break;
            }
        }
        if (bulundu)
            continue;

        const char *yer = strchr(cp1254, *p);
        if (*p >= 0x80 && yer != NULL)
            cikti[n++] = karsilik[yer - cp1254];
        else if (*p < 0x80)
            cikti[n++] = (char)((*p >= 'A' && *p <= 'Z') ? *p + 32 : *p);
        p++;
    }
    cikti[n] = '\0';
}

/* "48", "mugla", "Muğla" ya da tek anlamli bir kisaltma ("afyon") kabul eder */
int sehirBul(const char *girdi)
{
    char *son;
    long plaka = strtol(girdi, &son, 10);
    if (*girdi != '\0' && *son == '\0')
        return plakadanIndeks((int)plaka);

    char anahtar[64];
    anahtaraCevir(girdi, anahtar, sizeof(anahtar));
    int uzunluk = (int)strlen(anahtar);
    if (uzunluk == 0)
        return -1;

    int adayIndeks = -1, adaySayisi = 0;
    for (int i = 0; i < SEHIR_SAYISI; i++)
    {
        if (strcmp(sehirler[i].anahtar, anahtar) == 0)
            return i;
        if (strncmp(sehirler[i].anahtar, anahtar, uzunluk) == 0)
        {
            adayIndeks = i;
            adaySayisi++;
        }
    }
    return adaySayisi == 1 ? adayIndeks : -1;
}

int main(int argc, char *argv[])
{
    /* rota.exe              -> Mugla'dan Kars'a
       rota.exe trabzon      -> Mugla'dan Trabzon'a
       rota.exe izmir 61     -> Izmir'den Trabzon'a */
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8); /* hata mesajlarindaki il adlari da duzgun gorunsun */
#endif
    int baslangic = plakadanIndeks(48), hedef = plakadanIndeks(36);
    if (argc == 2)
    {
        hedef = sehirBul(argv[1]);
    }
    else if (argc >= 3)
    {
        baslangic = sehirBul(argv[1]);
        hedef = sehirBul(argv[2]);
    }
    if (baslangic < 0 || hedef < 0)
    {
        const char *bulunamayan = (baslangic < 0 || argc == 2) ? argv[1] : argv[2];
        printf("Il bulunamadi: \"%s\"\n", bulunamayan);
        printf("Ornek: rota.exe izmir trabzon  ya da  rota.exe 35 61\n\nHaritadaki iller:\n");
        for (int i = 0; i < SEHIR_SAYISI; i++)
        {
            /* %-15s bayt sayar; UTF-8 Turkce harfler 2 bayt oldugu icin elle hizala */
            int gorunen = 0;
            for (const unsigned char *p = (const unsigned char *)sehirler[i].ad; *p; p++)
                if ((*p & 0xC0) != 0x80)
                    gorunen++;
            printf("  %02d %s%*s%s", sehirler[i].plaka, sehirler[i].ad, 15 - gorunen, "",
                   (i % 4 == 3) ? "\n" : "");
        }
        printf("\n");
        return 1;
    }
    if (baslangic == hedef)
    {
        printf("Baslangic ve hedef ayni il (%s), yola cikmaya gerek yok :)\n", sehirler[baslangic].ad);
        return 0;
    }

    signal(SIGINT, kesmeYakala);
    terminalHazirla();
    grafKur();

    char baslik[128];
    snprintf(baslik, sizeof(baslik), "Yol Haritasi  |  %d il, %d yol", SEHIR_SAYISI, yolSayisi);
    baslikYaz(baslik);
    haritaHazirla();
    sehirleriCiz();
    yollariCiz();

    sehirCiz(baslangic, 231, 16);
    sehirCiz(hedef, 231, 16);
    bekle(600);
    snprintf(baslik, sizeof(baslik), "Yol Haritasi  |  Dijkstra en kisa yolu ariyor: %s -> %s",
             sehirler[baslangic].ad, sehirler[hedef].ad);
    baslikYaz(baslik);
    if (dijkstra(baslangic, hedef))
    {
        bekle(500);
        snprintf(baslik, sizeof(baslik), "Yol Haritasi  |  Yola cikiliyor: %s -> %s, %d km",
                 sehirler[baslangic].ad, sehirler[hedef].ad, mesafe[hedef]);
        baslikYaz(baslik);
        rotaCikar(hedef);
        araciYurut();
        snprintf(baslik, sizeof(baslik), "Yol Haritasi  |  Varildi: %s -> %s",
                 sehirler[baslangic].ad, sehirler[hedef].ad);
        baslikYaz(baslik);
        ozetYaz();
    }

    grafSil();
    terminalBirak();
    return 0;
}
