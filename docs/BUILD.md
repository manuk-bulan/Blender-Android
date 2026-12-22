# Cara build

Alat yang diperlukan dan langkah build ada di [README](../README.md#build-sendiri). Halaman ini berisi rincian untuk yang merawat atau mengubah aplikasinya.

## Pengingat setiap build

1. Versi tetap `0.0.3`. Naikkan hanya kalau pemilik proyek memintanya.
2. Library harus tetap dikompres. Build gagal sendiri kalau APK lebih dari 250 MB.
3. Jalankan `tools/check_apk.py` (semua baris harus `ok`) dan uji di `tools/tests`.
4. Commit, lalu kirim ke kedua repo dengan `python tools/release.py --push`. APK, berkas biner, dan kunci tanda tangan tidak boleh ikut.

Library baru harus bernama `lib*.so`. Android melewati nama lain saat memasang APK terkompresi, lalu Blender tidak bisa dibuka.

## Rilis publik

Kode sumber ada di dua repo dengan isi yang sama: repo privat sebagai cadangan, dan repo publik [Blender-Android](https://github.com/manuk-bulan/Blender-Android). APK dirilis hanya di repo publik. Salinan repo publik ada di folder `Blender-Android`, di sebelah folder repositori; jangan diubah langsung.

1. Untuk versi baru, naikkan `versionName` dan `versionCode` di `app/build.gradle`. Aplikasi lama hanya memberi tahu kalau `versionName` lebih tinggi.
2. Tulis perubahannya di `CHANGELOG.md`, satu baris `- ` per perubahan. Teks ini juga muncul di pemberitahuan aplikasi.
3. Build dan commit, lalu jalankan `python tools/release.py`. Skrip memeriksa APK, mengirim kode ke kedua repo, membuat rilis, lalu mengunduhnya lagi untuk dicocokkan.

`python tools/release.py --push` hanya mengirim kode dan panduan, tanpa rilis. Skrip berhenti kalau repo publik pernah diedit langsung di situs GitHub: salin dulu perubahannya ke sini. `--replace` mengganti APK pada versi yang sudah dirilis; pengguna lama tidak diberi tahu.

## Kunci tanda tangan

Kunci dibaca dari `keystore/` di sebelah folder repositori: `blender-android.jks` dan `keystore.properties` (`password=...`). Tanpa kunci itu, APK ditandatangani dengan kunci debug dan tidak bisa menimpa aplikasi yang sudah terpasang.

Untuk membuat kunci sendiri, jalankan dari folder repositori. Kata sandi keystore dan kunci harus sama.

```sh
mkdir ../keystore
keytool -genkeypair -keystore ../keystore/blender-android.jks -alias blender-android -keyalg RSA -keysize 4096 -validity 10000
```

`keytool` ada di `JAVA_HOME/bin`. Lalu buat `../keystore/keystore.properties` berisi satu baris `password=...`. Simpan salinannya di tempat aman: kalau hilang, pembaruan tidak bisa dipasang di atas versi lama.

## Uji gerakan sentuh di PC

`app/src/main/cpp/tests` berisi uji untuk `gestures.h`. Kompilasi `test_gestures.cpp` menjadi DLL Windows, lalu jalankan `python test_gestures.py <dll>`.

`test_session.cpp` menguji `session.cpp` dan `surfaces.cpp` (Blender tetap terbuka saat ditinggal) dengan Android dan EGL tiruan. Jalankan di prompt Visual Studio x64: `python test_session.py <folder kerja kosong>`.

## Uji peringatan RAM

```sh
javac -cp "$ANDROID_HOME/platforms/android-34/android.jar" -d <folder kosong> tools/tests/java/MemoryWatchTest.java <MemoryWatch.java dan R.java>
java -cp <folder kosong> com.epai.oblender.MemoryWatchTest
```

`R.java` cukup berisi `class R { static class string { static int low_memory, cache_used; } }` dengan paket `com.epai.oblender`.

## Uji cache memori

`app/src/main/cpp/tests/test_spill.sh` menguji `spill.cpp` di Linux dengan clang dan systemd, termasuk data 600 MB dengan RAM 200 MB.

## Uji di Blender PC

Perlu Blender 3.6 untuk PC. Atur variabel ini dulu, dengan folder kosong untuk yang bertanda `<...>`:

- `BLENDER_SYSTEM_SCRIPTS`: `blender-data/src/main/assets/scripts`
- `BLENDER_USER_SCRIPTS` dan `BLENDER_USER_CONFIG`: `<...>`
- Untuk uji add-on biner juga `BLENDER_ANDROID_ADDONS` dan `TMPDIR`: `<...>`

```sh
blender --background --factory-startup --python-exit-code 1 --python tools/tests/test_fbx_textures.py
blender --background --factory-startup --python-exit-code 1 --python tools/tests/test_compiled_addons.py
blender --background --factory-startup --python-exit-code 1 --python tools/tests/test_android_defaults.py
```

## Mengubah modul add-on `.py` menjadi `.so`

Salin `tools/build_addon_so.py` ke folder berisi file `.py`, lalu klik 2x. Perlu Android NDK. Hasilnya ada di `hasil_so`. Kalau ditaruh di dalam folder add-on, subfolder add-on itu ikut diubah.

## Hal yang mudah merusak aplikasi

- Paket Java harus tetap `com.epai.oblender`, karena mesin mencari kelas dengan nama itu. Yang boleh diganti hanya `applicationId`.
- Lapisan di `app/src/main/cpp` dibuat untuk `libblender.so` rilis v0.0.5. Kalau mesinnya diganti, alamat dan struktur di sana harus diperiksa lagi.
