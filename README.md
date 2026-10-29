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
