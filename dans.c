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
#include <stdarg.h>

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

/* Saniyeden ince tohum: ayni saniyede iki calistirma da farkli olsun */
unsigned rastgeleTohum()
{
    return (unsigned)time(NULL) * 2654435761u ^ (unsigned)(simdiMs() * 1000.0);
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

/* ---------- N vezir ----------
 * Sutunlar: n satir + n kolon (birincil: her biri tam bir vezir),
 *           2n-1 + 2n-1 kosegen (ikincil: en fazla bir vezir).
 * Matris satiri: "(r, c) karesine vezir koy" -> 4 sutunda 1. */

const long long VEZIR_BILINEN[] = {0, 1, 0, 0, 2, 10, 4, 40, 92, 352, 724, 2680,
                                   14200, 73712, 365596, 2279184};
#define VEZIR_EN_BUYUK 15

typedef struct
{
    int n;
    int *etiket;
    int ilk[VEZIR_EN_BUYUK]; /* ilk cozum: satir -> kolon */
    int dogru;               /* bulunan her cozum kurallara uyuyor mu */
} VezirVeri;

void vezirBulundu(Dlx *x, int k, void *v)
{
    VezirVeri *vv = v;
    int kol[VEZIR_EN_BUYUK];
    for (int i = 0; i < vv->n; i++)
        kol[i] = -1;
    if (k != vv->n)
        vv->dogru = 0;
    for (int i = 0; i < k; i++)
    {
        int e = vv->etiket[dlxSecilenSatir(x, i)];
        kol[e / vv->n] = e % vv->n;
    }
    for (int a = 0; a < vv->n; a++)
        for (int b = a + 1; b < vv->n; b++)
            if (kol[a] < 0 || kol[a] == kol[b] || abs(kol[a] - kol[b]) == b - a)
                vv->dogru = 0;
    if (x->cozumSayisi == 1)
        memcpy(vv->ilk, kol, sizeof kol);
}

/* Matrisi kurar; etiket dizisi cagirana ait */
int *vezirKur(Dlx *x, int n)
{
    SatirListesi l = {0};
    dlxOlustur(x, 2 * n, 2 * (2 * n - 1));
    for (int r = 0; r < n; r++)
        for (int c = 0; c < n; c++)
        {
            int s[4] = {r, n + c, 2 * n + (r + c), 2 * n + (2 * n - 1) + (r - c + n - 1)};
            listeEkle(&l, s, 4, r * n + c);
        }
    int *etiket = listeyiYukle(&l, x, 0);
    listeSerbest(&l);
    return etiket;
}

/* Tum cozumleri sayar; ilk cozum vv->ilk'e */
long long vezirSay(int n, VezirVeri *vv, Dlx *istatistik)
{
    Dlx x;
    memset(vv, 0, sizeof *vv);
    vv->n = n;
    vv->dogru = 1;
    vv->etiket = vezirKur(&x, n);
    x.bulundu = vezirBulundu;
    x.veri = vv;
    long long say = dlxCoz(&x, 0);
    if (!dlxSaglamMi(&x))
        vv->dogru = 0;
    if (istatistik)
        *istatistik = x;
    else
        dlxSerbest(&x);
    free(vv->etiket);
    vv->etiket = NULL;
    return say;
}

void vezirTahtasi(const int *kol, int n)
{
    for (int r = 0; r < n; r++)
    {
        printf("   ");
        for (int c = 0; c < n; c++)
        {
            int acik = (r + c) % 2 == 0;
            printf("\x1b[48;5;%dm\x1b[38;5;16m%s\x1b[0m", acik ? 223 : 137, kol[r] == c ? "♛ " : "  ");
        }
        printf("\n");
    }
}

void vezirKomutu(int n)
{
    if (n < 1 || n > VEZIR_EN_BUYUK)
    {
        printf("n 1 ile %d arasında olmalı.\n", VEZIR_EN_BUYUK);
        return;
    }
    VezirVeri vv;
    Dlx x;
    double t0 = simdiMs();
    long long say = vezirSay(n, &vv, &x);
    double sure = simdiMs() - t0;
    printf("\n\x1b[1m%d vezir\x1b[0m – birbirini yemeyen yerleşimler\n\n", n);
    if (say > 0)
    {
        vezirTahtasi(vv.ilk, n);
        printf("\n   (bulunan ilk çözüm)\n");
    }
    printf("\n   Çözüm sayısı      : \x1b[1m%s\x1b[0m", binlik(say));
    if (VEZIR_BILINEN[n] == say)
        printf("  \x1b[32m✓ bilinen değerle aynı\x1b[0m");
    else
        printf("  \x1b[31m✗ bilinen değer %s\x1b[0m", binlik(VEZIR_BILINEN[n]));
    printf("\n   Arama düğümü      : %s\n", binlik(x.ziyaret));
    printf("   Bağ güncellemesi  : %s\n", binlik(x.guncelleme));
    printf("   Süre              : %.1f ms\n", sure);
    printf("   Matris            : %d satır, %d birincil + %d ikincil sütun\n\n",
           x.satirSayisi, x.birincil, x.ikincil);
    dlxSerbest(&x);
}

/* ---------- Sudoku ----------
 * 324 birincil sutun, dort kisit ailesi:
 *   hucre (r,c) dolu        : r*9+c
 *   satir r'de rakam d var  : 81  + r*9+d
 *   kolon c'de rakam d var  : 162 + c*9+d
 *   kutu b'de rakam d var   : 243 + b*9+d
 * Matris satiri "(r,c)'ye d yaz" bu dort sutunu orter. Ipucu olan hucre
 * icin sadece o rakamin satiri eklenir; gerisini arama halleder. */

/* Dunyanin en zor sudokusu olarak bilinen bulmaca (Arto Inkala, 2012) */
const char *INKALA = "8..........36......7..9.2...5...7.......457.....1...3...1....68..85...1..9....4..";

typedef struct
{
    int *etiket;
    int ilk[81];
} SudokuVeri;

/* 81 hucre okur: rakam, '.' ya da '0'; bosluk, '|', '-', '+' yok sayilir */
int sudokuOku(const char *s, int g[81])
{
    int n = 0;
    for (; *s; s++)
    {
        if (*s >= '1' && *s <= '9')
        {
            if (n == 81)
                return 0;
            g[n++] = *s - '0';
        }
        else if (*s == '.' || *s == '0')
        {
            if (n == 81)
                return 0;
            g[n++] = 0;
        }
        else if (!strchr(" |-+\r\n\t", *s))
            return 0;
    }
    return n == 81;
}

void sudokuBulundu(Dlx *x, int k, void *v)
{
    SudokuVeri *sv = v;
    if (x->cozumSayisi != 1)
        return;
    for (int i = 0; i < k; i++)
    {
        int e = sv->etiket[dlxSecilenSatir(x, i)];
        sv->ilk[e / 9] = e % 9 + 1;
    }
}

int *sudokuKur(Dlx *x, const int g[81], int karistir)
{
    SatirListesi l = {0};
    dlxOlustur(x, 324, 0);
    for (int h = 0; h < 81; h++)
    {
        int r = h / 9, c = h % 9, b = (r / 3) * 3 + c / 3;
        for (int d = 0; d < 9; d++)
        {
            if (g[h] && g[h] != d + 1)
                continue;
            int s[4] = {h, 81 + r * 9 + d, 162 + c * 9 + d, 243 + b * 9 + d};
            listeEkle(&l, s, 4, h * 9 + d);
        }
    }
    int *etiket = listeyiYukle(&l, x, karistir);
    listeSerbest(&l);
    return etiket;
}

/* Cozum sayisini (sinir'e kadar) dondurur, ilk cozumu cozum'e yazar */
long long sudokuCoz(const int g[81], int cozum[81], long long sinir, int karistir, Dlx *istatistik)
{
    Dlx x;
    SudokuVeri sv;
    memset(&sv, 0, sizeof sv);
    sv.etiket = sudokuKur(&x, g, karistir);
    x.bulundu = sudokuBulundu;
    x.veri = &sv;
    long long say = dlxCoz(&x, sinir);
    if (cozum)
        memcpy(cozum, sv.ilk, sizeof sv.ilk);
    free(sv.etiket);
    if (istatistik)
        *istatistik = x;
    else
        dlxSerbest(&x);
    return say;
}

/* Tam dolu ve kurallara uygun mu, ipuclarini koruyor mu */
int sudokuGecerliMi(const int bulmaca[81], const int c[81])
{
    for (int i = 0; i < 81; i++)
        if (c[i] < 1 || c[i] > 9 || (bulmaca && bulmaca[i] && bulmaca[i] != c[i]))
            return 0;
    for (int a = 0; a < 9; a++)
    {
        int satir = 0, kolon = 0, kutu = 0;
        for (int b = 0; b < 9; b++)
        {
            satir |= 1 << c[a * 9 + b];
            kolon |= 1 << c[b * 9 + a];
            kutu |= 1 << c[((a / 3) * 3 + b / 3) * 9 + (a % 3) * 3 + b % 3];
        }
        if (satir != 0x3FE || kolon != 0x3FE || kutu != 0x3FE)
            return 0;
    }
    return 1;
}

int ipucuSayisi(const int g[81])
{
    int n = 0;
    for (int i = 0; i < 81; i++)
        n += g[i] != 0;
    return n;
}

/* Bir izgara satiri: ipucu kalin beyaz, bulunan rakam turkuaz, bos nokta */
void sudokuSatiri(const int bulmaca[81], const int g[81], int r)
{
    printf("│");
    for (int c = 0; c < 9; c++)
    {
        int h = r * 9 + c;
        if (g[h] == 0)
            printf(" \x1b[38;5;240m·\x1b[0m");
        else if (bulmaca[h])
            printf(" \x1b[1;97m%d\x1b[0m", g[h]);
        else
            printf(" \x1b[38;5;45m%d\x1b[0m", g[h]);
        if (c % 3 == 2)
            printf(" │");
    }
}

/* Bulmaca ve cozum yan yana (cozum NULL ise sadece bulmaca) */
void sudokuYaz(const int bulmaca[81], const int cozum[81])
{
    const char *ust = "┌───────┬───────┬───────┐", *orta = "├───────┼───────┼───────┤",
               *alt = "└───────┴───────┴───────┘";
    printf("   %-25s   %s\n", "Bulmaca", cozum ? "Çözüm" : "");
    printf("   %s%s%s\n", ust, cozum ? "   " : "", cozum ? ust : "");
    for (int r = 0; r < 9; r++)
    {
        if (r && r % 3 == 0)
            printf("   %s%s%s\n", orta, cozum ? "   " : "", cozum ? orta : "");
        printf("   ");
        sudokuSatiri(bulmaca, bulmaca, r);
        if (cozum)
        {
            printf("   ");
            sudokuSatiri(bulmaca, cozum, r);
        }
        printf("\n");
    }
    printf("   %s%s%s\n", alt, cozum ? "   " : "", cozum ? alt : "");
}

void sudokuKomutu(const char *metin)
{
    int g[81], cozum[81];
    if (!sudokuOku(metin, g))
    {
        printf("Sudoku 81 hücre olmalı (rakam, boş için . ya da 0).\n");
        return;
    }
    Dlx x;
    double t0 = simdiMs();
    long long say = sudokuCoz(g, cozum, 2, 0, &x);
    double sure = simdiMs() - t0;
    printf("\n\x1b[1mSudoku\x1b[0m – %d ipucu%s\n\n", ipucuSayisi(g),
           metin == INKALA ? " (Arto Inkala'nın \"dünyanın en zor sudokusu\")" : "");
    sudokuYaz(g, say ? cozum : NULL);
    printf("\n");
    if (say == 0)
        printf("   \x1b[31mÇözümü yok\x1b[0m – ipuçları birbiriyle çelişiyor.\n");
    else
        printf("   %s   kurallar: %s\n",
               say == 1 ? "\x1b[32mTek çözüm\x1b[0m" : "\x1b[33mBirden fazla çözüm var\x1b[0m (yukarıdaki biri)",
               sudokuGecerliMi(g, cozum) ? "\x1b[32m✓\x1b[0m" : "\x1b[31m✗\x1b[0m");
    printf("   Arama düğümü      : %s\n", binlik(x.ziyaret));
    printf("   Bağ güncellemesi  : %s\n", binlik(x.guncelleme));
    printf("   Süre              : %.2f ms (tekillik kontrolü dahil)\n\n", sure);
    dlxSerbest(&x);
}

/* Uretici: satirlar karisik sirada eklenmis bos izgarayi coz -> rastgele dolu
 * izgara. Sonra hucreleri rastgele sirayla silmeyi dene; cozum tekligini
 * bozan silmeyi geri al. Sonuc "minimal" olur: kalan her ipucu gereklidir
 * (bir ipucu o an silinemiyorsa, sonradan baska ipuclari gidince hic silinemez). */
void sudokuUret(unsigned tohum, int g[81], int tam[81])
{
    int bos[81] = {0}, sira[81];
    srand(tohum);
    sudokuCoz(bos, tam, 1, 1, NULL);
    memcpy(g, tam, 81 * sizeof(int));
    for (int i = 0; i < 81; i++)
        sira[i] = i;
    for (int i = 80; i > 0; i--)
    {
        int j = rand() % (i + 1), t = sira[i];
        sira[i] = sira[j];
        sira[j] = t;
    }
    for (int i = 0; i < 81; i++)
    {
        int h = sira[i], eski = g[h];
        g[h] = 0;
        if (sudokuCoz(g, NULL, 2, 0, NULL) != 1)
            g[h] = eski;
    }
}

void sudokuUretKomutu(unsigned tohum)
{
    int g[81], tam[81], cozum[81];
    double t0 = simdiMs();
    sudokuUret(tohum, g, tam);
    double sure = simdiMs() - t0;
    Dlx x, ink;
    int inkala[81];
    sudokuCoz(g, cozum, 2, 0, &x);
    sudokuOku(INKALA, inkala);
    sudokuCoz(inkala, NULL, 2, 0, &ink);
    printf("\n\x1b[1mYeni sudoku\x1b[0m – %d ipucu, tek çözümlü ve minimal\n\n", ipucuSayisi(g));
    sudokuYaz(g, NULL);
    printf("\n   Üretim süresi      : %.1f ms\n", sure);
    printf("   Zorluk (arama)     : %s düğüm  (Inkala bulmacası: %s)\n", binlik(x.ziyaret), binlik(ink.ziyaret));
    printf("   Aynısı için        : dans sudoku uret %u\n", tohum);
    printf("   Çözümü görmek için : dans sudoku ");
    for (int i = 0; i < 81; i++)
        putchar(g[i] ? '0' + g[i] : '.');
    printf("\n\n");
    dlxSerbest(&x);
    dlxSerbest(&ink);
}

/* ---------- Pentomino parcalari ----------
 * Bes kareden olusan 12 parca. Her biri 4 donme x 2 yansima = 8 donusume
 * sokulur, normallestirilir (sol ust kose 0,0 ve hucreler sirali), ayni
 * cikanlar atilir: F,L,N,P,Y 8; T,U,V,W,Z 4; I 2; X 1 yon -> toplam 63. */

typedef struct
{
    int r, c;
} Hucre;

typedef struct
{
    char harf;
    Hucre h[5];
    int arka, yazi; /* 256 renk: zemin ve harf */
} ParcaTanim;

const ParcaTanim PARCALAR[12] = {
    {'F', {{0, 1}, {0, 2}, {1, 0}, {1, 1}, {2, 1}}, 196, 231},
    {'I', {{0, 0}, {1, 0}, {2, 0}, {3, 0}, {4, 0}}, 33, 231},
    {'L', {{0, 0}, {1, 0}, {2, 0}, {3, 0}, {3, 1}}, 214, 16},
    {'N', {{0, 1}, {1, 1}, {2, 0}, {2, 1}, {3, 0}}, 129, 231},
    {'P', {{0, 0}, {0, 1}, {1, 0}, {1, 1}, {2, 0}}, 46, 16},
    {'T', {{0, 0}, {0, 1}, {0, 2}, {1, 1}, {2, 1}}, 226, 16},
    {'U', {{0, 0}, {0, 2}, {1, 0}, {1, 1}, {1, 2}}, 51, 16},
    {'V', {{0, 0}, {1, 0}, {2, 0}, {2, 1}, {2, 2}}, 201, 16},
    {'W', {{0, 0}, {1, 0}, {1, 1}, {2, 1}, {2, 2}}, 130, 231},
    {'X', {{0, 1}, {1, 0}, {1, 1}, {1, 2}, {2, 1}}, 252, 16},
    {'Y', {{0, 1}, {1, 0}, {1, 1}, {2, 1}, {3, 1}}, 105, 231},
    {'Z', {{0, 0}, {0, 1}, {1, 1}, {2, 1}, {2, 2}}, 30, 231},
};
#define X_PARCASI 9

typedef struct
{
    Hucre h[5];
    int yukseklik, genislik;
} Yon;

Yon yonler[12][8];
int yonSayisi[12];

int hucreKarsilastir(const void *a, const void *b)
{
    const Hucre *x = a, *y = b;
    return x->r != y->r ? x->r - y->r : x->c - y->c;
}

void normallestir(Yon *y)
{
    int enR = 99, enC = 99, buyukR = 0, buyukC = 0;
    for (int i = 0; i < 5; i++)
    {
        if (y->h[i].r < enR)
            enR = y->h[i].r;
        if (y->h[i].c < enC)
            enC = y->h[i].c;
    }
    for (int i = 0; i < 5; i++)
    {
        y->h[i].r -= enR;
        y->h[i].c -= enC;
        if (y->h[i].r > buyukR)
            buyukR = y->h[i].r;
        if (y->h[i].c > buyukC)
            buyukC = y->h[i].c;
    }
    qsort(y->h, 5, sizeof(Hucre), hucreKarsilastir);
    y->yukseklik = buyukR + 1;
    y->genislik = buyukC + 1;
}

void yonleriHazirla()
{
    for (int p = 0; p < 12; p++)
    {
        yonSayisi[p] = 0;
        for (int t = 0; t < 8; t++)
        {
            Yon y;
            for (int i = 0; i < 5; i++)
            {
                int r = PARCALAR[p].h[i].r, c = PARCALAR[p].h[i].c;
                if (t & 4) /* ayna */
                    c = -c;
                for (int d = 0; d < (t & 3); d++) /* 90 derece donme */
                {
                    int e = r;
                    r = c;
                    c = -e;
                }
                y.h[i].r = r;
                y.h[i].c = c;
            }
            normallestir(&y);
            int ayni = 0;
            for (int k = 0; k < yonSayisi[p] && !ayni; k++)
                ayni = memcmp(yonler[p][k].h, y.h, sizeof y.h) == 0;
            if (!ayni)
                yonler[p][yonSayisi[p]++] = y;
        }
    }
}

int toplamYon()
{
    int t = 0;
    for (int p = 0; p < 12; p++)
        t += yonSayisi[p];
    return t;
}

/* Parcalari 6'sar yan yana cizer, her biri en yatik yonunde */
void parcalariYaz()
{
    printf("\n\x1b[1m12 pentomino\x1b[0m – her biri 5 kare; dönme ve yansımayla toplam %d yön\n\n", toplamYon());
    for (int grup = 0; grup < 12; grup += 6)
    {
        int secim[6];
        for (int k = 0; k < 6; k++)
        {
            int p = grup + k, en = 0;
            for (int y = 1; y < yonSayisi[p]; y++)
                if (yonler[p][y].yukseklik < yonler[p][en].yukseklik)
                    en = y;
            secim[k] = en;
        }
        for (int satir = 0; satir < 3; satir++)
        {
            printf("   ");
            for (int k = 0; k < 6; k++)
            {
                int p = grup + k;
                const Yon *y = &yonler[p][secim[k]];
                for (int c = 0; c < 5; c++)
                {
                    int dolu = 0;
                    for (int i = 0; i < 5; i++)
                        dolu |= y->h[i].r == satir && y->h[i].c == c;
                    if (dolu)
                        printf("\x1b[48;5;%dm  \x1b[0m", PARCALAR[p].arka);
                    else
                        printf("  ");
                }
                printf("  ");
            }
            printf("\n");
        }
        printf("   ");
        for (int k = 0; k < 6; k++)
            printf("%c: %d yön    ", PARCALAR[grup + k].harf, yonSayisi[grup + k]);
        printf("\n\n");
    }
}

/* ---------- Pentomino tahtalari ----------
 * Sutunlar: 12 parca (her biri tam bir kez) + 60 bos hucre (her biri tam bir kez).
 * Matris satiri: "parca p, yon y, sol ust kosesi (r0,c0)" -> 1 parca + 5 hucre sutunu.
 * 6x10 tahtada 2056 satir, 72 sutun cikar. */

typedef struct
{
    const char *ad;
    int R, C;
    int delikli; /* 8x8: ortadaki 2x2 bos */
    long long bilinen; /* bilinen farkli cozum sayisi */
} Tahta;

const Tahta TAHTALAR[] = {
    {"6x10", 6, 10, 0, 2339}, {"5x12", 5, 12, 0, 1010}, {"4x15", 4, 15, 0, 368},
    {"3x20", 3, 20, 0, 2}, {"8x8", 8, 8, 1, 65}};
#define TAHTA_SAYISI 5
#define TAHTA_EN 20

int tahtaDeligi(const Tahta *t, int r, int c)
{
    return t->delikli && (r == 3 || r == 4) && (c == 3 || c == 4);
}

const Tahta *tahtaBul(const char *ad)
{
    for (int i = 0; i < TAHTA_SAYISI; i++)
        if (strcmp(TAHTALAR[i].ad, ad) == 0)
            return &TAHTALAR[i];
    return NULL;
}

/* Etiket: parca, yon ve kose tek tamsayida */
#define ETIKET(p, y, r, c) ((((p) * 8 + (y)) * TAHTA_EN + (r)) * TAHTA_EN + (c))
#define ETIKET_PARCA(e) ((e) / (8 * TAHTA_EN * TAHTA_EN))
#define ETIKET_YON(e) ((e) / (TAHTA_EN * TAHTA_EN) % 8)
#define ETIKET_R(e) ((e) / TAHTA_EN % TAHTA_EN)
#define ETIKET_C(e) ((e) % TAHTA_EN)

typedef struct
{
    const Tahta *t;
    int hucreNo[TAHTA_EN][TAHTA_EN]; /* bos hucrenin sutun sirasi, delikte -1 */
    int *etiket;
    int izgara[TAHTA_EN][TAHTA_EN];  /* anlik yerlesim: parca ya da -1 */
    int harfli[TAHTA_EN][TAHTA_EN];  /* parcanin harfi bu hucreye yazilir */
    int ilk[TAHTA_EN][TAHTA_EN], ilkHarfli[TAHTA_EN][TAHTA_EN];
    int dogru;                       /* her cozum tahtayi tam kapliyor mu */
    int kisit;                       /* X parcasi sadece temel bolgede */
    int grupBoyu;                    /* tahtanin simetri sayisi: 4 ya da 8 */
    int agirlik[TAHTA_EN][TAHTA_EN]; /* X merkezi burdaysa cozum kac cozume bedel */
    long long toplam;                /* simetrik esleri dahil cozum sayisi */
} Pento;

/* ---------- Simetri ----------
 * Bir dikdortgenin 4 simetrisi var (ozdeslik, iki ayna, 180 derece); kare
 * tahtada 8. Her cozumun simetrik esleri de cozumdur, yani ayni dosemeyi
 * 4 (ya da 8) kez saymak bosuna is. Knuth'un hilesi: X parcasi donunce
 * degismez, o yuzden onun merkezini tahtanin "temel bolgesine" sabitle.
 * Temel bolge: her hucre yorungesinden (simetri goruntuleri) en kucuk indisli
 * olani. Merkez bir simetri ekseni uzerindeyse (yorungesi kucukse) cozum o
 * eksene gore aynasi ile birlikte iki kez bulunur; agirlik G/|sabitleyen|
 * bunu duzeltir: toplam = agirliklarin toplami, farkli = toplam / G. */

void simetriGoruntusu(const Tahta *t, int g, int r, int c, int *rr, int *cc)
{
    int R = t->R, C = t->C;
    switch (g)
    {
    case 0: *rr = r; *cc = c; break;
    case 1: *rr = R - 1 - r; *cc = c; break;
    case 2: *rr = r; *cc = C - 1 - c; break;
    case 3: *rr = R - 1 - r; *cc = C - 1 - c; break;
    case 4: *rr = c; *cc = r; break;                 /* kosegen (sadece kare) */
    case 5: *rr = C - 1 - c; *cc = R - 1 - r; break; /* ters kosegen */
    case 6: *rr = c; *cc = R - 1 - r; break;         /* 90 derece */
    default: *rr = C - 1 - c; *cc = r; break;        /* 270 derece */
    }
}

void simetriHesapla(Pento *pt)
{
    const Tahta *t = pt->t;
    int gecerli[8], G = 0;
    for (int g = 0; g < (t->R == t->C ? 8 : 4); g++)
    {
        int tamam = 1;
        for (int r = 0; r < t->R && tamam; r++)
            for (int c = 0; c < t->C && tamam; c++)
            {
                int rr, cc;
                simetriGoruntusu(t, g, r, c, &rr, &cc);
                tamam = tahtaDeligi(t, r, c) == tahtaDeligi(t, rr, cc);
            }
        if (tamam)
            gecerli[G++] = g;
    }
    pt->grupBoyu = G;
    for (int r = 0; r < t->R; r++)
        for (int c = 0; c < t->C; c++)
        {
            int enKucuk = r * t->C + c, sabit = 0;
            for (int i = 0; i < G; i++)
            {
                int rr, cc;
                simetriGoruntusu(t, gecerli[i], r, c, &rr, &cc);
                if (rr * t->C + cc < enKucuk)
                    enKucuk = rr * t->C + cc;
                sabit += rr == r && cc == c;
            }
            pt->agirlik[r][c] = enKucuk == r * t->C + c ? G / sabit : 0;
        }
}

/* Secilen ilk k satiri izgaraya dok */
void pentoIzgaraKur(Pento *pt, Dlx *x, int k)
{
    const Tahta *t = pt->t;
    for (int r = 0; r < t->R; r++)
        for (int c = 0; c < t->C; c++)
            pt->izgara[r][c] = -1, pt->harfli[r][c] = 0;
    for (int i = 0; i < k; i++)
    {
        int e = pt->etiket[dlxSecilenSatir(x, i)];
        int p = ETIKET_PARCA(e), r0 = ETIKET_R(e), c0 = ETIKET_C(e);
        const Yon *y = &yonler[p][ETIKET_YON(e)];
        for (int j = 0; j < 5; j++)
        {
            int r = r0 + y->h[j].r, c = c0 + y->h[j].c;
            if (pt->izgara[r][c] != -1)
                pt->dogru = 0; /* ust uste binme: olmamali */
            pt->izgara[r][c] = p;
        }
        pt->harfli[r0 + y->h[0].r][c0 + y->h[0].c] = 1;
    }
}

void pentoBulundu(Dlx *x, int k, void *v)
{
    Pento *pt = v;
    pentoIzgaraKur(pt, x, k);
    int kullanildi = 0;
    for (int r = 0; r < pt->t->R; r++)
        for (int c = 0; c < pt->t->C; c++)
        {
            int p = pt->izgara[r][c];
            if ((p < 0) != tahtaDeligi(pt->t, r, c))
                pt->dogru = 0;
            if (p >= 0)
                kullanildi |= 1 << p;
        }
    if (k != 12 || kullanildi != 0xFFF)
        pt->dogru = 0;
    int agirlik = 1;
    if (pt->kisit)
        for (int i = 0; i < k; i++)
        {
            int e = pt->etiket[dlxSecilenSatir(x, i)];
            if (ETIKET_PARCA(e) == X_PARCASI)
                agirlik = pt->agirlik[ETIKET_R(e) + 1][ETIKET_C(e) + 1];
        }
    pt->toplam += agirlik;
    if (x->cozumSayisi == 1)
    {
        memcpy(pt->ilk, pt->izgara, sizeof pt->ilk);
        memcpy(pt->ilkHarfli, pt->harfli, sizeof pt->ilkHarfli);
    }
}

/* kisit: X parcasini temel bolgeyle sinirla (sayarken 4-8 kat hiz) */
void pentoKur(Pento *pt, Dlx *x, const Tahta *t, int karistir, int kisit)
{
    SatirListesi l = {0};
    memset(pt, 0, sizeof *pt);
    pt->t = t;
    pt->dogru = 1;
    pt->kisit = kisit;
    simetriHesapla(pt);
    int bos = 0;
    for (int r = 0; r < t->R; r++)
        for (int c = 0; c < t->C; c++)
            pt->hucreNo[r][c] = tahtaDeligi(t, r, c) ? -1 : bos++;
    dlxOlustur(x, 12 + bos, 0);
    for (int p = 0; p < 12; p++)
        for (int yi = 0; yi < yonSayisi[p]; yi++)
        {
            const Yon *y = &yonler[p][yi];
            for (int r0 = 0; r0 + y->yukseklik <= t->R; r0++)
                for (int c0 = 0; c0 + y->genislik <= t->C; c0++)
                {
                    int s[6] = {p}, sigar = 1;
                    for (int j = 0; j < 5 && sigar; j++)
                    {
                        int h = pt->hucreNo[r0 + y->h[j].r][c0 + y->h[j].c];
                        sigar = h >= 0;
                        s[j + 1] = 12 + h;
                    }
                    if (sigar && kisit && p == X_PARCASI && pt->agirlik[r0 + 1][c0 + 1] == 0)
                        sigar = 0; /* X'in merkezi temel bolge disinda */
                    if (sigar)
                        listeEkle(&l, s, 6, ETIKET(p, yi, r0, c0));
                }
        }
    pt->etiket = listeyiYukle(&l, x, karistir);
    listeSerbest(&l);
    x->bulundu = pentoBulundu;
    x->veri = pt;
}

/* Her hucre iki karakter: kareye yakin gorunur. Harf parcanin ilk hucresinde. */
void pentoYaz(const Tahta *t, int izgara[TAHTA_EN][TAHTA_EN], int harfli[TAHTA_EN][TAHTA_EN])
{
    for (int r = 0; r < t->R; r++)
    {
        printf("   ");
        for (int c = 0; c < t->C; c++)
        {
            int p = izgara[r][c];
            if (tahtaDeligi(t, r, c))
                printf("\x1b[48;5;236m  \x1b[0m");
            else if (p < 0)
                printf("\x1b[38;5;240m· \x1b[0m");
            else
                printf("\x1b[48;5;%dm\x1b[38;5;%dm%c \x1b[0m", PARCALAR[p].arka, PARCALAR[p].yazi,
                       harfli[r][c] ? PARCALAR[p].harf : ' ');
        }
        printf("\n");
    }
}

void pentominoKomutu(const Tahta *t, int karistir, int say)
{
    Pento pt;
    Dlx x;
    if (karistir)
        srand(rastgeleTohum());
    double t0 = simdiMs();
    pentoKur(&pt, &x, t, karistir, say);
    dlxCoz(&x, say ? 0 : 1);
    double sure = simdiMs() - t0;
    printf("\n\x1b[1mPentomino %s\x1b[0m – 12 parça, %d kare%s\n\n", t->ad, x.birincil - 12,
           t->delikli ? " (ortadaki 2x2 boş)" : "");
    if (x.cozumSayisi)
        pentoYaz(t, pt.ilk, pt.ilkHarfli);
    else
        printf("   Çözüm bulunamadı.\n");
    printf("\n");
    if (say)
    {
        long long farkli = pt.toplam / pt.grupBoyu;
        printf("   Farklı döşeme     : \x1b[1m%s\x1b[0m", binlik(farkli));
        if (farkli == t->bilinen)
            printf("  \x1b[32m✓ bilinen değerle aynı\x1b[0m\n");
        else
            printf("  \x1b[31m✗ bilinen değer %s\x1b[0m\n", binlik(t->bilinen));
        printf("   Simetrikler dahil : %s  (her döşemenin %d simetrik eşi var)\n", binlik(pt.toplam), pt.grupBoyu);
        printf("   Bulunan           : %s  (X parçası tahtanın 1/%d'ine sabitlendi)\n",
               binlik(x.cozumSayisi), pt.grupBoyu);
        printf("   Kurallara uygun   : %s\n", pt.dogru ? "\x1b[32m✓ hepsi\x1b[0m" : "\x1b[31m✗ hatalı döşeme var\x1b[0m");
    }
    printf("   Arama düğümü      : %s\n", binlik(x.ziyaret));
    printf("   Bağ güncellemesi  : %s\n", binlik(x.guncelleme));
    printf("   Süre              : %.2f ms\n", sure);
    printf("   Matris            : %d satır × %d sütun\n", x.satirSayisi, x.birincil);
    if (!say)
        printf("   Hepsini saymak    : dans pentomino %s say\n", t->ad);
    printf("\n");
    free(pt.etiket);
    dlxSerbest(&x);
}

/* ---------- Canli izleme ----------
 * Arama her satir sectiginde ve geri aldiginda adim geri cagrisi calisir.
 * Once sessizce ilk cozume kadar kac adim surdugu olculur, sonra ayni arama
 * (ayni sira, ayni sonuc) yaklasik 600 karede oynatilir. */

typedef struct
{
    int sudokuMu;
    Pento *pt;
    SudokuVeri *sv;
    int bulmaca[81];
    long long adimNo, toplamAdim, atla;
    long long yerlestirme, geriAlma;
    long long bulAdim, bulYer, bulGeri; /* ilk cozum anindaki sayaclar */
    int onceki, ciz, beklemeMs;
} Izleyici;

void izleCiz(Dlx *x, int k, Izleyici *iz)
{
    printf("\x1b[H\n");
    if (iz->sudokuMu)
    {
        int g[81];
        memcpy(g, iz->bulmaca, sizeof g);
        for (int i = 0; i < k; i++)
        {
            int e = iz->sv->etiket[dlxSecilenSatir(x, i)];
            g[e / 9] = e % 9 + 1;
        }
        printf("   \x1b[1mSudoku – arama canlı\x1b[0m\x1b[K\n\n");
        printf("   ┌───────┬───────┬───────┐\x1b[K\n");
        for (int r = 0; r < 9; r++)
        {
            if (r && r % 3 == 0)
                printf("   ├───────┼───────┼───────┤\x1b[K\n");
            printf("   ");
            sudokuSatiri(iz->bulmaca, g, r);
            printf("\x1b[K\n");
        }
        printf("   └───────┴───────┴───────┘\x1b[K\n");
        printf("\n   Derinlik %2d/81\x1b[K\n", k);
    }
    else
    {
        Pento *pt = iz->pt;
        pentoIzgaraKur(pt, x, k);
        printf("   \x1b[1mPentomino %s – arama canlı\x1b[0m\x1b[K\n\n", pt->t->ad);
        pentoYaz(pt->t, pt->izgara, pt->harfli);
        int kullanildi = 0;
        for (int r = 0; r < pt->t->R; r++)
            for (int c = 0; c < pt->t->C; c++)
                if (pt->izgara[r][c] >= 0)
                    kullanildi |= 1 << pt->izgara[r][c];
        printf("\n   Derinlik %2d/12   Kalan parçalar: ", k);
        for (int p = 0; p < 12; p++)
            if (kullanildi >> p & 1)
                printf("\x1b[38;5;238m%c\x1b[0m ", PARCALAR[p].harf);
            else
                printf("\x1b[48;5;%dm\x1b[38;5;%dm%c\x1b[0m ", PARCALAR[p].arka, PARCALAR[p].yazi, PARCALAR[p].harf);
        printf("\x1b[K\n");
    }
    printf("   Adım %s/%s   yerleştirme %s   geri alma %s\x1b[K\n", binlik(iz->adimNo), binlik(iz->toplamAdim),
           binlik(iz->yerlestirme), binlik(iz->geriAlma));
    fflush(stdout);
}

void izleAdim(Dlx *x, int k, void *v)
{
    Izleyici *iz = v;
    iz->adimNo++;
    if (k > iz->onceki)
        iz->yerlestirme++;
    else
        iz->geriAlma++;
    iz->onceki = k;
    if (iz->ciz && iz->adimNo % iz->atla == 0)
    {
        izleCiz(x, k, iz);
        bekle(iz->beklemeMs);
    }
}

void izleBulundu(Dlx *x, int k, void *v)
{
    Izleyici *iz = v;
    if (iz->sudokuMu)
        sudokuBulundu(x, k, iz->sv);
    else
        pentoBulundu(x, k, iz->pt);
    /* sayaclari cozum aninda dondur; aramanin geri sarilmasi cizilmez */
    iz->bulAdim = iz->adimNo;
    iz->bulYer = iz->yerlestirme;
    iz->bulGeri = iz->geriAlma;
    iz->ciz = 0;
}

/* hedef: tahta adi ya da "sudoku" */
void izleKomutu(const char *hedef)
{
    const Tahta *t = tahtaBul(hedef);
    int sudokuMu = strcmp(hedef, "sudoku") == 0;
    if (!t && !sudokuMu)
    {
        printf("izle: 6x10 5x12 4x15 3x20 8x8 ya da sudoku\n");
        return;
    }
    Izleyici iz;
    Pento pt;
    SudokuVeri sv;
    Dlx x;
    memset(&iz, 0, sizeof iz);
    iz.sudokuMu = sudokuMu;
    for (int tur = 0; tur < 2; tur++) /* 0: adimlari say, 1: oynat */
    {
        long long toplam = iz.bulAdim;
        memset(&sv, 0, sizeof sv);
        if (sudokuMu)
        {
            sudokuOku(INKALA, iz.bulmaca);
            sv.etiket = sudokuKur(&x, iz.bulmaca, 0);
        }
        else
            pentoKur(&pt, &x, t, 0, 0);
        iz.pt = &pt;
        iz.sv = &sv;
        iz.adimNo = iz.yerlestirme = iz.geriAlma = 0;
        iz.onceki = 0;
        iz.toplamAdim = toplam;
        iz.ciz = tur == 1 && animasyon;
        iz.atla = toplam / 600 + 1;
        iz.beklemeMs = toplam < 600 ? (int)(6000 / (toplam + 1)) : 16;
        if (iz.beklemeMs > 120)
            iz.beklemeMs = 120;
        x.adim = izleAdim;
        x.bulundu = izleBulundu;
        x.veri = &iz;
        if (iz.ciz)
            printf("\x1b[2J\x1b[?25l");
        dlxCoz(&x, 1);
        if (tur == 1)
        {
            if (animasyon) /* son kare: bulunan cozum, ekranin basindan */
                printf("\x1b[2J\x1b[H");
            if (sudokuMu)
            {
                printf("\n   \x1b[1mSudoku – arama canlı\x1b[0m\n\n");
                printf("   ┌───────┬───────┬───────┐\n");
                for (int r = 0; r < 9; r++)
                {
                    if (r && r % 3 == 0)
                        printf("   ├───────┼───────┼───────┤\n");
                    printf("   ");
                    sudokuSatiri(iz.bulmaca, sv.ilk, r);
                    printf("\n");
                }
                printf("   └───────┴───────┴───────┘\n\n");
                printf("   \x1b[32mÇözüm bulundu\x1b[0m\n\n");
            }
            else
            {
                printf("\n   \x1b[1mPentomino %s – arama canlı\x1b[0m\n\n", t->ad);
                pentoYaz(t, pt.ilk, pt.ilkHarfli);
                printf("\n   \x1b[32mÇözüm bulundu\x1b[0m\n\n");
            }
            printf("   İlk çözüm %s adımda: %s yerleştirme, %s geri alma.\n", binlik(iz.bulAdim),
                   binlik(iz.bulYer), binlik(iz.bulGeri));
            printf("   Geri almalarda bellek ayrılmadı: çıkarılan düğümler eski bağlarını hatırlıyordu.\n\n");
            if (animasyon)
                printf("\x1b[?25h");
        }
        if (sudokuMu)
            free(sv.etiket);
        else
            free(pt.etiket);
        dlxSerbest(&x);
    }
}

/* ---------- Test ---------- */

int testSayisi = 0, testHatasi = 0;

void kontrol(int kosul, const char *bicim, ...)
{
    va_list ap;
    testSayisi++;
    if (!kosul)
        testHatasi++;
    printf("   %s ", kosul ? "\x1b[32m✓\x1b[0m" : "\x1b[31m✗\x1b[0m");
    va_start(ap, bicim);
    vprintf(bicim, ap);
    va_end(ap);
    printf("\n");
    fflush(stdout);
}

/* Knuth'un makalesindeki 6x7 ornek: tek cozum {A D}, {B G}, {C E F} */
int knuthSatirlari[8], knuthAdet;
void knuthBulundu(Dlx *x, int k, void *v)
{
    (void)v;
    knuthAdet = k;
    for (int i = 0; i < k && i < 8; i++)
        knuthSatirlari[i] = dlxSecilenSatir(x, i);
}

void testKnuth()
{
    const int satirlar[6][3] = {{2, 4, 5}, {0, 3, 6}, {1, 2, 5}, {0, 3, -1}, {1, 6, -1}, {3, 4, 6}};
    Dlx x;
    dlxOlustur(&x, 7, 0);
    for (int i = 0; i < 6; i++)
        dlxSatirEkle(&x, satirlar[i], satirlar[i][2] < 0 ? 2 : 3);
    x.bulundu = knuthBulundu;
    int saglamOnce = dlxSaglamMi(&x);
    long long say = dlxCoz(&x, 0);
    int maske = 0;
    for (int i = 0; i < knuthAdet; i++)
        maske |= 1 << knuthSatirlari[i];
    kontrol(say == 1 && knuthAdet == 3 && maske == ((1 << 0) | (1 << 3) | (1 << 4)),
            "Knuth örneği: tek çözüm, satırlar {C E F} {A D} {B G}");
    kontrol(saglamOnce && dlxSaglamMi(&x), "Knuth örneği: arama sonrası bağlar eski haline döndü");
    dlxSerbest(&x);
}

void testVezir()
{
    int hepsi = 1, saglam = 1;
    for (int n = 1; n <= 12; n++)
    {
        VezirVeri vv;
        Dlx x;
        long long say = vezirSay(n, &vv, &x);
        if (say != VEZIR_BILINEN[n] || !vv.dogru)
        {
            hepsi = 0;
            printf("     n=%d: %lld (beklenen %lld)\n", n, say, VEZIR_BILINEN[n]);
        }
        saglam &= dlxSaglamMi(&x);
        dlxSerbest(&x);
    }
    kontrol(hepsi, "N vezir, n = 1..12: sayılar bilinenlerle aynı, her çözüm kurala uygun");
    kontrol(saglam, "N vezir: her aramadan sonra yapı sağlam");
}

void testSudoku()
{
    const char *beklenen = "812753649943682175675491283154237896369845721287169534521974368438526917796318452";
    int g[81], c[81], dolu[81], bos[81] = {0};
    Dlx x;
    sudokuOku(INKALA, g);
    long long say = sudokuCoz(g, c, 0, 0, &x);
    sudokuOku(beklenen, dolu);
    kontrol(say == 1 && memcmp(c, dolu, sizeof c) == 0 && sudokuGecerliMi(g, c),
            "Inkala sudokusu: tek çözüm, yayımlanan çözümle aynı");
    kontrol(dlxSaglamMi(&x), "Inkala: tüm çözümler arandıktan sonra yapı sağlam");
    dlxSerbest(&x);

    say = sudokuCoz(bos, c, 2, 0, &x);
    kontrol(say == 2 && sudokuGecerliMi(NULL, c) && dlxSaglamMi(&x),
            "Boş ızgara: 2'de durdu, bulduğu ızgara geçerli, yapı sağlam");
    dlxSerbest(&x);

    int celiski[81] = {5, 5};
    kontrol(sudokuCoz(celiski, NULL, 0, 0, NULL) == 0, "Aynı satırda iki 5: çözümsüz");
    char uzun[90];
    strcpy(uzun, beklenen);
    strcat(uzun, "1");
    kontrol(!sudokuOku("123", g) && !sudokuOku("12a", g) && !sudokuOku(uzun, g) && sudokuOku(beklenen, g),
            "Giriş: kısa, yabancı harfli ve 82 hücreli reddedildi, doğrusu kabul");

    int iyi = 1, minimal = 1;
    for (unsigned tohum = 1; tohum <= 15; tohum++)
    {
        int u[81], tam[81], cz[81];
        sudokuUret(tohum, u, tam);
        if (!sudokuGecerliMi(NULL, tam) || sudokuCoz(u, cz, 2, 0, NULL) != 1 || memcmp(cz, tam, sizeof cz) != 0)
            iyi = 0;
        for (int h = 0; h < 81 && minimal; h++)
            if (u[h])
            {
                int eski = u[h];
                u[h] = 0;
                if (sudokuCoz(u, NULL, 2, 0, NULL) < 2)
                    minimal = 0;
                u[h] = eski;
            }
    }
    kontrol(iyi, "Üretici, 15 tohum: her bulmacanın tek çözümü var ve o da üretilen ızgara");
    kontrol(minimal, "Üretici: hiçbir ipucu silinemiyor (minimal)");
}

/* Bir tahtayi say; kisit 1 ise farkli, 0 ise tum cozumleri dondurur */
long long pentoTestSay(const Tahta *t, int kisit, int *dogru, int *saglam)
{
    Pento pt;
    Dlx x;
    pentoKur(&pt, &x, t, 0, kisit);
    dlxCoz(&x, 0);
    *dogru &= pt.dogru;
    *saglam &= dlxSaglamMi(&x);
    long long sonuc = kisit ? pt.toplam / pt.grupBoyu : x.cozumSayisi;
    free(pt.etiket);
    dlxSerbest(&x);
    return sonuc;
}

void testPentomino()
{
    const int beklenenYon[12] = {8, 2, 8, 8, 8, 4, 4, 4, 4, 1, 8, 4};
    kontrol(memcmp(yonSayisi, beklenenYon, sizeof beklenenYon) == 0 && toplamYon() == 63,
            "12 parçanın yön sayıları (toplam 63)");
    int dogru = 1, saglam = 1;
    for (int i = 0; i < TAHTA_SAYISI; i++)
    {
        const Tahta *t = &TAHTALAR[i];
        double t0 = simdiMs();
        long long farkli = pentoTestSay(t, 1, &dogru, &saglam);
        kontrol(farkli == t->bilinen, "Pentomino %-4s: %s farklı döşeme (%.0f ms)", t->ad, binlik(farkli),
                simdiMs() - t0);
    }
    /* Simetri hilesi olmadan kaba sayim ayni sonucu vermeli */
    long long kaba3 = pentoTestSay(tahtaBul("3x20"), 0, &dogru, &saglam);
    long long kaba4 = pentoTestSay(tahtaBul("4x15"), 0, &dogru, &saglam);
    long long kaba8 = pentoTestSay(tahtaBul("8x8"), 0, &dogru, &saglam);
    kontrol(kaba3 == 2 * 4 && kaba4 == 368 * 4 && kaba8 == 65 * 8,
            "Hilesiz sayım: 3x20=%s, 4x15=%s, 8x8=%s (farklı × simetri)", binlik(kaba3), binlik(kaba4), binlik(kaba8));
    kontrol(dogru, "Bulunan her döşeme tahtayı tam kaplıyor, 12 parça birer kez");
    kontrol(saglam, "Pentomino: her aramadan sonra yapı sağlam");
}

int testKomutu()
{
    double t0 = simdiMs();
    printf("\n\x1b[1mTest\x1b[0m\n\n");
    testKnuth();
    testVezir();
    testSudoku();
    testPentomino();
    printf("\n   %d kontrol, %d hata (%.1f sn)\n\n", testSayisi, testHatasi, (simdiMs() - t0) / 1000);
    return testHatasi ? 1 : 0;
}

/* ---------- Komutlar ---------- */

void kullanimYaz()
{
    printf("   \x1b[1mKomutlar\x1b[0m\n");
    printf("   dans sudoku                       dünyanın en zor sudokusu (Inkala)\n");
    printf("   dans sudoku <81 karakter>         kendi bulmacan (boş hücre: . ya da 0)\n");
    printf("   dans sudoku uret [tohum]          tek çözümlü, minimal yeni bulmaca\n");
    printf("   dans vezir [n]                    n vezir, tüm çözümler (n ≤ %d)\n", VEZIR_EN_BUYUK);
    printf("   dans pentomino [tahta]            ilk döşeme; tahtalar: 6x10 5x12 4x15 3x20 8x8\n");
    printf("   dans pentomino [tahta] say        bütün farklı döşemeleri say\n");
    printf("   dans pentomino [tahta] karistir   her seferinde başka döşeme\n");
    printf("   dans pentomino parcalar           12 parça ve yönleri\n");
    printf("   dans izle [tahta|sudoku]          aramayı canlı izle\n");
    printf("   dans test                         doğruluk testi\n\n");
}

/* Argumansiz calisinca: fikir, rastgele bir dosemeyle birlikte */
void tanitim()
{
    Pento pt;
    Dlx x;
    srand(rastgeleTohum());
    pentoKur(&pt, &x, &TAHTALAR[0], 1, 0);
    dlxCoz(&x, 1);
    printf("\n   \x1b[1mDans Eden Bağlar\x1b[0m – Knuth'un Algoritma X'i\n\n");
    printf("   Listeden çıkarılan düğüm kendi bağlarını unutmaz; geri takmak için\n");
    printf("   iki atama yeter. Bu tek fikirle aynı motor sudoku, n vezir ve\n");
    printf("   pentomino çözüyor: hepsi \"tam örtü\" problemine çevriliyor.\n\n");
    pentoYaz(pt.t, pt.ilk, pt.ilkHarfli);
    printf("\n   \x1b[38;5;245m6x10 pentomino – %s bağ güncellemesinde bulundu.\n", binlik(x.guncelleme));
    printf("   Her çalıştırmada başka bir döşeme: 2.339 farklısı var.\x1b[0m\n\n");
    free(pt.etiket);
    dlxSerbest(&x);
    kullanimYaz();
}

int main(int argc, char **argv)
{
    terminalHazirla();
    yonleriHazirla();
    const char *komut = argc >= 2 ? argv[1] : "";
    if (strcmp(komut, "pentomino") == 0)
    {
        const Tahta *t = &TAHTALAR[0];
        int karistir = 0, parcalar = 0, say = 0;
        for (int i = 2; i < argc; i++)
        {
            if (tahtaBul(argv[i]))
                t = tahtaBul(argv[i]);
            else if (strcmp(argv[i], "karistir") == 0)
                karistir = 1;
            else if (strcmp(argv[i], "parcalar") == 0)
                parcalar = 1;
            else if (strcmp(argv[i], "say") == 0)
                say = 1;
            else
            {
                printf("Bilinmeyen seçenek: %s (tahtalar: 6x10 5x12 4x15 3x20 8x8)\n", argv[i]);
                return 1;
            }
        }
        if (parcalar)
            parcalariYaz();
        else
            pentominoKomutu(t, karistir, say);
    }
    else if (strcmp(komut, "izle") == 0)
        izleKomutu(argc >= 3 ? argv[2] : "6x10");
    else if (strcmp(komut, "test") == 0)
        return testKomutu();
    else if (strcmp(komut, "vezir") == 0)
        vezirKomutu(argc >= 3 ? atoi(argv[2]) : 8);
    else if (strcmp(komut, "sudoku") == 0 && argc >= 3 && strcmp(argv[2], "uret") == 0)
        sudokuUretKomutu(argc >= 4 ? (unsigned)strtoul(argv[3], NULL, 10) : rastgeleTohum());
    else if (strcmp(komut, "sudoku") == 0)
        sudokuKomutu(argc >= 3 ? argv[2] : INKALA);
    else if (komut[0] == '\0')
        tanitim();
    else
    {
        if (strcmp(komut, "yardim") != 0)
            printf("\n   Bilinmeyen komut: %s\n", komut);
        printf("\n");
        kullanimYaz();
        return strcmp(komut, "yardim") != 0;
    }
    fflush(stdout);
    return 0;
}
