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
