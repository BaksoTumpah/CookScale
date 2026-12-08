# CookScale (Android)

## Build
1. Buat repo GitHub baru, unggah SEMUA isi folder ini ke akar repo (termasuk folder .github).
2. Tab Actions -> "Build APK" jalan otomatis setiap push (bisa juga Run workflow).
3. Unduh artefak CookScale-apk, ekstrak, pasang CookScale.apk.

## Pakai
Sambungkan HP ke WiFi rumah (mode station) atau WiFi CookScale (mode AP), lalu buka aplikasi.
Aplikasi mencari timbangan sendiri.

APK bertanda tangan tetap (app/cookscale.keystore) dan versinya naik otomatis, jadi versi baru langsung menimpa yang lama. Khusus pemasangan pertama setelah perubahan ini, hapus aplikasi lama dulu (tanda tangan lama berbeda). APK juga ditanam di firmware: HP yang tersambung ke timbangan bisa mengunduhnya dari tombol di halaman timbangan, tanpa internet.

## Firmware (.bin)
Tab Actions -> "Build APK" juga membangun firmware (job firmware) setelah APK jadi, dengan APK itu ditanam di dalamnya.
Unduh artefak CookScale-firmware, ekstrak, unggah CookScale.ino.bin lewat menu gerigi (Update program).
Upload pertama tetap lewat USB.
