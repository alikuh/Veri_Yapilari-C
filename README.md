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

Seninle konuşan bir program. Aklından bir hayvan tutarsın, evet/hayır sorularıyla tahmin eder:

1. Bilirse nasıl düşündüğünü adım adım gösterir.
2. Yanılırsa hayvanın adını ve onu ayıran bir soruyu sana sorar, **öğrenir** ve unutmaz.
3. Zaten bildiği bir hayvanı söylersen hangi soruda çeliştiğini bulup seni yakalar.

```
gcc -Wall -O2 akil.c -o akil.exe
.\akil.exe            # oyna
.\akil.exe agac       # bildiklerini ağaç olarak göster
.\akil.exe sifirla    # öğrendiklerini unut (onay ister)
.\akil.exe egit       # hayvanlar.csv ile ID3 karar ağacı eğit
.\akil.exe egit veri.csv
```

**Eğitim:** `egit` komutu CSV veri setini okur. Her adımda bilgi kazancı en yüksek soruyu seçerek (ID3) ağacı kendisi kurar ve `akil.txt` dosyasına yazar. Hazır veri setinde (`hayvanlar.csv`, 100 hayvan, 60 soru) ağaç ortalama 6,8, en fazla 9 soruda sonuca gider. Var olan hafıza, onay alındıktan sonra `akil.txt.onceki` olarak saklanır.

CSV biçimi: ilk satır `hayvan,soru1,soru2`, diğer satırlar `Kedi,e,h`. Eğitim doğruluğu ezberi ölçer, her hayvan tek satır olduğu için yeni hayvanlara genelleme ölçülemez.

Öğrenilenler çalıştırılan klasördeki `akil.txt` dosyasında durur ve repoya gönderilmez. Dosya bozulursa `akil.txt.bozuk` olarak yedeklenir.

| Veri yapısı | Nerede |
|---|---|
| İkili karar ağacı | Sorular iç düğüm, hayvanlar yaprak; preorder ile dosyaya yazılır |
| Yığın | Sorulan soruların yolu, çelişki bulan DFS |
| Hash tablosu (zincirleme) | Yazım farkına rağmen bilinen hayvanı `O(1)` bulma |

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
