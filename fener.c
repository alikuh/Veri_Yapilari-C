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

/* ---------- Union-Find (ayrik kumeler) ----------
 * Her eleman bir agacta; kokleri ayni olanlar ayni kumede.
 * Yol kisaltma ve dereceye gore birlestirme sayesinde islemler neredeyse O(1).
 */

typedef struct
{
    int *ebeveyn;
    int *derece;
    int kumeSayisi;
} AyrikKume;

void kumeOlustur(AyrikKume *k, int n)
{
    k->ebeveyn = malloc(n * sizeof(int));
    k->derece = calloc(n, sizeof(int));
    k->kumeSayisi = n;
    for (int i = 0; i < n; i++)
        k->ebeveyn[i] = i;
}

int kumeBul(AyrikKume *k, int x)
{
    while (k->ebeveyn[x] != x)
    {
        k->ebeveyn[x] = k->ebeveyn[k->ebeveyn[x]]; /* yol kisaltma */
        x = k->ebeveyn[x];
    }
    return x;
}

/* Iki kume gercekten birlestiyse 1, zaten aynilarsa 0 doner */
int kumeBirlestir(AyrikKume *k, int a, int b)
{
    a = kumeBul(k, a);
    b = kumeBul(k, b);
    if (a == b)
        return 0;
    if (k->derece[a] < k->derece[b])
    {
        int gecici = a;
        a = b;
        b = gecici;
    }
    k->ebeveyn[b] = a;
    if (k->derece[a] == k->derece[b])
        k->derece[a]++;
    k->kumeSayisi--;
    return 1;
}

void kumeYoket(AyrikKume *k)
{
    free(k->ebeveyn);
    free(k->derece);
}

/* ---------- Odalar: zemin hucrelerini Union-Find ile grupla ---------- */

#define MAKS_ODA 512

typedef struct
{
    int boyut;
    long toplamY, toplamX; /* agirlik merkezini bulmak icin */
    int capaY, capaX;      /* merkeze en yakin zemin hucresi; tuneller buradan cikar */
} Oda;

Oda odalar[MAKS_ODA];
int odaSayisi = 0;
int hucreOdasi[MAKS_Y][MAKS_X]; /* hucrenin oda numarasi, duvarsa -1 */

/* Renk tonunda 97 derece atlayarak yan yana numaralara hep farkli renk ver */
void odaRengi(int oda, int *r, int *g, int *b)
{
    int ton = (oda * 97) % 360;
    int bolge = ton / 60, f = (ton % 60) * 255 / 60;
    int duzey[6][3] = {{255, f, 0}, {255 - f, 255, 0}, {0, 255, f},
                       {0, 255 - f, 255}, {f, 0, 255}, {255, 0, 255 - f}};
    *r = 60 + duzey[bolge][0] * 3 / 4;
    *g = 60 + duzey[bolge][1] * 3 / 4;
    *b = 60 + duzey[bolge][2] * 3 / 4;
}

void odalariBul()
{
    AyrikKume kume;
    kumeOlustur(&kume, yukseklik * genislik);

    /* Her zemin hucresini sag ve alt komsusuyla birlestir */
    for (int y = 0; y < yukseklik; y++)
        for (int x = 0; x < genislik; x++)
        {
            if (harita[y][x] != ZEMIN)
                continue;
            if (x + 1 < genislik && harita[y][x + 1] == ZEMIN)
                kumeBirlestir(&kume, y * genislik + x, y * genislik + x + 1);
            if (y + 1 < yukseklik && harita[y + 1][x] == ZEMIN)
                kumeBirlestir(&kume, y * genislik + x, (y + 1) * genislik + x);
        }

    /* Her farkli koke bir oda numarasi ver */
    int *kokOdasi = malloc(yukseklik * genislik * sizeof(int));
    for (int i = 0; i < yukseklik * genislik; i++)
        kokOdasi[i] = -1;

    odaSayisi = 0;
    for (int y = 0; y < yukseklik; y++)
        for (int x = 0; x < genislik; x++)
        {
            hucreOdasi[y][x] = -1;
            if (harita[y][x] != ZEMIN)
                continue;
            int kok = kumeBul(&kume, y * genislik + x);
            if (kokOdasi[kok] == -1 && odaSayisi < MAKS_ODA)
            {
                kokOdasi[kok] = odaSayisi;
                odalar[odaSayisi++] = (Oda){0, 0, 0, 0, 0};
            }
            int oda = kokOdasi[kok];
            if (oda == -1)
            {
                harita[y][x] = DUVAR; /* oda siniri asildi: kopuk kalmasin diye duvar yap */
                continue;
            }
            hucreOdasi[y][x] = oda;
            odalar[oda].boyut++;
            odalar[oda].toplamY += y;
            odalar[oda].toplamX += x;
        }

    free(kokOdasi);
    kumeYoket(&kume);
}

void odalariBoya()
{
    for (int oda = 0; oda < odaSayisi; oda++)
    {
        int r, g, b;
        odaRengi(oda, &r, &g, &b);
        for (int y = 0; y < yukseklik; y++)
            for (int x = 0; x < genislik; x++)
                if (hucreOdasi[y][x] == oda)
                    hucreBoya(y, x, r, g, b);
        fflush(stdout);
        bekle(250);
    }
}

/* Birkac hucrelik kirinti odalar tunele degmez: kirmizi yanip duvara donusur */
#define KUCUK_ODA 8

int kucukOdaSayisi = 0;

void kirintilariTemizle()
{
    int vardi = 0;
    for (int y = 0; y < yukseklik; y++)
        for (int x = 0; x < genislik; x++)
        {
            int oda = hucreOdasi[y][x];
            if (oda >= 0 && odalar[oda].boyut < KUCUK_ODA)
            {
                hucreBoya(y, x, 230, 40, 40);
                harita[y][x] = DUVAR;
                vardi = 1;
            }
        }
    for (int oda = 0; oda < odaSayisi; oda++)
        if (odalar[oda].boyut < KUCUK_ODA)
            kucukOdaSayisi++;

    if (!vardi)
        return;
    fflush(stdout);
    bekle(500);
    odalariBul(); /* kalan odalari yeniden numarala */
    for (int y = 0; y < yukseklik; y++)
        for (int x = 0; x < genislik; x++)
            if (harita[y][x] == DUVAR)
                hucreBoya(y, x, 28, 28, 36);
    odalariBoya();
}

/* ---------- Kruskal: odalari en kisa tunellerle bagla ---------- */

typedef struct
{
    int a, b;
    int uzunluk;
} TunelAdayi;

int tunelSayisi = 0, tunelHucresi = 0;

/* Her odanin agirlik merkezine en yakin zemin hucresi (merkez duvara denk gelebilir) */
void capalariBul()
{
    long enIyi[MAKS_ODA];
    for (int i = 0; i < odaSayisi; i++)
        enIyi[i] = -1;

    for (int y = 0; y < yukseklik; y++)
        for (int x = 0; x < genislik; x++)
        {
            int oda = hucreOdasi[y][x];
            if (oda < 0)
                continue;
            long dy = y - odalar[oda].toplamY / odalar[oda].boyut;
            long dx = x - odalar[oda].toplamX / odalar[oda].boyut;
            long d = dy * dy + dx * dx;
            if (enIyi[oda] < 0 || d < enIyi[oda])
            {
                enIyi[oda] = d;
                odalar[oda].capaY = y;
                odalar[oda].capaX = x;
            }
        }
}

int tunelKarsilastir(const void *p, const void *q)
{
    return ((const TunelAdayi *)p)->uzunluk - ((const TunelAdayi *)q)->uzunluk;
}

/* Her odayi, ait oldugu kumenin rengine boya: birlesen odalar ayni renge doner */
void kumeleriBoya(AyrikKume *kume)
{
    for (int y = 0; y < yukseklik; y++)
        for (int x = 0; x < genislik; x++)
        {
            if (hucreOdasi[y][x] < 0)
                continue;
            int r, g, b;
            odaRengi(kumeBul(kume, hucreOdasi[y][x]), &r, &g, &b);
            hucreBoya(y, x, r, g, b);
        }
    fflush(stdout);
}

/* Bir hucreyi tunel olarak ac. Yol uzerinde baska oda varsa o da kumeye katilir. */
void tunelAdimi(AyrikKume *kume, int oda, int y, int x)
{
    if (harita[y][x] == DUVAR)
    {
        harita[y][x] = ZEMIN;
        hucreOdasi[y][x] = oda;
        tunelHucresi++;
        hucreBoya(y, x, 255, 255, 255);
        fflush(stdout);
        bekle(18);
    }
    else if (hucreOdasi[y][x] >= 0)
    {
        kumeBirlestir(kume, oda, hucreOdasi[y][x]);
    }
}

/* Once yatay, sonra dikey giden L seklinde tunel */
void tunelKaz(AyrikKume *kume, int a, int b)
{
    int y = odalar[a].capaY, x = odalar[a].capaX;
    int hedefY = odalar[b].capaY, hedefX = odalar[b].capaX;

    while (x != hedefX)
    {
        x += (hedefX > x) ? 1 : -1;
        tunelAdimi(kume, a, y, x);
    }
    while (y != hedefY)
    {
        y += (hedefY > y) ? 1 : -1;
        tunelAdimi(kume, a, y, x);
    }
}

void odalariBagla()
{
    capalariBul();

    int adaySayisi = odaSayisi * (odaSayisi - 1) / 2, n = 0;
    TunelAdayi *adaylar = malloc((adaySayisi + 1) * sizeof(TunelAdayi));
    for (int a = 0; a < odaSayisi; a++)
        for (int b = a + 1; b < odaSayisi; b++)
        {
            int uzunluk = abs(odalar[a].capaY - odalar[b].capaY) + abs(odalar[a].capaX - odalar[b].capaX);
            adaylar[n++] = (TunelAdayi){a, b, uzunluk};
        }
    qsort(adaylar, n, sizeof(TunelAdayi), tunelKarsilastir);

    AyrikKume kume;
    kumeOlustur(&kume, odaSayisi > 0 ? odaSayisi : 1);
    for (int i = 0; i < n && kume.kumeSayisi > 1; i++)
    {
        /* Ayni kumedeki iki odayi baglamak dongu yaratir: atla */
        if (!kumeBirlestir(&kume, adaylar[i].a, adaylar[i].b))
            continue;
        tunelKaz(&kume, adaylar[i].a, adaylar[i].b);
        tunelSayisi++;
        kumeleriBoya(&kume);
        bekle(250);
    }

    kumeYoket(&kume);
    free(adaylar);
}

/* ---------- Kuyruk (Queue): dairesel dizi ---------- */

typedef struct
{
    int *veri; /* hucreler y * genislik + x olarak tutulur */
    int bas, son, adet, kapasite;
} Kuyruk;

void kuyrukOlustur(Kuyruk *k, int kapasite)
{
    k->veri = malloc(kapasite * sizeof(int));
    k->bas = k->son = k->adet = 0;
    k->kapasite = kapasite;
}

void kuyrukEkle(Kuyruk *k, int deger)
{
    k->veri[k->son] = deger;
    k->son = (k->son + 1) % k->kapasite;
    k->adet++;
}

int kuyrukCikar(Kuyruk *k)
{
    int deger = k->veri[k->bas];
    k->bas = (k->bas + 1) % k->kapasite;
    k->adet--;
    return deger;
}

void kuyrukYoket(Kuyruk *k)
{
    free(k->veri);
}

/* ---------- Fenerler: bagli liste, isik BFS ile yayilir ---------- */

#define ISIK_YARICAP 9

typedef struct Fener
{
    int y, x;
    int no;
    struct Fener *sonraki;
} Fener;

Fener *fenerler = NULL; /* listenin basi: en son yakilan fener */
int fenerSayisi = 0;

double isik[MAKS_Y][MAKS_X]; /* hucrenin parlakligi, 0 = zifiri karanlik */
int sahip[MAKS_Y][MAKS_X];   /* hucreyi en cok aydinlatan fenerin numarasi */
char fenerVar[MAKS_Y][MAKS_X];

int dy4[4] = {-1, 0, 1, 0};
int dx4[4] = {0, 1, 0, -1};

/* Parlakligi sicak bir fener rengine cevir. Kademeli yuvarlama, gereksiz
   ekran yazimini azaltir. */
void zeminBoya(int y, int x, double parlaklik)
{
    if (fenerVar[y][x])
        return;
    int kademe = (int)(parlaklik * 48 + 0.5);
    hucreBoya(y, x, kademe * 255 / 48, kademe * 190 / 48, kademe * 90 / 48);
}

double *titreme = NULL; /* her fenerin o anki gucu; NULL iken hepsi tam guc */

/* Hucrenin o anki isigi: kalici parlaklik x sahibi olan fenerin titremesi */
double hucreIsigi(int y, int x)
{
    return titreme == NULL ? isik[y][x] : isik[y][x] * titreme[sahip[y][x]];
}

/* Duvar kendi isik uretmez: 8 komsusundaki en parlak zeminin isigini soluk bir
   tas rengiyle yansitir */
void duvarBoya(int y, int x)
{
    double enParlak = 0;
    for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++)
        {
            int ny = y + dy, nx = x + dx;
            if (ny < 0 || ny >= yukseklik || nx < 0 || nx >= genislik)
                continue;
            if (harita[ny][nx] == ZEMIN && hucreIsigi(ny, nx) > enParlak)
                enParlak = hucreIsigi(ny, nx);
        }
    int kademe = (int)(enParlak * 48 + 0.5);
    hucreBoya(y, x, kademe * 95 / 48, kademe * 78 / 48, kademe * 66 / 48);
}

/* Bir zemin hucresi parlayinca cevresindeki duvarlar da guncellenir */
void cevreDuvarlariBoya(int y, int x)
{
    for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++)
        {
            int ny = y + dy, nx = x + dx;
            if (ny >= 0 && ny < yukseklik && nx >= 0 && nx < genislik && harita[ny][nx] == DUVAR)
                duvarBoya(ny, nx);
        }
}

void fenerCiz(Fener *f)
{
    printf("\x1b[%d;%dH\x1b[48;2;255;210;120m\xF0\x9F\x92\xA1\x1b[0m", f->y + UST_BOSLUK + 1, f->x * 2 + 1); /* ampul */
}

/* Ayni uzakliktaki hucreler ayni anda yanar; ekranda halka halka yayilan isik */
void fenerYak(int y, int x)
{
    Fener *f = malloc(sizeof(Fener));
    f->y = y;
    f->x = x;
    f->no = fenerSayisi++;
    f->sonraki = fenerler; /* listenin basina ekle: O(1) */
    fenerler = f;

    fenerVar[y][x] = 1;
    isik[y][x] = 1.0;
    sahip[y][x] = f->no;
    fenerCiz(f);
    cevreDuvarlariBoya(y, x);

    static int uzaklik[MAKS_Y][MAKS_X];
    for (int i = 0; i < yukseklik; i++)
        for (int j = 0; j < genislik; j++)
            uzaklik[i][j] = -1;

    Kuyruk kuyruk;
    kuyrukOlustur(&kuyruk, yukseklik * genislik);
    uzaklik[y][x] = 0;
    kuyrukEkle(&kuyruk, y * genislik + x);

    int sonKatman = 0;
    while (kuyruk.adet > 0)
    {
        int hucre = kuyrukCikar(&kuyruk);
        int cy = hucre / genislik, cx = hucre % genislik;
        int d = uzaklik[cy][cx];

        if (d != sonKatman)
        {
            sonKatman = d;
            fflush(stdout);
            bekle(20);
        }

        /* Isik uzakliga gore karesel azalir; en uzakta bile hafifce gorunur */
        double oran = 1.0 - (double)d / (ISIK_YARICAP + 1);
        double parlaklik = 0.12 + 0.88 * oran * oran;
        if (parlaklik > isik[cy][cx])
        {
            isik[cy][cx] = parlaklik;
            sahip[cy][cx] = f->no;
            zeminBoya(cy, cx, parlaklik);
            cevreDuvarlariBoya(cy, cx);
        }

        if (d == ISIK_YARICAP)
            continue;
        for (int yon = 0; yon < 4; yon++)
        {
            int ny = cy + dy4[yon], nx = cx + dx4[yon];
            if (harita[ny][nx] == ZEMIN && uzaklik[ny][nx] == -1)
            {
                uzaklik[ny][nx] = d + 1;
                kuyrukEkle(&kuyruk, ny * genislik + nx);
            }
        }
    }

    fflush(stdout);
    kuyrukYoket(&kuyruk);
}

/* Cok kaynakli BFS: tum fenerler ayni anda kuyruga girer, boylece her hucre
   en yakin fenere olan uzakligini alir. En uzak hucre en karanlik noktadir.
   Hicbir fenere ulasamayan hucre varsa onu tercih eder. Donus: en buyuk uzaklik. */
int enKaranlikNokta(int *enY, int *enX)
{
    static int uzaklik[MAKS_Y][MAKS_X];
    for (int y = 0; y < yukseklik; y++)
        for (int x = 0; x < genislik; x++)
            uzaklik[y][x] = -1;

    Kuyruk kuyruk;
    kuyrukOlustur(&kuyruk, yukseklik * genislik);
    for (Fener *f = fenerler; f != NULL; f = f->sonraki)
    {
        uzaklik[f->y][f->x] = 0;
        kuyrukEkle(&kuyruk, f->y * genislik + f->x);
    }

    int enBuyuk = 0;
    while (kuyruk.adet > 0)
    {
        int hucre = kuyrukCikar(&kuyruk);
        int cy = hucre / genislik, cx = hucre % genislik;
        if (uzaklik[cy][cx] > enBuyuk)
        {
            enBuyuk = uzaklik[cy][cx];
            *enY = cy;
            *enX = cx;
        }
        for (int yon = 0; yon < 4; yon++)
        {
            int ny = cy + dy4[yon], nx = cx + dx4[yon];
            if (harita[ny][nx] == ZEMIN && uzaklik[ny][nx] == -1)
            {
                uzaklik[ny][nx] = uzaklik[cy][cx] + 1;
                kuyrukEkle(&kuyruk, ny * genislik + nx);
            }
        }
    }
    kuyrukYoket(&kuyruk);

    for (int y = 0; y < yukseklik; y++)
        for (int x = 0; x < genislik; x++)
            if (harita[y][x] == ZEMIN && uzaklik[y][x] == -1)
            {
                *enY = y;
                *enX = x;
                return yukseklik * genislik; /* baglantisiz hucre: en karanliktan da karanlik */
            }
    return enBuyuk;
}

/* Isigin ulasmadigi hucre kalmayana kadar en karanlik noktaya fener koy */
void magarayiAydinlat()
{
    fenerYak(odalar[0].capaY, odalar[0].capaX);
    bekle(300);

    int y = 0, x = 0;
    while (enKaranlikNokta(&y, &x) > ISIK_YARICAP)
    {
        fenerYak(y, x);
        char baslik[96];
        snprintf(baslik, sizeof(baslik), "Karanlik Magara  |  4/4  En karanlik noktaya fener: %d", fenerSayisi);
        baslikYaz(baslik);
        bekle(180);
    }
}

/* Her fener kendi hedef gucune dogru yumusakca kayar: alev gibi titrer */
void fenerleriTitret(int kareSayisi)
{
    titreme = malloc(fenerSayisi * sizeof(double));
    for (int i = 0; i < fenerSayisi; i++)
        titreme[i] = 1.0;

    for (int kare = 0; kare < kareSayisi; kare++)
    {
        for (int i = 0; i < fenerSayisi; i++)
        {
            double hedef = 0.70 + (rand() % 31) / 100.0;
            titreme[i] += (hedef - titreme[i]) * 0.5;
        }
        for (int y = 0; y < yukseklik; y++)
            for (int x = 0; x < genislik; x++)
            {
                if (harita[y][x] == ZEMIN)
                    zeminBoya(y, x, hucreIsigi(y, x));
                else
                    duvarBoya(y, x);
            }
        fflush(stdout);
        bekle(70);
    }

    free(titreme);
    titreme = NULL;

    /* Titreme bitince kalici parlakliga don */
    for (int y = 0; y < yukseklik; y++)
        for (int x = 0; x < genislik; x++)
        {
            if (harita[y][x] == ZEMIN)
                zeminBoya(y, x, isik[y][x]);
            else
                duvarBoya(y, x);
        }
    fflush(stdout);
}

/* ---------- Ozet paneli ---------- */

void ozetYaz(unsigned tohum)
{
    int zemin = 0, aydinlik = 0;
    for (int y = 0; y < yukseklik; y++)
        for (int x = 0; x < genislik; x++)
            if (harita[y][x] == ZEMIN)
            {
                zemin++;
                if (isik[y][x] > 0)
                    aydinlik++;
            }

    printf("\x1b[0m\x1b[%d;1H", yukseklik + UST_BOSLUK + 2);
    printf("\x1b[1;97mMagara:\x1b[0m %d x %d, %d zemin hucresi\n", genislik, yukseklik, zemin);
    printf("\x1b[38;5;213mUnion-Find\x1b[0m %d oda buldu, %d kirinti oda duvar oldu\n", odaSayisi, kucukOdaSayisi);
    printf("\x1b[38;5;51mKruskal\x1b[0m    %d tunel kazdi (%d hucre)\n", tunelSayisi, tunelHucresi);
    printf("\x1b[38;5;220mBFS\x1b[0m        %d fenerle zeminin %%%d'ini aydinlatti\n",
           fenerSayisi, zemin > 0 ? 100 * aydinlik / zemin : 0);
    printf("\x1b[2mAyni magarayi tekrar gormek icin: fener.exe %u\x1b[0m", tohum);
    fflush(stdout);
}

void fenerleriSil()
{
    while (fenerler != NULL)
    {
        Fener *sonraki = fenerler->sonraki;
        free(fenerler);
        fenerler = sonraki;
    }
}

void herSeyiKarart()
{
    for (int y = 0; y < yukseklik; y++)
        for (int x = 0; x < genislik; x++)
            hucreBoya(y, x, 0, 0, 0);
    fflush(stdout);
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

    baslikYaz("Karanlik Magara  |  2/4  Union-Find kopuk odalari buluyor...");
    odalariBul();
    odalariBoya();
    kirintilariTemizle();
    if (odaSayisi == 0)
    {
        baslikYaz("Bu tohumda hic oda cikmadi, baska bir tohum dene.");
        printf("\x1b[%d;1H", yukseklik + UST_BOSLUK + 1);
        terminalBirak();
        return 1;
    }

    baslikYaz("Karanlik Magara  |  3/4  Kruskal odalari en kisa tunellerle bagliyor...");
    odalariBagla();
    bekle(800);

    baslikYaz("Karanlik Magara  |  4/4  Isiklar sondu...");
    herSeyiKarart();
    bekle(1000);
    magarayiAydinlat();
    baslikYaz("Karanlik Magara  |  Her yer aydinlandi!");
    fenerleriTitret(60);
    ozetYaz(tohum);
    fenerleriSil();

    terminalBirak();
    return 0;
}
