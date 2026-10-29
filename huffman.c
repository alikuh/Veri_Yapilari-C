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
#include <math.h>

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

int frekans[256];
int renk[256]; /* her karakterin kendine ait rengi, tum bolumlerde ayni */
unsigned char harfler[256]; /* metinde gecen farkli karakterler, cok gecenden aza */
int harfSayisi;

int palet[] = {196, 208, 226, 118, 46, 49, 51, 39, 27, 93, 165, 201, 205, 214, 190,
               84, 87, 75, 141, 177, 219, 223, 229, 157, 123, 111, 147, 183, 217, 230};
#define PALET_UZUNLUK (int)(sizeof(palet) / sizeof(palet[0]))

/* ---------- Huffman agaci dugumu ---------- */

typedef struct Dugum
{
    unsigned char karakter; /* sadece yapraklarda anlamli */
    int frekans;
    int sira; /* esit frekansta hep ayni agac cikmasi icin olusturulma sirasi */
    struct Dugum *sol, *sag;
} Dugum;

int dugumSayaci = 0;

Dugum *dugumOlustur(unsigned char karakter, int frekans, Dugum *sol, Dugum *sag)
{
    Dugum *d = malloc(sizeof(Dugum));
    d->karakter = karakter;
    d->frekans = frekans;
    d->sira = dugumSayaci++;
    d->sol = sol;
    d->sag = sag;
    return d;
}

int yaprakMi(Dugum *d)
{
    return d->sol == NULL && d->sag == NULL;
}

/* ---------- Min-heap (oncelik kuyrugu) ----------
 * Tam ikili agac bir dizide tutulur:
 *   i. elemanin ebeveyni (i-1)/2, cocuklari 2i+1 ve 2i+2.
 * En kucuk frekansli dugum hep dizi[0]'dadir.
 */

typedef struct
{
    Dugum **dizi;
    int boyut;
    int kapasite;
} MinHeap;

void heapOlustur(MinHeap *h, int kapasite)
{
    h->dizi = malloc(kapasite * sizeof(Dugum *));
    h->boyut = 0;
    h->kapasite = kapasite;
}

int dahaKucukMu(Dugum *a, Dugum *b)
{
    if (a->frekans != b->frekans)
        return a->frekans < b->frekans;
    return a->sira < b->sira;
}

void yerDegistir(MinHeap *h, int i, int j)
{
    Dugum *gecici = h->dizi[i];
    h->dizi[i] = h->dizi[j];
    h->dizi[j] = gecici;
}

void heapEkle(MinHeap *h, Dugum *d)
{
    int i = h->boyut++;
    h->dizi[i] = d;
    /* Yukari suz: ebeveyninden kucuk oldugu surece yer degistir */
    while (i > 0 && dahaKucukMu(h->dizi[i], h->dizi[(i - 1) / 2]))
    {
        yerDegistir(h, i, (i - 1) / 2);
        i = (i - 1) / 2;
    }
}

Dugum *heapCikar(MinHeap *h)
{
    Dugum *kok = h->dizi[0];
    h->dizi[0] = h->dizi[--h->boyut];

    /* Asagi suz: en kucuk cocugundan buyuk oldugu surece yer degistir */
    int i = 0;
    while (1)
    {
        int sol = 2 * i + 1, sag = 2 * i + 2, enKucuk = i;
        if (sol < h->boyut && dahaKucukMu(h->dizi[sol], h->dizi[enKucuk]))
            enKucuk = sol;
        if (sag < h->boyut && dahaKucukMu(h->dizi[sag], h->dizi[enKucuk]))
            enKucuk = sag;
        if (enKucuk == i)
            break;
        yerDegistir(h, i, enKucuk);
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

/* Postorder: once cocuklari, sonra kendisini serbest birak */
void agacSil(Dugum *d)
{
    if (d == NULL)
        return;
    agacSil(d->sol);
    agacSil(d->sag);
    free(d);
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

/* Karakteri ekranda gorunur hale getir: bosluk -> ␣, ASCII disi -> onaltilik */
const char *etiket(unsigned char c)
{
    static char tampon[8];
    if (c == ' ')
        return "\xE2\x90\xA3";
    if (c >= 33 && c <= 126)
    {
        tampon[0] = (char)c;
        tampon[1] = '\0';
    }
    else
    {
        sprintf(tampon, "%02X", c);
    }
    return tampon;
}

/* Karakteri kendi renginde kucuk bir rozet olarak yaz */
void rozet(unsigned char c)
{
    printf("\x1b[48;5;%dm\x1b[38;5;16m %s \x1b[0m", renk[c], etiket(c));
}

/* ---------- 1. Frekans sayimi ---------- */

void frekansSay()
{
    for (int i = 0; i < metinUzunluk; i++)
        frekans[(unsigned char)metin[i]]++;

    harfSayisi = 0;
    for (int c = 0; c < 256; c++)
        if (frekans[c] > 0)
            harfler[harfSayisi++] = (unsigned char)c;

    /* Cok gecenden aza dogru sirala (kucuk dizi, ekleme siralamasi yeter) */
    for (int i = 1; i < harfSayisi; i++)
    {
        unsigned char x = harfler[i];
        int j = i - 1;
        while (j >= 0 && frekans[harfler[j]] < frekans[x])
        {
            harfler[j + 1] = harfler[j];
            j--;
        }
        harfler[j + 1] = x;
    }

    for (int i = 0; i < harfSayisi; i++)
        renk[harfler[i]] = palet[i % PALET_UZUNLUK];
}

/* Her karakter icin cubugu soldan saga buyuterek ciz */
void histogramCiz()
{
    int enCok = frekans[harfler[0]];
    for (int i = 0; i < harfSayisi; i++)
    {
        unsigned char c = harfler[i];
        int boy = frekans[c] * 40 / enCok;
        if (boy == 0)
            boy = 1;

        printf("  ");
        rozet(c);
        printf(" \x1b[38;5;%dm", renk[c]);
        for (int k = 0; k < boy; k++)
        {
            printf("\xE2\x96\x88"); /* █ */
            fflush(stdout);
            bekle(6);
        }
        printf("\x1b[0m %d\n", frekans[c]);
    }
}

/* ---------- 2. Heap'in ekranda gosterilmesi ---------- */

/* Yaprak: harfin renginde rozet. Ic dugum: gri kutu. Ikisinde de frekans yazar. */
void dugumYaz(Dugum *d)
{
    if (yaprakMi(d))
        printf("\x1b[48;5;%dm\x1b[38;5;16m %s:%d \x1b[0m", renk[d->karakter], etiket(d->karakter), d->frekans);
    else
        printf("\x1b[48;5;240m\x1b[97m (%d) \x1b[0m", d->frekans);
}

/* Heap dizisini sirasiyla yaz: dizi[0] her zaman en kucuk */
void heapCiz(MinHeap *h)
{
    for (int i = 0; i < h->boyut; i++)
    {
        dugumYaz(h->dizi[i]);
        printf(" ");
    }
    printf("\n");
}

MinHeap heapDoldur()
{
    MinHeap h;
    heapOlustur(&h, harfSayisi);
    int eklendi[256] = {0};

    /* Harfleri metinde ilk goruldukleri sirayla ekle; kucuk olan yukari suzulur */
    for (int i = 0; i < metinUzunluk; i++)
    {
        unsigned char c = (unsigned char)metin[i];
        if (eklendi[c])
            continue;
        eklendi[c] = 1;

        heapEkle(&h, dugumOlustur(c, frekans[c], NULL, NULL));
        printf("  \x1b[2mekle\x1b[0m ");
        rozet(c);
        printf("  ->  ");
        heapCiz(&h);
        fflush(stdout);
        bekle(150);
    }
    return h;
}

/* ---------- 3. Agacin kurulmasi ---------- */

/* Heap'te tek dugum kalana kadar: en kucuk ikiyi cikar, birlestir, geri koy.
   Kalan son dugum Huffman agacinin kokudur. */
Dugum *agacKur(MinHeap *h)
{
    int adim = 1;
    while (h->boyut > 1)
    {
        Dugum *a = heapCikar(h);
        Dugum *b = heapCikar(h);
        Dugum *birlesik = dugumOlustur(0, a->frekans + b->frekans, a, b);
        heapEkle(h, birlesik);

        printf("  \x1b[2m%2d.\x1b[0m ", adim++);
        dugumYaz(a);
        printf(" + ");
        dugumYaz(b);
        printf(" = ");
        dugumYaz(birlesik);
        printf("\n");
        fflush(stdout);
        bekle(220);
    }
    return heapCikar(h);
}

/* ---------- 4. Kod tablosu ---------- */

#define MAKS_DERINLIK 64

char kodlar[256][MAKS_DERINLIK];

/* Kokten yapraga giden yol, o harfin kodudur: sola 0, saga 1 */
void kodUret(Dugum *d, char *yol, int derinlik)
{
    if (yaprakMi(d))
    {
        yol[derinlik] = '\0';
        /* Metinde tek cesit harf varsa agac tek yapraktir; yine de 1 bit gerekir */
        strcpy(kodlar[d->karakter], derinlik > 0 ? yol : "0");
        return;
    }
    yol[derinlik] = '0';
    kodUret(d->sol, yol, derinlik + 1);
    yol[derinlik] = '1';
    kodUret(d->sag, yol, derinlik + 1);
}

/* ---------- 5. Agacin cizimi (90 derece yatik: kok solda, sag cocuk ustte) ----------
 * yon: 0 = kok, 1 = sag cocuk (ustte cizilir), 2 = sol cocuk (altta cizilir)
 * onek, ustteki dallardan asagi inen dikey cizgileri tasir.
 */

#define DIKEY "\xE2\x94\x82    " /* "│    " */
#define BOS "     "

void agacCiz(Dugum *d, const char *onek, int yon)
{
    char yeniOnek[512];

    if (d->sag != NULL)
    {
        /* Kokun cocuklari kokle ayni sutundan baslar ki dikey cizgi koke degsin */
        snprintf(yeniOnek, sizeof(yeniOnek), "%s%s", onek, yon == 0 ? "" : yon == 2 ? DIKEY : BOS);
        agacCiz(d->sag, yeniOnek, 1);
    }

    printf("  \x1b[2m%s", onek);
    if (yon == 1)
        printf("\xE2\x94\x8C\xE2\x94\x80\x1b[0;1m1\x1b[0;2m\xE2\x94\x80 "); /* ┌─1─ */
    else if (yon == 2)
        printf("\xE2\x94\x94\xE2\x94\x80\x1b[0;1m0\x1b[0;2m\xE2\x94\x80 "); /* └─0─ */
    printf("\x1b[0m");

    if (yaprakMi(d))
    {
        rozet(d->karakter);
        printf(" \x1b[38;5;%dm%s\x1b[0m", renk[d->karakter], kodlar[d->karakter]);
    }
    else
    {
        printf("\x1b[48;5;240m\x1b[97m %d \x1b[0m", d->frekans);
    }
    printf("\n");
    fflush(stdout);
    bekle(45);

    if (d->sol != NULL)
    {
        snprintf(yeniOnek, sizeof(yeniOnek), "%s%s", onek, yon == 0 ? "" : yon == 1 ? DIKEY : BOS);
        agacCiz(d->sol, yeniOnek, 2);
    }
}

void kodTablosuYaz()
{
    for (int i = 0; i < harfSayisi; i++)
    {
        unsigned char c = harfler[i];
        printf("  ");
        rozet(c);
        printf("  %3d kez  ->  \x1b[1;38;5;%dm%-12s\x1b[0m \x1b[2m(%d bit, ASCII'de 8)\x1b[0m\n",
               frekans[c], renk[c], kodlar[c], (int)strlen(kodlar[c]));
        fflush(stdout);
        bekle(80);
    }
}

/* ---------- 6. Kodlama ---------- */

char bitler[MAKS_METIN * MAKS_DERINLIK];
int bitSayisi = 0;

/* Her harfin yerine kodunu yaz; bitler harfin renginde akar */
void kodla()
{
    printf("  ");
    for (int i = 0; i < metinUzunluk; i++)
    {
        unsigned char c = (unsigned char)metin[i];
        printf("\x1b[38;5;%dm", renk[c]);
        for (const char *b = kodlar[c]; *b; b++)
        {
            bitler[bitSayisi++] = *b;
            putchar(*b);
        }
        fflush(stdout);
        bekle(25);
    }
    bitler[bitSayisi] = '\0';
    printf("\x1b[0m\n");
}

/* ---------- 7. Kod cozme ---------- */

/* Kokten basla; 0 gelirse sola, 1 gelirse saga in. Yapraga varinca harfi yaz,
   koke geri don. Hicbir kod digerinin basi olmadigi icin ayirac gerekmez. */
int kodCoz(Dugum *kok)
{
    char cozulen[MAKS_METIN];
    int n = 0;
    Dugum *d = kok;

    printf("  ");
    for (int i = 0; i < bitSayisi; i++)
    {
        if (!yaprakMi(d))
            d = (bitler[i] == '0') ? d->sol : d->sag;
        if (yaprakMi(d))
        {
            unsigned char c = d->karakter;
            cozulen[n++] = (char)c;
            printf("\x1b[1;38;5;%dm%s\x1b[0m", renk[c], c == ' ' ? " " : etiket(c));
            fflush(stdout);
            bekle(35);
            d = kok;
        }
    }
    cozulen[n] = '\0';
    printf("\n\n");

    int ayni = (n == metinUzunluk && memcmp(cozulen, metin, n) == 0);
    if (ayni)
        printf("  \x1b[1;92m\xE2\x9C\x93 Orijinal metinle birebir ayni, tek bit bile kaybolmadi.\x1b[0m\n");
    else
        printf("  \x1b[1;91m\xE2\x9C\x97 Bir seyler ters gitti, metin farkli!\x1b[0m\n");
    return ayni;
}

/* ---------- 8. Sonuc ---------- */

void cubuk(int uzunluk, int renkKodu)
{
    printf("\x1b[38;5;%dm", renkKodu);
    for (int i = 0; i < uzunluk; i++)
    {
        printf("\xE2\x96\x88");
        fflush(stdout);
        bekle(12);
    }
    printf("\x1b[0m");
}

void sonucYaz()
{
    int ascii = metinUzunluk * 8;
    double ortalama = (double)bitSayisi / metinUzunluk;

    /* Entropi: bu frekanslarla harf basina ulasilabilecek en az bit (Shannon) */
    double entropi = 0;
    for (int i = 0; i < harfSayisi; i++)
    {
        double p = (double)frekans[harfler[i]] / metinUzunluk;
        entropi -= p * log2(p);
    }

    printf("  ASCII   %5d bit  ", ascii);
    cubuk(50, 245);
    printf("\n  Huffman %5d bit  ", bitSayisi);
    cubuk((bitSayisi * 50 + ascii - 1) / ascii, 46);
    printf("\n\n");

    printf("  \x1b[1;97mMetin %%%d kuculdu.\x1b[0m\n", 100 - 100 * bitSayisi / ascii);
    printf("  Harf basina ortalama %.2f bit (ASCII'de 8)\n", ortalama);
    printf("  \x1b[2mTeorik sinir (entropi): %.2f bit. Huffman bu sinira %.2f bit kadar yaklasti.\x1b[0m\n",
           entropi, ortalama - entropi);
}

int main(int argc, char *argv[])
{
    terminalHazirla();
    metniAl(argc, argv);
    if (metinUzunluk == 0)
    {
        printf("Sikistirilacak bir sey yok: metin bos.\n");
        return 1;
    }

    printf("\x1b[1;97mSikistirma Makinesi\x1b[0m  -  Huffman kodlamasi\n\n");
    printf("Metin: \"%s\" (%d karakter)\n", metin, metinUzunluk);

    frekansSay();
    bolumBasligi("1. Hangi harf kac kez geciyor?");
    histogramCiz();

    bolumBasligi("2. Harfler oncelik kuyruguna (min-heap) giriyor");
    MinHeap heap = heapDoldur();

    bolumBasligi("3. En kucuk iki dugum birlesiyor, agac buyuyor");
    Dugum *kok = agacKur(&heap);
    heapYoket(&heap);

    char yol[MAKS_DERINLIK];
    kodUret(kok, yol, 0);
    bolumBasligi("4. Huffman agaci (kokten yapraga giden yol = harfin kodu)");
    agacCiz(kok, "", 0);
    bolumBasligi("5. Cok gecen harfe kisa kod, az gecene uzun kod");
    kodTablosuYaz();

    bolumBasligi("6. Metin bitlere donusuyor");
    kodla();

    bolumBasligi("7. Bitler agacta yuruyerek geri aciliyor");
    kodCoz(kok);

    bolumBasligi("8. Sonuc");
    sonucYaz();

    agacSil(kok);

    printf("\x1b[0m\n");
    return 0;
}
