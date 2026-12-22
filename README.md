# Blender Android

Blender 3.6.22 LTS yang berjalan langsung di HP Android, dengan layar sentuh yang bekerja seperti mouse PC.

Dibuat oleh Manuk Bulan. Proyek tidak resmi, tidak berafiliasi dengan Blender Foundation.

## Unduh

**[Unduh APK versi terbaru](https://github.com/manuk-bulan/Blender-Android/releases/latest)** (sekitar 180-190 MB)

1. Buka halaman di atas, lalu ketuk berkas `.apk`.
2. Buka berkas yang sudah diunduh. Kalau diminta, izinkan pemasangan dari browser.
3. Saat pertama dibuka, izinkan akses penyimpanan dan tunggu Blender menyiapkan berkasnya.

Unduh hanya dari halaman ini. Kode SHA-256 setiap APK ada di catatan rilisnya. Perubahan tiap versi ada di [CHANGELOG.md](CHANGELOG.md).

## Syarat HP

| | Minimum |
|---|---|
| Android | 9, prosesor 64-bit (arm64) |
| GPU | OpenGL ES 3.2, atau 3.1 dengan ekstensi tambahan (belum diuji) |
| RAM | Perkiraan 4 GB, lebih nyaman 6 GB |
| Ruang kosong | Sekitar 1 GB |

## Kontrol sentuh

| Gerakan | Fungsi |
|---|---|
| Geser 1 jari | Gerakkan kursor |
| Ketuk 1 jari | Klik kiri |
| Ketuk 2 jari | Klik kanan |
| Ketuk, lalu sentuh lagi dan geser | Klik kiri sambil menarik |
| Geser 2 jari | Putar tampilan |
| Cubit | Zoom |
| Ketuk 3 jari | Ganti mode mouse / sentuh langsung |
| Ketuk pojok kiri bawah | Buka [panel tombol keyboard](#panel-tombol-keyboard) |

## Panel tombol keyboard

Panel ini menggantikan keyboard fisik untuk pintasan seperti Tab, Ctrl+Z, atau Shift+A.

**1. Ketuk sudut kiri bawah layar Blender.**

![Ketuk sudut kiri bawah layar untuk membuka panel tombol](docs/images/panel-1-buka.png)

**2. Pilih tombol yang diperlukan.**

![Bagian-bagian panel tombol dan kegunaannya](docs/images/panel-2-pakai.png)

| Halaman | Isi |
|---|---|
| Page 1 | Shift, Ctrl, Alt, MMB, RMB, scroll, Esc, F2, F3, F4, F12, Home, Enter, `` ` ``, 1–5, Q, W, T, I, O, A, X, Y, Z, C |
| Page 2 | N, M, koma, titik, Spasi, PgUp, PgDn, panah, Tab, Delete, R, S, G, H, /, D, J, V, E, B, F, angka numpad 0–5 |
| Page 3 | Numpad +, -, *, /, titik, Enter |

Contoh:

| Tujuan | Caranya |
|---|---|
| Pindah Object Mode dan Edit Mode | Arahkan kursor ke area 3D, lalu **Page 2** > **Tab** |
| Undo | Ketuk **Ctrl** sampai merah, ketuk **Z**, lalu ketuk **Ctrl** lagi untuk melepas |
| Tambah objek | Arahkan kursor ke area 3D, ketuk **Shift**, ketuk **A**, lalu lepas **Shift** |

Kalau Blender terasa aneh saat diklik, periksa apakah Shift, Ctrl, atau Alt masih merah.

## Pembaruan

Saat dibuka, aplikasi memeriksa versi baru di halaman rilis GitHub ini. Kalau ada, muncul info perubahannya dengan pilihan **Unduh**, **Nanti**, atau **Lewati versi ini**. Tanpa internet, aplikasi tetap jalan seperti biasa.

Pasang versi baru langsung di atas yang lama. Jangan hapus aplikasi lama dulu, karena pengaturan Blender ikut terhapus.

## Pindah ke aplikasi lain

Blender tetap terbuka saat Anda membuka aplikasi lain atau daftar aplikasi, dan lanjut dari posisi terakhir saat dibuka lagi. Selama ditinggal, Blender berhenti bekerja sementara dan muncul notifikasi "Blender masih terbuka".

Android masih bisa menutupnya kalau RAM habis. Karena itu salinan otomatis dibuat setiap kali Anda meninggalkan aplikasi: buka lagi lewat **File > Recover > Auto Save**. Menggeser Blender dari daftar aplikasi akan menutupnya.

## Folder di HP

| Folder | Isi |
|---|---|
| `Blender/Documents` | Salinan proyek saat keluar |
| `Blender/Addons` | Add-on yang dipasang (`.py` atau `.zip`) |
| `Blender/Logs` | Laporan dan log crash |

Add-on yang Anda pasang tetap aktif setiap kali aplikasi dibuka. Setelah APK dipasang ulang atau diperbarui, add-on itu dimatikan dulu dan bisa diaktifkan lagi di Preferences. Add-on bawaan Blender tidak terpengaruh.

### Add-on dengan file biner (`.pyd` / `.so`)

| Isi add-on | Di HP |
|---|---|
| `.py`, atau `.pyc` untuk Python 3.11 | Jalan, selama fiturnya didukung |
| `.pyd` Windows, tetapi ada `.py` dengan nama sama | `.py` yang dipakai |
| `.so` atau `.pyd` hasil build Android arm64, Python 3.11 | Dimuat (belum diuji di HP) |
| `.pyd` Windows saja | Tidak bisa jalan, muncul pesan penjelasan |

Add-on bisa membaca dan mengubah file di HP. Pasang hanya dari sumber tepercaya.

## Kalau ada masalah

Tulis di [Issues](https://github.com/manuk-bulan/Blender-Android/issues): tipe HP, versi Android, dan apa yang dilakukan sebelum masalah muncul. Lampirkan berkas dari `Blender/Logs` bila ada. Periksa isinya dulu, karena Issues bisa dibaca siapa saja.

## Dukung proyek ini

Aplikasi ini gratis. Kalau terbantu dan ingin mendukung pengembangannya, donasi bisa lewat [sociabuzz.com/manukbulan/tribe](https://sociabuzz.com/manukbulan/tribe).

## Isi repositori

| Folder | Isi |
|---|---|
| `app` | Aplikasi Android |
| `app/src/main/cpp` | Lapisan sentuh dan perbaikan untuk mesin Blender |
| `blender-data` | Berkas Python Blender yang diubah untuk aplikasi ini |
| `engine-glue` | Kode penghubung mesin dari proyek asal, hanya untuk acuan |
| `tools` | Skrip pengambil berkas biner dan pemeriksa APK, dan skrip rilis |
| `docs` | Cara build dan gambar panduan |

Mesin Blender, Python, dan data lain tidak disimpan di sini, tetapi diambil dengan `tools/get_binaries.py`. Lihat [docs/BUILD.md](docs/BUILD.md).

## Kredit dan lisensi

- [Blender](https://www.blender.org) oleh Blender Foundation. Nama dan logo Blender adalah milik Blender Foundation.
- Mesin Android dan aplikasi asal: [dshawshank/APP-android_arm64](https://github.com/dshawshank/APP-android_arm64), commit `1ebb8f4` dan rilis v0.0.5. Sumber mesinnya: [Blender-android_arm64](https://github.com/dshawshank/Blender-android_arm64).
- Diubah oleh Manuk Bulan sejak Desember 2026.
- Lisensi: GNU GPL, lihat [LICENSE](LICENSE). APK setiap rilis dibuat dari kode sumber pada tag versi yang sama.
