/*
 * siralama_yarisi.c - Siralama Yarisi
 *
 * Sekiz siralama algoritmasi ayni diziyi ekranda yan yana siralar. Her
 * karsilastirma ve her yazma bir zaman birimi sayilir: kim gercekten az is yapiyor?
 * Derle:  gcc -Wall -O2 siralama_yarisi.c -o siralama_yarisi.exe
 * Calistir: .\siralama_yarisi.exe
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
};
#define ALGORITMA_SAYISI (int)(sizeof(algoritmalar) / sizeof(algoritmalar[0]))

int main()
{
    terminalHazirla();
    printf("\x1b[1;97mSıralama Yarışı\x1b[0m\n");
    fflush(stdout);
    return 0;
}
