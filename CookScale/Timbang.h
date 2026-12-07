// Penyaring berat CookScale: stabil, dibacakan sekali, tahan angin dan sisa creep sel beban.
// Murni C++ tanpa Arduino, jadi bisa diuji di komputer.
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// ---------- Penyetelan (ubah di sini jika perlu) ----------
#define TB_WIN           12      // sampel per jendela: 1,2 detik pada 10 SPS
#define TB_SPREAD_G      1.0f    // sebaran maksimal agar dianggap tenang (gram). Naikkan jika angka tidak pernah "Stabil"
#define TB_SLOPE_G       0.35f   // beda antar-paruh jendela maksimal (gram). Beban yang sedang dituang pelan tidak dianggap stabil
#define TB_CALM_COUNT    3       // sampel tenang berturut-turut sebelum dianggap stabil
#define TB_MOVE_STEP_G   2.5f    // perubahan secepat ini dalam 1 detik = beban benar-benar berubah
#define TB_MOVE_FAR_G    6.0f    // geseran pelan sejauh ini dari titik stabil juga dihitung berubah
#define TB_SAY_DELTA_G   3       // berat harus beda sebesar ini dari yang terakhir dibacakan
#define TB_HYST_STABLE_G 0.9f    // saat stabil, angka baru berganti jika bergeser lebih dari ini
#define TB_EMPTY_G       4.0f    // di bawah ini setelah ada beban = piringan kosong
#define TB_LOADED_G      20.0f   // di atas ini dianggap pernah ada beban
#define TB_UNLOCK_DEV_G  1.0f    // setelah stabil angka DIKUNCI. Baru dilepas jika bergeser lebih dari ini DAN masih bergerak (bukan rayapan sel beban)
#define TB_RING          60      // riwayat rata-rata jendela: 6 detik, untuk mengukur laju perubahan
#define TB_CREEP_RATE_G  0.8f    // gerak antara 2 detik terakhir dan 2 detik di sekitar 4 detik sebelumnya (gram, sekitar 0,2 g/detik). Di bawah ini dianggap rayapan sel beban, di atasnya beban sedang ditambah/dikurangi
#define TB_RELEASE_FRAC  0.08f   // setelah beban diangkat, sisa pemulihan sel beban sampai sekian bagian dari beban tadi ditampilkan 0
#define TB_RELEASE_MIN_G 10.0f   // pita sisa pemulihan tidak pernah lebih sempit dari ini (gram), supaya beban ringan pun kembali ke 0
#define TB_RELEASE_MAX_G 40.0f   // batas atas pita sisa pemulihan (gram)
#define TB_REL_RISE_G    3.0f    // naik sebesar ini dari titik terendah sisa pemulihan = beban baru, bukan sisa

struct Timbang {
  // masukan
  int32_t rawHist[3];
  int rawN = 0;
  float filt = 0;                 // hitungan mentah tersaring cepat
  bool haveData = false;
  float win[TB_WIN];
  int winN = 0, winI = 0;
  float fastHist[10];
  int fastN = 0, fastI = 0;
  // keadaan
  bool settled = false, wasLoaded = false, needSay = false;
  int calmCnt = 0, emptyCnt = 0;
  float refG = 0;                 // angka yang dikunci saat stabil (gram bruto)
  float gHist[TB_RING];           // rata-rata jendela 6 detik terakhir, untuk membedakan rayapan dari beban yang ditambah
  int gN = 0, gI = 0;
  int moveCnt = 0;                // sampel berturut-turut yang melewati syarat lepas-kunci
  int loadCnt = 0;                // sampel berturut-turut di atas TB_LOADED_G
  float peakG = 0;                // beban stabil terakhir, menentukan lebar pita "sisa pemulihan" setelah diangkat
  float relMin = 1e9f;            // titik terendah sisa pemulihan sejak diangkat
  float winMean = 0;              // hitungan mentah rata-rata terpangkas (dipakai kalibrasi)
  // hasil
  float gross = 0, net = 0;
  int shown = 0, said = 0;
  bool stable = false, announce = false, over = false;

  static int32_t med3(int32_t a, int32_t b, int32_t c) {
    int32_t lo = a < b ? a : b, hi = a < b ? b : a;
    return c < lo ? lo : (c > hi ? hi : c);
  }

  void feed(int32_t r, float cpg) {
    rawHist[rawN % 3] = r;
    rawN++;
    float m = rawN >= 3 ? (float)med3(rawHist[0], rawHist[1], rawHist[2]) : (float)r;
    if (!haveData) { filt = m; haveData = true; }
    else if (fabsf(m - filt) > 8.0f * fabsf(cpg)) filt = m;   // lompatan besar: ikuti langsung
    else filt += 0.3f * (m - filt);
    win[winI] = m;
    winI = (winI + 1) % TB_WIN;
    if (winN < TB_WIN) winN++;
  }

  void clear() {
    winN = winI = fastN = fastI = calmCnt = emptyCnt = 0;
    gN = gI = moveCnt = loadCnt = 0; relMin = 1e9f; peakG = 0;
    settled = wasLoaded = needSay = stable = false;
  }
  void resay() { said = 0; needSay = true; }
  void afterTare() { shown = 0; said = 0; needSay = false; }

  void update(float cpg, int32_t &zero, float &tare, bool hold, bool autoZero, float maxG) {
    announce = false;
    const bool full = winN == TB_WIN;
    float fastG = (filt - zero) / cpg;
    const float oldFast = fastN == 10 ? fastHist[fastI] : fastG;       // sekitar 1 detik lalu
    fastHist[fastI] = fastG;
    fastI = (fastI + 1) % 10;
    if (fastN < 10) fastN++;

    float winG = fastG, spread = 99, slope = 99;
    if (full) {
      float s[TB_WIN];
      memcpy(s, win, sizeof(s));
      for (int i = 1; i < TB_WIN; i++) {
        float v = s[i];
        int j = i - 1;
        while (j >= 0 && s[j] > v) { s[j + 1] = s[j]; j--; }
        s[j + 1] = v;
      }
      float sum = 0;
      for (int i = 2; i < TB_WIN - 2; i++) sum += s[i];             // buang 2 terendah dan 2 tertinggi
      winMean = sum / (TB_WIN - 4);
      const float k = 1.0f / fabsf(cpg);
      spread = (s[TB_WIN - 3] - s[2]) * k;
      float a = 0, b = 0;
      for (int i = 0; i < TB_WIN / 2; i++) {
        a += win[(winI + i) % TB_WIN];
        b += win[(winI + TB_WIN / 2 + i) % TB_WIN];
      }
      slope = fabsf(b - a) / (TB_WIN / 2) * k;
      winG = (winMean - zero) / cpg;
    }
    const bool calm = full && spread < TB_SPREAD_G && slope < TB_SLOPE_G;
    calmCnt = calm ? calmCnt + 1 : 0;
    float rate4 = 0;                                                    // perubahan rata-rata dalam sekitar 4 detik
    if (gN == TB_RING) {
      float a = 0, b = 0;
      for (int k = 0; k < 20; k++) {
        a += gHist[(gI + k) % TB_RING];                                 // 20 sampel tertua
        b += gHist[(gI + TB_RING - 20 + k) % TB_RING];                  // 20 sampel terbaru
      }
      rate4 = (b - a) / 20;
    }
    gHist[gI] = winG;
    gI = (gI + 1) % TB_RING;
    if (gN < TB_RING) gN++;

    // Menetap hanya setelah benar-benar tenang. Setelah menetap angka DIKUNCI di refG dan tidak ikut
    // rayapan sel beban (500 -> 501 -> 502 ...). Kunci dilepas jika beban berubah cepat, atau bergeser
    // lebih dari TB_UNLOCK_DEV_G sambil masih bergerak (misal bahan yang dituang pelan).
    if (!settled) {
      if (calmCnt >= TB_CALM_COUNT) {
        settled = true;
        refG = winG;
        needSay = abs((int)lroundf(winG - tare) - said) >= TB_SAY_DELTA_G;
        if (winG > TB_LOADED_G) { wasLoaded = true; relMin = 1e9f; }
      }
    } else if (fastN == 10) {
      moveCnt = (fabsf(winG - refG) > TB_UNLOCK_DEV_G && fabsf(rate4) > TB_CREEP_RATE_G) ? moveCnt + 1 : 0;
      if (fabsf(fastG - oldFast) > TB_MOVE_STEP_G || fabsf(fastG - refG) > TB_MOVE_FAR_G || moveCnt >= 3) {
        settled = false;
        calmCnt = 0;
        moveCnt = 0;
      }
    }

    // Setelah beban diangkat, sel beban tidak langsung kembali ke nol: ada sisa beberapa gram yang turun
    // pelan-pelan. Selama sisa itu masih di dalam pita dan tidak naik, layar langsung menampilkan 0.
    // Beban yang diangkat sebelum sempat stabil (kurang dari 1 detik) juga dihitung pernah ada.
    if (fastG > TB_LOADED_G) {
      if (loadCnt < 1000) loadCnt++;
      if (loadCnt == 5) { wasLoaded = true; peakG = fastG; }
      else if (loadCnt > 5 && fastG > peakG) peakG = fastG;
    } else {
      loadCnt = 0;
    }
    const float band = fmaxf(TB_RELEASE_MIN_G, fminf(TB_RELEASE_MAX_G, peakG * TB_RELEASE_FRAC));
    const bool inBand = wasLoaded && fabsf(fastG) < band;
    bool nowEmpty = false;
    if (inBand) {
      if (relMin > 1e8f || fastG < relMin) relMin = fastG;
      nowEmpty = fastG <= relMin + TB_REL_RISE_G;
    }
    if (!inBand) relMin = 1e9f;
    // Sisa kecil (< TB_EMPTY_G) yang sudah tenang: nolkan ulang.
    const bool zeroNow = wasLoaded && fabsf(fastG) < TB_EMPTY_G;
    if (zeroNow) {
      if (++emptyCnt >= 15 && calm) {
        zero = (int32_t)lroundf(winMean);
        wasLoaded = false;
        emptyCnt = 0;
        fastG = (filt - zero) / cpg;
        winG = (winMean - zero) / cpg;
        for (int i = 0; i < 10; i++) fastHist[i] = fastG;
        refG = winG;
        gN = gI = 0;
        relMin = 1e9f;
      }
    } else {
      emptyCnt = 0;
    }

    // Piringan atau wadah kosong (berat bersih sekitar 0): kunci tidak dipakai, angka boleh mengikuti drift kecil.
    if (settled && full && autoZero && fabsf(winG - tare) < 1.0f) refG = winG;
    float useG = (settled && full) ? refG : fastG;
    if (nowEmpty) useG = 0;
    gross = useG;
    over = useG > maxG + 5;
    stable = settled && full;

    if (stable && autoZero && fabsf(useG - tare) < 1.0f) tare += (useG - tare) * 0.02f;   // drift kecil
    net = useG - tare;

    const float hyst = stable ? TB_HYST_STABLE_G : 0.5f;
    if (fabsf(net - shown) > hyst) shown = (int)lroundf(net);

    if (stable && !over && !hold) {
      if (abs(shown) < TB_SAY_DELTA_G) { said = 0; needSay = false; }
      else if (needSay) { needSay = false; said = shown; announce = true; }
    }
  }
};
