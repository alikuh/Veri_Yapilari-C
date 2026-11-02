/*
 * akil.c - Akil Okuyucu
 *
 * Aklindan bir hayvan tut; program evet/hayir sorulariyla tahmin eder.
 * Yanilirsa senden ogrenir ve ogrendigini unutmaz.
 * Derle:  gcc -Wall -O2 akil.c -o akil.exe   (Linux'ta sona -lm ekle)
 * Calistir: .\akil.exe           (oyna)
 *           .\akil.exe egit      (hayvanlar.csv ile ID3 karar agaci egit)
 *           .\akil.exe agac      (bildiklerini agac olarak goster)
 *           .\akil.exe sifirla   (ogrendiklerini unut, onay ister)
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

#define MAKS_SATIR 256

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
}

/* Metni daktilo gibi harf harf yaz. Devam baytlari (10xxxxxx) bir onceki harfe
   ait oldugu icin onlardan sonra beklenmez: Turkce harfler ortadan bolunmez. */
void daktilo(const char *metin, int gecikme)
{
    for (const unsigned char *p = (const unsigned char *)metin; *p; p++)
    {
        putchar(*p);
        if ((p[1] & 0xC0) != 0x80)
        {
            fflush(stdout);
            bekle(gecikme);
        }
    }
}

void dusun()
{
    printf("\n\x1b[2m");
    daktilo("Hmm", 120);
    for (int i = 0; i < 3; i++)
    {
        putchar('.');
        fflush(stdout);
        bekle(350);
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
    int gereken = bas >= 0xF0 ? 4 : bas >= 0xE0 ? 3 : bas >= 0xC0 ? 2 : 1;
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

/* ---------- Karar agaci ----------
 * Ic dugum bir sorudur, yaprak bir hayvandir.
 * Her soru dugumunun iki cocugu vardir: evet ve hayir.
 */

typedef struct Dugum
{
    char *metin;
    struct Dugum *evet, *hayir;
} Dugum;

Dugum *dugumOlustur(const char *metin, Dugum *evet, Dugum *hayir)
{
    Dugum *d = malloc(sizeof(Dugum));
    d->metin = malloc(strlen(metin) + 1);
    strcpy(d->metin, metin);
    d->evet = evet;
    d->hayir = hayir;
    return d;
}

int yaprakMi(Dugum *d)
{
    return d->evet == NULL;
}

/* Postorder: once cocuklari, sonra kendisini serbest birak */
void agacSil(Dugum *d)
{
    if (d == NULL)
        return;
    agacSil(d->evet);
    agacSil(d->hayir);
    free(d->metin);
    free(d);
}

/* ---------- Agacin okunmasi: preorder ----------
 * Her satir "S|soru" ya da "C|cevap". Bir soruyu once evet dali, sonra hayir
 * dali izler. Yapraklar ayrica isaretli oldugu icin bu sira agaci tam belirler.
 */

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

/* Satirlar ya hazir diziden ya da dosyadan gelir; okuyucu farki bilmez */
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

#define MAKS_DERINLIK 500

/* Bozuk ya da eksik veride NULL doner. Derinlik siniri, bozuk bir dosyanin
   ozyinelemeyi tasirip programi dusurmesini engeller. */
Dugum *agacOku(Kaynak *k, int derinlik)
{
    char satir[MAKS_SATIR + 8];
    if (derinlik > MAKS_DERINLIK || !sonrakiSatir(k, satir, sizeof(satir)))
        return NULL;
    if (strlen(satir) < 3 || satir[1] != '|')
        return NULL;

    if (satir[0] == 'C')
        return dugumOlustur(satir + 2, NULL, NULL);
    if (satir[0] != 'S')
        return NULL;

    Dugum *evet = agacOku(k, derinlik + 1);
    if (evet == NULL)
        return NULL;
    Dugum *hayir = agacOku(k, derinlik + 1);
    if (hayir == NULL)
    {
        agacSil(evet);
        return NULL;
    }
    return dugumOlustur(satir + 2, evet, hayir);
}

int yaprakSay(Dugum *d)
{
    if (yaprakMi(d))
        return 1;
    return yaprakSay(d->evet) + yaprakSay(d->hayir);
}

/* ---------- Metin sadelestirme ---------- */

/* Kucuk harfe indirir, Turkce harfleri ASCII'ye cevirir, harf/rakam disini atar:
   "Kutup Ayısı!" -> "kutupayisi". Boylece yazim farklari ayni sayilir. */
void sadelestir(const char *girdi, char *cikti, int boyut)
{
    static const struct
    {
        unsigned char b1, b2;
        char harf;
    } turkce[] = {
        {0xC3, 0xA7, 'c'}, {0xC3, 0x87, 'c'}, {0xC3, 0xB6, 'o'}, {0xC3, 0x96, 'o'},
        {0xC3, 0xBC, 'u'}, {0xC3, 0x9C, 'u'}, {0xC4, 0x9F, 'g'}, {0xC4, 0x9E, 'g'},
        {0xC4, 0xB1, 'i'}, {0xC4, 0xB0, 'i'}, {0xC5, 0x9F, 's'}, {0xC5, 0x9E, 's'},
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

/* ---------- Yigin: kokten buraya gelirken sorulan sorular ---------- */

typedef struct
{
    Dugum *dugum;
    int cevap;
} YolAdimi;

typedef struct
{
    YolAdimi *veri;
    int tepe; /* eleman sayisi */
    int kapasite;
} Yigin;

void yiginOlustur(Yigin *y)
{
    y->kapasite = 16;
    y->tepe = 0;
    y->veri = malloc(y->kapasite * sizeof(YolAdimi));
}

void yiginEkle(Yigin *y, Dugum *dugum, int cevap) /* push */
{
    if (y->tepe == y->kapasite)
    {
        y->kapasite *= 2;
        y->veri = realloc(y->veri, y->kapasite * sizeof(YolAdimi));
    }
    y->veri[y->tepe++] = (YolAdimi){dugum, cevap};
}

void yiginCikar(Yigin *y) /* pop */
{
    y->tepe--;
}

void yiginYoket(Yigin *y)
{
    free(y->veri);
    y->veri = NULL;
    y->tepe = y->kapasite = 0;
}

/* Yigini alttan uste yaz: kokten yapraga dogru dusunce zinciri */
void yolYaz(Yigin *yol, const char *sonuc)
{
    for (int i = 0; i < yol->tepe; i++)
    {
        printf("  \x1b[2m%*s\x1b[0m%s -> %s\n", i * 2, "", yol->veri[i].dugum->metin,
               yol->veri[i].cevap ? "\x1b[92mevet\x1b[0m" : "\x1b[91mhayır\x1b[0m");
    }
    printf("  %*s\x1b[1;93m%s\x1b[0m\n", yol->tepe * 2, "", sonuc);
}

/* ---------- Hash tablosu: sadelestirilmis ad -> yaprak ----------
 * Carpisan kayitlar ayni kovanin bagli listesinde durur (chaining).
 * Asal sayida kova, anahtarlari kovalara daha duzgun dagitir.
 */

#define KOVA_SAYISI 101

typedef struct Kayit
{
    char *anahtar;
    Dugum *yaprak;
    struct Kayit *sonraki;
} Kayit;

Kayit *kovalar[KOVA_SAYISI];

/* djb2: hash = hash * 33 + karakter */
unsigned hashHesapla(const char *anahtar)
{
    unsigned hash = 5381;
    for (const unsigned char *p = (const unsigned char *)anahtar; *p; p++)
        hash = hash * 33 + *p;
    return hash % KOVA_SAYISI;
}

Dugum *hashBul(const char *ad)
{
    char anahtar[MAKS_SATIR];
    sadelestir(ad, anahtar, sizeof(anahtar));
    for (Kayit *k = kovalar[hashHesapla(anahtar)]; k != NULL; k = k->sonraki)
        if (strcmp(k->anahtar, anahtar) == 0)
            return k->yaprak;
    return NULL;
}

/* Anahtar varsa yapragini gunceller, yoksa kovanin basina ekler */
void hashEkle(const char *ad, Dugum *yaprak)
{
    char anahtar[MAKS_SATIR];
    sadelestir(ad, anahtar, sizeof(anahtar));
    unsigned kova = hashHesapla(anahtar);
    for (Kayit *k = kovalar[kova]; k != NULL; k = k->sonraki)
    {
        if (strcmp(k->anahtar, anahtar) == 0)
        {
            k->yaprak = yaprak;
            return;
        }
    }
    Kayit *yeni = malloc(sizeof(Kayit));
    yeni->anahtar = malloc(strlen(anahtar) + 1);
    strcpy(yeni->anahtar, anahtar);
    yeni->yaprak = yaprak;
    yeni->sonraki = kovalar[kova];
    kovalar[kova] = yeni;
}

/* Agactaki tum yapraklari tabloya koy */
void hashDoldur(Dugum *d)
{
    if (yaprakMi(d))
    {
        hashEkle(d->metin, d);
        return;
    }
    hashDoldur(d->evet);
    hashDoldur(d->hayir);
}

void hashSil()
{
    for (int i = 0; i < KOVA_SAYISI; i++)
    {
        while (kovalar[i] != NULL)
        {
            Kayit *sonraki = kovalar[i]->sonraki;
            free(kovalar[i]->anahtar);
            free(kovalar[i]);
            kovalar[i] = sonraki;
        }
    }
}

/* ---------- Kalici hafiza ---------- */

#define HAFIZA_DOSYASI "akil.txt"
#define GECICI_DOSYA "akil.txt.tmp"
#define YEDEK_DOSYA "akil.txt.bozuk"
#define ONCEKI_DOSYA "akil.txt.onceki"

/* agacOku'nun tersi: once dugum, sonra evet dali, sonra hayir dali */
void agacYaz(Dugum *d, FILE *dosya)
{
    fprintf(dosya, "%c|%s\n", yaprakMi(d) ? 'C' : 'S', d->metin);
    if (!yaprakMi(d))
    {
        agacYaz(d->evet, dosya);
        agacYaz(d->hayir, dosya);
    }
}

/* Once gecici dosyaya yaz, sonra degistir: yarida kesilirse eski hafiza bozulmaz */
int hafizayaYaz(Dugum *kok)
{
    FILE *dosya = fopen(GECICI_DOSYA, "w");
    if (dosya == NULL)
        return 0;
    agacYaz(kok, dosya);
    int hatasiz = !ferror(dosya);
    if (fclose(dosya) != 0)
        hatasiz = 0;
    if (!hatasiz)
    {
        remove(GECICI_DOSYA);
        return 0;
    }
#ifdef _WIN32
    return MoveFileExA(GECICI_DOSYA, HAFIZA_DOSYASI, MOVEFILE_REPLACE_EXISTING) != 0;
#else
    return rename(GECICI_DOSYA, HAFIZA_DOSYASI) == 0;
#endif
}

/* Dosya yoksa NULL doner. Bozuksa ogrenilenler kaybolmasin diye yedeklenir,
   kullanici uyarilir ve yine NULL doner. */
Dugum *hafizadanOku()
{
    FILE *dosya = fopen(HAFIZA_DOSYASI, "r");
    if (dosya == NULL)
        return NULL;

    Kaynak kaynak = {NULL, 0, dosya};
    Dugum *kok = agacOku(&kaynak, 0);

    /* Agac bittikten sonra hala satir varsa dosya saglam degildir */
    char fazla[MAKS_SATIR + 8];
    if (kok != NULL && sonrakiSatir(&kaynak, fazla, sizeof(fazla)))
    {
        agacSil(kok);
        kok = NULL;
    }
    fclose(dosya);

    if (kok == NULL)
    {
        remove(YEDEK_DOSYA);
        if (rename(HAFIZA_DOSYASI, YEDEK_DOSYA) == 0)
            printf("\x1b[1;91mDikkat:\x1b[0m %s bozuk, %s olarak yedekledim ve baştan başlıyorum.\n",
                   HAFIZA_DOSYASI, YEDEK_DOSYA);
        else
            printf("\x1b[1;91mDikkat:\x1b[0m %s bozuk ve yedekleyemedim.\n", HAFIZA_DOSYASI);
    }
    return kok;
}

/* Ogrenilenleri siler; onay almadan hicbir sey yapmaz */
void hafizayiSifirla()
{
    FILE *dosya = fopen(HAFIZA_DOSYASI, "r");
    if (dosya == NULL)
    {
        printf("Silinecek bir şey yok, henüz bir şey öğrenmedim.\n");
        return;
    }
    fclose(dosya);

    if (evetHayirSor("Öğrendiğim her şeyi unutayım mı?") != 1)
    {
        printf("Tamam, hiçbir şey silmedim.\n");
        return;
    }
    if (remove(HAFIZA_DOSYASI) == 0)
        printf("Her şeyi unuttum. Baştan başlıyoruz.\n");
    else
        printf("\x1b[1;91m%s silinemedi.\x1b[0m\n", HAFIZA_DOSYASI);
}

/* ---------- Celiski bulma ---------- */

/* Yigin ile DFS: inerken push, sonuc yoksa geri donerken pop.
   Bulununca yigin kokten hedefe giden yolu tutar. */
int yolBul(Dugum *d, Dugum *hedef, Yigin *yol)
{
    if (d == hedef)
        return 1;
    if (yaprakMi(d))
        return 0;

    yiginEkle(yol, d, 1);
    if (yolBul(d->evet, hedef, yol))
        return 1;
    yiginCikar(yol);

    yiginEkle(yol, d, 0);
    if (yolBul(d->hayir, hedef, yol))
        return 1;
    yiginCikar(yol);
    return 0;
}

/* Kullanicinin yolu ile bilinen yaprağın yolu ayni kokten baslar; ilk farkli
   cevap, kullanicinin hayvanla celistigi sorudur. */
void celiskiGoster(Dugum *kok, Yigin *kullaniciYolu, Dugum *bilinen)
{
    Yigin dogruYol;
    yiginOlustur(&dogruYol);
    yolBul(kok, bilinen, &dogruYol);

    for (int i = 0; i < kullaniciYolu->tepe && i < dogruYol.tepe; i++)
    {
        if (kullaniciYolu->veri[i].cevap != dogruYol.veri[i].cevap)
        {
            printf("\n\x1b[1;93mYakaladım!\x1b[0m \"%s\" sorusuna \x1b[1m%s\x1b[0m dedin,\n",
                   dogruYol.veri[i].dugum->metin, kullaniciYolu->veri[i].cevap ? "evet" : "hayır");
            printf("ama bana öğretilene göre %s için cevap \x1b[1m%s\x1b[0m.\n",
                   bilinen->metin, dogruYol.veri[i].cevap ? "evet" : "hayır");
            break;
        }
    }
    printf("\n%s için bildiğim yol:\n\n", bilinen->metin);
    yolYaz(&dogruYol, bilinen->metin);
    yiginYoket(&dogruYol);
}

/* ---------- Ogrenme ---------- */

/* Bos olmayan bir metin ister. Giris bittiyse 0 doner. */
int metinSor(const char *soru, char *tampon, int boyut)
{
    while (1)
    {
        printf("\x1b[1;96m%s\x1b[0m ", soru);
        if (!satirOku(tampon, boyut))
            return 0;
        if (tampon[0] != '\0')
            return 1;
    }
}

/* Yaprak bir soruya donusur; eski hayvan ve yeni hayvan onun cocuklari olur.
   Agacin geri kalanina dokunulmaz: ogrenmek O(1). */
void yapragiBol(Dugum *yaprak, const char *soru, const char *yeniHayvan, int yeniIcinCevap)
{
    Dugum *eski = dugumOlustur(yaprak->metin, NULL, NULL);
    Dugum *yeni = dugumOlustur(yeniHayvan, NULL, NULL);

    free(yaprak->metin);
    yaprak->metin = malloc(strlen(soru) + 1);
    strcpy(yaprak->metin, soru);
    yaprak->evet = yeniIcinCevap ? yeni : eski;
    yaprak->hayir = yeniIcinCevap ? eski : yeni;

    /* Eski hayvanin yapragi artik baska bir dugum: tablo da guncellenmeli */
    hashEkle(eski->metin, eski);
    hashEkle(yeni->metin, yeni);
}

/* Tum cevaplar alinmadan agaca dokunulmaz: yarida kesilirse bilgi bozulmaz.
   Giris bittiyse 0 doner. */
int yenisiniOgren(Dugum *kok, Dugum *yaprak, Yigin *yol)
{
    char hayvan[MAKS_SATIR], soru[MAKS_SATIR], metin[MAKS_SATIR * 2 + 64];

    /* Yeni yapraklar okuyucunun sinirini asarsa dosya bir daha yuklenemez */
    if (yol->tepe + 1 > MAKS_DERINLIK)
    {
        printf("\x1b[1;93mBu dal çok derinleşti\x1b[0m, buraya yeni bir şey öğrenemiyorum.\n");
        return 1;
    }

    /* "!!!" gibi harfsiz bir ad sadelesince bos kalir ve hash anahtari olamaz */
    char sade[MAKS_SATIR];
    do
    {
        if (!metinSor("Peki hangi hayvandı?", hayvan, sizeof(hayvan)))
            return 0;
        sadelestir(hayvan, sade, sizeof(sade));
    } while (sade[0] == '\0');

    Dugum *bilinen = hashBul(hayvan);
    if (bilinen == yaprak)
    {
        printf("\n\x1b[1;93mDur bakalım!\x1b[0m Ben de tam olarak %s dedim, sen \"hayır\" dedin.\n", bilinen->metin);
        return 1;
    }
    if (bilinen != NULL)
    {
        celiskiGoster(kok, yol, bilinen);
        return 1;
    }

    snprintf(metin, sizeof(metin), "%s ile %s arasındaki farkı soran bir evet/hayır sorusu yaz:",
             hayvan, yaprak->metin);
    if (!metinSor(metin, soru, sizeof(soru)))
        return 0;

    snprintf(metin, sizeof(metin), "%s için bu sorunun cevabı evet mi?", hayvan);
    int cevap = evetHayirSor(metin);
    if (cevap < 0)
        return 0;

    yapragiBol(yaprak, soru, hayvan, cevap);
    printf("\n\x1b[1;92mÖğrendim!\x1b[0m Artık %s de biliyorum.\n", hayvan);
    if (!hafizayaYaz(kok))
        printf("\x1b[1;91mDikkat:\x1b[0m %s dosyasına yazamadım, program kapanınca bunu unuturum.\n", HAFIZA_DOSYASI);
    return 1;
}

/* ---------- Oyun ---------- */

/* Tek el. Giris bittiyse 0, oyun devam edebilirse 1 doner. */
int elOyna(Dugum *kok)
{
    printf("\n\x1b[1;97m");
    daktilo("Aklından bir hayvan tut.", 25);
    printf("\x1b[0m Hazır olunca sorulara cevap ver.\n\n");

    Yigin yol;
    yiginOlustur(&yol);

    Dugum *d = kok;
    while (!yaprakMi(d))
    {
        int cevap = evetHayirSor(d->metin);
        if (cevap < 0)
        {
            yiginYoket(&yol);
            return 0;
        }
        yiginEkle(&yol, d, cevap);
        d = cevap ? d->evet : d->hayir;
    }

    dusun();

    char tahmin[MAKS_SATIR + 32];
    snprintf(tahmin, sizeof(tahmin), "Tuttuğun hayvan: %s, doğru mu?", d->metin);
    int dogru = evetHayirSor(tahmin);
    if (dogru < 0)
    {
        yiginYoket(&yol);
        return 0;
    }
    if (dogru)
    {
        printf("\n\x1b[1;92m");
        daktilo("Bildim!", 60);
        printf("\x1b[0m Şöyle düşündüm:\n\n");
        yolYaz(&yol, d->metin);
    }
    else
    {
        printf("\n\x1b[1;91mBilemedim.\x1b[0m Bana öğretir misin?\n\n");
        if (!yenisiniOgren(kok, d, &yol))
        {
            yiginYoket(&yol);
            return 0;
        }
    }
    yiginYoket(&yol);
    return 1;
}

/* ---------- Agacin gosterilmesi ---------- */

#define DIKEY "\xE2\x94\x82   " /* "│   " */
#define BOS "    "

/* yon: 0 = kok, 1 = evet cocugu (ustte), 2 = hayir cocugu (altta) */
void agacCiz(Dugum *d, const char *onek, int yon)
{
    char yeniOnek[2048];

    if (!yaprakMi(d))
    {
        snprintf(yeniOnek, sizeof(yeniOnek), "%s%s", onek, yon == 0 ? "" : yon == 2 ? DIKEY : BOS);
        agacCiz(d->evet, yeniOnek, 1);
    }

    printf("\x1b[2m%s", onek);
    if (yon == 1)
        printf("\xE2\x94\x8C\xE2\x94\x80\x1b[0;92mE\x1b[0;2m "); /* ┌─E */
    else if (yon == 2)
        printf("\xE2\x94\x94\xE2\x94\x80\x1b[0;91mH\x1b[0;2m "); /* └─H */
    printf("\x1b[0m");

    if (yaprakMi(d))
        printf("\x1b[1;93m%s\x1b[0m\n", d->metin);
    else
        printf("\x1b[96m%s\x1b[0m\n", d->metin);

    if (!yaprakMi(d))
    {
        snprintf(yeniOnek, sizeof(yeniOnek), "%s%s", onek, yon == 0 ? "" : yon == 1 ? DIKEY : BOS);
        agacCiz(d->hayir, yeniOnek, 2);
    }
}

/* En derin yapragin derinligini ve yaprak derinliklerinin toplamini bulur */
void derinlikTopla(Dugum *d, int derinlik, int *enDerin, int *toplam)
{
    if (yaprakMi(d))
    {
        *toplam += derinlik;
        if (derinlik > *enDerin)
            *enDerin = derinlik;
        return;
    }
    derinlikTopla(d->evet, derinlik + 1, enDerin, toplam);
    derinlikTopla(d->hayir, derinlik + 1, enDerin, toplam);
}

void agacRaporu(Dugum *kok)
{
    int enDerin = 0, toplam = 0, hayvan = yaprakSay(kok);
    derinlikTopla(kok, 0, &enDerin, &toplam);

    agacCiz(kok, "", 0);
    printf("\n\x1b[1;97m%d hayvan, %d soru.\x1b[0m Bir hayvanı bulmak ortalama %.1f, en fazla %d soru sürer.\n",
           hayvan, hayvan - 1, (double)toplam / hayvan, enDerin);
}

/* ---------- Veri seti ----------
 * CSV: ilk satir "hayvan,soru1,soru2,...", diger satirlar "ad,e,h,...".
 */

#define MAKS_VERI 512
#define MAKS_OZELLIK 64
#define MAKS_CSV_SATIR 16384

typedef struct
{
    char *etiket;
    char deger[MAKS_OZELLIK]; /* her soru icin 1 = evet, 0 = hayir */
} VeriSatiri;

VeriSatiri veri[MAKS_VERI];
int veriSayisi = 0, ozellikSayisi = 0;
char *ozellikler[MAKS_OZELLIK];

char *metinKopyala(const char *s)
{
    char *kopya = malloc(strlen(s) + 1);
    strcpy(kopya, s);
    return kopya;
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

/* Hatali veride satir numarasiyla uyarir ve 0 doner */
int veriOku(const char *yol)
{
    FILE *dosya = fopen(yol, "r");
    if (dosya == NULL)
    {
        printf("\x1b[1;91m%s açılamadı.\x1b[0m\n", yol);
        return 0;
    }

    static char satir[MAKS_CSV_SATIR];
    char *alanlar[MAKS_OZELLIK + 2];
    char sade[MAKS_SATIR];
    int satirNo = 0, hatasiz = 1;

    while (hatasiz && fgets(satir, sizeof(satir), dosya) != NULL)
    {
        satirNo++;
        char *bas = satir;
        if (satirNo == 1 && strncmp(bas, "\xEF\xBB\xBF", 3) == 0)
            bas += 3; /* bazi editorlerin ekledigi UTF-8 imzasi */
        kirp(bas);
        if (bas[0] == '\0')
            continue;

        int n = alanlaraBol(bas, alanlar, MAKS_OZELLIK + 1);
        if (satirNo == 1)
        {
            if (n < 2 || n > MAKS_OZELLIK + 1)
            {
                printf("\x1b[1;91mBaşlık satırı:\x1b[0m 1 ile %d arasında soru olmalı.\n", MAKS_OZELLIK);
                hatasiz = 0;
                break;
            }
            ozellikSayisi = n - 1;
            for (int i = 0; i < ozellikSayisi; i++)
            {
                /* Hafiza dosyasi satiri bu uzunlugu asarsa geri okunamaz */
                if (alanlar[i + 1][0] == '\0' || strlen(alanlar[i + 1]) >= MAKS_SATIR)
                {
                    printf("\x1b[1;91mBaşlık satırı:\x1b[0m %d. soru boş ya da çok uzun.\n", i + 1);
                    hatasiz = 0;
                }
                ozellikler[i] = metinKopyala(alanlar[i + 1]);
            }
            continue;
        }

        if (n != ozellikSayisi + 1)
        {
            printf("\x1b[1;91mSatır %d:\x1b[0m %d sütun bekliyordum, %d buldum.\n", satirNo, ozellikSayisi + 1, n);
            hatasiz = 0;
            break;
        }
        if (veriSayisi == MAKS_VERI)
        {
            printf("\x1b[1;91mSatır %d:\x1b[0m en fazla %d satır okuyabilirim.\n", satirNo, MAKS_VERI);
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

        VeriSatiri *v = &veri[veriSayisi];
        for (int i = 0; i < ozellikSayisi && hatasiz; i++)
        {
            sadelestir(alanlar[i + 1], sade, sizeof(sade));
            if (strcmp(sade, "e") == 0 || strcmp(sade, "evet") == 0)
                v->deger[i] = 1;
            else if (strcmp(sade, "h") == 0 || strcmp(sade, "hayir") == 0)
                v->deger[i] = 0;
            else
            {
                printf("\x1b[1;91mSatır %d:\x1b[0m \"%s\" sorusunun değeri e ya da h olmalı.\n", satirNo, ozellikler[i]);
                hatasiz = 0;
            }
        }
        if (hatasiz)
        {
            v->etiket = metinKopyala(alanlar[0]);
            veriSayisi++;
        }
    }
    fclose(dosya);

    if (hatasiz && veriSayisi == 0)
    {
        printf("\x1b[1;91m%s içinde veri yok.\x1b[0m\n", yol);
        hatasiz = 0;
    }
    return hatasiz;
}

void veriSil()
{
    for (int i = 0; i < veriSayisi; i++)
        free(veri[i].etiket);
    for (int i = 0; i < ozellikSayisi; i++)
        free(ozellikler[i]);
    veriSayisi = ozellikSayisi = 0;
}

/* ---------- Egitim: ID3 karar agaci ----------
 * Entropi, bir grubun ne kadar karisik oldugunu olcer. Her adimda entropiyi en
 * cok dusuren (bilgi kazanci en yuksek) soru secilir, veri ikiye bolunur.
 */

int ozellikKullanildi[MAKS_OZELLIK];
int ayrilamayanSayisi = 0;

double entropi(int *satirlar, int n)
{
    double h = 0;
    for (int i = 0; i < n; i++)
    {
        /* Her etiketi yalniz ilk gorundugu yerde say */
        int ilk = 1, adet = 0;
        for (int j = 0; j < n; j++)
        {
            if (strcmp(veri[satirlar[i]].etiket, veri[satirlar[j]].etiket) == 0)
            {
                if (j < i)
                    ilk = 0;
                adet++;
            }
        }
        if (ilk)
        {
            double p = (double)adet / n;
            h -= p * log2(p);
        }
    }
    return h;
}

/* Satirlari soruya gore ayirir. Soru grubu bolmuyorsa -1 doner, yoksa kazanci. */
double bilgiKazanci(int *satirlar, int n, int ozellik, int *evetler, int *hayirlar, int *evetAdet)
{
    int e = 0, h = 0;
    for (int i = 0; i < n; i++)
    {
        if (veri[satirlar[i]].deger[ozellik])
            evetler[e++] = satirlar[i];
        else
            hayirlar[h++] = satirlar[i];
    }
    *evetAdet = e;
    if (e == 0 || h == 0)
        return -1;
    return entropi(satirlar, n) - ((double)e / n * entropi(evetler, e) + (double)h / n * entropi(hayirlar, h));
}

Dugum *agacEgit(int *satirlar, int n)
{
    /* Hepsi ayni hayvansa yaprak */
    int hepsiAyni = 1;
    for (int i = 1; i < n && hepsiAyni; i++)
        hepsiAyni = strcmp(veri[satirlar[0]].etiket, veri[satirlar[i]].etiket) == 0;
    if (hepsiAyni)
        return dugumOlustur(veri[satirlar[0]].etiket, NULL, NULL);

    int *evetler = malloc(n * sizeof(int));
    int *hayirlar = malloc(n * sizeof(int));

    int enIyi = -1, evetAdet = 0;
    double enIyiKazanc = -1;
    for (int f = 0; f < ozellikSayisi; f++)
    {
        double kazanc = bilgiKazanci(satirlar, n, f, evetler, hayirlar, &evetAdet);
        if (kazanc > enIyiKazanc + 1e-12)
        {
            enIyiKazanc = kazanc;
            enIyi = f;
        }
    }

    Dugum *d;
    if (enIyi < 0)
    {
        /* Hicbir soru bunlari ayirmiyor: veri setinde yeni bir soru gerekli */
        printf("\x1b[1;93mAyıramadım:\x1b[0m");
        for (int i = 0; i < n; i++)
            printf(" %s", veri[satirlar[i]].etiket);
        printf(" (bunların bütün cevapları aynı, ilki kaldı)\n");
        ayrilamayanSayisi += n - 1;
        d = dugumOlustur(veri[satirlar[0]].etiket, NULL, NULL);
    }
    else
    {
        ozellikKullanildi[enIyi] = 1;
        bilgiKazanci(satirlar, n, enIyi, evetler, hayirlar, &evetAdet);
        int hayirAdet = n - evetAdet;
        Dugum *evetDali = agacEgit(evetler, evetAdet);
        Dugum *hayirDali = agacEgit(hayirlar, hayirAdet);
        d = dugumOlustur(ozellikler[enIyi], evetDali, hayirDali);
    }

    free(evetler);
    free(hayirlar);
    return d;
}

/* Agacin, egitildigi veride kac satiri dogru buldugunu sayar */
int dogruSay(Dugum *kok)
{
    int dogru = 0;
    for (int i = 0; i < veriSayisi; i++)
    {
        Dugum *d = kok;
        while (!yaprakMi(d))
        {
            int cevap = 0;
            for (int f = 0; f < ozellikSayisi; f++)
                if (strcmp(ozellikler[f], d->metin) == 0)
                    cevap = veri[i].deger[f];
            d = cevap ? d->evet : d->hayir;
        }
        if (strcmp(d->metin, veri[i].etiket) == 0)
            dogru++;
    }
    return dogru;
}

/* Ilk sorunun nasil secildigini gosterir: en yuksek kazancli 5 soru */
void kazancTablosuYaz(int *satirlar)
{
    int *evetler = malloc(veriSayisi * sizeof(int));
    int *hayirlar = malloc(veriSayisi * sizeof(int));
    double kazanclar[MAKS_OZELLIK];
    char yazildi[MAKS_OZELLIK] = {0};
    int evetAdet;

    for (int f = 0; f < ozellikSayisi; f++)
        kazanclar[f] = bilgiKazanci(satirlar, veriSayisi, f, evetler, hayirlar, &evetAdet);

    printf("\x1b[1;97mİlk soru için bilgi kazançları\x1b[0m (toplam belirsizlik: %.2f bit)\n\n", entropi(satirlar, veriSayisi));
    for (int sira = 0; sira < 5 && sira < ozellikSayisi; sira++)
    {
        int enIyi = -1;
        for (int f = 0; f < ozellikSayisi; f++)
            if (!yazildi[f] && (enIyi < 0 || kazanclar[f] > kazanclar[enIyi] + 1e-12))
                enIyi = f;
        yazildi[enIyi] = 1;
        printf("  %.3f bit  %s\n", kazanclar[enIyi] < 0 ? 0.0 : kazanclar[enIyi], ozellikler[enIyi]);
    }
    printf("\n");
    free(evetler);
    free(hayirlar);
}

/* Mevcut hafizayi akil.txt.onceki olarak saklar */
int hafizayiYedekle()
{
    FILE *kaynak = fopen(HAFIZA_DOSYASI, "rb");
    if (kaynak == NULL)
        return 1; /* yedeklenecek bir sey yok */
    FILE *hedef = fopen(ONCEKI_DOSYA, "wb");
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

/* Basarili olursa 0, aksi halde 1 doner. Onay ve yedek olmadan hafizaya dokunmaz. */
int egit(const char *yol)
{
    if (!veriOku(yol))
    {
        veriSil();
        return 1;
    }

    FILE *varMi = fopen(HAFIZA_DOSYASI, "r");
    if (varMi != NULL)
    {
        fclose(varMi);
        printf("Oyunda öğrettiklerin bu eğitimde kaybolur (veri setinde değilse), eskisini %s olarak saklarım.\n", ONCEKI_DOSYA);
        if (evetHayirSor("Eğitilen ağaç hafızanın yerine geçsin mi?") != 1)
        {
            printf("Tamam, hafızaya dokunmadım.\n");
            veriSil();
            return 1;
        }
        if (!hafizayiYedekle())
        {
            printf("\x1b[1;91mYedek alınamadı, hafızaya dokunmadım.\x1b[0m\n");
            veriSil();
            return 1;
        }
    }

    printf("\n%d satır, %d soru okundu.\n\n", veriSayisi, ozellikSayisi);

    int satirlar[MAKS_VERI];
    for (int i = 0; i < veriSayisi; i++)
        satirlar[i] = i;
    kazancTablosuYaz(satirlar);

    Dugum *kok = agacEgit(satirlar, veriSayisi);
    agacRaporu(kok);

    int kullanilan = 0;
    for (int f = 0; f < ozellikSayisi; f++)
        kullanilan += ozellikKullanildi[f];
    int dogru = dogruSay(kok);
    printf("Veri setindeki %d sorudan %d tanesi yetti, %d tanesi hiç gerekmedi.\n",
           ozellikSayisi, kullanilan, ozellikSayisi - kullanilan);
    printf("Eğitim verisinde başarı: %d/%d. Teorik alt sınır: ortalama %.1f soru.\n",
           dogru, veriSayisi, log2(veriSayisi));

    int sonuc = 0;
    if (hafizayaYaz(kok))
    {
        printf("\n\x1b[1;92mEğitim bitti.\x1b[0m Ağaç %s dosyasına yazıldı.\n", HAFIZA_DOSYASI);
    }
    else
    {
        printf("\n\x1b[1;91m%s dosyasına yazılamadı.\x1b[0m\n", HAFIZA_DOSYASI);
        sonuc = 1;
    }

    agacSil(kok);
    veriSil();
    return sonuc;
}

int main(int argc, char *argv[])
{
    terminalHazirla();
    printf("\x1b[1;95m");
    daktilo("Akıl Okuyucu", 60);
    printf("\x1b[0m\n");

    if (argc > 1 && strcmp(argv[1], "egit") == 0)
    {
        int sonuc = egit(argc > 2 ? argv[2] : "hayvanlar.csv");
        fflush(stdout);
        return sonuc;
    }

    if (argc > 1 && strcmp(argv[1], "sifirla") == 0)
    {
        hafizayiSifirla();
        fflush(stdout);
        return 0;
    }

    Dugum *kok = hafizadanOku();
    if (kok == NULL)
    {
        Kaynak kaynak = {baslangicBilgisi, 0, NULL};
        kok = agacOku(&kaynak, 0);
    }
    hashDoldur(kok);

    if (argc > 1 && strcmp(argv[1], "agac") == 0)
    {
        printf("\n");
        agacRaporu(kok);
        hashSil();
        agacSil(kok);
        fflush(stdout);
        return 0;
    }

    printf("%d hayvan biliyorum.\n", yaprakSay(kok));

    while (elOyna(kok))
    {
        int tekrar = evetHayirSor("\nBir daha oynayalım mı?");
        if (tekrar != 1)
            break;
    }

    hashSil();
    agacSil(kok);
    fflush(stdout);
    return 0;
}
