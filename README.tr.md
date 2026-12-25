# Konsol Not Defteri

[![Derleme](https://github.com/ceylintacr/console-notepad/actions/workflows/build.yml/badge.svg)](https://github.com/ceylintacr/console-notepad/actions/workflows/build.yml)
![C11](https://img.shields.io/badge/C-C11-6E5A7E)
![Windows](https://img.shields.io/badge/Windows-10%20%7C%2011-6E5A7E)

[English](README.md) · **Türkçe**

Windows konsolunda çalışan bir metin editörü. C ile yazıldı, Windows API dışında kütüphane kullanmıyor.

<p align="center"><img src="docs/demo.gif" alt="Dosya açma, yazma, arama, bir kelimeyi her yerde değiştirme ve geri alma" width="720"></p>
<p align="center"><sub>Dosya açma, yazdıkça arama, bir kelimeyi her yerde değiştirme ve tek adımda geri alma.</sub></p>

## Neler yapıyor

- Dosyaları kendi dosya gezgininden ya da komut satırından açar.
- Geri alma ve yineleme kelime kelime çalışır. Yapıştırma, seçileni silme ve toplu değiştirme tek adım sayılır.
- Arama yazdıkça bulur, büyük küçük harfe bakmaz.
- Seçim, kelime atlama ve Windows panosu diğer editörlerdeki gibi çalışır.
- Kaydedilmemiş yazı kaybolmadan önce sorar.

| Tuş | İşlem |
|---|---|
| `Ctrl+S`, `Ctrl+Shift+S` | Kaydet, farklı kaydet |
| `Ctrl+O`, `Ctrl+N` | Aç, yeni dosya |
| `Ctrl+Z`, `Ctrl+Y` | Geri al, yinele |
| `Ctrl+F`, `F3`, `Shift+F3` | Ara, sonraki, önceki |
| `Ctrl+H` | Hepsini değiştir |
| `Shift` + yön tuşları, `Ctrl+A` | Seç, hepsini seç |
| `F1` | Bütün kısayollar |
| `Ctrl+Q` | Çık |

## Derleme

MinGW-w64 ile gelen `gcc` gerekir.

```bat
.\build.bat
.\notdefteri.exe notlar.txt
```

Testler için `.\build.bat test`.

## Nasıl kuruldu

```
├── src/
│   ├── main.c          kısayollar, sorular, açma ve kaydetme
│   ├── editor.c        metin, seçim, arama, geri alma
│   ├── buffer.c        bellekteki metin
│   ├── cursor.c        satır, kelime ve sütunlar
│   ├── undo.c          değişikliklerin geçmişi
│   ├── utf8.c          birden çok bayt tutan harfler
│   ├── file.c          dosya okuma ve yazma
│   ├── screen.c        çizim
│   ├── file_browser.c  dosya ya da klasör seçme
│   └── console.c       tuşlar, ekrana yazma ve pano
├── tests/
└── build.bat
```

- **Her değişiklik tek bir fonksiyondan geçer.** Neyin silinip neyin eklendiğini kaydeder, böylece geri alma hiçbir işlemi kaçırmaz. Bir test rastgele değişiklikler yapıp hepsini geri alır ve ilk metnin geri geldiğine bakar.
- **Türkçe harfler UTF-8'de iki bayt tutar.** İmleç bayt bayt değil, harf harf ilerler.
- **Arama I, ı, İ ve i harflerini aynı sayar.** `istanbul` yazınca `İSTANBUL` da bulunur. Değiştirme daha titizdir, yalnızca birebir aynı olanı değiştirir.
- **Kaydederken önce geçici bir dosya yazılır,** sonra eskisinin yerine geçer. Yazma başarısız olursa eski dosya olduğu gibi kalır.
- **Dosyalar satır sonlarını korur.** Eski Türkçe dosyalar (Windows-1254) UTF-8'e çevrilir.

## Sınırları

- Yalnızca Windows'ta çalışır, en fazla 64 MB'lık dosya açar.
- Uzun satırlar alta geçmez, yana kayar.
- Konsol penceresi fareyle kapatılırsa kaydedilmemiş yazı sorulmaz.
- Aile emojisi gibi birkaç parçalı emojiler olduğundan geniş görünebilir.
