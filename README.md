# Veri Yapıları – C Çalışmaları

2026-2027 Veri Yapıları dersi için C alıştırmaları.

## labirent.c – Canlı Labirent 🐭🧀

Tek dosyalık bir terminal gösterisi. Çalıştırınca:

1. **Yığın (stack)** ile derinlik öncelikli geri izleme yapılır ve labirent gözünün önünde kazılır (turuncu kare kazıcıdır).
2. **Kuyruk (queue)** ile genişlik öncelikli arama (BFS) yapılır ve çıkış aranır. Başlangıca aynı uzaklıktaki kareler aynı renge boyanır, bu yüzden arama gökkuşağı renginde bir dalga gibi yayılır.
3. Bulunan en kısa yol yine **yığınla** ters çevrilir ve bir fare bu yoldan peynire koşar.

```
gcc -Wall -O2 labirent.c -o labirent.exe
.\labirent.exe        # her seferinde yeni labirent
.\labirent.exe 42     # 42 tohumuyla hep aynı labirent
```

Labirentin boyutu terminal penceresine göre ayarlanır. Pencere büyüdükçe labirent de büyür.

| Veri yapısı | Nerede |
|---|---|
| Yığın (dinamik dizi, gerekirse 2 katına büyür) | Labirent üretimi, yolun ters çevrilmesi |
| Dairesel kuyruk | BFS ile çözüm |
| 2B dizi | Harita, uzaklıklar, `onceki[]` zinciri |

## huffman.c – Sıkıştırma Makinesi 🗜️

Bir cümleyi gözünün önünde Huffman kodlamasıyla sıkıştırır, sonra geri açar:

1. Harf frekansları sayılır ve her harfin kendi renginde bir histogram çizilir.
2. Harfler **min-heap'e (öncelik kuyruğu)** eklenir. Her eklemede dizinin son hali gösterilir.
3. En küçük iki düğüm çıkarılıp birleştirilir. Heap'te tek düğüm kalana kadar bu tekrarlanır ve **Huffman ağacı** oluşur.
4. Ağaç yan yatık olarak çizilir. Sol dallar 0, sağ dallar 1'dir, kökten yaprağa giden yol o harfin kodudur.
5. Metin renkli bir bit akışına dönüşür, sonra bitler ağaçta yürütülerek metin geri açılır ve orijinalle karşılaştırılır.
6. ASCII ile karşılaştırma, kazanç yüzdesi ve teorik sınır (entropi) gösterilir.

```
gcc -Wall -O2 huffman.c -o huffman.exe      # Linux'ta sona -lm ekle
.\huffman.exe                               # "bir berber bir berbere..." tekerlemesi
.\huffman.exe "kendi cumleni yaz"
```

| Veri yapısı | Nerede |
|---|---|
| Min-heap (dizide tam ikili ağaç) | Her adımda en az geçen iki düğümü bulmak |
| İkili ağaç | Huffman ağacı; özyinelemeli DFS ile kod üretimi, postorder ile silme |
| Dizi / sayaç tablosu | Frekanslar, kod tablosu |

## rota.c – Yol Haritası 🗺️

Türkiye haritası terminalde plaka numaralarıyla çizilir. Dijkstra iki il arasındaki en kısa yolu canlı olarak arar, sonra bir araç o yoldan gider:

1. 57 il, enlem ve boylamlarına göre ekrana yerleşir. 98 karayolu bağlantısı Bresenham çizgileriyle çizilir.
2. **Dijkstra** her adımda **min-heap'ten** en yakın ili alır. Kesinleşen iller mesafeye göre yeşilden kırmızıya boyanır, kısalan yollar parlar.
3. `onceki[]` zinciri **yığınla** ters çevrilir. Bulunan rotada sarı bir araç ilerler.
4. Alt panelde etap etap rota, toplam km ve algoritma istatistikleri gösterilir.

```
gcc -Wall -O2 rota.c -o rota.exe       # Linux'ta sona -lm ekle
.\rota.exe                             # Muğla -> Kars
.\rota.exe trabzon                     # Muğla -> Trabzon
.\rota.exe izmir 61                    # İzmir -> Trabzon (plaka, ad ya da kısaltma: "afyon")
```

> Mesafeler gerçek karayolu verisi değildir. Kuş uçuşu mesafenin 1,2 katı olarak tahmin edilir.

| Veri yapısı | Nerede |
|---|---|
| Graf (bağlı liste ile komşuluk listesi) | İller ve aralarındaki yollar |
| Min-heap (lazy deletion) | Dijkstra'da sıradaki en yakın il |
| Yığın | Rotanın ters çevrilmesi |

## fener.c – Karanlık Mağara 💡

Rastgele bir mağara oluşur, kopuk odaları bağlanır, sonra her yer aydınlanana kadar en karanlık noktaya yeni bir fener konur:

1. Rastgele gürültü, hücresel otomatla birkaç turda mağaraya dönüşür.
2. **Union-Find** birbirinden kopuk odaları bulur ve her birini ayrı renge boyar. Kırıntı odalar duvara dönüşür.
3. **Kruskal** olası tünelleri kısadan uzuna sıralar, sadece ayrı kümeleri birleştirenleri kazar. Birleşen odalar aynı renge döner.
4. Her yer kararır. Fener yanar ve ışık **BFS** ile zeminde yayılır: köşeleri döner, duvardan geçmez, mesafeyle zayıflar.
5. **Çok kaynaklı BFS** en karanlık noktayı bulur ve oraya yeni fener konur. Bu, ışıksız yer kalmayana kadar sürer.
6. Finalde her fener alev gibi kendi başına titrer.

```
gcc -Wall -O2 fener.c -o fener.exe
.\fener.exe        # her seferinde yeni mağara
.\fener.exe 42     # 42 tohumuyla hep aynı mağara
```

Renkler için 24 bit (truecolor) destekli bir terminal gerekir. VS Code terminali ve Windows Terminal bunu destekler.

| Veri yapısı | Nerede |
|---|---|
| Union-Find (yol kısaltma, dereceye göre birleştirme) | Oda bulma, Kruskal'da döngü engelleme |
| Dairesel kuyruk | Işığın yayılması, en karanlık noktanın bulunması |
| Bağlı liste | Fenerler |
| Sıralı dizi (`qsort`) | Kruskal'ın tünel adayları |

## akil.c – Akıl Okuyucu 🧠

Aklından bir hayvan tutarsın, program sorularla tahmin eder. Tek bir yol izleyen karar ağacı yerine bütün hayvanların olasılığını aynı anda tutar. Bu yüzden yanlış ya da kararsız bir cevap oyunu bitirmez.

**Oyunda:**

- Cevaplar: `e` evet, `h` hayır, `m` muhtemelen, `p` pek değil, `b` bilmiyorum.
- Komutlar: `g` geri al, `n` bu soru neden soruldu, `t` hemen tahmin et, `c` çık, `?` yardım.
- Her cevaptan sonra en olası adaylar ve kalan belirsizlik (bit) görünür.
- Bilince, her cevabın olasılığı nasıl değiştirdiğini gösterir ve bilgi tabanındaki bir eksiği sana sorar.
- Bilemezse öğrenir: bildiği hayvan ise cevaplarını not eder ve çelişkileri gösterir, yeni hayvan ise ayırt edici bir soru ister. Yazım hatalarını da düzeltir (`kaplumbga`).

```
gcc -Wall -O2 akil.c -o akil.exe     # Linux'ta sona -lm ekle
.\akil.exe                           # oyna
.\akil.exe test [n]                  # Bayes ile karar ağacını yarıştır
.\akil.exe agac                      # bilgileri ID3 karar ağacı olarak çiz
.\akil.exe bilgi kedi                # bir hayvan hakkında bilinenler
.\akil.exe benzer kedi               # en çok benzeyen hayvanlar
.\akil.exe istatistik                # oyun istatistikleri
.\akil.exe egit [veri.csv]           # bilgiyi veri setinden baştan kur
.\akil.exe disari [veri.csv]         # öğrenilenleri veri seti olarak yaz
.\akil.exe sifirla                   # öğrenilenleri unut (onay ister)
```

### Nasıl çalışır

Her hayvan ve soru için "evet" ve "hayır" ağırlıkları tutulur. Bir cevap geldiğinde her hayvanın olasılığı Bayes kuralıyla güncellenir:

```
P(hayvan | cevaplar) ∝ P(hayvan) × Π P(cevap | hayvan, soru)
```

Sıradaki soru, belirsizliği ortalama en çok azaltacak (bilgi kazancı en yüksek) sorudur. Olasılıklar hiçbir zaman tam 0 ya da 1 olmaz, bu yüzden tek bir yanlış cevap doğru hayvanı elemez. Tutulan hayvan, bir sonraki oyunda daha olası başlar.

### Ölçüm

`.\akil.exe test` komutunun çıktısı (100 hayvan, 60 soru, satır başına 2000 simüle oyun, ±2,2 puana kadar %95 güven aralığı). Karar ağacı tek tahmin yapar, Bayes en fazla 20 soru ve 3 tahmin kullanır:

| Oyuncunun yanlış cevabı | Ağaç: doğru / soru | Bayes: ilk tahminde | Bayes: 3 tahminde / soru |
|---|---|---|---|
| %0 | %100 / 6,8 | %100 | %100 / 8,6 |
| %5 | %71,8 / 6,8 | %86,5 | %97,4 / 10,8 |
| %10 | %48,0 / 6,9 | %67,8 | %87,7 / 13,4 |
| %20 | %22,5 / 6,8 | %34,0 | %58,0 / 16,7 |

| Modelden gizlenen veri (oyuncu %5 yanlış) | Ağaç: doğru | Bayes: ilk tahminde | Bayes: 3 tahminde |
|---|---|---|---|
| %10 | %48,0 | %76,1 | %92,7 |
| %20 | %40,0 | %63,4 | %89,3 |
| %40 | %20,8 | %44,0 | %69,3 |

Dayanıklılığın bedeli daha çok sorudur: hatasız oyuncuda Bayes ortalama 8,6, ağaç 6,8 soru sorar. Simüle oyuncu rastgele hata yapar, gerçek insanlar farklı davranabilir. Veri setindeki cevaplar elle yazılmıştır, uzman kontrolünden geçmemiştir.

### Dosyalar

- `hayvanlar.csv`: başlangıç veri seti (100 hayvan, 60 soru). Biçim: ilk satır `hayvan,soru1,soru2`, diğer satırlar `Kedi,e,h,?`. `?` bilinmiyor demektir, aynı hayvan birden çok satırda olabilir.
- `akil.db`: öğrenilenler, programın yanında durur ve repoya gönderilmez. Bozulursa `akil.db.bozuk` olarak yedeklenir. `egit` ve `sifirla`, önceki halini `akil.db.onceki` olarak saklar.
- Eski sürümün `akil.txt` dosyasındaki hayvanlar ilk açılışta otomatik aktarılır.

| Veri yapısı | Nerede |
|---|---|
| Dinamik matris | Hayvan × soru ağırlıkları, satır ve sütun eklenebilir |
| Hash tablosu (zincirleme, büyüyen) | Yazım farkına rağmen hayvan ve soruyu `O(1)` bulma |
| Yığın | Verilen cevaplar, `geri al` için |
| Max-heap | Binlerce hayvan içinde en olası k tanesi, `O(n + k log n)` |
| İkili karar ağacı | `agac` komutu ve karşılaştırma ölçümü (ID3) |
| Dinamik programlama | Yazım hatası için Levenshtein uzaklığı |

## avl.c – Dengeli Ağaç 🌳

Sıralı sayılar sıradan bir ikili arama ağacını bağlı listeye çevirir. AVL ağacı ise her eklemede kendini döndürerek dengeler. Program ikisini gözünün önünde yarıştırır:

1. 1'den 12'ye kadar sayılar sıradan ağaçta merdivene dönüşür (yükseklik 12), AVL'de 4 seviyede kalır.
2. Dört döndürme türü (Sol-Sol, Sağ-Sağ, Sol-Sağ, Sağ-Sol) canlı gösterilir. Dengesiz düğüm kırmızı, yeni alt ağaç kökü sarı, düğüm rengi de denge faktörünü gösterir.
3. Son ağaç dört farklı sırayla gezilir: inorder, preorder, postorder ve seviye sırası.

```
gcc -Wall -O2 avl.c -o avl.exe
.\avl.exe              # gösteri
.\avl.exe oyna         # kendi sayılarını ekle, sil, ara (ekle 5 8 13, sil 8, ara 13, rastgele 10, gez)
.\avl.exe yaris 20000  # iki ağacı yarıştır
.\avl.exe test         # 300.000 rastgele işlemle doğruluk testi
```

`yaris 20000` sonucu:

| | Sıralı: yükseklik | Sıralı: arama başına karşılaştırma | Karışık: yükseklik | Karışık: arama başına karşılaştırma |
|---|---|---|---|---|
| Sıradan ağaç | 20000 | 10000,5 | 33 | 18,0 |
| AVL ağacı | 15 | 13,4 | 17 | 13,6 |

Karışık veride sıradan ağaç zaten makul yüksekliktedir ve döndürme yapmadığı için eklemede biraz daha hızlıdır. AVL'nin farkı en kötü durumda ortaya çıkar.

| Veri yapısı | Nerede |
|---|---|
| AVL ağacı | Yükseklik ve denge faktörüyle dört tür döndürme |
| Bağlantı yığını (`Dugum **`) | Özyinelemesiz ekleme/silme, döndürme doğrudan ebeveyn bağlantısına yazılır |
| Yığın | Inorder (tek yığın) ve postorder (iki yığın) gezinme |
| Kuyruk | Seviye sırası ve yükseklik ölçümü |

## siralama_yarisi.c – Sıralama Yarışı 🏁

Sekiz sıralama algoritması aynı diziyi ekranda yan yana sıralar. Her karşılaştırma ve her yazma bir zaman birimi sayılır: algoritmalar önce kendi kopyalarını sıralarken her işlemi bir olay günlüğüne kaydeder, sonra bütün günlükler aynı hızda oynatılır. Karşılaştırılan çubuklar sarı, yazılanlar kırmızı, bitenler yeşil görünür.

```
gcc -Wall -O2 siralama_yarisi.c -o siralama_yarisi.exe
.\siralama_yarisi.exe                  # rastgele veriyle yarış
.\siralama_yarisi.exe sirali           # desenler: rastgele, sirali, ters, neredeyse, azfarkli, eksili
.\siralama_yarisi.exe ters 40          # desen ve boyut
.\siralama_yarisi.exe karsilastir      # 10000 sayıda ölçüm (karsilastir 100000 de olur)
.\siralama_yarisi.exe test             # 8 algoritma × 6 desen × 7 boyut, qsort ile karşılaştırma
```

Veri deseni sonucu değiştirir. Sıralı veride kabarcık ve eklemeli sıralama birinci gelir, seçmeli sıralama hep aynı sayıda karşılaştırma yaptığı için sonuncu kalır. Radix sıralama hiç karşılaştırma yapmaz.

`karsilastir 10000`, rastgele veri:

| Algoritma | Karşılaştırma | Yazma | ms |
|---|---|---|---|
| Kabarcık | 49.982.280 | 49.886.778 | 199,3 |
| Seçmeli | 49.995.000 | 19.986 | 111,7 |
| Eklemeli | 24.953.378 | 24.953.377 | 24,1 |
| Birleştirme | 120.442 | 133.616 | 1,3 |
| Hızlı | 192.081 | 69.034 | 1,0 |
| Yığın | 235.283 | 248.302 | 0,9 |
| Shell | 193.679 | 160.913 | 1,1 |
| Radix | 0 | 40.000 | 0,3 |

Süreler bu bilgisayarda, sayaç işlemleri dahil ölçülmüştür.

| Veri yapısı | Nerede |
|---|---|
| Dinamik dizi | Olay günlüğü |
| Yığın | Hızlı sıralama özyineleme yerine açık yığınla, derinlik O(log n) |
| Max-heap (dizide) | Yığın sıralaması |
| Bağlı liste kuyrukları | Radix sıralamanın kararlı kovaları |
| Yardımcı dizi | Birleştirme sıralaması |

## dans.c – Dans Eden Bağlar 💃

Knuth'un Dancing Links yapısı ve Algoritma X'i. Matrisin her 1'i dört yönlü, dairesel, çift bağlı listelerde durur. Listeden çıkarılan düğüm kendi bağlarını unutmaz, geri takmak için iki atama yeter. Geri izleme bu yüzden bellek ayırmadan, sadece bağları oynatarak ilerler. Aynı motor üç bulmacayı da "tam örtü" (exact cover) problemine çevirip çözer.

```
gcc -Wall -O2 dans.c -o dans.exe
.\dans.exe                         # tanıtım: her çalıştırmada başka bir 6x10 döşeme
.\dans.exe sudoku                  # Arto Inkala'nın "dünyanın en zor sudokusu"
.\dans.exe sudoku uret             # tek çözümlü, minimal yeni bulmaca (tohumla tekrarlanır)
.\dans.exe vezir 12                # 12 vezir: 14.200 çözüm
.\dans.exe pentomino 8x8 say       # ortası delik satranç tahtası: 65 döşeme
.\dans.exe izle sudoku             # aramayı canlı izle (izle 6x10, izle 3x20 ...)
.\dans.exe test                    # 20 kontrol
```

| Bulmaca | Sütunlar | Satırlar |
|---|---|---|
| Sudoku | 324 birincil: hücre dolu, satırda/kolonda/kutuda rakam var | "(r,c)'ye d yaz" |
| N vezir | 2n birincil (satır, kolon) + 4n-2 ikincil (köşegenler en fazla bir kez) | "(r,c)'ye vezir koy" |
| Pentomino | 12 parça + 60 hücre | "parça p, yön y, köşe (r,c)": 6x10'da 2056 satır |

Pentomino sayarken Knuth'un hilesi kullanılır. X parçası döndürülünce değişmediği için merkezi tahtanın simetri bakımından temel bölgesine sabitlenir. Böylece her döşeme 4 (kare tahtada 8) kez değil, bir kez bulunur. Merkezi simetri ekseni üzerine düşen çözümler eksene göre aynasıyla birlikte iki kez bulunur, bunlar ağırlıkla düzeltilir. 3x20'de 4 çözüm bulunur ama farklı döşeme 2'dir.

| Tahta | Farklı döşeme | Simetrikler dahil | Süre |
|---|---|---|---|
| 6x10 | 2.339 | 9.356 | 1,7 sn |
| 5x12 | 1.010 | 4.040 | 1,4 sn |
| 4x15 | 368 | 1.472 | 0,4 sn |
| 3x20 | 2 | 8 | 0,03 sn |
| 8x8 (ortası boş) | 65 | 520 | 0,1 sn |

Bütün sayılar bilinen değerlerle aynı. Test ayrıca hilesiz kaba sayımın da aynı sonucu verdiğini kontrol eder. Inkala sudokusu 2.740 arama düğümünde, tekillik kontrolü dahil yaklaşık 1,5 ms'de çözülür. Üreticinin bulmacaları 23–25 ipuçludur ve genelde 100 düğüm civarında çözülür. Süreler bu bilgisayarda ölçülmüştür.

| Veri yapısı | Nerede |
|---|---|
| Dört yönlü dairesel çift bağlı liste (indisli) | Seyrek tam örtü matrisi |
| Sütun başlıkları + boy sayaçları | En az seçenekli sütunu seçme (dallanmayı azaltır) |
| Özyineleme yığını | Algoritma X geri izlemesi |
| Ardışık dizi + başlangıç indisleri | Satırları toplayıp karışık sırada ekleme |
| Geri çağırma fonksiyonları | Çözüm bulununca ve her adımda (canlı izleme) |
