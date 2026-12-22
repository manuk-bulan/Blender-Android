# Cara build

## Yang diperlukan

- JDK 17 atau 21, Python 3.10+, Git
- Android SDK: platform 34, build-tools 34+, NDK 26.1.10909125, CMake 3.22.1
- `JAVA_HOME`, dan `ANDROID_HOME` atau berkas `local.properties` berisi `sdk.dir=...`

## Langkah

```sh
python tools/get_binaries.py          # sekali saja, mengunduh sekitar 1 GB
./gradlew :app:assembleRelease
python tools/check_apk.py "../outputapk/Blender Android.apk"
```

APK disimpan di `outputapk`, di sebelah folder repositori.

## Pengingat setiap build

1. Versi tetap `0.0.1`. Naikkan hanya kalau pemilik proyek memintanya.
2. Library harus tetap dikompres. Build gagal sendiri kalau APK lebih dari 250 MB.
3. Jalankan `tools/check_apk.py` (semua baris harus `ok`) dan uji di `tools/tests`.
4. Commit, lalu kirim ke kedua repo dengan `python tools/release.py --push`. APK, berkas biner, dan kunci tanda tangan tidak boleh ikut.

Library baru harus bernama `lib*.so`. Android melewati nama lain saat memasang APK terkompresi, lalu Blender tidak bisa dibuka.

## Rilis publik

Kode sumber ada di dua repo dengan isi yang sama: repo privat sebagai cadangan, dan repo publik [Blender-Android](https://github.com/manuk-bulan/Blender-Android). APK dirilis hanya di repo publik. Salinan repo publik ada di folder `Blender-Android`, di sebelah folder repositori; jangan diubah langsung.

1. Untuk versi baru, naikkan `versionName` dan `versionCode` di `app/build.gradle`. Aplikasi lama hanya memberi tahu kalau `versionName` lebih tinggi.
2. Tulis perubahannya di `CHANGELOG.md`, satu baris `- ` per perubahan. Teks ini juga muncul di pemberitahuan aplikasi.
3. Build dan commit, lalu jalankan `python tools/release.py`. Skrip memeriksa APK, mengirim kode ke kedua repo, membuat rilis, lalu mengunduhnya lagi untuk dicocokkan.

`python tools/release.py --push` hanya mengirim kode dan panduan, tanpa rilis. `--replace` mengganti APK pada versi yang sudah dirilis; pengguna lama tidak diberi tahu.

## Kunci tanda tangan

Kunci dibaca dari `keystore/` di sebelah folder repositori: `blender-android.jks` dan `keystore.properties` (`password=...`). Tanpa kunci itu, APK ditandatangani dengan kunci debug dan tidak bisa menimpa aplikasi yang sudah terpasang.

## Uji gerakan sentuh di PC

`app/src/main/cpp/tests` berisi uji untuk `gestures.h`. Kompilasi `test_gestures.cpp` menjadi DLL Windows, lalu jalankan `python test_gestures.py <dll>`.

`test_session.cpp` menguji `session.cpp` dan `surfaces.cpp` (Blender tetap terbuka saat ditinggal) dengan Android dan EGL tiruan. Jalankan di prompt Visual Studio x64: `python test_session.py <folder kerja kosong>`.

## Uji di Blender PC

Perlu Blender 3.6 untuk PC. Atur variabel ini dulu, dengan folder kosong untuk yang bertanda `<...>`:

- `BLENDER_SYSTEM_SCRIPTS`: `blender-data/src/main/assets/scripts`
- `BLENDER_USER_SCRIPTS` dan `BLENDER_USER_CONFIG`: `<...>`
- Untuk uji add-on biner juga `BLENDER_ANDROID_ADDONS` dan `TMPDIR`: `<...>`

```sh
blender --background --factory-startup --python-exit-code 1 --python tools/tests/test_fbx_textures.py
blender --background --factory-startup --python-exit-code 1 --python tools/tests/test_compiled_addons.py
```

## Mengubah modul add-on `.py` menjadi `.so`

Salin `tools/build_addon_so.py` ke folder berisi file `.py`, lalu klik 2x. Perlu Android NDK. Hasilnya ada di `hasil_so`. Kalau ditaruh di dalam folder add-on, subfolder add-on itu ikut diubah.

## Hal yang mudah merusak aplikasi

- Paket Java harus tetap `com.epai.oblender`, karena mesin mencari kelas dengan nama itu. Yang boleh diganti hanya `applicationId`.
- Lapisan di `app/src/main/cpp` dibuat untuk `libblender.so` rilis v0.0.5. Kalau mesinnya diganti, alamat dan struktur di sana harus diperiksa lagi.
