/*
 * siralama_yarisi.c - Siralama Yarisi
 *
 * Sekiz siralama algoritmasi ayni diziyi ekranda yan yana siralar. Her
 * karsilastirma ve her yazma bir zaman birimi sayilir: kim gercekten az is yapiyor?
 * Derle:  gcc -Wall -O2 siralama_yarisi.c -o siralama_yarisi.exe
 * Calistir: .\siralama_yarisi.exe                yaris (rastgele veri)
 *           .\siralama_yarisi.exe ters 40        desen ve boyut sec
 *           .\siralama_yarisi.exe karsilastir    10000 sayida olcum
 *           .\siralama_yarisi.exe test           dogruluk testi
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

int animasyon = 1; /* cikti dosyaya ya da boruya gidiyorsa beklenmez, imlec oynatilmaz */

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
    setvbuf(stdout, NULL, _IOFBF, 1 << 18);
}

void terminalBoyutu(int *genislik, int *yukseklik)
{
    *genislik = 120;
    *yukseklik = 36;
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

/* ---------- Olay gunlugu ----------
 * Algoritmalar diziye dogrudan dokunmaz: her karsilastirma, yer degistirme ve
 * yazma asagidaki fonksiyonlardan gecer ve bir olay olarak kaydedilir. Sonra
 * butun algoritmalarin gunlukleri ayni hizda yan yana oynatilir.
 */

typedef enum
{
    OLAY_KARSILASTIR, /* a[i] ile a[j] */
    OLAY_DEGISTIR,    /* a[i] <-> a[j] */
    OLAY_YAZ          /* a[i] = deger */
} OlayTuru;

typedef struct
{
    unsigned char tur;
    int i, j; /* YAZ olayinda j yazilan degerdir */
} Olay;

typedef struct
{
    int *a; /* siralanan dizi */
    int n;
    Olay *olaylar; /* NULL ise kaydetme, sadece say (buyuk dizilerde) */
    long olaySayisi, kapasite;
    long long karsilastirma, yazma;
} Siralayici;

void olayEkle(Siralayici *s, OlayTuru tur, int i, int j)
{
    if (s->olaylar == NULL)
        return;
    if (s->olaySayisi == s->kapasite)
    {
        s->kapasite *= 2;
        s->olaylar = realloc(s->olaylar, s->kapasite * sizeof(Olay));
    }
    s->olaylar[s->olaySayisi++] = (Olay){(unsigned char)tur, i, j};
}

/* a[i] < a[j] mi? */
int kucukMu(Siralayici *s, int i, int j)
{
    s->karsilastirma++;
    olayEkle(s, OLAY_KARSILASTIR, i, j);
    return s->a[i] < s->a[j];
}

/* Dizi disindaki degerleri karsilastirir (birlestirmede yardimci dizi gibi);
   ekranda i ve j konumlari vurgulanir */
int degerKucukMu(Siralayici *s, int x, int y, int i, int j)
{
    s->karsilastirma++;
    olayEkle(s, OLAY_KARSILASTIR, i, j);
    return x < y;
}

void degistir(Siralayici *s, int i, int j)
{
    s->yazma += 2;
    olayEkle(s, OLAY_DEGISTIR, i, j);
    int t = s->a[i];
    s->a[i] = s->a[j];
    s->a[j] = t;
}

void yaz(Siralayici *s, int i, int deger)
{
    s->yazma++;
    olayEkle(s, OLAY_YAZ, i, deger);
    s->a[i] = deger;
}

/* kaydet 0 ise sadece sayar: 100.000 elemanda gunluk gigabaytlari bulabilir */
void siralayiciBaslat(Siralayici *s, const int *veri, int n, int kaydet)
{
    s->n = n;
    s->a = malloc((n > 0 ? n : 1) * sizeof(int));
    memcpy(s->a, veri, n * sizeof(int));
    s->kapasite = 1024;
    s->olaySayisi = 0;
    s->olaylar = kaydet ? malloc(s->kapasite * sizeof(Olay)) : NULL;
    s->karsilastirma = s->yazma = 0;
}

void siralayiciBitir(Siralayici *s)
{
    free(s->a);
    free(s->olaylar);
    s->a = NULL;
    s->olaylar = NULL;
}

/* ---------- O(n^2) algoritmalar ---------- */

/* Kabarcik: komsulari karsilastir, buyugu saga it. Bir turda hic degisim
   olmazsa dizi siralidir: sirali veride tek turda biter. */
void kabarcikSirala(Siralayici *s)
{
    for (int son = s->n - 1; son > 0; son--)
    {
        int degisti = 0;
        for (int i = 0; i < son; i++)
        {
            if (kucukMu(s, i + 1, i))
            {
                degistir(s, i, i + 1);
                degisti = 1;
            }
        }
        if (!degisti)
            return;
    }
}

/* Secmeli: kalan kisimdaki en kucugu bul, basa koy. Veri ne olursa olsun
   hep n(n-1)/2 karsilastirma yapar, ama en az yazmayi o yapar. */
void secmeliSirala(Siralayici *s)
{
    for (int i = 0; i < s->n - 1; i++)
    {
        int enKucuk = i;
        for (int j = i + 1; j < s->n; j++)
            if (kucukMu(s, j, enKucuk))
                enKucuk = j;
        if (enKucuk != i)
            degistir(s, i, enKucuk);
    }
}

/* Eklemeli: her elemani soldaki sirali kismin dogru yerine kaydirarak yerlestir.
   Neredeyse sirali veride neredeyse dogrusal. */
void eklemeliSirala(Siralayici *s)
{
    for (int i = 1; i < s->n; i++)
    {
        int anahtar = s->a[i], j = i - 1;
        while (j >= 0 && degerKucukMu(s, anahtar, s->a[j], i, j))
        {
            yaz(s, j + 1, s->a[j]);
            j--;
        }
        if (j + 1 != i)
            yaz(s, j + 1, anahtar);
    }
}

/* ---------- O(n log n) algoritmalar ---------- */

/* Birlestirme: iki yariyi ayri ayri sirala, sonra fermuar gibi birlestir.
   Esitlikte soldaki once gelir: kararli (stable). Ek bellek O(n). */
void birlestirmeAdimi(Siralayici *s, int *yardimci, int bas, int son)
{
    if (son - bas < 1)
        return;
    int orta = bas + (son - bas) / 2;
    birlestirmeAdimi(s, yardimci, bas, orta);
    birlestirmeAdimi(s, yardimci, orta + 1, son);

    memcpy(yardimci + bas, s->a + bas, (son - bas + 1) * sizeof(int));
    int i = bas, j = orta + 1, k = bas;
    while (i <= orta && j <= son)
    {
        if (degerKucukMu(s, yardimci[j], yardimci[i], j, i))
            yaz(s, k++, yardimci[j++]);
        else
            yaz(s, k++, yardimci[i++]);
    }
    while (i <= orta)
        yaz(s, k++, yardimci[i++]);
    while (j <= son)
        yaz(s, k++, yardimci[j++]);
}

void birlestirmeSirala(Siralayici *s)
{
    int *yardimci = malloc((s->n > 0 ? s->n : 1) * sizeof(int));
    birlestirmeAdimi(s, yardimci, 0, s->n - 1);
    free(yardimci);
}

/* Hizli: pivot ucun ortancasi (sirali veride kotulesmesin diye), bolme Hoare
   yontemiyle (cok tekrar eden degerlerde de dengeli). Ozyineleme yerine yigin:
   buyuk parca yigina atilir, kucukle devam edilir, yigin O(log n)'i gecmez. */
int hoareBol(Siralayici *s, int bas, int son)
{
    int orta = bas + (son - bas) / 2;
    if (kucukMu(s, orta, bas))
        degistir(s, orta, bas);
    if (kucukMu(s, son, bas))
        degistir(s, son, bas);
    if (kucukMu(s, son, orta))
        degistir(s, son, orta);
    int pivot = s->a[orta];

    int i = bas - 1, j = son + 1;
    while (1)
    {
        do
            i++;
        while (degerKucukMu(s, s->a[i], pivot, i, orta));
        do
            j--;
        while (degerKucukMu(s, pivot, s->a[j], orta, j));
        if (i >= j)
            return j;
        degistir(s, i, j);
    }
}

void hizliSirala(Siralayici *s)
{
    int yigin[2 * 64], tepe = 0;
    if (s->n < 2)
        return;
    yigin[tepe++] = 0;
    yigin[tepe++] = s->n - 1;
    while (tepe > 0)
    {
        int son = yigin[--tepe], bas = yigin[--tepe]; /* pop */
        while (bas < son)
        {
            int p = hoareBol(s, bas, son);
            /* Buyuk parcayi sonraya birak, kucukle devam et */
            if (p - bas < son - p)
            {
                yigin[tepe++] = p + 1;
                yigin[tepe++] = son;
                son = p;
            }
            else
            {
                yigin[tepe++] = bas;
                yigin[tepe++] = p;
                bas = p + 1;
            }
        }
    }
}

/* Yigin (heap): dizi yerinde max-heap yapilir (i. elemanin cocuklari 2i+1, 2i+2),
   en buyuk eleman kokten sona alinir, heap bir kucultulur. Ek bellek O(1),
   en kotu durumda bile O(n log n). */
void asagiSuz(Siralayici *s, int i, int boyut)
{
    while (1)
    {
        int sol = 2 * i + 1, sag = sol + 1, enBuyuk = i;
        if (sol < boyut && kucukMu(s, enBuyuk, sol))
            enBuyuk = sol;
        if (sag < boyut && kucukMu(s, enBuyuk, sag))
            enBuyuk = sag;
        if (enBuyuk == i)
            return;
        degistir(s, i, enBuyuk);
        i = enBuyuk;
    }
}

void yiginSirala(Siralayici *s)
{
    for (int i = s->n / 2 - 1; i >= 0; i--) /* alttan uste heap kur: O(n) */
        asagiSuz(s, i, s->n);
    for (int son = s->n - 1; son > 0; son--)
    {
        degistir(s, 0, son);
        asagiSuz(s, 0, son);
    }
}

/* Shell: once birbirinden uzak elemanlar eklemeli siralanir, aralik daralir,
   son tur siradan eklemeli siralamadir ama dizi artik neredeyse siralidir.
   Araliklar Ciura'nin deneyle buldugu dizi. */
void shellSirala(Siralayici *s)
{
    static const int araliklar[] = {1750, 701, 301, 132, 57, 23, 10, 4, 1};
    for (int k = 0; k < (int)(sizeof(araliklar) / sizeof(araliklar[0])); k++)
    {
        int h = araliklar[k];
        for (int i = h; i < s->n; i++)
        {
            int anahtar = s->a[i], j = i;
            while (j >= h && degerKucukMu(s, anahtar, s->a[j - h], i, j - h))
            {
                yaz(s, j, s->a[j - h]);
                j -= h;
            }
            if (j != i)
                yaz(s, j, anahtar);
        }
    }
}

/* Radix (LSD, taban 10): hic karsilastirma yapmaz. Sayilar en dusuk basamaktan
   baslayarak 10 kovaya dagitilir, kovalar sirayla geri toplanir. Kovalar bagli
   liste kuyrugudur: ayni kovaya ilk giren ilk cikar, bu da siralamayi kararli
   kilar ve onceki basamaklarin duzeni bozulmaz. Eksi sayilar icin degerler en
   kucuge gore kaydirilir. */
void radixSirala(Siralayici *s)
{
    if (s->n < 2)
        return;
    int enKucuk = s->a[0], enBuyuk = s->a[0];
    for (int i = 1; i < s->n; i++)
    {
        if (s->a[i] < enKucuk)
            enKucuk = s->a[i];
        if (s->a[i] > enBuyuk)
            enBuyuk = s->a[i];
    }
    long long aralik = (long long)enBuyuk - enKucuk;

    int *sonraki = malloc(s->n * sizeof(int)); /* sonraki[i]: kuyrukta i'den sonraki eleman */
    int *deger = malloc(s->n * sizeof(int));
    int bas[10], kuyrukSonu[10];

    for (long long basamak = 1; aralik / basamak > 0; basamak *= 10)
    {
        memcpy(deger, s->a, s->n * sizeof(int));
        for (int k = 0; k < 10; k++)
            bas[k] = kuyrukSonu[k] = -1;

        for (int i = 0; i < s->n; i++) /* enqueue: sira korunur */
        {
            int k = (int)((((long long)deger[i] - enKucuk) / basamak) % 10);
            sonraki[i] = -1;
            if (bas[k] < 0)
                bas[k] = i;
            else
                sonraki[kuyrukSonu[k]] = i;
            kuyrukSonu[k] = i;
        }

        int yer = 0;
        for (int k = 0; k < 10; k++) /* dequeue: kova 0'dan 9'a */
            for (int i = bas[k]; i >= 0; i = sonraki[i])
                yaz(s, yer++, deger[i]);
    }
    free(sonraki);
    free(deger);
}

/* ---------- Algoritma tablosu ---------- */

typedef struct
{
    const char *ad;
    const char *karmasiklik;
    void (*sirala)(Siralayici *s);
    int kareSure; /* O(n^2): cok buyuk dizide atlanir */
} Algoritma;

Algoritma algoritmalar[] = {
    {"Kabarcık", "O(n²)", kabarcikSirala, 1},
    {"Seçmeli", "O(n²)", secmeliSirala, 1},
    {"Eklemeli", "O(n²)", eklemeliSirala, 1},
    {"Birleştirme", "O(n log n)", birlestirmeSirala, 0},
    {"Hızlı", "O(n log n)", hizliSirala, 0},
    {"Yığın", "O(n log n)", yiginSirala, 0},
    {"Shell", "~O(n^1.3)", shellSirala, 0},
    {"Radix", "O(n·k)", radixSirala, 0},
};
#define ALGORITMA_SAYISI (int)(sizeof(algoritmalar) / sizeof(algoritmalar[0]))

/* ---------- Metin yardimcilari ---------- */

/* Ekranda kac harf yer kaplar: UTF-8 devam baytlari (10xxxxxx) sayilmaz.
   printf'in %-12s'i bayt saydigi icin Turkce harfli adlar kayiyordu. */
int gorunenUzunluk(const char *s)
{
    int n = 0;
    for (const unsigned char *p = (const unsigned char *)s; *p; p++)
        if ((*p & 0xC0) != 0x80)
            n++;
    return n;
}

void hizaliYaz(const char *s, int genislik)
{
    printf("%s%*s", s, genislik > gorunenUzunluk(s) ? genislik - gorunenUzunluk(s) : 0, "");
}

/* ---------- Veri desenleri ---------- */

typedef enum
{
    DESEN_RASTGELE,
    DESEN_SIRALI,
    DESEN_TERS,
    DESEN_NEREDEYSE, /* sirali, sadece %5'i yer degistirmis */
    DESEN_AZ_FARKLI, /* sadece 5 farkli deger: cok tekrar */
    DESEN_EKSILI,    /* eksi ve arti karisik genis aralik */
    DESEN_SAYISI
} Desen;

const char *desenAdi[] = {"rastgele", "sirali", "ters", "neredeyse", "azfarkli", "eksili"};

/* rand() bazi derleyicilerde sadece 15 bit: iki cagriyi birlestir */
int rastgeleSayi(int ust)
{
    return (int)((((long long)rand() << 15) ^ rand()) % ust);
}

void veriUret(Desen desen, int n, int *a)
{
    for (int i = 0; i < n; i++)
        a[i] = i + 1;
    switch (desen)
    {
    case DESEN_RASTGELE:
        for (int i = n - 1; i > 0; i--) /* Fisher-Yates karistirma */
        {
            int j = rastgeleSayi(i + 1), t = a[i];
            a[i] = a[j];
            a[j] = t;
        }
        break;
    case DESEN_TERS:
        for (int i = 0; i < n; i++)
            a[i] = n - i;
        break;
    case DESEN_NEREDEYSE:
        for (int k = 0; k < n / 20 + 1 && n > 1; k++)
        {
            int i = rastgeleSayi(n), j = rastgeleSayi(n), t = a[i];
            a[i] = a[j];
            a[j] = t;
        }
        break;
    case DESEN_AZ_FARKLI:
        for (int i = 0; i < n; i++)
            a[i] = 1 + rastgeleSayi(5);
        break;
    case DESEN_EKSILI:
        for (int i = 0; i < n; i++)
            a[i] = rastgeleSayi(2000001) - 1000000;
        break;
    default:
        break;
    }
}

/* Gunlugu baslangic dizisine uygula: oynatma da tam olarak bunu yapar */
void olaylariUygula(int *a, const Olay *olaylar, long adet)
{
    for (long k = 0; k < adet; k++)
    {
        const Olay *o = &olaylar[k];
        if (o->tur == OLAY_DEGISTIR)
        {
            int t = a[o->i];
            a[o->i] = a[o->j];
            a[o->j] = t;
        }
        else if (o->tur == OLAY_YAZ)
        {
            a[o->i] = o->j;
        }
    }
}

/* ---------- Panel ----------
 * Her algoritmanin oynatma durumu: dizinin o anki hali, gunlukte nerede
 * kalindigi ve son olayin vurgulanacak konumlari.
 */

typedef struct
{
    Siralayici kayit; /* algoritmanin tam gunlugu */
    int *a;           /* oynatilan dizi */
    long konum;       /* gunlukte siradaki olay */
    long long karsilastirma, yazma;
    int vurguI, vurguJ, vurguTur;
    int bitisSirasi; /* 0: devam ediyor */
} Panel;

int panelYuk, enKucukDeger, enBuyukDeger;

/* Bir panelin s. satirini yazar (0: ad, 1: sayaclar, 2..: cubuklar) */
void panelSatiri(Panel *p, Algoritma *al, int satir, int genislik)
{
    int n = p->kayit.n;
    if (satir == 0)
    {
        printf("\x1b[1;97m");
        hizaliYaz(al->ad, 12);
        printf("\x1b[0m");
        if (p->bitisSirasi > 0)
            printf("\x1b[1;92m%2d. \xE2\x9C\x93\x1b[0m", p->bitisSirasi); /* ✓ */
        else
            printf("     ");
        printf("%*s", genislik - 17 > 0 ? genislik - 17 : 0, "");
        return;
    }
    if (satir == 1)
    {
        char sayac[64];
        int u = snprintf(sayac, sizeof(sayac), "K %lld  Y %lld", p->karsilastirma, p->yazma);
        printf("\x1b[2m%s\x1b[0m%*s", sayac, genislik - u > 0 ? genislik - u : 0, "");
        return;
    }

    /* Cubuk satiri: yukaridan asagi. Her satir 8 kademe: ▁▂▃▄▅▆▇█ */
    static const char *kademe[] = {" ", "\xE2\x96\x81", "\xE2\x96\x82", "\xE2\x96\x83", "\xE2\x96\x84",
                                   "\xE2\x96\x85", "\xE2\x96\x86", "\xE2\x96\x87", "\xE2\x96\x88"};
    int seviye = panelYuk - 1 - (satir - 2);
    long aralik = (long)enBuyukDeger - enKucukDeger + 1;
    int sonRenk = -1;
    for (int i = 0; i < n; i++)
    {
        int birim = (int)(((long)p->a[i] - enKucukDeger + 1) * panelYuk * 8 / aralik);
        int doluluk = birim - seviye * 8;
        if (doluluk < 0)
            doluluk = 0;
        if (doluluk > 8)
            doluluk = 8;

        int renk = 252;
        if (p->bitisSirasi > 0)
            renk = 46;
        else if (i == p->vurguI || i == p->vurguJ)
            renk = p->vurguTur == OLAY_KARSILASTIR ? 226 : 196;
        if (renk != sonRenk)
        {
            printf("\x1b[38;5;%dm", renk);
            sonRenk = renk;
        }
        printf("%s", kademe[doluluk]);
    }
    printf("\x1b[0m%*s", genislik - n > 0 ? genislik - n : 0, "");
}

/* Butun panelleri izgara halinde ciz */
void panelleriCiz(Panel *paneller, int sutun, int genislik)
{
    for (int bas = 0; bas < ALGORITMA_SAYISI; bas += sutun)
    {
        for (int satir = 0; satir < panelYuk + 2; satir++)
        {
            printf("\x1b[2K ");
            for (int k = bas; k < bas + sutun && k < ALGORITMA_SAYISI; k++)
            {
                panelSatiri(&paneller[k], &algoritmalar[k], satir, genislik);
                printf("  ");
            }
            printf("\n");
        }
        printf("\x1b[2K\n");
    }
}

/* ---------- Yaris ---------- */

/* Paneli k olay ilerletir; son olayin konumlari vurgulanir */
void panelIlerlet(Panel *p, long k)
{
    long son = p->konum + k;
    if (son > p->kayit.olaySayisi)
        son = p->kayit.olaySayisi;
    for (; p->konum < son; p->konum++)
    {
        Olay *o = &p->kayit.olaylar[p->konum];
        olaylariUygula(p->a, o, 1);
        if (o->tur == OLAY_KARSILASTIR)
            p->karsilastirma++;
        else
            p->yazma += o->tur == OLAY_DEGISTIR ? 2 : 1;
        p->vurguI = o->i;
        p->vurguJ = o->tur == OLAY_YAZ ? -1 : o->j;
        p->vurguTur = o->tur;
    }
}

/* Bitis sirasi = toplam olay sayisi sirasi: her karede herkes ayni sayida
   olay ilerledigi icin az olayli olan once biter */
void bitisSiralariniHesapla(Panel *paneller, int *sira)
{
    for (int k = 0; k < ALGORITMA_SAYISI; k++)
    {
        sira[k] = 1;
        for (int d = 0; d < ALGORITMA_SAYISI; d++)
            if (paneller[d].kayit.olaySayisi < paneller[k].kayit.olaySayisi ||
                (paneller[d].kayit.olaySayisi == paneller[k].kayit.olaySayisi && d < k))
                sira[k]++;
    }
}

void ozetYaz(Panel *paneller, const int *sira)
{
    printf("\n  \x1b[1;97mSıra  Algoritma     Karmaşıklık   Karşılaştırma     Yazma         Adım\x1b[0m\n");
    for (int r = 1; r <= ALGORITMA_SAYISI; r++)
    {
        for (int k = 0; k < ALGORITMA_SAYISI; k++)
        {
            if (sira[k] != r)
                continue;
            Siralayici *s = &paneller[k].kayit;
            printf("  %3d.  ", r);
            hizaliYaz(algoritmalar[k].ad, 14);
            hizaliYaz(algoritmalar[k].karmasiklik, 12);
            printf("%14lld %9lld %12ld\n", s->karsilastirma, s->yazma, s->olaySayisi);
        }
    }
    printf("  \x1b[2mAdım: karşılaştırma + yer değiştirme + yazma. Yer değiştirme tek adım ama iki yazma sayılır.\x1b[0m\n");
}

void yaris(Desen desen, int istenenN)
{
    int genislik, yukseklik;
    terminalBoyutu(&genislik, &yukseklik);

    /* Panel izgarasi: genis ekranda 4, dar ekranda 2 sutun */
    int sutun = genislik >= 4 * 30 ? 4 : 2;
    int satirSayisi = (ALGORITMA_SAYISI + sutun - 1) / sutun;
    int panelGen = (genislik - 2) / sutun - 2;
    int n = istenenN > 0 ? istenenN : panelGen;
    if (n > panelGen)
        n = panelGen;
    if (n < 8)
        n = 8;
    if (panelGen < 17)
        panelGen = 17;
    panelYuk = (yukseklik - 4) / satirSayisi - 3;
    if (panelYuk < 4)
        panelYuk = 4;
    if (panelYuk > 16)
        panelYuk = 16;

    int *veri = malloc(n * sizeof(int));
    veriUret(desen, n, veri);
    enKucukDeger = enBuyukDeger = veri[0];
    for (int i = 1; i < n; i++)
    {
        if (veri[i] < enKucukDeger)
            enKucukDeger = veri[i];
        if (veri[i] > enBuyukDeger)
            enBuyukDeger = veri[i];
    }

    /* 1. Herkes kendi kopyasini siralar, her islemini kaydeder */
    Panel paneller[ALGORITMA_SAYISI];
    long enCokOlay = 1;
    for (int k = 0; k < ALGORITMA_SAYISI; k++)
    {
        memset(&paneller[k], 0, sizeof(Panel));
        siralayiciBaslat(&paneller[k].kayit, veri, n, 1);
        algoritmalar[k].sirala(&paneller[k].kayit);
        paneller[k].a = malloc(n * sizeof(int));
        memcpy(paneller[k].a, veri, n * sizeof(int));
        paneller[k].vurguI = paneller[k].vurguJ = -1;
        if (paneller[k].kayit.olaySayisi > enCokOlay)
            enCokOlay = paneller[k].kayit.olaySayisi;
    }
    int sira[ALGORITMA_SAYISI];
    bitisSiralariniHesapla(paneller, sira);

    /* 2. Gunlukler ayni hizda oynatilir: en uzunu ~12 saniyede biter */
    long adim = enCokOlay / 700 + 1;
    if (animasyon)
        printf("\x1b[2J\x1b[?25l");
    for (long olay = 0; animasyon; olay += adim)
    {
        int devam = 0;
        for (int k = 0; k < ALGORITMA_SAYISI; k++)
        {
            panelIlerlet(&paneller[k], adim);
            if (paneller[k].konum >= paneller[k].kayit.olaySayisi)
            {
                paneller[k].bitisSirasi = sira[k];
                paneller[k].vurguI = paneller[k].vurguJ = -1;
            }
            else
            {
                devam = 1;
            }
        }
        printf("\x1b[H\x1b[1;97mSıralama Yarışı\x1b[0m  \x1b[2m%d sayı, %s, %ld işlem\x1b[0m\n\n", n, desenAdi[desen], olay + adim);
        panelleriCiz(paneller, sutun, panelGen);
        fflush(stdout);
        if (!devam)
            break;
        bekle(16);
    }
    if (animasyon)
        printf("\x1b[?25h");
    else
        printf("Sıralama Yarışı: %d sayı, %s\n", n, desenAdi[desen]);

    ozetYaz(paneller, sira);
    for (int k = 0; k < ALGORITMA_SAYISI; k++)
    {
        free(paneller[k].a);
        siralayiciBitir(&paneller[k].kayit);
    }
    free(veri);
}

/* ---------- Test ---------- */

int tamsayiKarsilastir(const void *x, const void *y)
{
    int a = *(const int *)x, b = *(const int *)y;
    return (a > b) - (a < b);
}

/* Her algoritma, her desen ve boyutta qsort ile ayni sonucu vermeli; kaydedilen
   gunluk de bastan oynatilinca ayni sirali diziye ulasmali. Hata yoksa 0. */
int testKomutu()
{
    int boyutlar[] = {0, 1, 2, 3, 7, 64, 1000};
    int enBuyuk = 1000, hata = 0, deneme = 0;
    int *veri = malloc(enBuyuk * sizeof(int));
    int *beklenen = malloc(enBuyuk * sizeof(int));
    int *oynatilan = malloc(enBuyuk * sizeof(int));
    srand(7);

    for (int al = 0; al < ALGORITMA_SAYISI; al++)
    {
        int alHata = 0;
        for (int d = 0; d < DESEN_SAYISI; d++)
        {
            for (int b = 0; b < (int)(sizeof(boyutlar) / sizeof(boyutlar[0])); b++)
            {
                int n = boyutlar[b];
                veriUret((Desen)d, n, veri);
                memcpy(beklenen, veri, n * sizeof(int));
                qsort(beklenen, n, sizeof(int), tamsayiKarsilastir);

                Siralayici s;
                siralayiciBaslat(&s, veri, n, 1);
                algoritmalar[al].sirala(&s);
                memcpy(oynatilan, veri, n * sizeof(int));
                olaylariUygula(oynatilan, s.olaylar, s.olaySayisi);
                deneme++;

                if (memcmp(s.a, beklenen, n * sizeof(int)) != 0 || memcmp(oynatilan, beklenen, n * sizeof(int)) != 0)
                {
                    if (alHata++ == 0)
                        printf("  \x1b[1;91mHATA\x1b[0m %s: desen %s, n=%d\n", algoritmalar[al].ad, desenAdi[d], n);
                }
                siralayiciBitir(&s);
            }
        }
        printf("  ");
        hizaliYaz(algoritmalar[al].ad, 13);
        printf("%s\n", alHata ? "\x1b[1;91mhatalı\x1b[0m" : "\x1b[92mdoğru\x1b[0m");
        hata += alHata;
    }
    printf("\n%d deneme, %d hata.\n", deneme, hata);
    free(veri);
    free(beklenen);
    free(oynatilan);
    return hata ? 1 : 0;
}

/* ---------- Buyuk dizide olcum ---------- */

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

/* Gunluk tutulmaz, sadece sayilir ve sure olculur. Sonuc yanlissa 1 doner. */
int karsilastirKomutu(int n)
{
    Desen desenler[] = {DESEN_RASTGELE, DESEN_SIRALI, DESEN_TERS, DESEN_AZ_FARKLI};
    int *veri = malloc(n * sizeof(int)), *beklenen = malloc(n * sizeof(int));
    int hata = 0;
    srand(11);

    printf("\x1b[1;97m%d sayı\x1b[0m \x1b[2m(süre bu bilgisayarda, sayaç işlemleri dahil)\x1b[0m\n", n);
    for (int d = 0; d < (int)(sizeof(desenler) / sizeof(desenler[0])); d++)
    {
        veriUret(desenler[d], n, veri);
        memcpy(beklenen, veri, n * sizeof(int));
        qsort(beklenen, n, sizeof(int), tamsayiKarsilastir);
        printf("\n  \x1b[1m%-10s\x1b[0m    \x1b[2mkarşılaştırma        yazma          ms\x1b[0m\n", desenAdi[desenler[d]]);

        for (int k = 0; k < ALGORITMA_SAYISI; k++)
        {
            printf("  ");
            hizaliYaz(algoritmalar[k].ad, 12);
            if (algoritmalar[k].kareSure && n > 20000)
            {
                printf("  \x1b[2matlandı: O(n²) bu boyutta çok uzun sürer\x1b[0m\n");
                continue;
            }
            Siralayici s;
            siralayiciBaslat(&s, veri, n, 0);
            double t = simdiMs();
            algoritmalar[k].sirala(&s);
            t = simdiMs() - t;
            int dogru = memcmp(s.a, beklenen, n * sizeof(int)) == 0;
            hata += !dogru;
            printf("%15lld %12lld %11.1f%s\n", s.karsilastirma, s.yazma, t, dogru ? "" : "  \x1b[1;91mYANLIŞ\x1b[0m");
            fflush(stdout);
            siralayiciBitir(&s);
        }
    }
    free(veri);
    free(beklenen);
    return hata ? 1 : 0;
}

void kullanimYaz()
{
    printf("\nKullanım:\n"
           "  siralama_yarisi.exe [desen] [n]    yarış (desen: rastgele, sirali, ters, neredeyse, azfarkli, eksili)\n"
           "  siralama_yarisi.exe karsilastir [n] büyük dizide ölçüm (varsayılan 10000)\n"
           "  siralama_yarisi.exe test           doğruluk testi\n");
}

int main(int argc, char *argv[])
{
    terminalHazirla();
    int sonuc = 0;
    const char *komut = argc > 1 ? argv[1] : "";

    if (strcmp(komut, "test") == 0)
    {
        sonuc = testKomutu();
    }
    else if (strcmp(komut, "karsilastir") == 0)
    {
        int n = argc > 2 ? atoi(argv[2]) : 10000;
        if (n < 1 || n > 10000000)
        {
            printf("n 1 ile 10000000 arasında olmalı.\n");
            sonuc = 1;
        }
        else
        {
            sonuc = karsilastirKomutu(n);
        }
    }
    else if (strcmp(komut, "yardim") == 0)
    {
        kullanimYaz();
    }
    else
    {
        /* Desen ve boyut herhangi bir sirada verilebilir: "ters 40" ya da "40 ters" */
        Desen desen = DESEN_RASTGELE;
        int n = 0;
        for (int i = 1; i < argc && sonuc == 0; i++)
        {
            int bulundu = 0;
            for (int d = 0; d < DESEN_SAYISI; d++)
                if (strcmp(argv[i], desenAdi[d]) == 0)
                {
                    desen = (Desen)d;
                    bulundu = 1;
                }
            if (!bulundu && atoi(argv[i]) >= 8 && atoi(argv[i]) <= 1000)
            {
                n = atoi(argv[i]);
                bulundu = 1;
            }
            if (!bulundu)
            {
                printf("\"%s\" anlaşılmadı. n 8 ile 1000 arasında olmalı (ekrana sığdığı kadarı gösterilir).\n", argv[i]);
                kullanimYaz();
                sonuc = 1;
            }
        }
        if (sonuc == 0)
        {
            srand((unsigned)time(NULL));
            yaris(desen, n);
        }
    }
    fflush(stdout);
    return sonuc;
}
