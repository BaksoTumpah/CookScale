# CookScale (Android)

## Build
1. Buat repo GitHub baru, unggah SEMUA isi folder ini ke akar repo (termasuk folder .github).
2. Tab Actions -> "Build APK" jalan otomatis setiap push (bisa juga Run workflow).
3. Unduh artefak CookScale-apk, ekstrak, pasang CookScale.apk.

## Pakai
Sambungkan HP ke WiFi rumah (mode station) atau WiFi CookScale (mode AP), lalu buka aplikasi.
Aplikasi mencari timbangan sendiri.

APK ini bertanda tangan debug yang berbeda tiap build. Untuk memperbarui, hapus aplikasi lama dulu.

## Firmware (.bin)
Tab Actions -> "Build Firmware" berjalan saat folder CookScale berubah (bisa juga Run workflow).
Unduh artefak CookScale-firmware, ekstrak, unggah CookScale.ino.bin lewat menu gerigi (Update program).
Upload pertama tetap lewat USB.
