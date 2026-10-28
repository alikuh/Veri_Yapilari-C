/*
 * labirent.c - Canli Labirent
 *
 * Terminalde gozunun onunde bir labirent kazilir ve cozulur.
 * Derle:  gcc -Wall -O2 labirent.c -o labirent.exe
 * Calistir: .\labirent.exe        (her seferinde yeni labirent)
 *           .\labirent.exe 42     (42 tohumuyla hep ayni labirent)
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
#define ALT_BOSLUK 6 /* istatistik paneli icin ayrilan satir sayisi */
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

/* ---------- Kuyruk (Queue): dairesel (circular) dizi ---------- */

typedef struct
{
    Konum *veri;
    int bas;  /* siradaki cikacak elemanin indisi */
    int son;  /* siradaki eklenecek yerin indisi */
    int adet;
    int kapasite;
} Kuyruk;

void kuyrukOlustur(Kuyruk *k, int kapasite)
{
    k->veri = malloc(kapasite * sizeof(Konum));
    k->bas = k->son = k->adet = 0;
    k->kapasite = kapasite;
}

int kuyrukEkle(Kuyruk *k, Konum x) /* enqueue; doluysa 0 doner */
{
    if (k->adet == k->kapasite)
        return 0;
    k->veri[k->son] = x;
    k->son = (k->son + 1) % k->kapasite; /* sona gelince basa sar */
    k->adet++;
    return 1;
}

Konum kuyrukCikar(Kuyruk *k) /* dequeue */
{
    Konum x = k->veri[k->bas];
    k->bas = (k->bas + 1) % k->kapasite;
    k->adet--;
    return x;
}

int kuyrukBosMu(Kuyruk *k)
{
    return k->adet == 0;
}

void kuyrukYoket(Kuyruk *k)
{
    free(k->veri);
    k->veri = NULL;
    k->bas = k->son = k->adet = k->kapasite = 0;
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

/* Ctrl+C ile kesilirse imleci gorunmez, renkleri bozuk birakmayalim */
void kesmeYakala(int sinyal)
{
    (void)sinyal;
    fflush(stdout);
    printf("\x1b[0m\x1b[?25h\x1b[%d;1H\nYarida kesildi.\n", 999);
    fflush(stdout);
    exit(1);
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

/* ---------- Uretim: yigin ile derinlik oncelikli geri izleme ---------- */

int dr[4] = {-1, 0, 1, 0};
int dc[4] = {0, 1, 0, -1};
int gecikme = 6;
int uretimAdimi = 0;

void labirentKaz()
{
    Yigin yigin;
    yiginOlustur(&yigin, 16);

    Konum baslangic = {1, 1};
    harita[1][1] = YOL;
    yiginEkle(&yigin, baslangic);
    hucreCiz(1, 1, RENK_KAZICI);

    while (!yiginBosMu(&yigin))
    {
        Konum simdiki = yiginTepe(&yigin);

        /* Henuz kazilmamis komsu hucreleri (2 adim otede) topla */
        int adaylar[4], adaySayisi = 0;
        for (int y = 0; y < 4; y++)
        {
            int nr = simdiki.r + 2 * dr[y];
            int nc = simdiki.c + 2 * dc[y];
            if (nr > 0 && nr < satirSayisi - 1 && nc > 0 && nc < sutunSayisi - 1 && harita[nr][nc] == DUVAR)
            {
                adaylar[adaySayisi++] = y;
            }
        }

        hucreCiz(simdiki.r, simdiki.c, RENK_YOL);

        if (adaySayisi == 0)
        {
            /* Cikmaz sokak: geri don */
            yiginCikar(&yigin);
            if (!yiginBosMu(&yigin))
            {
                Konum onceki = yiginTepe(&yigin);
                hucreCiz(onceki.r, onceki.c, RENK_KAZICI);
            }
        }
        else
        {
            /* Rastgele bir yon sec, aradaki duvari yik */
            int y = adaylar[rand() % adaySayisi];
            Konum yeni = {simdiki.r + 2 * dr[y], simdiki.c + 2 * dc[y]};
            harita[simdiki.r + dr[y]][simdiki.c + dc[y]] = YOL;
            harita[yeni.r][yeni.c] = YOL;
            hucreCiz(simdiki.r + dr[y], simdiki.c + dc[y], RENK_YOL);
            hucreCiz(yeni.r, yeni.c, RENK_KAZICI);
            yiginEkle(&yigin, yeni);
        }

        uretimAdimi++;
        fflush(stdout);
        bekle(gecikme);
    }

    yiginYoket(&yigin);
}

/* ---------- Cozum: kuyruk ile genislik oncelikli arama (BFS) ---------- */

int gokkusagi[] = {196, 202, 208, 214, 220, 226, 190, 154, 118, 82, 46, 47, 48, 49, 50,
                   51, 45, 39, 33, 27, 21, 57, 93, 129, 165, 201, 200, 199, 198, 197};
#define GOKKUSAGI_UZUNLUK (int)(sizeof(gokkusagi) / sizeof(gokkusagi[0]))

int mesafe[MAKS_SATIR][MAKS_SUTUN];  /* baslangica uzaklik, -1 = ziyaret edilmedi */
Konum onceki[MAKS_SATIR][MAKS_SUTUN]; /* yolu geri izlemek icin: buraya nereden geldik */
int ziyaretSayisi = 0;

/* BFS hedefe ulasirsa 1 doner. Ayni uzakliktaki hucreler ayni renge boyanir,
   boylece arama ekranda halka halka yayilan bir dalga gibi gorunur. */
int labirentCoz(Konum baslangic, Konum hedef)
{
    for (int r = 0; r < satirSayisi; r++)
        for (int c = 0; c < sutunSayisi; c++)
            mesafe[r][c] = -1;

    Kuyruk kuyruk;
    kuyrukOlustur(&kuyruk, satirSayisi * sutunSayisi);

    mesafe[baslangic.r][baslangic.c] = 0;
    kuyrukEkle(&kuyruk, baslangic);
    int bulundu = 0;
    int sonKatman = 0;

    while (!kuyrukBosMu(&kuyruk))
    {
        Konum simdiki = kuyrukCikar(&kuyruk);
        int d = mesafe[simdiki.r][simdiki.c];
        ziyaretSayisi++;

        if (d != sonKatman) /* yeni bir katmana gectik: ekrani guncelle */
        {
            sonKatman = d;
            fflush(stdout);
            bekle(gecikme);
        }

        hucreCiz(simdiki.r, simdiki.c, gokkusagi[(d / 2) % GOKKUSAGI_UZUNLUK]);

        if (simdiki.r == hedef.r && simdiki.c == hedef.c)
        {
            bulundu = 1;
            break;
        }

        for (int y = 0; y < 4; y++)
        {
            int nr = simdiki.r + dr[y];
            int nc = simdiki.c + dc[y];
            if (harita[nr][nc] == YOL && mesafe[nr][nc] == -1)
            {
                mesafe[nr][nc] = d + 1;
                onceki[nr][nc] = simdiki;
                kuyrukEkle(&kuyruk, (Konum){nr, nc});
            }
        }
    }

    fflush(stdout);
    kuyrukYoket(&kuyruk);
    return bulundu;
}

/* ---------- En kisa yol: onceki[] zincirini yigin ile ters cevir ---------- */

#define RENK_ROTA 231

void emojiCiz(int r, int c, int renk, const char *emoji)
{
    printf("\x1b[%d;%dH\x1b[48;5;%dm%s", r + UST_BOSLUK + 1, c * 2 + 1, renk, emoji);
}

/* onceki[] hedeften baslangica dogru gider. Yigina atip geri cekince
   sira kendiliginden baslangictan hedefe dogru olur. */
void fareyiKostur(Konum baslangic, Konum hedef)
{
    Yigin rota;
    yiginOlustur(&rota, 64);

    Konum k = hedef;
    while (k.r != baslangic.r || k.c != baslangic.c)
    {
        yiginEkle(&rota, k);
        k = onceki[k.r][k.c];
    }
    yiginEkle(&rota, baslangic);

    /* Yol ne kadar uzun olursa olsun kosu ~3 saniye sursun */
    int adimGecikmesi = 3000 / rota.tepe;
    if (adimGecikmesi < 5)
        adimGecikmesi = 5;
    if (adimGecikmesi > 60)
        adimGecikmesi = 60;

    emojiCiz(hedef.r, hedef.c, RENK_ROTA, "\xF0\x9F\xA7\x80"); /* peynir */
    fflush(stdout);
    bekle(400);

    Konum fare = yiginCikar(&rota);
    emojiCiz(fare.r, fare.c, RENK_ROTA, "\xF0\x9F\x90\xAD"); /* fare */
    fflush(stdout);
    bekle(400);

    while (!yiginBosMu(&rota))
    {
        Konum sonraki = yiginCikar(&rota);
        hucreCiz(fare.r, fare.c, RENK_ROTA);
        emojiCiz(sonraki.r, sonraki.c, RENK_ROTA, "\xF0\x9F\x90\xAD");
        fare = sonraki;
        fflush(stdout);
        bekle(adimGecikmesi);
    }

    yiginYoket(&rota);
}

/* ---------- Istatistik paneli ---------- */

/* Gercek (duvar saati) zamani milisaniye olarak; clock() Linux'ta bekleme suresini saymaz */
double simdiMs()
{
#ifdef _WIN32
    return (double)GetTickCount64();
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
#endif
}

void panelYaz(Konum hedef, double sure)
{
    int hucreSayisi = ((satirSayisi - 1) / 2) * ((sutunSayisi - 1) / 2);
    int yolUzunlugu = mesafe[hedef.r][hedef.c];
    int satir = satirSayisi + UST_BOSLUK + 2;

    printf("\x1b[0m\x1b[%d;1H", satir);
    printf("\x1b[1;97mLabirent:\x1b[0m %d x %d hucre (%d oda)   \x1b[1;97mSure:\x1b[0m %.1f sn\n",
           (sutunSayisi - 1) / 2, (satirSayisi - 1) / 2, hucreSayisi, sure);
    printf("\x1b[38;5;214mYigin\x1b[0m  kazarken %d adim atti (her odaya bir girip bir cikti)\n",
           uretimAdimi);
    printf("\x1b[38;5;39mKuyruk\x1b[0m hedefi bulana kadar %d kareye bakti (%%%d)\n",
           ziyaretSayisi, 100 * ziyaretSayisi / (satirSayisi * sutunSayisi));
    printf("\x1b[38;5;231mFare\x1b[0m   en kisa yoldan %d adimda peynire ulasti\n", yolUzunlugu);
    fflush(stdout);
}

int main(int argc, char *argv[])
{
    /* Ayni tohum her zaman ayni labirenti uretir: .\labirent.exe 42 */
    unsigned tohum = (argc > 1) ? (unsigned)strtoul(argv[1], NULL, 10) : (unsigned)time(NULL);
    srand(tohum);

    double basla = simdiMs();
    signal(SIGINT, kesmeYakala);
    terminalHazirla();
    baslikYaz("Canli Labirent  |  1/2  Yigin labirenti kaziyor...");
    haritaHazirla();

    /* Buyuk labirentte de, kucukte de animasyon birkac saniye sursun */
    int odaSayisi = ((satirSayisi - 1) / 2) * ((sutunSayisi - 1) / 2);
    gecikme = 4000 / (2 * odaSayisi);
    if (gecikme < 1)
        gecikme = 1;
    if (gecikme > 25)
        gecikme = 25;

    labirentKaz();

    Konum baslangic = {1, 1};
    Konum hedef = {satirSayisi - 2, sutunSayisi - 2};
    bekle(500);
    baslikYaz("Canli Labirent  |  2/2  Kuyruk cikisi ariyor...");
    if (labirentCoz(baslangic, hedef))
    {
        baslikYaz("Canli Labirent  |  En kisa yol bulundu, fare peynire kosuyor!");
        fareyiKostur(baslangic, hedef);
        baslikYaz("Canli Labirent  |  Bitti!");
        panelYaz(hedef, (simdiMs() - basla) / 1000.0);
        printf("\x1b[2mAyni labirenti tekrar gormek icin: labirent.exe %u\x1b[0m", tohum);
    }
    terminalBirak();
    return 0;
}
