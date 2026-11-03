/*
 * akil.c - Akil Okuyucu
 *
 * Aklindan bir hayvan tut; program sorularla tahmin eder. Tek bir yol izleyen
 * karar agaci yerine tum hayvanlarin olasiligini ayni anda tutar (Bayes), bu
 * yuzden yanlis ya da kararsiz cevaplar oyunu bozmaz. Her oyundan ogrenir.
 *
 * Derle:  gcc -Wall -O2 akil.c -o akil.exe   (Linux'ta sona -lm ekle)
 * Calistir: .\akil.exe              oyna
 *           .\akil.exe test [n]     dogrulugu olc: Bayes ile karar agacini yaristir
 *           .\akil.exe agac         bilgileri ID3 karar agaci olarak ciz
 *           .\akil.exe bilgi kedi   bir hayvan hakkinda bilinenler
 *           .\akil.exe benzer kedi  en cok benzeyen hayvanlar
 *           .\akil.exe istatistik   oyun istatistikleri
 *           .\akil.exe egit [csv]   bilgiyi veri setinden bastan kur
 *           .\akil.exe disari [csv] ogrenilenleri veri seti olarak yaz
 *           .\akil.exe sifirla      ogrenilenleri unut
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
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

#define MAKS_SATIR 256
#define MAKS_HAYVAN 20000
#define MAKS_SORU 2000

#define BILGI_DOSYASI "akil.db"
#define GECICI_DOSYA "akil.db.tmp"
#define BOZUK_DOSYA "akil.db.bozuk"
#define ONCEKI_DOSYA "akil.db.onceki"
#define ESKI_AGAC_DOSYASI "akil.txt"
#define ESKI_AGAC_YEDEGI "akil.txt.onceki"
#define VERI_DOSYASI "hayvanlar.csv"
#define DISARI_DOSYASI "hayvanlar_yeni.csv"

#define AGIRLIK_VERI 8.0    /* veri setindeki bir cevap, 8 oyuncunun cevabi kadar sayilir */
#define AGIRLIK_OGRETME 4.0 /* oyunda ogretilen bilgi biraz daha az kesin kabul edilir */
#define GUVEN_ESIGI 0.85    /* bu olasiliga ulasinca tahmin et */
#define OYUN_SORU_SINIRI 20
#define TAHMIN_SINIRI 3

int animasyon = 1; /* cikti dosyaya ya da boruya gidiyorsa beklemeler kapanir */

/* ---------- Terminal ve girdi ---------- */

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

/* Calisma klasorunu programin bulundugu klasor yap. VS Code'un Calistir dugmesi
   programi baska bir klasorde acabildigi icin hafiza dosyasi ikiye bolunuyordu. */
void programKlasorunaGec()
{
    char yol[4096];
#ifdef _WIN32
    DWORD n = GetModuleFileNameA(NULL, yol, sizeof(yol));
    if (n == 0 || n >= sizeof(yol))
        return;
    char *son = strrchr(yol, '\\');
    if (son == NULL)
        return;
    *son = '\0';
    SetCurrentDirectoryA(yol);
#else
    ssize_t n = readlink("/proc/self/exe", yol, sizeof(yol) - 1);
    if (n <= 0)
        return;
    yol[n] = '\0';
    char *son = strrchr(yol, '/');
    if (son == NULL)
        return;
    *son = '\0';
    if (chdir(yol) != 0)
        return;
#endif
}

/* Metni daktilo gibi harf harf yaz. Devam baytlari (10xxxxxx) bir onceki harfe
   ait oldugu icin onlardan sonra beklenmez: Turkce harfler ortadan bolunmez. */
void daktilo(const char *metin, int gecikme)
{
    for (const unsigned char *p = (const unsigned char *)metin; *p; p++)
    {
        putchar(*p);
        if (animasyon && (p[1] & 0xC0) != 0x80)
        {
            fflush(stdout);
            bekle(gecikme);
        }
    }
}

void dusun()
{
    printf("\n\x1b[2m");
    daktilo("Hmm", 100);
    for (int i = 0; i < 3; i++)
    {
        putchar('.');
        if (animasyon)
        {
            fflush(stdout);
            bekle(280);
        }
    }
    printf("\x1b[0m\n\n");
    fflush(stdout);
}

/* Satir sonu ve bastaki/sondaki bosluklari at */
void kirp(char *s)
{
    int n = (int)strlen(s);
    while (n > 0 && (s[n - 1] == '\n' || s[n - 1] == '\r' || s[n - 1] == ' ' || s[n - 1] == '\t'))
        s[--n] = '\0';
    int bas = 0;
    while (s[bas] == ' ' || s[bas] == '\t')
        bas++;
    if (bas > 0)
        memmove(s, s + bas, n - bas + 1);
}

/* Kesilen metnin sonunda yarim kalan UTF-8 harfini at */
void yarimHarfiAt(char *s)
{
    int n = (int)strlen(s), i = n - 1;
    while (i >= 0 && n - i < 4 && ((unsigned char)s[i] & 0xC0) == 0x80)
        i--;
    if (i < 0)
        return;
    unsigned char bas = (unsigned char)s[i];
    int gereken = bas >= 0xF0 ? 4 : bas >= 0xE0 ? 3
                                : bas >= 0xC0   ? 2
                                                : 1;
    if (n - i < gereken)
        s[i] = '\0';
}

/* Bir satir oku, UTF-8 olarak dondur. Giris bittiyse 0 doner.
   Windows konsolunda fgets Turkce harfleri bozabildigi icin ReadConsoleW kullanilir. */
int satirOku(char *tampon, int boyut)
{
    fflush(stdout);
#ifdef _WIN32
    HANDLE giris = GetStdHandle(STD_INPUT_HANDLE);
    DWORD mod;
    if (GetConsoleMode(giris, &mod))
    {
        wchar_t genis[512];
        DWORD okunan = 0;
        if (!ReadConsoleW(giris, genis, 511, &okunan, NULL) || okunan == 0 || genis[0] == 0x1A)
            return 0; /* 0x1A: Ctrl+Z */
        int n = WideCharToMultiByte(CP_UTF8, 0, genis, (int)okunan, tampon, boyut - 1, NULL, NULL);
        tampon[n] = '\0';
        kirp(tampon);
        return 1;
    }
#endif
    if (fgets(tampon, boyut, stdin) == NULL)
        return 0;
    if (strchr(tampon, '\n') == NULL)
    {
        int c; /* sigmayan kismi at ki sonraki soruya cevap sanilmasin */
        while ((c = getchar()) != '\n' && c != EOF)
            ;
        yarimHarfiAt(tampon);
    }
    kirp(tampon);
    return 1;
}

char *metinKopyala(const char *s)
{
    char *kopya = malloc(strlen(s) + 1);
    strcpy(kopya, s);
    return kopya;
}

/* Kucuk harfe indirir, Turkce harfleri ASCII'ye cevirir, harf/rakam disini atar:
   "Kutup Ayısı!" -> "kutupayisi". Boylece yazim farklari ayni sayilir. */
void sadelestir(const char *girdi, char *cikti, int boyut)
{
    static const struct
    {
        unsigned char b1, b2;
        char harf;
    } turkce[] = {
        {0xC3, 0xA7, 'c'},
        {0xC3, 0x87, 'c'},
        {0xC3, 0xB6, 'o'},
        {0xC3, 0x96, 'o'},
        {0xC3, 0xBC, 'u'},
        {0xC3, 0x9C, 'u'},
        {0xC4, 0x9F, 'g'},
        {0xC4, 0x9E, 'g'},
        {0xC4, 0xB1, 'i'},
        {0xC4, 0xB0, 'i'},
        {0xC5, 0x9F, 's'},
        {0xC5, 0x9E, 's'},
    };

    const unsigned char *p = (const unsigned char *)girdi;
    int n = 0;
    while (*p && n < boyut - 1)
    {
        int bulundu = 0;
        for (int i = 0; i < (int)(sizeof(turkce) / sizeof(turkce[0])); i++)
        {
            if (p[0] == turkce[i].b1 && p[1] == turkce[i].b2)
            {
                cikti[n++] = turkce[i].harf;
                p += 2;
                bulundu = 1;
                break;
            }
        }
        if (bulundu)
            continue;

        if (*p >= 'A' && *p <= 'Z')
            cikti[n++] = (char)(*p + 32);
        else if ((*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9') || *p >= 0x80)
            cikti[n++] = (char)*p;
        p++;
    }
    cikti[n] = '\0';
}

/* Dosya bicimlerini bozacak | ve , isaretlerini metinden temizle */
void metniTemizle(char *s)
{
    for (char *p = s; *p; p++)
        if (*p == '|' || *p == ',')
            *p = ' ';
    kirp(s);
}

/* Evet icin 1, hayir icin 0, giris bittiyse -1 doner; anlasilmazsa tekrar sorar */
int evetHayirSor(const char *soru)
{
    char satir[MAKS_SATIR], sade[MAKS_SATIR];
    while (1)
    {
        printf("\x1b[1;96m%s\x1b[0m \x1b[2m(e/h)\x1b[0m ", soru);
        if (!satirOku(satir, sizeof(satir)))
            return -1;
        sadelestir(satir, sade, sizeof(sade));
        if (strcmp(sade, "e") == 0 || strcmp(sade, "evet") == 0)
            return 1;
        if (strcmp(sade, "h") == 0 || strcmp(sade, "hayir") == 0)
            return 0;
        printf("\x1b[2mSadece e ya da h yaz lütfen.\x1b[0m\n");
    }
}

/* Bos olmayan bir metin ister. Giris bittiyse 0 doner. */
int metinSor(const char *soru, char *tampon, int boyut)
{
    while (1)
    {
        printf("\x1b[1;96m%s\x1b[0m ", soru);
        if (!satirOku(tampon, boyut))
            return 0;
        metniTemizle(tampon);
        if (tampon[0] != '\0')
            return 1;
    }
}

/* ---------- Hash tablosu: sadelestirilmis metin -> indeks ----------
 * Carpisan kayitlar ayni kovanin bagli listesinde durur (chaining). Doluluk
 * orani 0.75'i gecince kova sayisi iki katina cikar, kayitlar yeniden dagitilir.
 */

typedef struct Kayit
{
    char *anahtar;
    int deger;
    struct Kayit *sonraki;
} Kayit;

typedef struct
{
    Kayit **kovalar;
    int kovaSayisi;
    int adet;
} Tablo;

void tabloOlustur(Tablo *t)
{
    t->kovaSayisi = 64;
    t->adet = 0;
    t->kovalar = calloc(t->kovaSayisi, sizeof(Kayit *));
}

/* djb2: hash = hash * 33 + karakter */
unsigned hashHesapla(const char *anahtar)
{
    unsigned hash = 5381;
    for (const unsigned char *p = (const unsigned char *)anahtar; *p; p++)
        hash = hash * 33 + *p;
    return hash;
}

int tabloBul(Tablo *t, const char *metin)
{
    char anahtar[MAKS_SATIR];
    sadelestir(metin, anahtar, sizeof(anahtar));
    for (Kayit *k = t->kovalar[hashHesapla(anahtar) & (t->kovaSayisi - 1)]; k != NULL; k = k->sonraki)
        if (strcmp(k->anahtar, anahtar) == 0)
            return k->deger;
    return -1;
}

void tabloBuyut(Tablo *t)
{
    int yeniSayi = t->kovaSayisi * 2;
    Kayit **yeni = calloc(yeniSayi, sizeof(Kayit *));
    for (int i = 0; i < t->kovaSayisi; i++)
    {
        Kayit *k = t->kovalar[i];
        while (k != NULL)
        {
            Kayit *sonraki = k->sonraki;
            unsigned kova = hashHesapla(k->anahtar) & (yeniSayi - 1);
            k->sonraki = yeni[kova];
            yeni[kova] = k;
            k = sonraki;
        }
    }
    free(t->kovalar);
    t->kovalar = yeni;
    t->kovaSayisi = yeniSayi;
}

void tabloEkle(Tablo *t, const char *metin, int deger)
{
    if (t->adet * 4 >= t->kovaSayisi * 3)
        tabloBuyut(t);
    char anahtar[MAKS_SATIR];
    sadelestir(metin, anahtar, sizeof(anahtar));
    unsigned kova = hashHesapla(anahtar) & (t->kovaSayisi - 1);
    Kayit *k = malloc(sizeof(Kayit));
    k->anahtar = metinKopyala(anahtar);
    k->deger = deger;
    k->sonraki = t->kovalar[kova];
    t->kovalar[kova] = k;
    t->adet++;
}

void tabloSil(Tablo *t)
{
    for (int i = 0; i < t->kovaSayisi; i++)
    {
        while (t->kovalar[i] != NULL)
        {
            Kayit *sonraki = t->kovalar[i]->sonraki;
            free(t->kovalar[i]->anahtar);
            free(t->kovalar[i]);
            t->kovalar[i] = sonraki;
        }
    }
    free(t->kovalar);
    t->kovalar = NULL;
    t->kovaSayisi = t->adet = 0;
}

/* ---------- Bilgi tabani: hayvan x soru matrisi ----------
 * Her hucrede o hayvan icin o soruya verilen "evet" ve "hayir" agirliklari durur.
 * Satir ve sutun eklenebilsin diye matris tek boyutlu dinamik dizide tutulur.
 */

typedef struct
{
    char *ad;
    double oyun; /* kac kez tutuldu; sik tutulan hayvanin baslangic olasiligi yuksektir */
} Hayvan;

Hayvan *hayvanlar = NULL;
char **sorular = NULL;
int hayvanSayisi = 0, hayvanKapasite = 0;
int soruSayisi = 0, soruKapasite = 0;
double *evetSay = NULL, *hayirSay = NULL;
int toplamOyun = 0, kazanilanOyun = 0;
Tablo hayvanTablosu, soruTablosu;

#define HUCRE(dizi, h, s) ((dizi)[(size_t)(h) * soruKapasite + (s)])

/* Matrisi yeni boyuta tasi: eski degerler ayni (hayvan, soru) konumunda kalir */
void matrisBuyut(int yeniHayvan, int yeniSoru)
{
    double *yeniEvet = calloc((size_t)yeniHayvan * yeniSoru, sizeof(double));
    double *yeniHayir = calloc((size_t)yeniHayvan * yeniSoru, sizeof(double));
    for (int h = 0; h < hayvanSayisi; h++)
        for (int s = 0; s < soruSayisi; s++)
        {
            yeniEvet[(size_t)h * yeniSoru + s] = HUCRE(evetSay, h, s);
            yeniHayir[(size_t)h * yeniSoru + s] = HUCRE(hayirSay, h, s);
        }
    free(evetSay);
    free(hayirSay);
    evetSay = yeniEvet;
    hayirSay = yeniHayir;
    hayvanKapasite = yeniHayvan;
    soruKapasite = yeniSoru;
}

void bilgiBaslat()
{
    tabloOlustur(&hayvanTablosu);
    tabloOlustur(&soruTablosu);
    hayvanlar = malloc(32 * sizeof(Hayvan));
    sorular = malloc(32 * sizeof(char *));
    hayvanKapasite = soruKapasite = 0;
    matrisBuyut(32, 32);
}

void bilgiSil()
{
    for (int i = 0; i < hayvanSayisi; i++)
        free(hayvanlar[i].ad);
    for (int i = 0; i < soruSayisi; i++)
        free(sorular[i]);
    free(hayvanlar);
    free(sorular);
    free(evetSay);
    free(hayirSay);
    tabloSil(&hayvanTablosu);
    tabloSil(&soruTablosu);
    hayvanlar = NULL;
    sorular = NULL;
    evetSay = hayirSay = NULL;
    hayvanSayisi = soruSayisi = hayvanKapasite = soruKapasite = 0;
    toplamOyun = kazanilanOyun = 0;
}

/* Varsa indeksini dondurur, yoksa ekler. Sinir asilirsa -1 */
int hayvanEkle(const char *ad)
{
    int mevcut = tabloBul(&hayvanTablosu, ad);
    if (mevcut >= 0)
        return mevcut;
    if (hayvanSayisi >= MAKS_HAYVAN)
        return -1;
    if (hayvanSayisi == hayvanKapasite)
    {
        hayvanlar = realloc(hayvanlar, hayvanKapasite * 2 * sizeof(Hayvan));
        matrisBuyut(hayvanKapasite * 2, soruKapasite);
    }
    hayvanlar[hayvanSayisi].ad = metinKopyala(ad);
    hayvanlar[hayvanSayisi].oyun = 0;
    tabloEkle(&hayvanTablosu, ad, hayvanSayisi);
    return hayvanSayisi++;
}

int soruEkle(const char *metin)
{
    int mevcut = tabloBul(&soruTablosu, metin);
    if (mevcut >= 0)
        return mevcut;
    if (soruSayisi >= MAKS_SORU)
        return -1;
    if (soruSayisi == soruKapasite)
    {
        sorular = realloc(sorular, soruKapasite * 2 * sizeof(char *));
        matrisBuyut(hayvanKapasite, soruKapasite * 2);
    }
    sorular[soruSayisi] = metinKopyala(metin);
    tabloEkle(&soruTablosu, metin, soruSayisi);
    return soruSayisi++;
}

/* "Bu hayvan icin bu soruya evet denir" olasiligi (Laplace duzeltmeli).
   Hic 0 ya da 1 olmaz: tek bir yanlis cevap bir hayvani asla tamamen elemez. */
double evetOlasiligi(int h, int s)
{
    double e = HUCRE(evetSay, h, s), n = HUCRE(hayirSay, h, s);
    double p = (e + 0.5) / (e + n + 1.0);
    if (p < 0.02)
        return 0.02;
    if (p > 0.98)
        return 0.98;
    return p;
}

int hucreBilinmiyor(int h, int s)
{
    return HUCRE(evetSay, h, s) + HUCRE(hayirSay, h, s) < 0.5;
}

/* Iki metnin kac harf farkli oldugu (Levenshtein, dinamik programlama).
   Tablonun tamami yerine son iki satir tutulur: bellek O(n). */
int duzenlemeUzakligi(const char *a, const char *b)
{
    int la = (int)strlen(a), lb = (int)strlen(b);
    int onceki[MAKS_SATIR + 1], simdiki[MAKS_SATIR + 1];
    if (la > MAKS_SATIR || lb > MAKS_SATIR)
        return MAKS_SATIR;
    for (int j = 0; j <= lb; j++)
        onceki[j] = j;
    for (int i = 1; i <= la; i++)
    {
        simdiki[0] = i;
        for (int j = 1; j <= lb; j++)
        {
            int enAz = onceki[j - 1] + (a[i - 1] != b[j - 1]);
            if (onceki[j] + 1 < enAz)
                enAz = onceki[j] + 1;
            if (simdiki[j - 1] + 1 < enAz)
                enAz = simdiki[j - 1] + 1;
            simdiki[j] = enAz;
        }
        memcpy(onceki, simdiki, (lb + 1) * sizeof(int));
    }
    return onceki[lb];
}

/* Yazim hatasi varsa en yakin hayvani bulur: 2 harf farka ve yarim kelimeye kadar */
int enYakinHayvan(const char *ad)
{
    char sade[MAKS_SATIR], diger[MAKS_SATIR];
    sadelestir(ad, sade, sizeof(sade));
    int enIyi = -1, enAz = 3;
    for (int h = 0; h < hayvanSayisi; h++)
    {
        sadelestir(hayvanlar[h].ad, diger, sizeof(diger));
        int d = duzenlemeUzakligi(sade, diger);
        if (d < enAz && d * 2 < (int)strlen(sade))
        {
            enAz = d;
            enIyi = h;
        }
    }
    return enIyi;
}

/* ---------- Dosya ---------- */

/* Hafiza dosyasinin bir satiri cok soru icerebilir */
#define MAKS_DOSYA_SATIRI (1 << 20)
static char dosyaSatiri[MAKS_DOSYA_SATIRI];

/* Once gecici dosyaya yaz, sonra degistir: yarida kesilirse eski bilgi bozulmaz */
int bilgiKaydet()
{
    FILE *d = fopen(GECICI_DOSYA, "w");
    if (d == NULL)
        return 0;
    fprintf(d, "AKILDB 2\nOYUN %d %d\n", toplamOyun, kazanilanOyun);
    for (int s = 0; s < soruSayisi; s++)
        fprintf(d, "S|%s\n", sorular[s]);
    for (int h = 0; h < hayvanSayisi; h++)
    {
        fprintf(d, "H|%s|%.6g|", hayvanlar[h].ad, hayvanlar[h].oyun);
        for (int s = 0; s < soruSayisi; s++)
            fprintf(d, "%s%.6g:%.6g", s ? "," : "", HUCRE(evetSay, h, s), HUCRE(hayirSay, h, s));
        fputc('\n', d);
    }
    fprintf(d, "SON\n"); /* bu satir yoksa dosya yarim kalmistir */
    int hatasiz = !ferror(d);
    if (fclose(d) != 0)
        hatasiz = 0;
    if (!hatasiz)
    {
        remove(GECICI_DOSYA);
        return 0;
    }
#ifdef _WIN32
    return MoveFileExA(GECICI_DOSYA, BILGI_DOSYASI, MOVEFILE_REPLACE_EXISTING) != 0;
#else
    return rename(GECICI_DOSYA, BILGI_DOSYASI) == 0;
#endif
}

/* Dosya tam ve gecerliyse 1, degilse 0 doner. 0 donerse bilgi tabani bos birakilir. */
int bilgiOku(FILE *d)
{
    int surum = 0, sonGoruldu = 0;
    if (fgets(dosyaSatiri, MAKS_DOSYA_SATIRI, d) == NULL || sscanf(dosyaSatiri, "AKILDB %d", &surum) != 1 || surum != 2)
        return 0;
    if (fgets(dosyaSatiri, MAKS_DOSYA_SATIRI, d) == NULL ||
        sscanf(dosyaSatiri, "OYUN %d %d", &toplamOyun, &kazanilanOyun) != 2)
        return 0;

    while (fgets(dosyaSatiri, MAKS_DOSYA_SATIRI, d) != NULL)
    {
        kirp(dosyaSatiri);
        if (strcmp(dosyaSatiri, "SON") == 0)
        {
            sonGoruldu = 1;
            break;
        }
        if (strncmp(dosyaSatiri, "S|", 2) == 0)
        {
            if (hayvanSayisi > 0 || dosyaSatiri[2] == '\0' || strlen(dosyaSatiri + 2) >= MAKS_SATIR)
                return 0;
            int onceki = soruSayisi;
            if (soruEkle(dosyaSatiri + 2) != onceki)
                return 0; /* tekrar eden soru */
        }
        else if (strncmp(dosyaSatiri, "H|", 2) == 0)
        {
            char *ad = dosyaSatiri + 2;
            char *a1 = strchr(ad, '|');
            if (a1 == NULL)
                return 0;
            *a1 = '\0';
            char *oyunMetni = a1 + 1;
            char *a2 = strchr(oyunMetni, '|');
            if (a2 == NULL || ad[0] == '\0' || strlen(ad) >= MAKS_SATIR)
                return 0;
            *a2 = '\0';

            int onceki = hayvanSayisi;
            int h = hayvanEkle(ad);
            if (h != onceki)
                return 0; /* tekrar eden hayvan */
            char *son;
            hayvanlar[h].oyun = strtod(oyunMetni, &son);
            if (son == oyunMetni || hayvanlar[h].oyun < 0)
                return 0;

            char *p = a2 + 1;
            for (int s = 0; s < soruSayisi; s++)
            {
                double e = strtod(p, &son);
                if (son == p || *son != ':')
                    return 0;
                p = son + 1;
                double n = strtod(p, &son);
                if (son == p || (s + 1 < soruSayisi ? *son != ',' : *son != '\0') || e < 0 || n < 0)
                    return 0;
                p = son + 1;
                HUCRE(evetSay, h, s) = e;
                HUCRE(hayirSay, h, s) = n;
            }
        }
        else
        {
            return 0;
        }
    }
    return sonGoruldu && hayvanSayisi > 0;
}

/* Satiri virgullerden boler; bos alanlari da sayar. Donus: alan sayisi */
int alanlaraBol(char *satir, char **alanlar, int enFazla)
{
    int n = 0;
    char *p = satir;
    while (n < enFazla)
    {
        char *virgul = strchr(p, ',');
        if (virgul != NULL)
            *virgul = '\0';
        kirp(p);
        alanlar[n++] = p;
        if (virgul == NULL)
            return n;
        p = virgul + 1;
    }
    return n + 1; /* sinir asildi: cagiran sutun sayisi hatasi olarak gorur */
}

/* CSV: ilk satir "hayvan,soru1,...", sonrakiler "ad,e,h,?,...". "?" bilinmiyor demek.
   Ayni hayvan birden cok satirda olabilir: cevaplari toplanir. Hata varsa satir
   numarasiyla uyarir ve 0 doner. */
int veriSetiOku(const char *yol)
{
    FILE *d = fopen(yol, "r");
    if (d == NULL)
    {
        printf("\x1b[1;91m%s açılamadı.\x1b[0m\n", yol);
        return 0;
    }

    static char *alanlar[MAKS_SORU + 2];
    static int sutunSorusu[MAKS_SORU];
    char sade[MAKS_SATIR];
    int satirNo = 0, sutunSayisi = 0, veriSatiri = 0, hatasiz = 1;

    while (hatasiz && fgets(dosyaSatiri, MAKS_DOSYA_SATIRI, d) != NULL)
    {
        satirNo++;
        char *bas = dosyaSatiri;
        if (satirNo == 1 && strncmp(bas, "\xEF\xBB\xBF", 3) == 0)
            bas += 3; /* bazi editorlerin ekledigi UTF-8 imzasi */
        kirp(bas);
        if (bas[0] == '\0')
            continue;

        int n = alanlaraBol(bas, alanlar, MAKS_SORU + 1);
        if (sutunSayisi == 0)
        {
            if (n < 2 || n > MAKS_SORU + 1)
            {
                printf("\x1b[1;91mSatır %d:\x1b[0m başlıkta 1 ile %d arasında soru olmalı.\n", satirNo, MAKS_SORU);
                hatasiz = 0;
                break;
            }
            sutunSayisi = n - 1;
            for (int i = 0; i < sutunSayisi && hatasiz; i++)
            {
                sadelestir(alanlar[i + 1], sade, sizeof(sade));
                if (sade[0] == '\0' || strlen(alanlar[i + 1]) >= MAKS_SATIR)
                {
                    printf("\x1b[1;91mSatır %d:\x1b[0m %d. soru boş ya da çok uzun.\n", satirNo, i + 1);
                    hatasiz = 0;
                }
                else
                {
                    sutunSorusu[i] = soruEkle(alanlar[i + 1]);
                }
            }
            continue;
        }

        if (n != sutunSayisi + 1)
        {
            printf("\x1b[1;91mSatır %d:\x1b[0m %d sütun bekliyordum, %d buldum.\n", satirNo, sutunSayisi + 1, n);
            hatasiz = 0;
            break;
        }
        sadelestir(alanlar[0], sade, sizeof(sade));
        if (sade[0] == '\0' || strlen(alanlar[0]) >= MAKS_SATIR)
        {
            printf("\x1b[1;91mSatır %d:\x1b[0m hayvan adı boş ya da çok uzun.\n", satirNo);
            hatasiz = 0;
            break;
        }

        /* Hatali satir bilgi tabanina hic girmesin diye once dogrula */
        for (int i = 0; i < sutunSayisi && hatasiz; i++)
        {
            sadelestir(alanlar[i + 1], sade, sizeof(sade));
            if (strcmp(sade, "e") != 0 && strcmp(sade, "evet") != 0 && strcmp(sade, "h") != 0 &&
                strcmp(sade, "hayir") != 0 && strcmp(alanlar[i + 1], "?") != 0)
            {
                printf("\x1b[1;91mSatır %d:\x1b[0m \"%s\" sorusunun değeri e, h ya da ? olmalı.\n", satirNo, sorular[sutunSorusu[i]]);
                hatasiz = 0;
            }
        }
        if (!hatasiz)
            break;

        int h = hayvanEkle(alanlar[0]);
        if (h < 0)
        {
            printf("\x1b[1;91mSatır %d:\x1b[0m en fazla %d hayvan okuyabilirim.\n", satirNo, MAKS_HAYVAN);
            hatasiz = 0;
            break;
        }
        for (int i = 0; i < sutunSayisi; i++)
        {
            if (alanlar[i + 1][0] == 'e' || alanlar[i + 1][0] == 'E')
                HUCRE(evetSay, h, sutunSorusu[i]) += AGIRLIK_VERI;
            else if (alanlar[i + 1][0] == 'h' || alanlar[i + 1][0] == 'H')
                HUCRE(hayirSay, h, sutunSorusu[i]) += AGIRLIK_VERI;
        }
        veriSatiri++;
    }
    fclose(d);

    if (hatasiz && veriSatiri == 0)
    {
        printf("\x1b[1;91m%s içinde veri yok.\x1b[0m\n", yol);
        hatasiz = 0;
    }
    return hatasiz;
}

/* ---------- Eski surum agaclarini iceri alma ----------
 * Eski akil.txt preorder bir karar agaci: "S|soru" ya da "C|cevap".
 * Kokten yapraga giden yol, o hayvan icin bir dizi evet/hayir cevabidir.
 * Bilgi tabaninda olmayan yapraklar yeni hayvan olarak eklenir.
 */

#define ESKI_DERINLIK 500

typedef struct
{
    int soru;
    int cevap;
} YolAdimi;

const char *baslangicBilgisi[] = {
    "S|Suda mı yaşar?",
    "S|Memeli mi?",
    "C|Yunus",
    "S|Kıskaçları var mı?",
    "C|Yengeç",
    "C|Hamsi",
    "S|Uçabilir mi?",
    "S|Geceleri mi avlanır?",
    "C|Baykuş",
    "S|Bal yapar mı?",
    "C|Arı",
    "C|Serçe",
    "S|Evcil hayvan mı?",
    "S|Havlar mı?",
    "C|Köpek",
    "S|Miyavlar mı?",
    "C|Kedi",
    "C|Koyun",
    "S|Et yer mi?",
    "S|Çizgili mi?",
    "C|Kaplan",
    "C|Aslan",
    "S|Hortumu var mı?",
    "C|Fil",
    "C|Zürafa",
    NULL,
};

typedef struct
{
    const char **dizi;
    int sira;
    FILE *dosya;
} Kaynak;

int sonrakiSatir(Kaynak *k, char *tampon, int boyut)
{
    if (k->dizi != NULL)
    {
        if (k->dizi[k->sira] == NULL)
            return 0;
        snprintf(tampon, boyut, "%s", k->dizi[k->sira++]);
        return 1;
    }
    if (fgets(tampon, boyut, k->dosya) == NULL)
        return 0;
    kirp(tampon);
    return 1;
}

/* Yapisi bozuksa 0 doner */
int agacIceriAl(Kaynak *k, YolAdimi *yol, int derinlik, int *eklenen)
{
    char satir[MAKS_SATIR + 8];
    if (derinlik >= ESKI_DERINLIK || !sonrakiSatir(k, satir, sizeof(satir)))
        return 0;
    if (strlen(satir) < 3 || satir[1] != '|')
        return 0;

    if (satir[0] == 'C')
    {
        char *ad = satir + 2;
        metniTemizle(ad);
        if (ad[0] == '\0')
            return 0;
        if (tabloBul(&hayvanTablosu, ad) >= 0)
            return 1;
        int h = hayvanEkle(ad);
        if (h < 0)
            return 0;
        for (int i = 0; i < derinlik; i++)
        {
            if (yol[i].cevap)
                HUCRE(evetSay, h, yol[i].soru) = AGIRLIK_OGRETME;
            else
                HUCRE(hayirSay, h, yol[i].soru) = AGIRLIK_OGRETME;
        }
        (*eklenen)++;
        return 1;
    }
    if (satir[0] != 'S')
        return 0;

    metniTemizle(satir + 2);
    if (satir[2] == '\0')
        return 0;
    int s = soruEkle(satir + 2);
    if (s < 0)
        return 0;
    yol[derinlik].soru = s;
    yol[derinlik].cevap = 1;
    if (!agacIceriAl(k, yol, derinlik + 1, eklenen))
        return 0;
    yol[derinlik].soru = s;
    yol[derinlik].cevap = 0;
    return agacIceriAl(k, yol, derinlik + 1, eklenen);
}

/* Basarisiz olursa bilgi tabani bos birakilir */
int bilgiYedegiKur(int sessiz)
{
    static YolAdimi yol[ESKI_DERINLIK];
    int eklenen = 0;

    /* Veri seti yoksa program yine calissin: koddaki kucuk agactan basla */
    FILE *csv = fopen(VERI_DOSYASI, "r");
    if (csv != NULL)
    {
        fclose(csv);
        if (!veriSetiOku(VERI_DOSYASI))
            return 0;
    }
    else
    {
        Kaynak gomulu = {baslangicBilgisi, 0, NULL};
        agacIceriAl(&gomulu, yol, 0, &eklenen);
        eklenen = 0;
    }

    /* Eski surumde ogretilen hayvanlar kaybolmasin */
    FILE *eski = fopen(ESKI_AGAC_DOSYASI, "r");
    if (eski != NULL)
    {
        Kaynak kaynak = {NULL, 0, eski};
        if (!agacIceriAl(&kaynak, yol, 0, &eklenen) && !sessiz)
            printf("\x1b[1;93mDikkat:\x1b[0m %s dosyasının bir kısmı okunamadı.\n", ESKI_AGAC_DOSYASI);
        fclose(eski);
        if (eklenen > 0 && !sessiz)
            printf("Eski hafızadan %d hayvan aktardım.\n", eklenen);
    }
    return 1;
}

/* Sirayla: akil.db, sonra veri seti. Bozuk dosya yedeklenir, sessizce silinmez. */
int bilgiYukle()
{
    bilgiBaslat();
    FILE *d = fopen(BILGI_DOSYASI, "r");
    if (d != NULL)
    {
        int tamam = bilgiOku(d);
        fclose(d);
        if (tamam)
            return 1;

        bilgiSil();
        bilgiBaslat();
        remove(BOZUK_DOSYA);
        if (rename(BILGI_DOSYASI, BOZUK_DOSYA) == 0)
            printf("\x1b[1;91mDikkat:\x1b[0m %s bozuk, %s olarak yedekledim, veri setinden başlıyorum.\n", BILGI_DOSYASI, BOZUK_DOSYA);
        else
            printf("\x1b[1;91mDikkat:\x1b[0m %s bozuk ve yedekleyemedim.\n", BILGI_DOSYASI);
    }
    return bilgiYedegiKur(0);
}

/* ---------- Bayesci cikarim ----------
 * P(hayvan | cevaplar) ~ P(hayvan) * carpim P(cevap | hayvan, soru)
 * Carpim cok kucuk sayilara indigi icin logaritmalari toplanir.
 */

typedef enum
{
    EVET,
    HAYIR,
    MUHTEMELEN,
    PEK_DEGIL,
    BILMIYORUM
} Cevap;

/* Yigin: verilen cevaplar. "Geri al" son cevabi pop edip dagilimi yeniden kurar. */
typedef struct
{
    int soru;
    Cevap cevap;
} CevapKaydi;

typedef struct
{
    CevapKaydi *veri;
    int tepe;
    int kapasite;
} CevapYigini;

typedef struct
{
    double *olasilik; /* her hayvanin o anki olasiligi, toplam 1 */
    char *elendi;     /* yanlis tahmin edilen hayvanlar */
    char *soruldu;
    int *etkin; /* olasiligi ihmal edilemeyecek hayvanlar: hesabi hizlandirir */
    int etkinSayisi;
    double *gecici;
    CevapYigini cevaplar;
    int tahminSayisi;
    int ilkYanlis; /* yeni bir hayvan ogrenirken ayirt edilecek hayvan */
} Oturum;

void oturumBaslat(Oturum *o)
{
    o->olasilik = malloc(hayvanSayisi * sizeof(double));
    o->gecici = malloc(hayvanSayisi * sizeof(double));
    o->etkin = malloc(hayvanSayisi * sizeof(int));
    o->elendi = calloc(hayvanSayisi, 1);
    o->soruldu = calloc(soruSayisi + 1, 1);
    o->cevaplar.kapasite = 32;
    o->cevaplar.tepe = 0;
    o->cevaplar.veri = malloc(o->cevaplar.kapasite * sizeof(CevapKaydi));
    o->tahminSayisi = 0;
    o->ilkYanlis = -1;
    o->etkinSayisi = 0;
}

void oturumBitir(Oturum *o)
{
    free(o->olasilik);
    free(o->gecici);
    free(o->etkin);
    free(o->elendi);
    free(o->soruldu);
    free(o->cevaplar.veri);
}

void cevapEkle(Oturum *o, int soru, Cevap c) /* push */
{
    CevapYigini *y = &o->cevaplar;
    if (y->tepe == y->kapasite)
    {
        y->kapasite *= 2;
        y->veri = realloc(y->veri, y->kapasite * sizeof(CevapKaydi));
    }
    y->veri[y->tepe++] = (CevapKaydi){soru, c};
    o->soruldu[soru] = 1;
}

/* Kararsiz cevaplar kanit olarak daha zayif sayilir, "bilmiyorum" hic sayilmaz */
double cevapOlabilirligi(double p, Cevap c)
{
    switch (c)
    {
    case EVET:
        return p;
    case HAYIR:
        return 1.0 - p;
    case MUHTEMELEN:
        return 0.75 * p + 0.25 * (1.0 - p);
    case PEK_DEGIL:
        return 0.25 * p + 0.75 * (1.0 - p);
    default:
        return 1.0;
    }
}

/* En olasi hayvani dondurur; elenmemis aday kalmadiysa -1.
   adim: yigindaki ilk kac cevap kullanilsin (dusunce zinciri icin) */
int dagilimKurAdim(Oturum *o, int adim)
{
    double enBuyukLog = -HUGE_VAL;
    for (int h = 0; h < hayvanSayisi; h++)
    {
        if (o->elendi[h])
            continue;
        double l = log(hayvanlar[h].oyun + 1.0);
        for (int i = 0; i < adim; i++)
            l += log(cevapOlabilirligi(evetOlasiligi(h, o->cevaplar.veri[i].soru), o->cevaplar.veri[i].cevap));
        o->gecici[h] = l;
        if (l > enBuyukLog)
            enBuyukLog = l;
    }

    double toplam = 0;
    int enIyi = -1;
    for (int h = 0; h < hayvanSayisi; h++)
    {
        o->olasilik[h] = o->elendi[h] ? 0.0 : exp(o->gecici[h] - enBuyukLog);
        toplam += o->olasilik[h];
    }
    o->etkinSayisi = 0;
    for (int h = 0; h < hayvanSayisi; h++)
    {
        if (toplam > 0)
            o->olasilik[h] /= toplam;
        if (o->olasilik[h] > 1e-6)
            o->etkin[o->etkinSayisi++] = h;
        if (!o->elendi[h] && (enIyi < 0 || o->olasilik[h] > o->olasilik[enIyi]))
            enIyi = h;
    }
    return enIyi;
}

int dagilimKur(Oturum *o)
{
    return dagilimKurAdim(o, o->cevaplar.tepe);
}

double dagilimEntropisi(Oturum *o)
{
    double h = 0;
    for (int i = 0; i < o->etkinSayisi; i++)
    {
        double p = o->olasilik[o->etkin[i]];
        h -= p * log2(p);
    }
    return h;
}

/* Bu soru sorulursa belirsizlik ortalama kac bit azalir? (bilgi kazanci)
   Evet ve hayir ihtimallerine gore olusacak iki dagilimin entropisi hesaplanir. */
double soruKazanci(Oturum *o, int s, double mevcutEntropi)
{
    double pEvet = 0;
    for (int i = 0; i < o->etkinSayisi; i++)
    {
        int h = o->etkin[i];
        pEvet += o->olasilik[h] * evetOlasiligi(h, s);
    }
    double pHayir = 1.0 - pEvet;
    if (pEvet <= 1e-9 || pHayir <= 1e-9)
        return 0;

    double hEvet = 0, hHayir = 0;
    for (int i = 0; i < o->etkinSayisi; i++)
    {
        int h = o->etkin[i];
        double p = evetOlasiligi(h, s);
        double e = o->olasilik[h] * p / pEvet;
        double n = o->olasilik[h] * (1.0 - p) / pHayir;
        if (e > 0)
            hEvet -= e * log2(e);
        if (n > 0)
            hHayir -= n * log2(n);
    }
    return mevcutEntropi - (pEvet * hEvet + pHayir * hHayir);
}

/* En cok bilgi veren soruyu sec. rastgele ise neredeyse esit iyi sorular arasindan
   rastgele alinir, boylece her oyun ayni gitmez. Faydali soru kalmadiysa -1. */
int soruSec(Oturum *o, int rastgele)
{
    double mevcut = dagilimEntropisi(o);
    double enIyiKazanc = 0.001;
    int enIyi = -1;
    int adaylar[3], adaySayisi = 0;
    double adayKazanc[3];

    for (int s = 0; s < soruSayisi; s++)
    {
        if (o->soruldu[s])
            continue;
        double k = soruKazanci(o, s, mevcut);
        if (k > enIyiKazanc)
        {
            enIyiKazanc = k;
            enIyi = s;
        }
        if (rastgele && k > 0.001)
        {
            /* Kazanci en yuksek 3 soruyu tut (kucuk sabit dizide ekleme) */
            if (adaySayisi == 3 && adayKazanc[2] >= k)
                continue;
            int yer = adaySayisi < 3 ? adaySayisi++ : 2;
            while (yer > 0 && adayKazanc[yer - 1] < k)
            {
                adaylar[yer] = adaylar[yer - 1];
                adayKazanc[yer] = adayKazanc[yer - 1];
                yer--;
            }
            adaylar[yer] = s;
            adayKazanc[yer] = k;
        }
    }

    if (rastgele && enIyi >= 0)
    {
        int uygun = 0;
        for (int i = 0; i < adaySayisi; i++)
            if (adayKazanc[i] >= enIyiKazanc - 0.03)
                uygun++;
        if (uygun > 0)
            return adaylar[rand() % uygun];
    }
    return enIyi;
}

/* ---------- Max-heap: en olasi k hayvan ----------
 * Tum diziyi siralamak yerine O(n) heap kurulur, k kez cikarilir: O(n + k log n)
 */

void heapAsagiSuz(int *heap, int boyut, int i, const double *anahtar)
{
    while (1)
    {
        int sol = 2 * i + 1, sag = 2 * i + 2, enBuyuk = i;
        if (sol < boyut && anahtar[heap[sol]] > anahtar[heap[enBuyuk]])
            enBuyuk = sol;
        if (sag < boyut && anahtar[heap[sag]] > anahtar[heap[enBuyuk]])
            enBuyuk = sag;
        if (enBuyuk == i)
            return;
        int gecici = heap[i];
        heap[i] = heap[enBuyuk];
        heap[enBuyuk] = gecici;
        i = enBuyuk;
    }
}

/* n eleman icinde anahtari en buyuk k tanesinin indeksini sonuc'a yazar */
int enIyileriBul(const double *anahtar, int n, int k, int *sonuc)
{
    int *heap = malloc((n > 0 ? n : 1) * sizeof(int));
    for (int i = 0; i < n; i++)
        heap[i] = i;
    for (int i = n / 2 - 1; i >= 0; i--)
        heapAsagiSuz(heap, n, i, anahtar);

    int adet = 0, boyut = n;
    while (adet < k && boyut > 0)
    {
        sonuc[adet++] = heap[0];
        heap[0] = heap[--boyut];
        heapAsagiSuz(heap, boyut, 0, anahtar);
    }
    free(heap);
    return adet;
}

/* ---------- Ekran ---------- */

void cubukYaz(double oran, int genislik, int renk)
{
    int dolu = (int)(oran * genislik + 0.5);
    printf("\x1b[38;5;%dm", renk);
    for (int i = 0; i < genislik; i++)
        printf(i < dolu ? "\xE2\x96\x88" : "\x1b[38;5;238m\xE2\x96\x91");
    printf("\x1b[0m");
}

/* En olasi adaylari ve kalan belirsizligi goster */
void dagilimGoster(Oturum *o, int adet)
{
    int enIyiler[8];
    int n = enIyileriBul(o->olasilik, hayvanSayisi, adet, enIyiler);
    double h = dagilimEntropisi(o);
    printf("  \x1b[2mbelirsizlik %.1f bit, yaklaşık %.0f aday\x1b[0m\n", h, pow(2.0, h));
    for (int i = 0; i < n; i++)
    {
        if (o->olasilik[enIyiler[i]] < 0.01)
            break;
        printf("  ");
        cubukYaz(o->olasilik[enIyiler[i]], 18, i == 0 ? 220 : 245);
        printf(" %3.0f%% %s\n", 100 * o->olasilik[enIyiler[i]], hayvanlar[enIyiler[i]].ad);
    }
}

void yardimYaz()
{
    printf("\n  \x1b[1me\x1b[0m evet     \x1b[1mh\x1b[0m hayır     \x1b[1mm\x1b[0m muhtemelen     \x1b[1mp\x1b[0m pek değil     \x1b[1mb\x1b[0m bilmiyorum\n");
    printf("  \x1b[1mg\x1b[0m son cevabı geri al     \x1b[1mn\x1b[0m bu soru neden soruldu?     \x1b[1mt\x1b[0m hemen tahmin et     \x1b[1mc\x1b[0m çık\n\n");
}

/* Sorunun neden secildigini acikla */
void soruyuAcikla(Oturum *o, int s)
{
    double kazanc = soruKazanci(o, s, dagilimEntropisi(o));
    double pEvet = 0;
    for (int i = 0; i < o->etkinSayisi; i++)
        pEvet += o->olasilik[o->etkin[i]] * evetOlasiligi(o->etkin[i], s);

    printf("\n  Cevabın ortalama \x1b[1m%.2f bit\x1b[0m bilgi verecek. Şu anki adaylara göre %%%.0f evet, %%%.0f hayır bekliyorum.\n",
           kazanc, 100 * pEvet, 100 * (1 - pEvet));

    /* Evet ve hayir diyecek en olasi adaylar */
    double *evetSkor = o->gecici;
    int enIyiler[3];
    for (int yon = 0; yon < 2; yon++)
    {
        for (int h = 0; h < hayvanSayisi; h++)
        {
            double p = evetOlasiligi(h, s);
            evetSkor[h] = o->olasilik[h] * (yon == 0 ? p : 1 - p);
        }
        int n = enIyileriBul(evetSkor, hayvanSayisi, 3, enIyiler);
        printf("  %s:", yon == 0 ? "Evet derse" : "Hayır derse");
        for (int i = 0; i < n; i++)
            printf(" %s%s", i ? ", " : "", hayvanlar[enIyiler[i]].ad);
        printf("\n");
    }
    printf("\n");
}

/* Cevaplar sirayla bu hayvanin olasiligini nasil degistirdi? */
void dusunceZinciriYaz(Oturum *o, int hedef)
{
    double onceki = 0;
    dagilimKurAdim(o, 0);
    onceki = o->olasilik[hedef];
    for (int i = 0; i < o->cevaplar.tepe; i++)
    {
        dagilimKurAdim(o, i + 1);
        double simdi = o->olasilik[hedef];
        static const char *cevapAdi[] = {"evet", "hayır", "muhtemelen", "pek değil", "bilmiyorum"};
        double oran = simdi - onceki;
        printf("  %3.0f%% -> %3.0f%%  %s%+4.0f\x1b[0m  %s \x1b[2m%s\x1b[0m\n", 100 * onceki, 100 * simdi,
               oran > 0.005 ? "\x1b[92m" : oran < -0.005 ? "\x1b[91m"
                                                         : "\x1b[2m",
               100 * oran,
               sorular[o->cevaplar.veri[i].soru], cevapAdi[o->cevaplar.veri[i].cevap]);
        onceki = simdi;
    }
    dagilimKur(o);
}

/* ---------- Ogrenme ---------- */

/* Oyuncunun cevaplarini bu hayvanin hucrelerine isle */
void cevaplariOgren(Oturum *o, int h, double agirlik)
{
    for (int i = 0; i < o->cevaplar.tepe; i++)
    {
        int s = o->cevaplar.veri[i].soru;
        switch (o->cevaplar.veri[i].cevap)
        {
        case EVET:
            HUCRE(evetSay, h, s) += agirlik;
            break;
        case HAYIR:
            HUCRE(hayirSay, h, s) += agirlik;
            break;
        case MUHTEMELEN:
            HUCRE(evetSay, h, s) += 0.75 * agirlik;
            HUCRE(hayirSay, h, s) += 0.25 * agirlik;
            break;
        case PEK_DEGIL:
            HUCRE(evetSay, h, s) += 0.25 * agirlik;
            HUCRE(hayirSay, h, s) += 0.75 * agirlik;
            break;
        default:
            break;
        }
    }
}

/* Cevaplar bildiklerimle celisiyor mu? Ogrenmeden once cagrilmali. */
void celiskileriGoster(Oturum *o, int h)
{
    int bulunan = 0;
    for (int i = 0; i < o->cevaplar.tepe; i++)
    {
        int s = o->cevaplar.veri[i].soru;
        Cevap c = o->cevaplar.veri[i].cevap;
        if (hucreBilinmiyor(h, s))
            continue;
        double p = evetOlasiligi(h, s);
        if ((c == EVET && p < 0.3) || (c == HAYIR && p > 0.7))
        {
            if (bulunan++ == 0)
                printf("\n\x1b[1;93mYakaladım!\x1b[0m %s için bildiklerimle çelişen cevapların:\n", hayvanlar[h].ad);
            printf("  \"%s\" sorusuna \x1b[1m%s\x1b[0m dedin, ama bende %%%.0f %s.\n", sorular[s], c == EVET ? "evet" : "hayır",
                   100 * (c == EVET ? 1 - p : p), c == EVET ? "hayır" : "evet");
        }
    }
    if (bulunan > 0)
        printf("  \x1b[2mBelki sen haklısın: cevabını not ettim, tek oyunla fikrimi değiştirmem ama sayısı artarsa değiştiririm.\x1b[0m\n");
}

/* Bir hayvanin bos hucrelerinden en ayirt edici olani sor. Her dogru tahminden
   sonra bilgi tabaninin bir eksigi kapanir. Giris bittiyse 0 doner. */
int eksikBilgiSor(int h)
{
    int enIyi = -1;
    double enIyiSkor = -1;
    for (int s = 0; s < soruSayisi; s++)
    {
        if (!hucreBilinmiyor(h, s))
            continue;
        /* Diger hayvanlarda evet orani 0.5'e ne kadar yakinsa soru o kadar ayirt edicidir */
        double toplam = 0;
        int adet = 0;
        for (int d = 0; d < hayvanSayisi; d++)
        {
            if (!hucreBilinmiyor(d, s))
            {
                toplam += evetOlasiligi(d, s);
                adet++;
            }
        }
        if (adet == 0)
            continue;
        double oran = toplam / adet;
        double skor = 0.5 - fabs(oran - 0.5);
        if (skor > enIyiSkor)
        {
            enIyiSkor = skor;
            enIyi = s;
        }
    }
    if (enIyi < 0)
        return 1;

    char satir[MAKS_SATIR], sade[MAKS_SATIR];
    printf("\n\x1b[2mBir şeyi merak ettim (bilmiyorsan b):\x1b[0m\n");
    while (1)
    {
        printf("\x1b[1;96m%s: %s\x1b[0m \x1b[2m(e/h/b)\x1b[0m ", hayvanlar[h].ad, sorular[enIyi]);
        if (!satirOku(satir, sizeof(satir)))
            return 0;
        sadelestir(satir, sade, sizeof(sade));
        if (strcmp(sade, "e") == 0 || strcmp(sade, "evet") == 0)
        {
            HUCRE(evetSay, h, enIyi) += AGIRLIK_OGRETME;
            printf("\x1b[2mNot ettim.\x1b[0m\n");
            return 1;
        }
        if (strcmp(sade, "h") == 0 || strcmp(sade, "hayir") == 0)
        {
            HUCRE(hayirSay, h, enIyi) += AGIRLIK_OGRETME;
            printf("\x1b[2mNot ettim.\x1b[0m\n");
            return 1;
        }
        if (strcmp(sade, "b") == 0 || strcmp(sade, "bilmiyorum") == 0)
            return 1;
    }
}

void kaydetVeUyar()
{
    if (!bilgiKaydet())
        printf("\x1b[1;91mDikkat:\x1b[0m %s dosyasına yazamadım, program kapanınca bunu unuturum.\n", BILGI_DOSYASI);
}

/* Bilemedik: hayvani ogren. Tum bilgi alinmadan hicbir sey degismez.
   Giris bittiyse 0 doner. */
int yenilgidenOgren(Oturum *o)
{
    char ad[MAKS_SATIR], sade[MAKS_SATIR];
    do
    {
        if (!metinSor("Peki hangi hayvandı?", ad, sizeof(ad)))
            return 0;
        sadelestir(ad, sade, sizeof(sade));
    } while (sade[0] == '\0'); /* "!!!" gibi harfsiz bir ad anahtar olamaz */

    int h = tabloBul(&hayvanTablosu, ad);

    /* Yazim hatasi olabilir */
    if (h < 0)
    {
        int yakin = enYakinHayvan(ad);
        if (yakin >= 0)
        {
            char soru[MAKS_SATIR + 32];
            snprintf(soru, sizeof(soru), "%s mı demek istedin?", hayvanlar[yakin].ad);
            int c = evetHayirSor(soru);
            if (c < 0)
                return 0;
            if (c == 1)
                h = yakin;
        }
    }

    if (h >= 0)
    {
        celiskileriGoster(o, h);
        cevaplariOgren(o, h, 1.0);
        hayvanlar[h].oyun += 1;
        printf("\n\x1b[1;92mBir dahakine %s konusunda daha iyi olacağım.\x1b[0m\n", hayvanlar[h].ad);
        return 1;
    }

    /* Tamamen yeni hayvan: ayirt edici bir soru da iste */
    char soru[MAKS_SATIR] = "", metin[MAKS_SATIR * 2 + 96];
    int ayirt = o->ilkYanlis, yeniIcinCevap = 0;
    if (ayirt >= 0)
    {
        snprintf(metin, sizeof(metin), "%s ile %s arasındaki farkı soran bir evet/hayır sorusu yaz:", ad, hayvanlar[ayirt].ad);
        if (!metinSor(metin, soru, sizeof(soru)))
            return 0;
        snprintf(metin, sizeof(metin), "%s için bu sorunun cevabı evet mi?", ad);
        yeniIcinCevap = evetHayirSor(metin);
        if (yeniIcinCevap < 0)
            return 0;
    }

    int yeni = hayvanEkle(ad);
    if (yeni < 0)
    {
        printf("\x1b[1;91mDaha fazla hayvan öğrenemem.\x1b[0m\n");
        return 1;
    }
    cevaplariOgren(o, yeni, AGIRLIK_OGRETME);
    hayvanlar[yeni].oyun = 1;

    int s = -1;
    if (soru[0] != '\0')
    {
        sadelestir(soru, metin, sizeof(metin));
        if (metin[0] != '\0')
            s = soruEkle(soru);
    }
    if (s >= 0)
    {
        HUCRE(yeniIcinCevap ? evetSay : hayirSay, yeni, s) += AGIRLIK_OGRETME;
        HUCRE(yeniIcinCevap ? hayirSay : evetSay, ayirt, s) += AGIRLIK_OGRETME;
    }
    printf("\n\x1b[1;92mÖğrendim!\x1b[0m Artık %s de biliyorum (%d hayvan, %d soru).\n", ad, hayvanSayisi, soruSayisi);
    return 1;
}

/* ---------- Oyun ---------- */

/* Cevap girdisi ve komutlar */
typedef enum
{
    KOMUT_CEVAP,
    KOMUT_GERI,
    KOMUT_NEDEN,
    KOMUT_TAHMIN,
    KOMUT_CIK,
    KOMUT_YARDIM,
    KOMUT_BILINMIYOR
} Komut;

Komut girdiCoz(const char *satir, Cevap *c)
{
    char sade[MAKS_SATIR];
    sadelestir(satir, sade, sizeof(sade));
    static const struct
    {
        const char *metin;
        Komut komut;
        Cevap cevap;
    } tablo[] = {
        {"e", KOMUT_CEVAP, EVET},
        {"evet", KOMUT_CEVAP, EVET},
        {"h", KOMUT_CEVAP, HAYIR},
        {"hayir", KOMUT_CEVAP, HAYIR},
        {"m", KOMUT_CEVAP, MUHTEMELEN},
        {"muhtemelen", KOMUT_CEVAP, MUHTEMELEN},
        {"sanirim", KOMUT_CEVAP, MUHTEMELEN},
        {"p", KOMUT_CEVAP, PEK_DEGIL},
        {"pekdegil", KOMUT_CEVAP, PEK_DEGIL},
        {"sanmam", KOMUT_CEVAP, PEK_DEGIL},
        {"b", KOMUT_CEVAP, BILMIYORUM},
        {"bilmiyorum", KOMUT_CEVAP, BILMIYORUM},
        {"belki", KOMUT_CEVAP, BILMIYORUM},
        {"g", KOMUT_GERI, EVET},
        {"geri", KOMUT_GERI, EVET},
        {"n", KOMUT_NEDEN, EVET},
        {"neden", KOMUT_NEDEN, EVET},
        {"t", KOMUT_TAHMIN, EVET},
        {"tahmin", KOMUT_TAHMIN, EVET},
        {"c", KOMUT_CIK, EVET},
        {"cik", KOMUT_CIK, EVET},
        {"yardim", KOMUT_YARDIM, EVET},
    };
    if (strcmp(satir, "?") == 0)
        return KOMUT_YARDIM;
    for (int i = 0; i < (int)(sizeof(tablo) / sizeof(tablo[0])); i++)
    {
        if (strcmp(sade, tablo[i].metin) == 0)
        {
            *c = tablo[i].cevap;
            return tablo[i].komut;
        }
    }
    return KOMUT_BILINMIYOR;
}

typedef enum
{
    EL_DEVAM, /* el bitti, tekrar oynanabilir */
    EL_CIKIS, /* oyuncu cikmak istedi */
    EL_GIRIS_BITTI
} ElSonucu;

/* Motorun karari: tahmin mi, soru mu? Oyun ve simulasyon ayni kurali kullanir. */
int tahminZamaniMi(Oturum *o, int enIyi, int soru)
{
    return o->olasilik[enIyi] >= GUVEN_ESIGI || o->cevaplar.tepe >= OYUN_SORU_SINIRI || soru < 0;
}

ElSonucu elOyna()
{
    Oturum o;
    oturumBaslat(&o);
    ElSonucu sonuc = EL_DEVAM;
    int bulunan = -1, tahminIstendi = 0;

    printf("\n\x1b[1;97m");
    daktilo("Aklından bir hayvan tut.", 20);
    printf("\x1b[0m \x1b[2m(%d hayvan, %d soru biliyorum. Komutlar için: ?)\x1b[0m\n", hayvanSayisi, soruSayisi);

    while (1)
    {
        int enIyi = dagilimKur(&o);
        if (enIyi < 0)
            break; /* butun adaylar elendi */

        int soru = soruSec(&o, 1);
        if (tahminIstendi || tahminZamaniMi(&o, enIyi, soru))
        {
            tahminIstendi = 0;
            dusun();
            char tahmin[MAKS_SATIR + 64];
            snprintf(tahmin, sizeof(tahmin), "%%%.0f eminim: %s, doğru mu?", 100 * o.olasilik[enIyi], hayvanlar[enIyi].ad);
            int dogru = evetHayirSor(tahmin);
            if (dogru < 0)
            {
                sonuc = EL_GIRIS_BITTI;
                goto bitis;
            }
            if (dogru)
            {
                bulunan = enIyi;
                break;
            }
            o.elendi[enIyi] = 1;
            if (o.ilkYanlis < 0)
                o.ilkYanlis = enIyi;
            o.tahminSayisi++;
            if (o.tahminSayisi >= TAHMIN_SINIRI)
                break;
            printf("\x1b[2mTamam, %s değil. Devam edelim.\x1b[0m\n", hayvanlar[enIyi].ad);
            continue;
        }

        /* Soru sor; gecerli bir cevap gelene kadar komutlari isle */
        char satir[MAKS_SATIR];
        Cevap cevap = BILMIYORUM;
        int adimBitti = 0;
        while (!adimBitti)
        {
            printf("\n\x1b[2m%2d.\x1b[0m \x1b[1;96m%s\x1b[0m \x1b[2m(e/h/m/p/b)\x1b[0m ", o.cevaplar.tepe + 1, sorular[soru]);
            if (!satirOku(satir, sizeof(satir)))
            {
                sonuc = EL_GIRIS_BITTI;
                goto bitis;
            }
            switch (girdiCoz(satir, &cevap))
            {
            case KOMUT_CEVAP:
                cevapEkle(&o, soru, cevap);
                dagilimKur(&o);
                dagilimGoster(&o, 3);
                adimBitti = 1;
                break;
            case KOMUT_GERI:
                if (o.cevaplar.tepe == 0)
                {
                    printf("\x1b[2mGeri alınacak cevap yok.\x1b[0m\n");
                }
                else
                {
                    CevapKaydi son = o.cevaplar.veri[--o.cevaplar.tepe]; /* pop */
                    o.soruldu[son.soru] = 0;
                    printf("\x1b[2mGeri aldım: %s\x1b[0m\n", sorular[son.soru]);
                    adimBitti = 1;
                }
                break;
            case KOMUT_NEDEN:
                soruyuAcikla(&o, soru);
                dagilimKur(&o); /* gecici dizi kullanildi */
                break;
            case KOMUT_TAHMIN:
                tahminIstendi = 1;
                adimBitti = 1;
                break;
            case KOMUT_CIK:
                sonuc = EL_CIKIS;
                goto bitis;
            case KOMUT_YARDIM:
                yardimYaz();
                break;
            default:
                printf("\x1b[2mAnlamadım. Komutlar için ? yaz.\x1b[0m\n");
                break;
            }
        }
    }

    toplamOyun++;
    if (bulunan >= 0)
    {
        kazanilanOyun++;
        printf("\n\x1b[1;92m");
        daktilo("Bildim!", 50);
        printf("\x1b[0m %d soruda buldum. Düşünce zincirim:\n\n", o.cevaplar.tepe);
        dusunceZinciriYaz(&o, bulunan);
        cevaplariOgren(&o, bulunan, 1.0);
        hayvanlar[bulunan].oyun += 1;
        if (!eksikBilgiSor(bulunan))
            sonuc = EL_GIRIS_BITTI;
        kaydetVeUyar();
    }
    else
    {
        printf("\n\x1b[1;91mBilemedim.\x1b[0m Bana öğretir misin?\n\n");
        if (yenilgidenOgren(&o))
            kaydetVeUyar();
        else
            sonuc = EL_GIRIS_BITTI; /* yarim kalan oyun sayilmaz, diskteki bilgi degismez */
    }

bitis:
    oturumBitir(&o);
    return sonuc;
}

/* ---------- ID3 karar agaci: gosterim ve karsilastirma icin ----------
 * Her hayvan tek satir oldugu icin bir grubun entropisi log2(n)'dir.
 * Her adimda bilgi kazanci en yuksek soru secilir.
 */

typedef struct Dugum
{
    int soru;   /* yaprakta -1 */
    int hayvan; /* yaprakta hayvan indeksi */
    struct Dugum *evet, *hayir;
} Dugum;

/* Egitim matrisi: 1 = evet, 0 = hayir ya da bilinmiyor */
char *egitimVerisi = NULL;
#define EGITIM(h, s) egitimVerisi[(size_t)(h) * soruSayisi + (s)]

Dugum *dugumOlustur(int soru, int hayvan, Dugum *evet, Dugum *hayir)
{
    Dugum *d = malloc(sizeof(Dugum));
    d->soru = soru;
    d->hayvan = hayvan;
    d->evet = evet;
    d->hayir = hayir;
    return d;
}

/* Postorder: once cocuklari, sonra kendisini serbest birak */
void agacSil(Dugum *d)
{
    if (d == NULL)
        return;
    agacSil(d->evet);
    agacSil(d->hayir);
    free(d);
}

void egitimVerisiKur()
{
    free(egitimVerisi);
    egitimVerisi = malloc((size_t)hayvanSayisi * (soruSayisi > 0 ? soruSayisi : 1));
    for (int h = 0; h < hayvanSayisi; h++)
        for (int s = 0; s < soruSayisi; s++)
            EGITIM(h, s) = !hucreBilinmiyor(h, s) && evetOlasiligi(h, s) >= 0.5;
}

Dugum *agacEgit(int *satirlar, int n)
{
    if (n == 1)
        return dugumOlustur(-1, satirlar[0], NULL, NULL);

    int enIyi = -1;
    double enAzEntropi = 0;
    for (int s = 0; s < soruSayisi; s++)
    {
        int e = 0;
        for (int i = 0; i < n; i++)
            e += EGITIM(satirlar[i], s);
        int h = n - e;
        if (e == 0 || h == 0)
            continue;
        double kalan = (double)e / n * log2(e) + (double)h / n * log2(h);
        if (enIyi < 0 || kalan < enAzEntropi - 1e-12)
        {
            enIyi = s;
            enAzEntropi = kalan;
        }
    }
    if (enIyi < 0)
        return dugumOlustur(-1, satirlar[0], NULL, NULL); /* ayrilamayan hayvanlar */

    int *evetler = malloc(n * sizeof(int));
    int *hayirlar = malloc(n * sizeof(int));
    int e = 0, h = 0;
    for (int i = 0; i < n; i++)
    {
        if (EGITIM(satirlar[i], enIyi))
            evetler[e++] = satirlar[i];
        else
            hayirlar[h++] = satirlar[i];
    }
    Dugum *evetDali = agacEgit(evetler, e);
    Dugum *hayirDali = agacEgit(hayirlar, h);
    free(evetler);
    free(hayirlar);
    return dugumOlustur(enIyi, -1, evetDali, hayirDali);
}

Dugum *agacKur()
{
    egitimVerisiKur();
    int *satirlar = malloc(hayvanSayisi * sizeof(int));
    for (int i = 0; i < hayvanSayisi; i++)
        satirlar[i] = i;
    Dugum *kok = agacEgit(satirlar, hayvanSayisi);
    free(satirlar);
    return kok;
}

#define DIKEY "\xE2\x94\x82   " /* "│   " */
#define BOS "    "

/* yon: 0 = kok, 1 = evet cocugu (ustte), 2 = hayir cocugu (altta) */
void agacCiz(Dugum *d, const char *onek, int yon)
{
    char yeniOnek[2048];

    if (d->soru >= 0)
    {
        snprintf(yeniOnek, sizeof(yeniOnek), "%s%s", onek, yon == 0 ? "" : yon == 2 ? DIKEY
                                                                                    : BOS);
        agacCiz(d->evet, yeniOnek, 1);
    }

    printf("\x1b[2m%s", onek);
    if (yon == 1)
        printf("\xE2\x94\x8C\xE2\x94\x80\x1b[0;92mE\x1b[0;2m "); /* ┌─E */
    else if (yon == 2)
        printf("\xE2\x94\x94\xE2\x94\x80\x1b[0;91mH\x1b[0;2m "); /* └─H */
    printf("\x1b[0m");

    if (d->soru < 0)
        printf("\x1b[1;93m%s\x1b[0m\n", hayvanlar[d->hayvan].ad);
    else
        printf("\x1b[96m%s\x1b[0m\n", sorular[d->soru]);

    if (d->soru >= 0)
    {
        snprintf(yeniOnek, sizeof(yeniOnek), "%s%s", onek, yon == 0 ? "" : yon == 1 ? DIKEY
                                                                                    : BOS);
        agacCiz(d->hayir, yeniOnek, 2);
    }
}

void derinlikTopla(Dugum *d, int derinlik, int *enDerin, long *toplam, int *yaprak)
{
    if (d->soru < 0)
    {
        *toplam += derinlik;
        (*yaprak)++;
        if (derinlik > *enDerin)
            *enDerin = derinlik;
        return;
    }
    derinlikTopla(d->evet, derinlik + 1, enDerin, toplam, yaprak);
    derinlikTopla(d->hayir, derinlik + 1, enDerin, toplam, yaprak);
}

void agacKomutu()
{
    Dugum *kok = agacKur();
    int enDerin = 0, yaprak = 0;
    long toplam = 0;
    derinlikTopla(kok, 0, &enDerin, &toplam, &yaprak);
    printf("\n");
    agacCiz(kok, "", 0);
    printf("\n\x1b[1;97m%d hayvan.\x1b[0m Bu ağaçla bir hayvanı bulmak ortalama %.1f, en fazla %d soru sürer.\n",
           yaprak, (double)toplam / yaprak, enDerin);
    if (yaprak < hayvanSayisi)
        printf("\x1b[1;93m%d hayvan\x1b[0m bilinen cevaplarla ayrılamıyor, oyunda daha çok cevap gerekiyor.\n", hayvanSayisi - yaprak);
    printf("\x1b[2mNot: Oyun bu ağacı değil, olasılık motorunu kullanır. Ağaç sadece gösterim ve karşılaştırma içindir.\x1b[0m\n");
    agacSil(kok);
}

/* ---------- Olcum: yanlis cevaplara karsi dayaniklilik ----------
 * Simule oyuncu bir hayvan tutar ve her soruya "gurultu" olasiligiyla yanlis cevap
 * verir. Ayni oyuncu hem karar agacina hem Bayes motoruna karsi oynar.
 * "gizli" oraninda hucre iki modelden de saklanir; oyuncu gercegi bilmeye devam eder.
 */

/* Gercek cevap: bilinmeyen hucrede oyuncu yazi tura atar */
Cevap simuleCevap(const char *gercek, int h, int s, double gurultu)
{
    int d = gercek[(size_t)h * soruSayisi + s];
    if (d < 0)
        d = rand() % 2;
    if ((double)rand() / RAND_MAX < gurultu)
        d = !d;
    return d ? EVET : HAYIR;
}

typedef struct
{
    int oyun;
    int agacDogru;
    long agacSoru;
    int bayesIlk;
    int bayesUc;
    long bayesSoru;
} OlcumSonucu;

void olcumYap(const char *gercek, double gurultu, double gizli, int tekrar, OlcumSonucu *r)
{
    memset(r, 0, sizeof(*r));

    /* Gizli hucreleri modelin gorecegi kopyadan sil */
    double *asilEvet = evetSay, *asilHayir = hayirSay;
    size_t boyut = (size_t)hayvanKapasite * soruKapasite;
    double *gizliEvet = malloc(boyut * sizeof(double));
    double *gizliHayir = malloc(boyut * sizeof(double));
    memcpy(gizliEvet, evetSay, boyut * sizeof(double));
    memcpy(gizliHayir, hayirSay, boyut * sizeof(double));
    evetSay = gizliEvet;
    hayirSay = gizliHayir;
    for (int h = 0; h < hayvanSayisi; h++)
        for (int s = 0; s < soruSayisi; s++)
            if ((double)rand() / RAND_MAX < gizli)
                HUCRE(evetSay, h, s) = HUCRE(hayirSay, h, s) = 0;

    Dugum *kok = agacKur();

    Oturum o;
    for (int t = 0; t < tekrar; t++)
    {
        for (int hedef = 0; hedef < hayvanSayisi; hedef++)
        {
            r->oyun++;

            /* Karar agaci: tek yol, tek tahmin */
            Dugum *d = kok;
            while (d->soru >= 0)
            {
                d = simuleCevap(gercek, hedef, d->soru, gurultu) == EVET ? d->evet : d->hayir;
                r->agacSoru++;
            }
            if (d->hayvan == hedef)
                r->agacDogru++;

            /* Bayes: oyundaki kurallarin aynisi */
            oturumBaslat(&o);
            while (1)
            {
                int enIyi = dagilimKur(&o);
                if (enIyi < 0)
                    break;
                int soru = soruSec(&o, 0);
                if (tahminZamaniMi(&o, enIyi, soru))
                {
                    if (enIyi == hedef)
                    {
                        if (o.tahminSayisi == 0)
                            r->bayesIlk++;
                        r->bayesUc++;
                        break;
                    }
                    o.elendi[enIyi] = 1;
                    if (++o.tahminSayisi >= TAHMIN_SINIRI)
                        break;
                    continue;
                }
                cevapEkle(&o, soru, simuleCevap(gercek, hedef, soru, gurultu));
            }
            r->bayesSoru += o.cevaplar.tepe;
            oturumBitir(&o);
        }
    }

    agacSil(kok);
    evetSay = asilEvet;
    hayirSay = asilHayir;
    free(gizliEvet);
    free(gizliHayir);
}

/* %95 guven araligi (normal yaklasim), yuzde puan */
double guvenAraligi(int basari, int n)
{
    double p = (double)basari / n;
    return 196.0 * sqrt(p * (1 - p) / n);
}

void olcumSatiri(const char *etiket, const OlcumSonucu *r)
{
    printf("  %-8s  %5.1f%% \x1b[2m±%3.1f\x1b[0m  %4.1f soru   \x1b[1m%5.1f%%\x1b[0m \x1b[2m±%3.1f\x1b[0m  %5.1f%% \x1b[2m±%3.1f\x1b[0m  %4.1f soru\n", etiket,
           100.0 * r->agacDogru / r->oyun, guvenAraligi(r->agacDogru, r->oyun), (double)r->agacSoru / r->oyun,
           100.0 * r->bayesIlk / r->oyun, guvenAraligi(r->bayesIlk, r->oyun),
           100.0 * r->bayesUc / r->oyun, guvenAraligi(r->bayesUc, r->oyun), (double)r->bayesSoru / r->oyun);
    fflush(stdout);
}

void testKomutu(int tekrar)
{
    char *gercek = malloc((size_t)hayvanSayisi * (soruSayisi > 0 ? soruSayisi : 1));
    for (int h = 0; h < hayvanSayisi; h++)
        for (int s = 0; s < soruSayisi; s++)
            gercek[(size_t)h * soruSayisi + s] = hucreBilinmiyor(h, s) ? -1 : evetOlasiligi(h, s) >= 0.5;

    srand(12345); /* ayni sonuc tekrar uretilebilsin */

    printf("\n\x1b[1;97m%d hayvan, %d soru.\x1b[0m Her satır %d simüle oyun (tohum sabit).\n", hayvanSayisi, soruSayisi, tekrar * hayvanSayisi);
    printf("Ağaç tek tahmin yapar. Bayes en fazla %d soru ve %d tahmin kullanır.\n\n", OYUN_SORU_SINIRI, TAHMIN_SINIRI);

    const char *baslik = "            Karar ağacı              Bayes: ilk tahmin  3 tahminde      soru";
    printf("\x1b[1;97mOyuncu yanlış cevap verirse\x1b[0m\n\x1b[2m  yanlış %s\x1b[0m\n", baslik + 8);
    double gurultuler[] = {0.0, 0.05, 0.10, 0.20};
    OlcumSonucu r;
    for (int i = 0; i < 4; i++)
    {
        char etiket[16];
        snprintf(etiket, sizeof(etiket), "%%%.0f", 100 * gurultuler[i]);
        olcumYap(gercek, gurultuler[i], 0.0, tekrar, &r);
        olcumSatiri(etiket, &r);
    }

    printf("\n\x1b[1;97mVeri eksikse\x1b[0m (hücrelerin bir kısmı modelden gizlenir, oyuncu %%5 yanlış yapar)\n\x1b[2m  eksik %s\x1b[0m\n", baslik + 7);
    double gizliler[] = {0.10, 0.20, 0.40};
    for (int i = 0; i < 3; i++)
    {
        char etiket[16];
        snprintf(etiket, sizeof(etiket), "%%%.0f", 100 * gizliler[i]);
        olcumYap(gercek, 0.05, gizliler[i], tekrar, &r);
        olcumSatiri(etiket, &r);
    }
    printf("\n\x1b[2mBu oyuncu rastgele hata yapan bir simülasyondur, gerçek insanlar farklı davranabilir.\x1b[0m\n");
    free(gercek);
}

/* ---------- Diger komutlar ---------- */

int adiCoz(const char *ad)
{
    int h = tabloBul(&hayvanTablosu, ad);
    if (h >= 0)
        return h;
    h = enYakinHayvan(ad);
    if (h >= 0)
        printf("\x1b[2m\"%s\" bulunamadı, %s olarak aldım.\x1b[0m\n", ad, hayvanlar[h].ad);
    else
        printf("\x1b[1;91m\"%s\" adında bir hayvan bilmiyorum.\x1b[0m\n", ad);
    return h;
}

void bilgiKomutu(int h)
{
    int evet = 0, hayir = 0, bilinmeyen = 0;
    printf("\n\x1b[1;97m%s\x1b[0m \x1b[2m(%.0f kez tutuldu)\x1b[0m\n\n", hayvanlar[h].ad, hayvanlar[h].oyun);
    for (int s = 0; s < soruSayisi; s++)
    {
        if (hucreBilinmiyor(h, s))
        {
            bilinmeyen++;
            continue;
        }
        double p = evetOlasiligi(h, s);
        if (p >= 0.5)
        {
            evet++;
            printf("  \x1b[92m%3.0f%% evet\x1b[0m  %s\n", 100 * p, sorular[s]);
        }
        else
        {
            hayir++;
        }
    }
    printf("\n  \x1b[2m%d sorunun cevabı evet, %d tanesi hayır, %d tanesi bilinmiyor.\x1b[0m\n", evet, hayir, bilinmeyen);
}

/* Iki hayvanin ortak bilinen sorulardaki ortalama cevap farki */
double hayvanFarki(int a, int b)
{
    double toplam = 0;
    int adet = 0;
    for (int s = 0; s < soruSayisi; s++)
    {
        if (hucreBilinmiyor(a, s) || hucreBilinmiyor(b, s))
            continue;
        toplam += fabs(evetOlasiligi(a, s) - evetOlasiligi(b, s));
        adet++;
    }
    return adet > 0 ? toplam / adet : 1.0;
}

void benzerKomutu(int h)
{
    double *benzerlik = malloc(hayvanSayisi * sizeof(double));
    for (int i = 0; i < hayvanSayisi; i++)
        benzerlik[i] = i == h ? -1.0 : 1.0 - hayvanFarki(h, i);

    int enIyiler[5];
    int n = enIyileriBul(benzerlik, hayvanSayisi, 5, enIyiler);
    printf("\n\x1b[1;97m%s\x1b[0m hayvanına en çok benzeyenler:\n\n", hayvanlar[h].ad);
    for (int i = 0; i < n; i++)
    {
        if (benzerlik[enIyiler[i]] < 0)
            break;
        printf("  ");
        cubukYaz(benzerlik[enIyiler[i]], 18, 220);
        printf(" %3.0f%% %s\n", 100 * benzerlik[enIyiler[i]], hayvanlar[enIyiler[i]].ad);
    }
    free(benzerlik);
}

void istatistikKomutu()
{
    printf("\n\x1b[1;97m%d hayvan, %d soru.\x1b[0m\n", hayvanSayisi, soruSayisi);
    if (toplamOyun == 0)
    {
        printf("Henüz hiç oynamadık.\n");
    }
    else
    {
        printf("%d oyun, %d bilinen, başarı %%%.0f.\n", toplamOyun, kazanilanOyun, 100.0 * kazanilanOyun / toplamOyun);
    }

    double *oyunlar = malloc(hayvanSayisi * sizeof(double));
    int bosHucre = 0;
    for (int h = 0; h < hayvanSayisi; h++)
    {
        oyunlar[h] = hayvanlar[h].oyun;
        for (int s = 0; s < soruSayisi; s++)
            bosHucre += hucreBilinmiyor(h, s);
    }
    int enIyiler[5];
    int n = enIyileriBul(oyunlar, hayvanSayisi, 5, enIyiler);
    if (toplamOyun > 0)
    {
        printf("\nEn çok tutulanlar:\n");
        for (int i = 0; i < n && oyunlar[enIyiler[i]] > 0; i++)
            printf("  %3.0f  %s\n", oyunlar[enIyiler[i]], hayvanlar[enIyiler[i]].ad);
    }
    long toplamHucre = (long)hayvanSayisi * soruSayisi;
    printf("\n\x1b[2mBilgi tabanı %%%.0f dolu (%d boş hücre).\x1b[0m\n",
           toplamHucre > 0 ? 100.0 * (toplamHucre - bosHucre) / toplamHucre : 0.0, bosHucre);
    free(oyunlar);
}

int dosyaVarMi(const char *yol)
{
    FILE *d = fopen(yol, "r");
    if (d == NULL)
        return 0;
    fclose(d);
    return 1;
}

/* Dosyayi yedege kopyala; yoksa basarili sayilir */
int dosyaYedekle(const char *kaynakYol, const char *hedefYol)
{
    FILE *kaynak = fopen(kaynakYol, "rb");
    if (kaynak == NULL)
        return 1;
    FILE *hedef = fopen(hedefYol, "wb");
    if (hedef == NULL)
    {
        fclose(kaynak);
        return 0;
    }
    char tampon[4096];
    size_t n;
    int hatasiz = 1;
    while ((n = fread(tampon, 1, sizeof(tampon), kaynak)) > 0)
        if (fwrite(tampon, 1, n, hedef) != n)
            hatasiz = 0;
    fclose(kaynak);
    if (fclose(hedef) != 0)
        hatasiz = 0;
    return hatasiz;
}

/* Bilgiyi veri setinden bastan kur. Onay ve yedek olmadan mevcut bilgiye dokunmaz. */
int egitKomutu(const char *yol)
{
    bilgiBaslat();
    int tamam = veriSetiOku(yol);
    if (!tamam)
    {
        bilgiSil();
        return 1;
    }
    if (dosyaVarMi(BILGI_DOSYASI))
    {
        printf("Oyunda öğrendiklerim silinir, eskisini %s olarak saklarım.\n", ONCEKI_DOSYA);
        printf("\x1b[2mÖğrendiklerimi korumak için önce: akil.exe disari\x1b[0m\n");
        if (evetHayirSor("Bilgi tabanı veri setinden yeniden kurulsun mu?") != 1)
        {
            printf("Tamam, hiçbir şeye dokunmadım.\n");
            bilgiSil();
            return 1;
        }
        if (!dosyaYedekle(BILGI_DOSYASI, ONCEKI_DOSYA))
        {
            printf("\x1b[1;91mYedek alınamadı, hiçbir şeye dokunmadım.\x1b[0m\n");
            bilgiSil();
            return 1;
        }
    }

    int sonuc = bilgiKaydet() ? 0 : 1;
    if (sonuc == 0)
        printf("\x1b[1;92mEğitim bitti.\x1b[0m %d hayvan, %d soru %s dosyasına yazıldı.\n", hayvanSayisi, soruSayisi, BILGI_DOSYASI);
    else
        printf("\x1b[1;91m%s dosyasına yazılamadı.\x1b[0m\n", BILGI_DOSYASI);
    bilgiSil();
    return sonuc;
}

/* Bilgi tabanini CSV olarak yaz: ogrenilenler veri setine donusur */
int disariKomutu(const char *yol)
{
    if (dosyaVarMi(yol))
    {
        char soru[4300];
        snprintf(soru, sizeof(soru), "%s zaten var, üzerine yazılsın mı?", yol);
        if (evetHayirSor(soru) != 1)
        {
            printf("Tamam, hiçbir şey yazmadım.\n");
            return 1;
        }
    }
    FILE *d = fopen(yol, "w");
    if (d == NULL)
    {
        printf("\x1b[1;91m%s açılamadı.\x1b[0m\n", yol);
        return 1;
    }
    fprintf(d, "hayvan");
    for (int s = 0; s < soruSayisi; s++)
        fprintf(d, ",%s", sorular[s]);
    fputc('\n', d);
    for (int h = 0; h < hayvanSayisi; h++)
    {
        fprintf(d, "%s", hayvanlar[h].ad);
        for (int s = 0; s < soruSayisi; s++)
            fprintf(d, ",%s", hucreBilinmiyor(h, s) ? "?" : evetOlasiligi(h, s) >= 0.5 ? "e"
                                                                                       : "h");
        fputc('\n', d);
    }
    int hatasiz = !ferror(d);
    if (fclose(d) != 0)
        hatasiz = 0;
    if (hatasiz)
        printf("\x1b[1;92m%d hayvan, %d soru\x1b[0m %s dosyasına yazıldı.\n", hayvanSayisi, soruSayisi, yol);
    else
        printf("\x1b[1;91m%s dosyasına yazılamadı.\x1b[0m\n", yol);
    return hatasiz ? 0 : 1;
}

void hafizayiSifirla()
{
    if (!dosyaVarMi(BILGI_DOSYASI) && !dosyaVarMi(ESKI_AGAC_DOSYASI))
    {
        printf("Silinecek bir şey yok, henüz bir şey öğrenmedim.\n");
        return;
    }
    if (evetHayirSor("Öğrendiğim her şeyi unutayım mı?") != 1)
    {
        printf("Tamam, hiçbir şey silmedim.\n");
        return;
    }
    if (dosyaVarMi(BILGI_DOSYASI))
    {
        remove(ONCEKI_DOSYA);
        if (rename(BILGI_DOSYASI, ONCEKI_DOSYA) != 0)
        {
            printf("\x1b[1;91m%s kaldırılamadı.\x1b[0m\n", BILGI_DOSYASI);
            return;
        }
    }
    /* Eski agac kalirsa icindeki hayvanlar bir sonraki acilista geri gelir */
    if (dosyaVarMi(ESKI_AGAC_DOSYASI))
    {
        remove(ESKI_AGAC_YEDEGI);
        if (rename(ESKI_AGAC_DOSYASI, ESKI_AGAC_YEDEGI) != 0)
        {
            printf("\x1b[1;91m%s kaldırılamadı.\x1b[0m\n", ESKI_AGAC_DOSYASI);
            return;
        }
    }
    printf("Her şeyi unuttum, veri setinden başlıyoruz. Yedek: %s\n", ONCEKI_DOSYA);
}

void kullanimYaz()
{
    printf("\nKomutlar:\n"
           "  akil.exe              oyna\n"
           "  akil.exe test [n]     doğruluğu ölç (n: hayvan başına oyun, varsayılan 20)\n"
           "  akil.exe agac         bilgileri karar ağacı olarak çiz\n"
           "  akil.exe bilgi kedi   bir hayvan hakkında bilinenler\n"
           "  akil.exe benzer kedi  en çok benzeyen hayvanlar\n"
           "  akil.exe istatistik   oyun istatistikleri\n"
           "  akil.exe egit [csv]   bilgiyi veri setinden baştan kur\n"
           "  akil.exe disari [csv] öğrenilenleri veri seti olarak yaz\n"
           "  akil.exe sifirla      öğrenilenleri unut\n");
}

/* Kullanicinin verdigi yol, klasor degismeden once tam yola cevrilir */
void tamYolYap(const char *girdi, char *cikti, int boyut)
{
#ifdef _WIN32
    if (_fullpath(cikti, girdi, boyut) == NULL)
        snprintf(cikti, boyut, "%s", girdi);
#else
    /* realpath var olmayan dosyada calismaz: goreli yol oldugu gibi kalirsa
       program klasorune gore cozulur */
    (void)boyut;
    if (realpath(girdi, cikti) == NULL)
        snprintf(cikti, boyut, "%s", girdi);
#endif
}

int main(int argc, char *argv[])
{
    const char *komut = argc > 1 ? argv[1] : "";
    static char dosyaYolu[4096];
    if (argc > 2)
        tamYolYap(argv[2], dosyaYolu, sizeof(dosyaYolu));

    programKlasorunaGec();
    terminalHazirla();
    srand((unsigned)time(NULL));

    printf("\x1b[1;95m");
    daktilo("Akıl Okuyucu", 50);
    printf("\x1b[0m\n");

    int sonuc = 0;

    if (strcmp(komut, "egit") == 0)
    {
        sonuc = egitKomutu(argc > 2 ? dosyaYolu : VERI_DOSYASI);
    }
    else if (strcmp(komut, "sifirla") == 0)
    {
        hafizayiSifirla();
    }
    else if (komut[0] != '\0' && strcmp(komut, "test") != 0 && strcmp(komut, "agac") != 0 && strcmp(komut, "bilgi") != 0 &&
             strcmp(komut, "benzer") != 0 && strcmp(komut, "istatistik") != 0 && strcmp(komut, "disari") != 0)
    {
        if (strcmp(komut, "yardim") != 0)
            printf("\x1b[1;91m\"%s\" komutunu bilmiyorum.\x1b[0m\n", komut);
        kullanimYaz();
        sonuc = strcmp(komut, "yardim") == 0 ? 0 : 1;
    }
    else if (!bilgiYukle())
    {
        printf("\x1b[1;91mBilgi tabanı kurulamadı, %s dosyasını düzeltmen gerekiyor.\x1b[0m\n", VERI_DOSYASI);
        sonuc = 1;
    }
    else
    {
        if (strcmp(komut, "test") == 0)
        {
            int tekrar = argc > 2 ? atoi(argv[2]) : 20;
            testKomutu(tekrar > 0 ? tekrar : 20);
        }
        else if (strcmp(komut, "agac") == 0)
        {
            agacKomutu();
        }
        else if (strcmp(komut, "istatistik") == 0)
        {
            istatistikKomutu();
        }
        else if (strcmp(komut, "disari") == 0)
        {
            sonuc = disariKomutu(argc > 2 ? dosyaYolu : DISARI_DOSYASI);
        }
        else if (strcmp(komut, "bilgi") == 0 || strcmp(komut, "benzer") == 0)
        {
            int h = argc > 2 ? adiCoz(argv[2]) : -1;
            if (argc <= 2)
                printf("Hangi hayvan? Örnek: akil.exe %s kedi\n", komut);
            if (h < 0)
                sonuc = 1;
            else if (komut[1] == 'i')
                bilgiKomutu(h);
            else
                benzerKomutu(h);
        }
        else
        {
            printf("%d hayvan biliyorum.\n", hayvanSayisi);
            while (1)
            {
                ElSonucu el = elOyna();
                if (el != EL_DEVAM)
                    break;
                printf("\n");
                if (evetHayirSor("Bir daha oynayalım mı?") != 1)
                    break;
            }
        }
        free(egitimVerisi);
        bilgiSil();
    }

    fflush(stdout);
    return sonuc;
}
