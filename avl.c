/*
 * avl.c - Dengeli Agac
 *
 * Sirali sayilar normal ikili arama agacini bagli listeye cevirir. AVL agaci
 * her eklemede kendini dondurerek dengeler. Ikisi gozunun onunde yarisir.
 * Derle:  gcc -Wall -O2 avl.c -o avl.exe
 * Calistir: .\avl.exe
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

typedef struct
{
    Dugum *kok;
    int boyut;
    int dengeli;          /* 0 ise siradan ikili arama agaci: dondurme yapmaz,
                             dugumlerin yukseklik alani da guncellenmez */
    long long karsilastirma;
    long donme[4];
} Agac;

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
    if (b > 1)
    {
        if (denge(d->sol) < 0)
        {
            d->sol = solaDondur(d->sol); /* sol-sag: once sola, sonra saga */
            a->donme[DONME_LR]++;
        }
        else
        {
            a->donme[DONME_LL]++;
        }
        *bag = sagaDondur(d);
    }
    else if (b < -1)
    {
        if (denge(d->sag) > 0)
        {
            d->sag = sagaDondur(d->sag); /* sag-sol: once saga, sonra sola */
            a->donme[DONME_RL]++;
        }
        else
        {
            a->donme[DONME_RR]++;
        }
        *bag = solaDondur(d);
    }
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

int main(int argc, char *argv[])
{
    terminalHazirla();
    int sonuc = 0;
    if (argc > 1 && strcmp(argv[1], "test") == 0)
    {
        sonuc = testKomutu();
    }
    else
    {
        ekraniTemizle();
        printf("\x1b[1;97mDengeli Ağaç\x1b[0m\n");
    }
    fflush(stdout);
    return sonuc;
}
