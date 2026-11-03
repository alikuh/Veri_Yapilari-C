/*
 * avl.c - Dengeli Agac
 *
 * Sirali sayilar normal ikili arama agacini bagli listeye cevirir. AVL agaci
 * her eklemede kendini dondurerek dengeler. Ikisi gozunun onunde yarisir.
 * Derle:  gcc -Wall -O2 avl.c -o avl.exe
 * Calistir: .\avl.exe              gosteri: merdiven BST'ye karsi AVL, dort dondurme turu
 *           .\avl.exe oyna         kendi sayilarini ekle, sil, ara
 *           .\avl.exe yaris [n]    n sayida iki agaci yaristir (varsayilan 20000)
 *           .\avl.exe test         300.000 rastgele islemle dogruluk testi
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

int animasyon = 1; /* cikti dosyaya ya da boruya gidiyorsa ekran temizlenmez, beklenmez */

/* ---------- Terminal ---------- */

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

void duraklat(int ms)
{
    fflush(stdout);
    if (animasyon)
        bekle(ms);
}

void ekraniTemizle()
{
    if (animasyon)
        printf("\x1b[2J\x1b[H");
    else
        printf("\n");
}

/* ---------- Dugum ---------- */

typedef struct Dugum
{
    int deger;
    int yukseklik; /* yaprak 1, bos agac 0 */
    struct Dugum *sol, *sag;
} Dugum;

Dugum *dugumOlustur(int deger)
{
    Dugum *d = malloc(sizeof(Dugum));
    d->deger = deger;
    d->yukseklik = 1;
    d->sol = d->sag = NULL;
    return d;
}

int yukseklik(Dugum *d)
{
    return d == NULL ? 0 : d->yukseklik;
}

void yukseklikGuncelle(Dugum *d)
{
    int sol = yukseklik(d->sol), sag = yukseklik(d->sag);
    d->yukseklik = 1 + (sol > sag ? sol : sag);
}

/* Denge faktoru: sol yukseklik - sag yukseklik. AVL'de hep -1, 0 ya da 1 */
int denge(Dugum *d)
{
    return d == NULL ? 0 : yukseklik(d->sol) - yukseklik(d->sag);
}

/* ---------- Dondurmeler ----------
 *
 *   Saga dondurme:        y              x
 *                        / \            / \
 *                       x   C   ->     A   y
 *                      / \                / \
 *                     A   B              B   C
 *
 * Siralama (A < x < B < y < C) degismez, sadece yukseklik dengelenir.
 */

Dugum *sagaDondur(Dugum *y)
{
    Dugum *x = y->sol;
    y->sol = x->sag;
    x->sag = y;
    yukseklikGuncelle(y);
    yukseklikGuncelle(x);
    return x;
}

Dugum *solaDondur(Dugum *x)
{
    Dugum *y = x->sag;
    x->sag = y->sol;
    y->sol = x;
    yukseklikGuncelle(x);
    yukseklikGuncelle(y);
    return y;
}

/* ---------- Agac ---------- */

#define MAKS_DERINLIK 64 /* AVL yuksekligi 1.44 log2(n)'i gecmez: 64, 2^40 dugume yeter */

enum
{
    DONME_LL,
    DONME_RR,
    DONME_LR,
    DONME_RL
};

typedef struct Agac Agac;

/* Gosteri sirasinda dondurmeden once (asama 0) ve sonra (asama 1) cagrilir */
void (*donmeBildirimi)(Agac *a, Dugum *dugum, int asama, int tur) = NULL;

struct Agac
{
    Dugum *kok;
    int boyut;
    int dengeli;          /* 0 ise siradan ikili arama agaci: dondurme yapmaz,
                             dugumlerin yukseklik alani da guncellenmez */
    long long karsilastirma;
    long donme[4];
};

void agacBaslat(Agac *a, int dengeli)
{
    memset(a, 0, sizeof(*a));
    a->dengeli = dengeli;
}

/* bag: dengesiz dugumu gosteren isaretci (ebeveynin sol/sag alani ya da kok).
   Dondurulen alt agacin yeni koku dogrudan bu baglantiya yazilir. */
void dengele(Agac *a, Dugum **bag)
{
    Dugum *d = *bag;
    int b = denge(d);
    int tur = b > 1 ? (denge(d->sol) < 0 ? DONME_LR : DONME_LL) : (denge(d->sag) > 0 ? DONME_RL : DONME_RR);
    if (donmeBildirimi != NULL)
        donmeBildirimi(a, d, 0, tur);

    if (tur == DONME_LR)
        d->sol = solaDondur(d->sol); /* sol-sag: once sola, sonra saga */
    else if (tur == DONME_RL)
        d->sag = sagaDondur(d->sag); /* sag-sol: once saga, sonra sola */
    *bag = (tur == DONME_LL || tur == DONME_LR) ? sagaDondur(d) : solaDondur(d);
    a->donme[tur]++;

    if (donmeBildirimi != NULL)
        donmeBildirimi(a, *bag, 1, tur);
}

/* ---------- Baglanti yigini ----------
 * Agacta inerken gecilen baglantilar (Dugum **) tutulur. Islemden sonra yigindan
 * cekerek yukari cikilir: yukseklikler guncellenir, gerekirse dondurulur.
 * Ozyineleme olmadigi icin dengesiz agacta bile program yigini tasmaz.
 */

typedef struct
{
    Dugum ***veri;
    int tepe;
    int kapasite;
    Dugum **sabit[MAKS_DERINLIK]; /* cogu zaman yeter, malloc gerekmez */
} BagYigini;

void bagYiginiBaslat(BagYigini *y)
{
    y->veri = y->sabit;
    y->tepe = 0;
    y->kapasite = MAKS_DERINLIK;
}

void bagEkle(BagYigini *y, Dugum **bag) /* push */
{
    if (y->tepe == y->kapasite)
    {
        Dugum ***yeni = malloc(2 * y->kapasite * sizeof(Dugum **));
        memcpy(yeni, y->veri, y->tepe * sizeof(Dugum **));
        if (y->veri != y->sabit)
            free(y->veri);
        y->veri = yeni;
        y->kapasite *= 2;
    }
    y->veri[y->tepe++] = bag;
}

void bagYiginiBitir(BagYigini *y)
{
    if (y->veri != y->sabit)
        free(y->veri);
}

/* Yigindaki her baglantiyi alttan uste dengele */
void yukariDengele(Agac *a, BagYigini *y)
{
    while (y->tepe > 0)
    {
        Dugum **b = y->veri[--y->tepe]; /* pop */
        yukseklikGuncelle(*b);
        if (denge(*b) > 1 || denge(*b) < -1)
            dengele(a, b);
    }
}

/* Deger zaten varsa 0 doner */
int agacaEkle(Agac *a, int deger)
{
    BagYigini yigin;
    bagYiginiBaslat(&yigin);

    Dugum **bag = &a->kok;
    while (*bag != NULL)
    {
        a->karsilastirma++;
        if (deger == (*bag)->deger)
        {
            bagYiginiBitir(&yigin);
            return 0;
        }
        if (a->dengeli)
            bagEkle(&yigin, bag);
        bag = deger < (*bag)->deger ? &(*bag)->sol : &(*bag)->sag;
    }
    *bag = dugumOlustur(deger);
    a->boyut++;

    yukariDengele(a, &yigin);
    bagYiginiBitir(&yigin);
    return 1;
}

/* Deger yoksa 0 doner. Iki cocuklu dugumde sag alt agacin en kucugu (inorder
   ardili) yerine gecer. Eklemeden farkli olarak birden cok dondurme gerekebilir. */
int agactanSil(Agac *a, int deger)
{
    BagYigini yigin;
    bagYiginiBaslat(&yigin);

    Dugum **bag = &a->kok;
    while (*bag != NULL && (*bag)->deger != deger)
    {
        a->karsilastirma++;
        if (a->dengeli)
            bagEkle(&yigin, bag);
        bag = deger < (*bag)->deger ? &(*bag)->sol : &(*bag)->sag;
    }
    if (*bag == NULL)
    {
        bagYiginiBitir(&yigin);
        return 0;
    }

    Dugum *d = *bag;
    if (d->sol != NULL && d->sag != NULL)
    {
        if (a->dengeli)
            bagEkle(&yigin, bag);
        Dugum **ardil = &d->sag;
        while ((*ardil)->sol != NULL)
        {
            if (a->dengeli)
                bagEkle(&yigin, ardil);
            ardil = &(*ardil)->sol;
        }
        Dugum *s = *ardil;
        d->deger = s->deger;
        *ardil = s->sag;
        free(s);
    }
    else
    {
        *bag = d->sol != NULL ? d->sol : d->sag;
        free(d);
    }
    a->boyut--;

    yukariDengele(a, &yigin);
    bagYiginiBitir(&yigin);
    return 1;
}

/* Bulursa 1 doner; karsilastirmalar sayilir */
int agactaAra(Agac *a, int deger)
{
    Dugum *d = a->kok;
    while (d != NULL)
    {
        a->karsilastirma++;
        if (deger == d->deger)
            return 1;
        d = deger < d->deger ? d->sol : d->sag;
    }
    return 0;
}

/* Ozyinelemesiz silme: sol cocuk varsa saga dondurerek agaci dugum dugum sok.
   Bagli listeye donmus 100.000 dugumluk agacta bile yigin tasmaz. */
void agacSil(Agac *a)
{
    Dugum *d = a->kok;
    while (d != NULL)
    {
        if (d->sol != NULL)
        {
            Dugum *sol = d->sol;
            d->sol = sol->sag;
            sol->sag = d;
            d = sol;
        }
        else
        {
            Dugum *sag = d->sag;
            free(d);
            d = sag;
        }
    }
    a->kok = NULL;
    a->boyut = 0;
}

/* ---------- Cizim ----------
 * Her dugumun sutunu inorder sirasindan gelir: kucuk sayi solda, buyuk sagda.
 * Satiri derinligidir. Aradaki satira ┌──┴──┐ baglantilari cizilir.
 */

#define TUVAL_YUK 80
#define TUVAL_GEN 400

typedef struct
{
    char metin[4]; /* tek bir UTF-8 harf */
    int yazi;      /* 256 renk kodu, 0 = varsayilan */
    int zemin;     /* -1 = yok */
} Hucre;

Hucre tuval[TUVAL_YUK][TUVAL_GEN];
int tuvalSatir, tuvalSutun, hucreGenisligi;

/* Isaretli dugumler: yeni eklenen, dondurulen, arama yolu... */
#define MAKS_ISARET MAKS_DERINLIK
int isaretDeger[MAKS_ISARET], isaretZemin[MAKS_ISARET], isaretSayisi = 0;

void isaretleriTemizle()
{
    isaretSayisi = 0;
}

void isaretle(int deger, int zemin)
{
    if (isaretSayisi < MAKS_ISARET)
    {
        isaretDeger[isaretSayisi] = deger;
        isaretZemin[isaretSayisi++] = zemin;
    }
}

int terminalGenisligi()
{
#ifdef _WIN32
    CONSOLE_SCREEN_BUFFER_INFO bilgi;
    if (GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE), &bilgi))
        return bilgi.srWindow.Right - bilgi.srWindow.Left + 1;
#endif
    return 120;
}

void tuvalYaz(int satir, int sutun, const char *metin, int yazi, int zemin)
{
    if (satir < 0 || satir >= TUVAL_YUK || sutun < 0 || sutun >= TUVAL_GEN)
        return;
    snprintf(tuval[satir][sutun].metin, sizeof(tuval[satir][sutun].metin), "%s", metin);
    tuval[satir][sutun].yazi = yazi;
    tuval[satir][sutun].zemin = zemin;
    if (satir + 1 > tuvalSatir)
        tuvalSatir = satir + 1;
    if (sutun + 1 > tuvalSutun)
        tuvalSutun = sutun + 1;
}

/* Dugumu ve cocuklarina giden baglantilari tuvale yazar, dugumun orta sutununu doner */
int yerlestir(Dugum *d, int derinlik, int *sira, int dengeli)
{
    if (d == NULL)
        return -1;
    int sol = yerlestir(d->sol, derinlik + 1, sira, dengeli);
    int x = (*sira)++ * hucreGenisligi;
    int orta = x + (hucreGenisligi - 1) / 2;
    int sag = yerlestir(d->sag, derinlik + 1, sira, dengeli);

    /* Renk dengeyi soyler: 0 beyaz, +-1 mavi, +-2 (dengesiz) kirmizi */
    int b = dengeli ? denge(d) : 0;
    int yazi = b == 0 ? 252 : (b == 1 || b == -1) ? 75 : 196;
    int zemin = -1;
    for (int i = 0; i < isaretSayisi; i++)
        if (isaretDeger[i] == d->deger)
        {
            zemin = isaretZemin[i];
            yazi = 16;
        }

    char etiket[16];
    snprintf(etiket, sizeof(etiket), "%*d", hucreGenisligi - 1, d->deger);
    for (int i = 0; etiket[i]; i++)
    {
        char harf[2] = {etiket[i], '\0'};
        tuvalYaz(2 * derinlik, x + i, harf, yazi, zemin);
    }

    int satir = 2 * derinlik + 1;
    if (sol >= 0)
    {
        tuvalYaz(satir, sol, "\xE2\x94\x8C", 240, -1); /* ┌ */
        for (int i = sol + 1; i < orta; i++)
            tuvalYaz(satir, i, "\xE2\x94\x80", 240, -1); /* ─ */
    }
    if (sag >= 0)
    {
        for (int i = orta + 1; i < sag; i++)
            tuvalYaz(satir, i, "\xE2\x94\x80", 240, -1);
        tuvalYaz(satir, sag, "\xE2\x94\x90", 240, -1); /* ┐ */
    }
    if (sol >= 0 && sag >= 0)
        tuvalYaz(satir, orta, "\xE2\x94\xB4", 240, -1); /* ┴ */
    else if (sol >= 0)
        tuvalYaz(satir, orta, "\xE2\x94\x98", 240, -1); /* ┘ */
    else if (sag >= 0)
        tuvalYaz(satir, orta, "\xE2\x94\x94", 240, -1); /* └ */
    return orta;
}

/* En uzun etiket ya en kucuk (eksi isaretli) ya da en buyuk degerdir:
   agaci gezmeye gerek yok, en sola ve en saga inmek yeter. +1 bosluk icin. */
int etiketGenisligi(Dugum *kok)
{
    Dugum *enKucuk = kok, *enBuyuk = kok;
    while (enKucuk->sol != NULL)
        enKucuk = enKucuk->sol;
    while (enBuyuk->sag != NULL)
        enBuyuk = enBuyuk->sag;
    char tampon[16];
    int a = snprintf(tampon, sizeof(tampon), "%d", enKucuk->deger);
    int b = snprintf(tampon, sizeof(tampon), "%d", enBuyuk->deger);
    return (a > b ? a : b) + 1;
}

/* Agaci ciz; ekrana sigmazsa bir satirlik ozet yazip 0 doner */
int agacCiz(Agac *a)
{
    if (a->kok == NULL)
    {
        printf("  \x1b[2m(boş ağaç)\x1b[0m\n");
        return 1;
    }
    hucreGenisligi = etiketGenisligi(a->kok);
    if (hucreGenisligi < 3)
        hucreGenisligi = 3;
    int genislik = terminalGenisligi() - 4;
    if (genislik > TUVAL_GEN)
        genislik = TUVAL_GEN;
    if ((long)a->boyut * hucreGenisligi > genislik || a->boyut > TUVAL_YUK / 2)
    {
        printf("  \x1b[2m(%d düğüm ekrana sığmıyor)\x1b[0m\n", a->boyut);
        return 0;
    }

    for (int i = 0; i < TUVAL_YUK; i++)
        for (int j = 0; j < TUVAL_GEN; j++)
            tuval[i][j] = (Hucre){" ", 0, -1};
    tuvalSatir = tuvalSutun = 0;
    int sira = 0;
    yerlestir(a->kok, 0, &sira, a->dengeli);

    for (int i = 0; i < tuvalSatir; i++)
    {
        printf("  ");
        int sonYazi = -2, sonZemin = -2;
        for (int j = 0; j < tuvalSutun; j++)
        {
            Hucre *h = &tuval[i][j];
            if (h->yazi != sonYazi || h->zemin != sonZemin)
            {
                printf("\x1b[0m");
                if (h->zemin >= 0)
                    printf("\x1b[48;5;%dm", h->zemin);
                if (h->yazi > 0)
                    printf("\x1b[38;5;%dm", h->yazi);
                sonYazi = h->yazi;
                sonZemin = h->zemin;
            }
            printf("%s", h->metin);
        }
        printf("\x1b[0m\n");
    }
    return 1;
}

void gezinmeleriYaz(Agac *a); /* asagida, Gezinme bolumunde */

/* ---------- Gosteri ---------- */

const char *donmeAdi[] = {
    "Sol-Sol durumu: sağa döndürme",
    "Sağ-Sağ durumu: sola döndürme",
    "Sol-Sağ durumu: önce sola, sonra sağa çift döndürme",
    "Sağ-Sol durumu: önce sağa, sonra sola çift döndürme",
};

const char *gosteriBasligi = "";
int kareSuresi = 900;
/* Dondurme karesinde dengeyi hangi islemin bozdugunu gostermek icin */
int sonIslemDegeri = 0;
const char *sonIslemFiili = "eklenince";

/* Seviye seviye gezerek yukseklik: kuyruga bir seviyenin dugumleri girer, cikarken
   cocuklari eklenir. Siradan BST'de yukseklik alani tutulmadigi icin gerekli. */
int agacYuksekligi(Agac *a)
{
    if (a->kok == NULL)
        return 0;
    int kapasite = a->boyut + 1, bas = 0, son = 0, seviye = 0;
    Dugum **kuyruk = malloc(kapasite * sizeof(Dugum *));
    kuyruk[son++] = a->kok; /* enqueue */
    while (bas < son)
    {
        int seviyeSonu = son;
        while (bas < seviyeSonu)
        {
            Dugum *d = kuyruk[bas++]; /* dequeue */
            if (d->sol != NULL)
                kuyruk[son++] = d->sol;
            if (d->sag != NULL)
                kuyruk[son++] = d->sag;
        }
        seviye++;
    }
    free(kuyruk);
    return seviye;
}

void kareGoster(Agac *a, const char *mesaj)
{
    ekraniTemizle();
    printf("\x1b[1;97mDengeli Ağaç\x1b[0m  \x1b[2m|\x1b[0m  %s\n\n", gosteriBasligi);
    agacCiz(a);
    printf("\n  %s\n", mesaj);
    if (a->dengeli)
        printf("  \x1b[2m%d düğüm, yükseklik %d, döndürme: LL %ld  RR %ld  LR %ld  RL %ld\x1b[0m\n", a->boyut, agacYuksekligi(a),
               a->donme[DONME_LL], a->donme[DONME_RR], a->donme[DONME_LR], a->donme[DONME_RL]);
    else
        printf("  \x1b[2m%d düğüm, yükseklik %d\x1b[0m\n", a->boyut, agacYuksekligi(a));
    duraklat(kareSuresi);
}

void donmeyiGoster(Agac *a, Dugum *dugum, int asama, int tur)
{
    char mesaj[256];
    isaretleriTemizle();
    if (asama == 0)
    {
        /* Dondurmeden once ust dugumlerin yuksekligi henuz guncel degil: kendi dengesini hesapla */
        isaretle(dugum->deger, 196);
        isaretle(sonIslemDegeri, 46);
        snprintf(mesaj, sizeof(mesaj), "%d %s \x1b[1;91m%d dengesiz (denge %+d).\x1b[0m %s", sonIslemDegeri, sonIslemFiili,
                 dugum->deger, denge(dugum), donmeAdi[tur]);
    }
    else
    {
        isaretle(dugum->deger, 220);
        snprintf(mesaj, sizeof(mesaj), "\x1b[1;93mDöndürüldü:\x1b[0m alt ağacın yeni kökü %d", dugum->deger);
    }
    kareGoster(a, mesaj);
    isaretleriTemizle();
}

/* Sayilari tek tek ekle; her ekleme ve her dondurme bir kare */
void ekleVeGoster(Agac *a, const int *sayilar, int n)
{
    char mesaj[128];
    donmeBildirimi = donmeyiGoster;
    for (int i = 0; i < n; i++)
    {
        sonIslemDegeri = sayilar[i];
        sonIslemFiili = "eklenince";
        agacaEkle(a, sayilar[i]);
        isaretleriTemizle();
        isaretle(sayilar[i], 46);
        snprintf(mesaj, sizeof(mesaj), "\x1b[1;92m%d eklendi.\x1b[0m", sayilar[i]);
        kareGoster(a, mesaj);
        isaretleriTemizle();
    }
    donmeBildirimi = NULL;
}

void gosteri()
{
    char mesaj[256];

    /* 1. Sirali sayilar: siradan agac bir merdivene, yani bagli listeye doner */
    int sirali[12];
    for (int i = 0; i < 12; i++)
        sirali[i] = i + 1;
    Agac bst, avl;
    agacBaslat(&bst, 0);
    gosteriBasligi = "1/2  Sıralı sayılar, sıradan ikili arama ağacı";
    kareSuresi = 350;
    ekleVeGoster(&bst, sirali, 12);
    snprintf(mesaj, sizeof(mesaj),
             "\x1b[1;91mBu bir ağaç değil, bağlı liste!\x1b[0m 12'yi bulmak için %d karşılaştırma gerekir.", agacYuksekligi(&bst));
    kareSuresi = 3000;
    kareGoster(&bst, mesaj);

    agacBaslat(&avl, 1);
    gosteriBasligi = "1/2  Aynı sayılar, AVL ağacı";
    kareSuresi = 700;
    ekleVeGoster(&avl, sirali, 12);
    snprintf(mesaj, sizeof(mesaj), "\x1b[1;92mAynı 12 sayı, yükseklik %d yerine %d.\x1b[0m", agacYuksekligi(&bst), agacYuksekligi(&avl));
    kareSuresi = 3000;
    kareGoster(&avl, mesaj);
    agacSil(&bst);
    agacSil(&avl);

    /* 2. Bu sira dort dondurme turunun hepsini ortaya cikarir */
    int karisik[] = {30, 20, 10, 40, 50, 35, 5, 3, 4, 45, 47, 25, 27};
    agacBaslat(&avl, 1);
    gosteriBasligi = "2/2  Dört döndürme türü";
    kareSuresi = 900;
    ekleVeGoster(&avl, karisik, (int)(sizeof(karisik) / sizeof(karisik[0])));
    printf("\n");
    gezinmeleriYaz(&avl);
    agacSil(&avl);
}

/* ---------- Yaris ---------- */

double simdiMs()
{
#ifdef _WIN32
    LARGE_INTEGER frekans, an;
    QueryPerformanceFrequency(&frekans);
    QueryPerformanceCounter(&an);
    return 1000.0 * an.QuadPart / frekans.QuadPart;
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
#endif
}

typedef struct
{
    int yukseklik;
    long long eklemeKarsilastirma, aramaKarsilastirma;
    double eklemeMs, aramaMs;
} YarisSonucu;

/* sayilar sirasiyla eklenir, sonra hepsi tek tek aranir */
void yarisKos(int dengeli, const int *sayilar, int n, YarisSonucu *r)
{
    Agac a;
    agacBaslat(&a, dengeli);
    double t0 = simdiMs();
    for (int i = 0; i < n; i++)
        agacaEkle(&a, sayilar[i]);
    double t1 = simdiMs();
    r->eklemeKarsilastirma = a.karsilastirma;
    a.karsilastirma = 0;
    for (int i = 0; i < n; i++)
        agactaAra(&a, sayilar[i]);
    double t2 = simdiMs();
    r->aramaKarsilastirma = a.karsilastirma;
    r->eklemeMs = t1 - t0;
    r->aramaMs = t2 - t1;
    r->yukseklik = agacYuksekligi(&a);
    agacSil(&a);
}

void yarisSatiri(const char *ad, const YarisSonucu *r, int n)
{
    printf("  %-14s yükseklik %6d   arama başına %8.1f karşılaştırma   ekleme %8.1f ms   arama %8.1f ms\n", ad, r->yukseklik,
           (double)r->aramaKarsilastirma / n, r->eklemeMs, r->aramaMs);
}

void yarisKomutu(int n)
{
    /* Siradan agac sirali veride her eklemede listenin sonuna yurur: n^2/2 karsilastirma */
    if (n > 50000)
    {
        printf("En fazla 50000: sıradan ağaç sıralı veride n²/2 karşılaştırma yapar, daha büyüğü çok uzun sürer.\n");
        n = 50000;
    }
    int *sayilar = malloc(n * sizeof(int));
    YarisSonucu r;

    for (int tur = 0; tur < 2; tur++)
    {
        for (int i = 0; i < n; i++)
            sayilar[i] = i;
        if (tur == 1)
        {
            srand(42);
            for (int i = n - 1; i > 0; i--) /* Fisher-Yates karistirma */
            {
                int j = (int)(((long long)rand() * (RAND_MAX + 1LL) + rand()) % (i + 1));
                int t = sayilar[i];
                sayilar[i] = sayilar[j];
                sayilar[j] = t;
            }
        }
        printf("\n\x1b[1;97m%d %s sayı\x1b[0m\n", n, tur == 0 ? "sıralı" : "karışık");
        yarisKos(0, sayilar, n, &r);
        yarisSatiri("Sıradan ağaç", &r, n);
        yarisKos(1, sayilar, n, &r);
        yarisSatiri("AVL ağacı", &r, n);
        fflush(stdout);
    }
    free(sayilar);
}

/* ---------- Gezinme ---------- */

/* Inorder (sol, kok, sag) ozyinelemesiz: aciklanmamis dugumler yiginda bekler.
   Ikili arama agacinda sonuc her zaman kucukten buyuge siralidir. Donus: dugum sayisi */
int inorderTopla(Dugum *kok, int *cikti)
{
    int kapasite = 64, tepe = 0, n = 0;
    Dugum **yigin = malloc(kapasite * sizeof(Dugum *));
    Dugum *d = kok;
    while (d != NULL || tepe > 0)
    {
        while (d != NULL)
        {
            if (tepe == kapasite)
            {
                kapasite *= 2;
                yigin = realloc(yigin, kapasite * sizeof(Dugum *));
            }
            yigin[tepe++] = d; /* push */
            d = d->sol;
        }
        d = yigin[--tepe]; /* pop */
        cikti[n++] = d->deger;
        d = d->sag;
    }
    free(yigin);
    return n;
}

/* Preorder (kok, sol, sag): agaci ayni sekilde yeniden kurmak icin kullanilir */
void preorderYaz(Dugum *d)
{
    if (d == NULL)
        return;
    printf("%d ", d->deger);
    preorderYaz(d->sol);
    preorderYaz(d->sag);
}

/* Postorder (sol, sag, kok) iki yiginla: birinci yigindan cikan her dugum ikinciye
   atilir, ikinci yigin ters sirayla bosaltilir. Silme ve hesap agaclari bu siradadir. */
void postorderYaz(Dugum *kok, int boyut)
{
    if (kok == NULL)
        return;
    Dugum **birinci = malloc(boyut * sizeof(Dugum *));
    Dugum **ikinci = malloc(boyut * sizeof(Dugum *));
    int t1 = 0, t2 = 0;
    birinci[t1++] = kok;
    while (t1 > 0)
    {
        Dugum *d = birinci[--t1];
        ikinci[t2++] = d;
        if (d->sol != NULL)
            birinci[t1++] = d->sol;
        if (d->sag != NULL)
            birinci[t1++] = d->sag;
    }
    while (t2 > 0)
        printf("%d ", ikinci[--t2]->deger);
    free(birinci);
    free(ikinci);
}

/* Seviye sirasi (BFS): kuyruk ile ust seviyeden alt seviyeye, soldan saga */
void seviyeSirasiYaz(Dugum *kok, int boyut)
{
    if (kok == NULL)
        return;
    Dugum **kuyruk = malloc(boyut * sizeof(Dugum *));
    int bas = 0, son = 0;
    kuyruk[son++] = kok;
    while (bas < son)
    {
        int seviyeSonu = son;
        printf("[");
        while (bas < seviyeSonu)
        {
            Dugum *d = kuyruk[bas++];
            printf("%d%s", d->deger, bas < seviyeSonu ? " " : "");
            if (d->sol != NULL)
                kuyruk[son++] = d->sol;
            if (d->sag != NULL)
                kuyruk[son++] = d->sag;
        }
        printf("] ");
    }
    free(kuyruk);
}

void gezinmeleriYaz(Agac *a)
{
    int *liste = malloc((a->boyut + 1) * sizeof(int));
    int n = inorderTopla(a->kok, liste);
    printf("  \x1b[1mInorder\x1b[0m      \x1b[2m(sol, kök, sağ: sıralı)\x1b[0m       ");
    for (int i = 0; i < n; i++)
        printf("%d ", liste[i]);
    printf("\n  \x1b[1mPreorder\x1b[0m     \x1b[2m(kök, sol, sağ)\x1b[0m               ");
    preorderYaz(a->kok);
    printf("\n  \x1b[1mPostorder\x1b[0m    \x1b[2m(sol, sağ, kök)\x1b[0m               ");
    postorderYaz(a->kok, a->boyut);
    printf("\n  \x1b[1mSeviye sırası\x1b[0m \x1b[2m(kuyrukla, her [] bir seviye)\x1b[0m ");
    seviyeSirasiYaz(a->kok, a->boyut);
    printf("\n");
    free(liste);
}

/* ---------- Dogrulama ----------
 * AVL kurallari: sol < dugum < sag, saklanan yukseklik dogru, denge -1..1.
 * Ihlal yoksa gercek yuksekligi, varsa -1 doner.
 */
int avlDogrula(Dugum *d, long enAz, long enCok)
{
    if (d == NULL)
        return 0;
    if (d->deger <= enAz || d->deger >= enCok)
        return -1;
    int sol = avlDogrula(d->sol, enAz, d->deger);
    int sag = avlDogrula(d->sag, d->deger, enCok);
    if (sol < 0 || sag < 0 || sol - sag > 1 || sag - sol > 1)
        return -1;
    int h = 1 + (sol > sag ? sol : sag);
    return h == d->yukseklik ? h : -1;
}

/* Rastgele ekle/sil/ara; her iki agac da basit bir "var mi" dizisiyle
   karsilastirilir. Hata yoksa 0 doner. */
int testKomutu()
{
    enum
    {
        ARALIK = 2000,
        ISLEM = 300000
    };
    static char var[ARALIK];
    static int liste[ARALIK];
    int hata = 0;
    Agac avl, bst;
    agacBaslat(&avl, 1);
    agacBaslat(&bst, 0);
    srand(2026);

    printf("%d rastgele işlem, değerler 0..%d\n", ISLEM, ARALIK - 1);
    for (int i = 1; i <= ISLEM && hata == 0; i++)
    {
        int x = rand() % ARALIK, islem = rand() % 3;
        int beklenen = var[x];
        if (islem == 0)
        {
            if (agacaEkle(&avl, x) != !beklenen || agacaEkle(&bst, x) != !beklenen)
                hata = i;
            var[x] = 1;
        }
        else if (islem == 1)
        {
            if (agactanSil(&avl, x) != beklenen || agactanSil(&bst, x) != beklenen)
                hata = i;
            var[x] = 0;
        }
        else if (agactaAra(&avl, x) != beklenen || agactaAra(&bst, x) != beklenen)
        {
            hata = i;
        }

        if (hata == 0 && i % 1000 == 0)
        {
            int beklenenBoyut = 0;
            for (int k = 0; k < ARALIK; k++)
                beklenenBoyut += var[k];
            if (avlDogrula(avl.kok, -1, ARALIK) < 0 || avl.boyut != beklenenBoyut || bst.boyut != beklenenBoyut)
                hata = i;
            /* Iki agacin inorder sirasi, "var" dizisindeki sirayla ayni olmali */
            for (int t = 0; t < 2 && hata == 0; t++)
            {
                int n = inorderTopla(t == 0 ? avl.kok : bst.kok, liste), j = 0;
                for (int k = 0; k < ARALIK && hata == 0; k++)
                    if (var[k] && (j >= n || liste[j++] != k))
                        hata = i;
                if (j != n)
                    hata = i;
            }
        }
    }

    if (hata)
        printf("\x1b[1;91mHATA:\x1b[0m %d. işlemde ağaç bozuldu.\n", hata);
    else
        printf("\x1b[1;92mGeçti.\x1b[0m Son boyut %d, AVL yüksekliği %d, döndürme LL %ld, RR %ld, LR %ld, RL %ld\n", avl.boyut,
               yukseklik(avl.kok), avl.donme[DONME_LL], avl.donme[DONME_RR], avl.donme[DONME_LR], avl.donme[DONME_RL]);
    agacSil(&avl);
    agacSil(&bst);
    return hata ? 1 : 0;
}

/* ---------- Etkilesimli mod ---------- */

#define EN_KUCUK_DEGER -9999
#define EN_BUYUK_DEGER 99999

void oynaYardim()
{
    printf("\n  \x1b[1mekle\x1b[0m 5 8 13     sayı(lar) ekle\n"
           "  \x1b[1msil\x1b[0m 8           sayı sil\n"
           "  \x1b[1mara\x1b[0m 13          izlenen yolu göster\n"
           "  \x1b[1mrastgele\x1b[0m 10     rastgele 10 sayı ekle\n"
           "  \x1b[1mgez\x1b[0m             dört gezinme sırası\n"
           "  \x1b[1mtemizle\x1b[0m         ağacı boşalt\n"
           "  \x1b[1mcik\x1b[0m             çık\n");
}

/* Metinden sayi oku; gecersizse 0 doner */
int sayiOku(const char *metin, int *sayi)
{
    char *son;
    long deger = strtol(metin, &son, 10);
    if (son == metin || *son != '\0' || deger < EN_KUCUK_DEGER || deger > EN_BUYUK_DEGER)
        return 0;
    *sayi = (int)deger;
    return 1;
}

/* Kokten degere giden yolu isaretler, karsilastirma sayisini doner */
int aramaYoluIsaretle(Agac *a, int deger, int *bulundu)
{
    int adim = 0;
    *bulundu = 0;
    isaretleriTemizle();
    for (Dugum *d = a->kok; d != NULL; d = deger < d->deger ? d->sol : d->sag)
    {
        adim++;
        if (d->deger == deger)
        {
            isaretle(d->deger, 46);
            *bulundu = 1;
            break;
        }
        isaretle(d->deger, 39);
    }
    return adim;
}

void oyna()
{
    Agac a;
    agacBaslat(&a, 1);
    char satir[512], mesaj[256] = "Bir komut yaz. Yardım için: yardim";
    gosteriBasligi = "Kendi ağacın";
    donmeBildirimi = donmeyiGoster;
    kareSuresi = 0;
    kareGoster(&a, mesaj);

    while (1)
    {
        printf("\n\x1b[1;96m>\x1b[0m ");
        fflush(stdout);
        if (fgets(satir, sizeof(satir), stdin) == NULL)
            break;
        satir[strcspn(satir, "\r\n")] = '\0';

        char *komut = strtok(satir, " \t");
        if (komut == NULL)
            continue;

        kareSuresi = 700; /* dondurme kareleri izlenebilsin */
        isaretleriTemizle();
        mesaj[0] = '\0';

        if (strcmp(komut, "ekle") == 0 || strcmp(komut, "sil") == 0)
        {
            int ekle = komut[0] == 'e', sayi;
            for (char *s = strtok(NULL, " \t,"); s != NULL; s = strtok(NULL, " \t,"))
            {
                if (!sayiOku(s, &sayi))
                {
                    snprintf(mesaj, sizeof(mesaj), "\x1b[1;91m\"%s\" geçerli bir sayı değil\x1b[0m (%d..%d)", s,
                             EN_KUCUK_DEGER, EN_BUYUK_DEGER);
                    break;
                }
                sonIslemDegeri = sayi;
                sonIslemFiili = ekle ? "eklenince" : "silinince";
                int oldu = ekle ? agacaEkle(&a, sayi) : agactanSil(&a, sayi);
                isaretleriTemizle();
                if (ekle)
                    isaretle(sayi, 46);
                snprintf(mesaj, sizeof(mesaj), oldu ? (ekle ? "\x1b[1;92m%d eklendi.\x1b[0m" : "\x1b[1;92m%d silindi.\x1b[0m")
                                                  : (ekle ? "%d zaten var." : "%d ağaçta yok."),
                         sayi);
            }
            if (mesaj[0] == '\0')
                snprintf(mesaj, sizeof(mesaj), "Hangi sayı? Örnek: %s 5 8 13", komut);
        }
        else if (strcmp(komut, "ara") == 0)
        {
            char *s = strtok(NULL, " \t");
            int sayi, bulundu;
            if (s == NULL || !sayiOku(s, &sayi))
            {
                snprintf(mesaj, sizeof(mesaj), "Hangi sayı? Örnek: ara 13");
            }
            else
            {
                int adim = aramaYoluIsaretle(&a, sayi, &bulundu);
                snprintf(mesaj, sizeof(mesaj), "%s%d %s\x1b[0m: %d karşılaştırma (yükseklik %d).", bulundu ? "\x1b[1;92m" : "\x1b[1;91m",
                         sayi, bulundu ? "bulundu" : "yok", adim, agacYuksekligi(&a));
            }
        }
        else if (strcmp(komut, "rastgele") == 0)
        {
            char *s = strtok(NULL, " \t");
            int adet = 10, eklenen = 0, deneme = 0;
            if (s != NULL && (!sayiOku(s, &adet) || adet < 1 || adet > 30))
                adet = 10;
            kareSuresi = 250;
            while (eklenen < adet && deneme++ < 1000)
            {
                int sayi = 1 + rand() % 99;
                sonIslemDegeri = sayi;
                sonIslemFiili = "eklenince";
                if (agacaEkle(&a, sayi))
                {
                    eklenen++;
                    isaretleriTemizle();
                    isaretle(sayi, 46);
                    snprintf(mesaj, sizeof(mesaj), "\x1b[1;92m%d eklendi.\x1b[0m", sayi);
                    kareGoster(&a, mesaj);
                }
            }
            snprintf(mesaj, sizeof(mesaj), "%d rastgele sayı eklendi.", eklenen);
            isaretleriTemizle();
        }
        else if (strcmp(komut, "gez") == 0)
        {
            kareGoster(&a, "");
            gezinmeleriYaz(&a);
            continue;
        }
        else if (strcmp(komut, "temizle") == 0)
        {
            agacSil(&a);
            snprintf(mesaj, sizeof(mesaj), "Ağaç boşaltıldı.");
        }
        else if (strcmp(komut, "yardim") == 0 || strcmp(komut, "?") == 0)
        {
            oynaYardim();
            continue;
        }
        else if (strcmp(komut, "cik") == 0 || strcmp(komut, "q") == 0)
        {
            break;
        }
        else
        {
            snprintf(mesaj, sizeof(mesaj), "\"%s\" komutunu bilmiyorum. Yardım için: yardim", komut);
        }

        kareSuresi = 0;
        kareGoster(&a, mesaj);
        isaretleriTemizle();
    }
    donmeBildirimi = NULL;
    agacSil(&a);
}

int main(int argc, char *argv[])
{
    terminalHazirla();
    int sonuc = 0;
    if (argc > 1 && strcmp(argv[1], "test") == 0)
    {
        sonuc = testKomutu();
    }
    else if (argc > 1 && strcmp(argv[1], "yaris") == 0)
    {
        int n = argc > 2 ? atoi(argv[2]) : 20000;
        yarisKomutu(n > 0 ? n : 20000);
    }
    else if (argc > 1 && strcmp(argv[1], "oyna") == 0)
    {
        srand((unsigned)time(NULL));
        oyna();
    }
    else if (argc > 1)
    {
        if (strcmp(argv[1], "yardim") != 0)
        {
            printf("\"%s\" komutunu bilmiyorum.\n", argv[1]);
            sonuc = 1;
        }
        printf("\nKomutlar:\n"
               "  avl.exe              gösteri\n"
               "  avl.exe oyna         kendi sayılarını ekle, sil, ara\n"
               "  avl.exe yaris [n]    iki ağacı n sayıda yarıştır (varsayılan 20000)\n"
               "  avl.exe test         300.000 rastgele işlemle doğruluk testi\n");
    }
    else
    {
        gosteri();
    }
    fflush(stdout);
    return sonuc;
}
