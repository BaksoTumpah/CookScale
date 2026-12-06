# CookScale: skema kabel dan cara pasang

## Daya
Baterai (+/-) -> TP4056 B+ / B-
TP4056 OUT+ -> saklar -> IN+ step up
TP4056 OUT- -> IN- step up
Step up OUT 5,0 V -> pin 5V ESP32-C3, OUT- -> GND

PERINGATAN: Atur dan ukur output step up tepat 5,0 V sebelum menyambungkannya ke ESP.
Matikan saklar saat mencolok USB ke ESP. Jangan pakai baterai yang kembung atau rusak.
Pakai TP4056 versi dengan proteksi (ada OUT+ / OUT-). Matikan timbangan saat mengisi daya.

## Sinyal
| Bagian | Sambungan |
|---|---|
| Load cell merah | HX711 E+ |
| Load cell hitam | HX711 E- |
| Load cell putih | HX711 A- |
| Load cell hijau | HX711 A+ |
| HX711 VCC / GND | 3V3 / GND |
| HX711 DT | GPIO4 |
| HX711 SCK | GPIO5 |
| HX711 RATE | GND (10 SPS, biasanya sudah bawaan modul) |
| Buzzer aktif 2 kaki (langsung) | + ke GPIO6; - ke GND (pakai buzzer 3 V, arus maksimal 20 mA) |
| LED merah 2 kaki | GPIO7 -> 330 ohm -> kaki + (panjang); kaki - (pendek) -> GND |
| LED biru 2 kaki | GPIO10 -> 150 ohm -> kaki + (panjang); kaki - (pendek) -> GND |
| Tactile switch | GPIO3 -> tombol -> GND |
| Pull-up tombol (wajib) | resistor 10k antara GPIO3 dan 3V3 |
| Sensor baterai | titik setelah saklar (+) -> 100k -> GPIO0 -> 100k -> GND |

Kapasitor: 100 uF dan 100 nF di VCC-GND HX711, 100 nF di GPIO0-GND.
Warna kabel load cell bisa berbeda. Jika angka minus saat dibebani, tidak apa: kalibrasi memperbaiki tandanya.
Buzzer langsung: ukur arusnya dulu. Di atas 20 mA berisiko merusak pin. BUZZER_ACTIVE_LOW tetap 0.

## Upload (Arduino IDE)
1. Pasang board "esp32 by Espressif Systems" versi 3.0.7.
2. Buka folder CookScale, buka CookScale.ino (web.h harus satu folder).
3. Board: ESP32C3 Dev Module. USB CDC On Boot: Enabled.
4. Upload. Buka Serial Monitor 115200.

## Pemakaian pertama
1. Piringan kosong setiap kali dinyalakan (titik nol diambil saat itu).
2. Tahan tombol sambil menyalakan saklar (mode AP).
3. Sambung HP ke WiFi "CookScale", sandi 12345678, buka http://192.168.1.200 di Chrome.
4. Gerigi: Kalibrasi (wajib), ganti sandi AP, tambah WiFi rumah, kalibrasi baterai.
5. Setelah WiFi rumah ditambah, timbangan menyala ulang sendiri dan mencoba tersambung (sambungkan HP ke WiFi rumah yang sama). Jika gagal, timbangan kembali ke mode AP dan menampilkan alasannya di bawah daftar WiFi di menu gerigi. Serial Monitor menampilkan alamat IP (atau lihat di router).
6. Alamatnya tetap dan berakhiran .200 (contoh http://192.168.1.200). Buat QR code berisi alamat itu.
   Router tidak perlu diatur. Jika ada perangkat lain memakai .200, ubah IP_AKHIR di CookScale.ino.

## Update tanpa kabel (OTA)
Upload pertama tetap lewat USB. Partition Scheme: Minimal SPIFFS (1.9MB APP with OTA). Jangan aktifkan Erase All Flash.
Buat kata sandi OTA di menu gerigi. Selama belum dibuat, OTA mati.
- Arduino IDE: komputer di WiFi yang sama, nyalakan timbangan, Tools > Port > cookscale (port jaringan), Upload, isi sandi OTA.
- Web / aplikasi: Sketch > Export Compiled Binary, pilih CookScale.ino.bin (BUKAN merged, bootloader, atau partitions), unggah di menu gerigi.
Jangan matikan alat saat update. Program yang rusak hanya bisa dipulihkan lewat USB.

WiFi rumah harus 2,4 GHz (ESP32-C3 tidak mendukung 5 GHz). Daya pancar dicoba bergantian (normal dan rendah) dan yang berhasil diingat, jadi LOW_TX_POWER biasanya tidak perlu diubah.
Mode AP cadangan (setelah gagal tersambung) tidak menetap: setiap bangun dari tidur timbangan mencoba WiFi rumah lagi. Hanya AP yang diminta (tombol ditahan saat daya masuk) yang menetap.
Lupa sandi AP: upload ulang dengan "Erase All Flash Before Sketch Upload: Enabled".

## Tips kalibrasi tanpa batu timbangan
Yang dibutuhkan hanya satu beban yang beratnya diketahui pasti. Makin berat (1 sampai 2 kg), makin akurat.
Beban acuan yang mudah didapat:
- Kemasan bersegel berlabel berat bersih: gula, beras, tepung, minyak goreng 1 liter botol. Pakai label "berat bersih", bukan berat dengan kemasan. Toleransi pabrik kecil, tapi pilih merek besar.
- Air: 1 ml = 1 gram. Botol air mineral 1,5 liter penuh sekitar 1500 g. Timbang botol kosong dulu atau tekan Tare, lalu isi air ukur dengan gelas ukur.
- Paling akurat: bawa satu beban (misal botol air tertutup atau kemasan gula) ke timbangan toko, apotek, atau pasar yang ditera. Catat angkanya, pakai beban itu di rumah.
- Koin: 1 koin Rp1000 baru sekitar 4,5 g. Tidak cocok untuk kalibrasi, tapi boleh untuk cek ketelitian kecil.
Cara:
1. Nyalakan 2 menit dulu agar elektronik hangat. Tempat rata, jauh dari kipas atau angin.
2. Piringan kosong, buka Kalibrasi, tekan Lanjut saat Stabil.
3. Taruh beban di tengah piringan, isi beratnya, simpan.
4. Cek di beberapa titik: pojok dan tengah harus selisih tidak lebih dari 1 sampai 2 gram. Lalu cek beban lain (misal 500 g) dan angkat lagi, harus kembali 0.
5. Jika selisih di pojok besar, itu masalah mekanis sensor (baut atau pelat), bukan kalibrasi.
6. Jika hasil beban kecil meleset, ulangi dengan beban yang lebih berat.

## Penyetelan kestabilan (Timbang.h)
TB_SPREAD_G naikkan (misal 1.5) jika angka sulit "Stabil" karena angin. Turunkan jika ingin lebih ketat.
TB_SAY_DELTA_G: berat harus beda sekian gram dari yang terakhir dibacakan agar dibacakan lagi.
