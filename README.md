# Blender Android

Blender 3.6.22 LTS yang berjalan langsung di HP Android, dengan layar sentuh yang bekerja seperti mouse PC.

[Unduh](#unduh) · [Panel keyboard](#panel-tombol-keyboard) · [Build sendiri](#build-sendiri) · [Dukung](#dukung-proyek-ini)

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

## Hemat RAM

- Undo dibatasi 10 langkah dan 256 MB. Bisa diubah di **Edit > Preferences > System > Memory & Limits**.
- Saat RAM mulai penuh, sebagian data model, tekstur, dan undo disimpan di cache penyimpanan (maksimal 8 GB). Cache terhapus sendiri saat aplikasi ditutup, dan mati kalau ruang kosong HP di bawah 2 GB. Model besar bisa terasa lebih lambat.
- Pemakaian cache dicatat di `Blender/Logs/cache.txt`.
- Kalau muncul "RAM HP hampir habis", simpan proyek dulu, lalu tutup aplikasi lain atau kurangi poligon dengan modifier **Decimate**.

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

## Build sendiri

Siapa saja boleh membangun dan mengubah aplikasi ini sesuai lisensi GNU GPL. Build memakai mesin Blender yang sudah jadi dari proyek asal, jadi Blender tidak perlu dikompilasi.

### Yang diperlukan

| | Versi |
|---|---|
| JDK | 17 atau 21 (bawaan Android Studio bisa dipakai) |
| Android SDK | Platform 34, build-tools 34 atau lebih baru |
| Android NDK | 26.1.10909125 |
| CMake | 3.22.1 (dari SDK Manager) |
| Python | 3.10 atau lebih baru |
| Git | Versi baru |
| Ruang kosong | Sekitar 6 GB |

Platform, NDK, dan CMake bisa dipasang lewat Android Studio: **Settings > Languages & Frameworks > Android SDK**, lalu centang **Show Package Details** untuk memilih versinya.

### Langkah

1. Ambil kode sumber di dalam folder kosong. Hasil build nanti ditaruh di sebelah folder repo.

   ```sh
   mkdir blender-android
   cd blender-android
   git clone https://github.com/manuk-bulan/Blender-Android.git
   cd Blender-Android
   ```

2. Atur lokasi JDK dan Android SDK. Sesuaikan dengan komputermu.

   Windows (PowerShell):

   ```powershell
   $env:JAVA_HOME = "C:\Program Files\Android\Android Studio\jbr"
   $env:ANDROID_HOME = "$env:LOCALAPPDATA\Android\Sdk"
   ```

   Linux (belum diuji):

   ```sh
   export JAVA_HOME=/path/ke/jdk-17
   export ANDROID_HOME=$HOME/Android/Sdk
   ```

3. Unduh mesin Blender, Python, dan data lainnya. Cukup sekali, sekitar 850 MB.

   ```sh
   python tools/get_binaries.py
   ```

4. Build. Di Linux pakai `./gradlew`.

   ```sh
   .\gradlew :app:assembleRelease
   ```

5. Periksa hasilnya. Semua baris harus `ok`.

   ```sh
   python tools/check_apk.py "../outputapk/Blender Android.apk"
   ```

6. Pasang ke HP lewat USB, atau salin APK-nya ke HP. `adb` ada di folder `platform-tools` milik Android SDK.

   ```sh
   adb install "../outputapk/Blender Android.apk"
   ```

### Sebelum dipasang atau dibagikan

- **Tanda tangan:** tanpa kunci sendiri, APK memakai kunci debug. APK itu tidak bisa menimpa versi resmi. Hapus versi resmi dulu, atau ganti `applicationId` di `app/build.gradle` supaya keduanya bisa terpasang.
- **Kunci sendiri:** cara membuatnya ada di [docs/BUILD.md](docs/BUILD.md#kunci-tanda-tangan).
- **Kalau membagikan hasil ubahan:** ganti nama aplikasi dan `applicationId`, ubah alamat rilis di `UpdateCheck.java`, dan sertakan kode sumbernya sesuai GNU GPL.
- **Paket Java** `com.epai.oblender` jangan diganti, karena mesin Blender mencari kelas dengan nama itu.

### Kalau build gagal

| Pesan | Solusi |
|---|---|
| `SDK location not found` | Atur `ANDROID_HOME`, atau buat `local.properties` berisi `sdk.dir=...` |
| `NDK not configured` atau CMake tidak ditemukan | Pasang versi yang sama persis dengan tabel di atas |
| `the libraries are not compressed` | Kembalikan `useLegacyPackaging = true` di `app/build.gradle` |
| `libraries unchanged` atau `Blender data` tidak `ok` | Jalankan `tools/get_binaries.py` sampai muncul `Done`, lalu build ulang |

Rincian lain, termasuk pengujian dan cara rilis, ada di [docs/BUILD.md](docs/BUILD.md).

## Kredit dan lisensi

- [Blender](https://www.blender.org) oleh Blender Foundation. Nama dan logo Blender adalah milik Blender Foundation.
- Mesin Android dan aplikasi asal: [dshawshank/APP-android_arm64](https://github.com/dshawshank/APP-android_arm64), commit `1ebb8f4` dan rilis v0.0.5. Sumber mesinnya: [Blender-android_arm64](https://github.com/dshawshank/Blender-android_arm64).
- Diubah oleh Manuk Bulan sejak Desember 2026.
- Lisensi: GNU GPL, lihat [LICENSE](LICENSE). APK setiap rilis dibuat dari kode sumber pada tag versi yang sama.
