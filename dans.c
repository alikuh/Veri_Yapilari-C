/*
 * dans.c - Dans Eden Baglar (Knuth'un Dancing Links / Algoritma X'i)
 *
 * Tek bir veri yapisi: dort yonlu, dairesel, cift bagli bir seyrek matris.
 * Bir dugum listeden cikarildiginda kendi bag degerlerini unutmaz; geri
 * takmak icin iki atama yeter. Geri izleme boylece "dans" eder.
 * Ayni motor Sudoku'yu, N-vezir problemini ve pentomino bulmacalarini cozer:
 * hepsi "tam ortu" (exact cover) problemine cevrilir.
 *
 * Derle:  gcc -Wall -O2 dans.c -o dans.exe
 * Calistir: .\dans.exe                     kisa tanitim
 *           .\dans.exe sudoku              dunyanin en zor sudokusu
 *           .\dans.exe sudoku uret         yeni, tek cozumlu bulmaca
 *           .\dans.exe vezir 10            10 vezir, tum cozumler
 *           .\dans.exe pentomino 6x10 say  2339 farkli dosemeyi say
 *           .\dans.exe izle                aramayi canli izle
 *           .\dans.exe test                dogruluk testi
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

int animasyon = 1; /* cikti dosyaya ya da boruya gidiyorsa beklenmez, imlec oynatilmaz */

/* ---------- Terminal ve zaman ---------- */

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

double simdiMs()
{
#ifdef _WIN32
    LARGE_INTEGER f, t;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t);
    return (double)t.QuadPart * 1000.0 / (double)f.QuadPart;
#else
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000.0 + t.tv_nsec / 1e6;
#endif
}

/* Binlik ayiricili sayi: 1234567 -> "1.234.567" */
const char *binlik(long long x)
{
    static char tampon[4][32];
    static int sira = 0;
    char *s = tampon[sira = (sira + 1) % 4], ters[32];
    int n = 0, basamak = 0;
    int eksi = x < 0;
    unsigned long long u = eksi ? -(unsigned long long)x : (unsigned long long)x;
    do
    {
        if (basamak && basamak % 3 == 0)
            ters[n++] = '.';
        ters[n++] = '0' + u % 10;
        u /= 10;
        basamak++;
    } while (u);
    int k = 0;
    if (eksi)
        s[k++] = '-';
    while (n)
        s[k++] = ters[--n];
    s[k] = '\0';
    return s;
}

/* ---------- Dans eden baglar: veri yapisi ----------
 *
 * Tum dugumler tek bir dizide durur, baglar isaretci degil dizi indisidir.
 *   0           : kok (birincil sutunlarin yatay listesinin basi)
 *   1..n        : sutun basliklari
 *   n+1..       : matrisin 1'leri; her biri satirinda yatay, sutununda dikey
 *                 dairesel listede.
 * Birincil sutun tam bir kez ortulmeli; ikincil sutun en fazla bir kez
 * (ikincil basliklar kok listesine hic takilmaz, kendilerini gosterirler).
 */

typedef struct
{
    int sol, sag, yukari, asagi; /* dort bag */
    int sutun;                   /* ait oldugu sutun basligi */
    int satir;                   /* ait oldugu satirin numarasi (baslikta -1) */
} Dugum;

typedef struct Dlx
{
    Dugum *d;
    int dugumSayisi, kapasite;
    int *boy;       /* sutundaki aktif dugum sayisi */
    int birincil, ikincil;
    int satirSayisi;
    int *cozum;     /* derinlik basina secilen satirin bir dugumu */
    long long guncelleme;  /* bag guncellemesi (Knuth'un "updates" olcusu) */
    long long ziyaret;     /* arama agacinda dallanilan dugum */
    long long cozumSayisi, sinir;
    int durdur;
    void (*bulundu)(struct Dlx *, int derinlik, void *veri);
    void (*adim)(struct Dlx *, int derinlik, void *veri);
    void *veri;
} Dlx;

void dlxOlustur(Dlx *x, int birincil, int ikincil)
{
    int n = birincil + ikincil;
    memset(x, 0, sizeof *x);
    x->birincil = birincil;
    x->ikincil = ikincil;
    x->kapasite = n + 1 + 4096;
    x->d = malloc(x->kapasite * sizeof(Dugum));
    x->boy = calloc(n + 1, sizeof(int));
    x->cozum = malloc((birincil + 1) * sizeof(int));
    for (int i = 0; i <= n; i++)
    {
        Dugum *b = &x->d[i];
        b->yukari = b->asagi = i;
        b->sol = b->sag = i; /* ikincil basliklar boyle kalir */
        b->sutun = i;
        b->satir = -1;
    }
    for (int i = 0; i <= birincil; i++) /* kok + birincil basliklar: dairesel */
    {
        x->d[i].sag = (i == birincil) ? 0 : i + 1;
        x->d[i].sol = (i == 0) ? birincil : i - 1;
    }
    x->dugumSayisi = n + 1;
}

void dlxSerbest(Dlx *x)
{
    free(x->d);
    free(x->boy);
    free(x->cozum);
    memset(x, 0, sizeof *x);
}

/* Matrise bir satir ekler; sutunlar 0 tabanli. Satir numarasini dondurur. */
int dlxSatirEkle(Dlx *x, const int *sutunlar, int k)
{
    int satir = x->satirSayisi++, ilk = -1;
    for (int i = 0; i < k; i++)
    {
        if (x->dugumSayisi == x->kapasite)
        {
            x->kapasite *= 2;
            x->d = realloc(x->d, x->kapasite * sizeof(Dugum));
        }
        int yeni = x->dugumSayisi++, c = sutunlar[i] + 1;
        Dugum *n = &x->d[yeni];
        n->sutun = c;
        n->satir = satir;
        n->asagi = c; /* sutunun en altina */
        n->yukari = x->d[c].yukari;
        x->d[x->d[c].yukari].asagi = yeni;
        x->d[c].yukari = yeni;
        x->boy[c]++;
        if (ilk < 0)
        {
            ilk = yeni;
            n->sol = n->sag = yeni;
        }
        else /* satirin sonuna */
        {
            n->sag = ilk;
            n->sol = x->d[ilk].sol;
            x->d[x->d[ilk].sol].sag = yeni;
            x->d[ilk].sol = yeni;
        }
    }
    return satir;
}

/* c sutununu basliklardan, onu kesen tum satirlari da diger sutunlardan cikar */
void ort(Dlx *x, int c)
{
    Dugum *d = x->d;
    d[d[c].sag].sol = d[c].sol;
    d[d[c].sol].sag = d[c].sag;
    for (int i = d[c].asagi; i != c; i = d[i].asagi)
        for (int j = d[i].sag; j != i; j = d[j].sag)
        {
            d[d[j].asagi].yukari = d[j].yukari;
            d[d[j].yukari].asagi = d[j].asagi;
            x->boy[d[j].sutun]--;
            x->guncelleme++;
        }
}

/* ort'un tam tersi, ters sirada: dugumler eski baglarini hatirlar */
void ac(Dlx *x, int c)
{
    Dugum *d = x->d;
    for (int i = d[c].yukari; i != c; i = d[i].yukari)
        for (int j = d[i].sol; j != i; j = d[j].sol)
        {
            x->boy[d[j].sutun]++;
            d[d[j].asagi].yukari = j;
            d[d[j].yukari].asagi = j;
        }
    d[d[c].sag].sol = c;
    d[d[c].sol].sag = c;
}

/* Yapi saglam mi? Her bag karsiligiyla tutarli, her boy gercek sayiyla esit,
 * tum birincil sutunlar listede. Arama bittikten sonra hep dogru olmali. */
int dlxSaglamMi(const Dlx *x)
{
    const Dugum *d = x->d;
    int adet = 0;
    for (int c = d[0].sag; c != 0; c = d[c].sag)
    {
        if (d[d[c].sag].sol != c || ++adet > x->birincil)
            return 0;
    }
    if (adet != x->birincil)
        return 0;
    for (int c = 1; c <= x->birincil + x->ikincil; c++)
    {
        int say = 0;
        for (int i = d[c].asagi; i != c; i = d[i].asagi)
        {
            if (d[d[i].asagi].yukari != i || d[i].sutun != c || d[d[i].sag].sol != i)
                return 0;
            if (++say > x->dugumSayisi)
                return 0;
        }
        if (say != x->boy[c])
            return 0;
    }
    return 1;
}

/* ---------- Algoritma X ----------
 * Ortulmemis birincil sutun kalmadiysa cozum bulundu. Yoksa en az secenegi
 * olan sutunu sec (Knuth'un S sezgisi: dallanmayi en aza indirir), onu ort,
 * sirayla her satirini dene: satirin diger sutunlarini da ort, derine in,
 * sonra ters sirada ac. Geri izleme hic bellek ayirmaz, sadece bag oynatir. */

void ara(Dlx *x, int k)
{
    Dugum *d = x->d;
    if (d[0].sag == 0)
    {
        x->cozumSayisi++;
        if (x->bulundu)
            x->bulundu(x, k, x->veri);
        if (x->sinir && x->cozumSayisi >= x->sinir)
            x->durdur = 1;
        return;
    }
    x->ziyaret++;
    int c = d[0].sag, enAz = x->boy[c];
    for (int j = d[c].sag; j != 0 && enAz > 0; j = d[j].sag)
        if (x->boy[j] < enAz)
        {
            c = j;
            enAz = x->boy[j];
        }
    if (enAz == 0) /* bu sutunu kimse ortemiyor: cikmaz */
        return;
    ort(x, c);
    for (int r = d[c].asagi; r != c && !x->durdur; r = d[r].asagi)
    {
        x->cozum[k] = r;
        for (int j = d[r].sag; j != r; j = d[j].sag)
            ort(x, d[j].sutun);
        if (x->adim)
            x->adim(x, k + 1, x->veri);
        ara(x, k + 1);
        for (int j = d[r].sol; j != r; j = d[j].sol)
            ac(x, d[j].sutun);
        if (x->adim)
            x->adim(x, k, x->veri);
    }
    ac(x, c);
}

/* sinir > 0 ise o kadar cozum bulununca durur; yapi yine eski haline doner */
long long dlxCoz(Dlx *x, long long sinir)
{
    x->sinir = sinir;
    x->durdur = 0;
    x->cozumSayisi = x->guncelleme = x->ziyaret = 0;
    ara(x, 0);
    return x->cozumSayisi;
}

/* k. derinlikte secilen satirin numarasi */
int dlxSecilenSatir(const Dlx *x, int k)
{
    return x->d[x->cozum[k]].satir;
}

/* Satir ekleme sirasini karistirmak icin: once satirlari topla, sonra ekle */
typedef struct
{
    int *sutun;   /* tum satirlarin sutunlari ardisik */
    int *bas;     /* satir i: sutun[bas[i] .. bas[i+1]) */
    int *etiket;  /* cagiranin satir bilgisi (ornegin hucre*9+rakam) */
    int adet, sutunAdet, satirKap, sutunKap;
} SatirListesi;

void listeEkle(SatirListesi *l, const int *sutunlar, int k, int etiket)
{
    if (l->adet + 2 > l->satirKap)
    {
        l->satirKap = l->satirKap ? l->satirKap * 2 : 256;
        l->bas = realloc(l->bas, l->satirKap * sizeof(int));
        l->etiket = realloc(l->etiket, l->satirKap * sizeof(int));
    }
    while (l->sutunAdet + k > l->sutunKap)
    {
        l->sutunKap = l->sutunKap ? l->sutunKap * 2 : 1024;
        l->sutun = realloc(l->sutun, l->sutunKap * sizeof(int));
    }
    l->bas[l->adet] = l->sutunAdet;
    l->etiket[l->adet] = etiket;
    memcpy(l->sutun + l->sutunAdet, sutunlar, k * sizeof(int));
    l->sutunAdet += k;
    l->adet++;
    l->bas[l->adet] = l->sutunAdet;
}

/* Satirlari (karistir ise rastgele sirada) DLX'e ekler. satirEtiketi[dlx satiri]
 * = cagiranin etiketi; dizi cagirana aittir ve free ile birakilir. */
int *listeyiYukle(SatirListesi *l, Dlx *x, int karistir)
{
    int *sira = malloc((l->adet + 1) * sizeof(int));
    int *etiket = malloc((l->adet + 1) * sizeof(int));
    for (int i = 0; i < l->adet; i++)
        sira[i] = i;
    if (karistir)
        for (int i = l->adet - 1; i > 0; i--)
        {
            int j = rand() % (i + 1), t = sira[i];
            sira[i] = sira[j];
            sira[j] = t;
        }
    for (int i = 0; i < l->adet; i++)
    {
        int s = sira[i];
        int no = dlxSatirEkle(x, l->sutun + l->bas[s], l->bas[s + 1] - l->bas[s]);
        etiket[no] = l->etiket[s];
    }
    free(sira);
    return etiket;
}

void listeSerbest(SatirListesi *l)
{
    free(l->sutun);
    free(l->bas);
    free(l->etiket);
    memset(l, 0, sizeof *l);
}

/* ---------- Komutlar ---------- */

void kullanimYaz()
{
    printf("\n\x1b[1mDans Eden Bağlar\x1b[0m – tek veri yapısı, üç bulmaca\n\n");
    printf("  dans sudoku [81 karakter]     sudoku çöz (boş hücre: . veya 0)\n");
    printf("  dans sudoku uret [tohum]      tek çözümlü yeni sudoku üret\n");
    printf("  dans vezir [n]                n vezir: tüm çözümleri say\n");
    printf("  dans pentomino [tahta] [say]  tahtalar: 6x10 5x12 4x15 3x20 8x8\n");
    printf("  dans izle [tahta|sudoku]      aramayı canlı izle\n");
    printf("  dans test                     doğruluk testi\n\n");
}

int main(int argc, char **argv)
{
    terminalHazirla();
    (void)argc;
    (void)argv;
    kullanimYaz();
    return 0;
}
