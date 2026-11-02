/*
 * akil.c - Akil Okuyucu
 *
 * Aklindan bir hayvan tut; program evet/hayir sorulariyla tahmin eder.
 * Yanilirsa senden ogrenir ve ogrendigini unutmaz.
 * Derle:  gcc -Wall -O2 akil.c -o akil.exe
 * Calistir: .\akil.exe           (oyna)
 *           .\akil.exe agac      (bildiklerini agac olarak goster)
 *           .\akil.exe sifirla   (ogrendiklerini unut, onay ister)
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

int main(int argc, char *argv[])
{
    terminalHazirla();
    printf("\x1b[1;95m");
    daktilo("Akıl Okuyucu", 60);
    printf("\x1b[0m\n");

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
