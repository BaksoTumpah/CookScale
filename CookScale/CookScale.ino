/*
 * CookScale - timbangan dapur 5 kg, ESP32-C3 + HX711, layar di HP.
 * Board: "ESP32C3 Dev Module", USB CDC On Boot: Enabled. Tanpa library tambahan.
 */
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include "Timbang.h"
#include <ESPmDNS.h>
#include <Preferences.h>
#include <ArduinoOTA.h>
#include <Update.h>
#include <math.h>
#include "esp_sleep.h"
#include "esp_system.h"
#include "driver/gpio.h"
#include "web.h"
#include "apk_data.h"      // APK aplikasi, ditanam otomatis oleh CI (bawaan repo: kosong)

// ---------- Pin ----------
const int PIN_BAT = 0, PIN_BTN = 3, PIN_DT = 4, PIN_SCK = 5, PIN_BUZ = 6, PIN_RED = 7, PIN_BLUE = 10;

// ---------- Sesuaikan jika perlu ----------
#define BUZZER_ACTIVE_LOW 0        // 1 jika modul buzzer berbunyi saat pin LOW
#define LOW_TX_POWER      1        // 1 = percobaan pertama pakai daya pancar rendah (hemat arus, aman untuk SuperMini); percobaan berikutnya bergantian
const uint8_t IP_AKHIR          = 200;      // IP tetap: angka terakhir. 0 = pakai IP dari router
const IPAddress AP_IP(192, 168, 1, 200);    // alamat mode AP, sama dengan mode station
const float DEFAULT_CPG        = 420.0f;   // perkiraan hitungan per gram, WAJIB dikalibrasi
const uint32_t SLEEP_AFTER_MS  = 300000;   // tidur setelah 5 menit diam
const uint32_t STA_TIMEOUT_MS  = 30000;   // batas total mencari WiFi rumah, lalu pindah ke mode AP
const uint32_t STA_SLOT_MS     = 9000;    // lama tiap percobaan sambung (kekuatan sinyal bergantian tiap putaran)
const float MAX_GRAM           = 5000;

// ---------- Pengaturan tersimpan ----------
Preferences pref;
const int MAX_NETS = 5;
String netS[MAX_NETS], netP[MAX_NETS];
int netCount = 0;
String apName, apPass, unitName, otaPass;   // otaPass kosong = OTA mati
float cpg, vCal, vMax, vMin;
bool lowTx = LOW_TX_POWER;
int crashCount = 0;                         // restart tidak normal berturut-turut (brownout, panic, watchdog)
bool safeAp = false, crashCleared = false;
String bootNote;                            // penjelasan restart tidak normal, tampil di HP saat mode AP                  // daya pancar rendah terakhir yang berhasil

// ---------- Bertahan selama deep sleep ----------
RTC_DATA_ATTR bool rtcValid = false;
RTC_DATA_ATTR bool rtcApMode = false;      // hanya true jika AP DIMINTA (tombol ditahan), bukan AP cadangan
RTC_DATA_ATTR int32_t rtcZero = 0;
RTC_DATA_ATTR float rtcTare = 0;
RTC_DATA_ATTR int rtcTarget = 0;
RTC_DATA_ATTR int rtcItems[20];
RTC_DATA_ATTR int rtcItemCount = 0;

// ---------- Keadaan ----------
enum Phase { LAMP, CONNECT, FAILBEEP, READY, SLEEPING };
Phase phase = LAMP;
bool apMode = false, wokeUp = false;
uint32_t phaseAt = 0, lastActive = 0, lastPoll = 0;
WebServer server(80);
DNSServer dns;                          // mode AP: semua nama domain diarahkan ke timbangan (captive portal)
bool dnsOn = false;

// timbang
Timbang tb;                        // penyaring berat (Timbang.h)
bool zeroSet = false;
uint32_t lastSample = 0;
bool stableW = false, holdOn = false, overload = false;
float grossG = 0, netG = 0, lastIdleG = 0;
int shownG = 0;
uint32_t sc = 0, pc = 0, oc = 0;   // penghitung kejadian untuk suara di HP
int swG = 0;

// takaran
enum Zone { Z_NONE, Z_NEAR, Z_OK, Z_OVER };
Zone zone = Z_NONE;
bool hitDone = false;
uint32_t nextDoseBeep = 0;

// baterai
float battV = 0;
int battPct = -1;
uint32_t nextBattRead = 0, nextBattBeep = 0;

// LED
uint32_t blinkStart = 0, blinkUntil = 0;

// tombol
bool btnLast = false, btnIgnore = false;
uint32_t btnAt = 0;

// ---------- Buzzer tanpa delay ----------
struct Step { uint16_t ms; bool on; };
Step bq[32];
int bqHead = 0, bqTail = 0;
bool bqBusy = false;
uint32_t bqEnd = 0;

void buzzer(bool on) { digitalWrite(PIN_BUZ, (on ^ BUZZER_ACTIVE_LOW) ? HIGH : LOW); }
void pushStep(uint16_t ms, bool on) {
  int n = (bqTail + 1) % 32;
  if (n == bqHead) return;
  bq[bqTail] = {ms, on};
  bqTail = n;
}
void beep(uint16_t onMs, int times = 1, uint16_t gap = 80, uint16_t delayMs = 0) {
  if (delayMs) pushStep(delayMs, false);
  for (int i = 0; i < times; i++) { pushStep(onMs, true); pushStep(gap, false); }
}
void buzzerTask(uint32_t now) {
  if (bqBusy && (int32_t)(now - bqEnd) < 0) return;
  if (bqHead == bqTail) { bqBusy = false; buzzer(false); return; }
  Step s = bq[bqHead];
  bqHead = (bqHead + 1) % 32;
  buzzer(s.on);
  bqEnd = now + s.ms;
  bqBusy = true;
}

// ---------- Pengaturan ----------
void loadSettings() {
  pref.begin("cookscale", false);
  netCount = constrain(pref.getInt("n", 0), 0, MAX_NETS);
  for (int i = 0; i < netCount; i++) {
    netS[i] = pref.getString(("s" + String(i)).c_str(), "");
    netP[i] = pref.getString(("p" + String(i)).c_str(), "");
  }
  apName = pref.getString("apn", "CookScale");
  apPass = pref.getString("app", "12345678");
  if (apPass.length() < 8) apPass = "12345678";
  unitName = pref.getString("unit", "g");
  otaPass = pref.getString("ota", "");
  cpg = pref.getFloat("cpg", DEFAULT_CPG);
  if (!isfinite(cpg) || fabsf(cpg) < 1) cpg = DEFAULT_CPG;
  vCal = pref.getFloat("vcal", 1.0f);
  vMax = pref.getFloat("vmax", 4.20f);
  vMin = pref.getFloat("vmin", 3.30f);
  lowTx = pref.getBool("lowtx", LOW_TX_POWER);
}
void saveNets() {
  pref.putInt("n", netCount);
  for (int i = 0; i < netCount; i++) {
    pref.putString(("s" + String(i)).c_str(), netS[i]);
    pref.putString(("p" + String(i)).c_str(), netP[i]);
  }
}

// ---------- HX711 (10 SPS, gain 128) ----------
bool hxRead(int32_t &out) {
  if (digitalRead(PIN_DT) == HIGH) return false;
  uint32_t v = 0;
  noInterrupts();                       // SCK HIGH > 60 us akan mematikan HX711
  for (int i = 0; i < 24; i++) {
    digitalWrite(PIN_SCK, HIGH); delayMicroseconds(1);
    v = (v << 1) | digitalRead(PIN_DT);
    digitalWrite(PIN_SCK, LOW); delayMicroseconds(1);
  }
  digitalWrite(PIN_SCK, HIGH); delayMicroseconds(1);
  digitalWrite(PIN_SCK, LOW);
  interrupts();
  if (v & 0x800000) v |= 0xFF000000;
  out = (int32_t)v;
  return true;
}

// ---------- Baterai ----------
float readBattRaw() {                   // volt sebelum kalibrasi (pembagi 100k + 100k)
  uint32_t sum = 0;
  for (int i = 0; i < 16; i++) sum += analogReadMilliVolts(PIN_BAT);
  return sum / 16.0f * 2.0f / 1000.0f;
}
void updateBatt(bool first) {
  float v = readBattRaw() * vCal;
  battV = (first || battV < 2.5f) ? v : battV * 0.9f + v * 0.1f;
  if (battV < 2.5f || battV > 4.6f) battPct = -1;   // tidak terpasang
  else battPct = (int)lroundf(constrain((battV - vMin) / (vMax - vMin), 0.0f, 1.0f) * 100);
}
uint32_t battGap() {
  return battPct >= 15 ? 180000 : battPct >= 10 ? 120000 : battPct >= 5 ? 60000 : 10000;
}
bool battLow() { return battPct >= 0 && battPct < 20; }

// ---------- Timbang ----------
bool pageOpen() { return lastPoll && millis() - lastPoll < 2500; }

void tare() {
  lastActive = millis();
  if (phase == LAMP || !zeroSet) return;
  int n = (int)lroundf(netG);
  if (n >= 3 && stableW) {
    if (rtcItemCount == 20) { memmove(rtcItems, rtcItems + 1, 19 * sizeof(int)); rtcItemCount--; }
    rtcItems[rtcItemCount++] = n;
  }
  rtcTare = grossG;
  netG = 0; shownG = 0; tb.afterTare();
  holdOn = false;
}

void doseAlerts(uint32_t now, int net) {
  int t = rtcTarget;
  if (!t || overload) { zone = Z_NONE; return; }
  Zone z = net > t + 5 ? Z_OVER : net >= t - 5 ? Z_OK : net >= t * 0.8f ? Z_NEAR : Z_NONE;
  if (z == Z_NEAR && (int32_t)(now - nextDoseBeep) >= 0) {
    beep(50, 1, 20);
    float k = (net - t * 0.8f) / (t * 0.2f);
    nextDoseBeep = now + 800 - (uint32_t)(680 * min(1.0f, k));
  }
  if (z == Z_OVER && (int32_t)(now - nextDoseBeep) >= 0) { beep(50, 3, 50, 200); nextDoseBeep = now + 1200; }
  if (z == Z_OK && stableW && !hitDone) { hitDone = true; beep(700, 1, 80, 150); pc++; }
  if (z == Z_OVER && zone != Z_OVER) oc++;
  if (z != Z_OK) hitDone = false;
  zone = z;
}

void scaleTask(uint32_t now) {
  int32_t r;
  if (!hxRead(r)) return;
  lastSample = now;
  tb.feed(r, cpg);
  if (!zeroSet) return;
  tb.update(cpg, rtcZero, rtcTare, holdOn, !rtcTarget, MAX_GRAM);
  grossG = tb.gross; netG = tb.net; shownG = tb.shown;
  stableW = tb.stable; overload = tb.over;

  if (fabsf(grossG - lastIdleG) > 3) { lastIdleG = grossG; lastActive = now; }

  if (phase == LAMP) return;
  if (tb.announce) {
    swG = tb.said; sc++;
    beep(80, 2);
    blinkStart = now; blinkUntil = now + 320;
  }
  doseAlerts(now, shownG);
}

// ---------- WiFi ----------
int cand[MAX_NETS], candCount = 0, candI = 0;
bool scanning = false, triedLow = false;
uint32_t tryUntil = 0, staStart = 0;
int attemptNo = 0;
volatile uint16_t lastReason = 0;      // alasan putus terakhir dari WiFi (kode ESP-IDF)
uint16_t failReason = 0;               // alasan gagal yang ditampilkan di HP saat mode AP
bool failed = false;
uint32_t restartAt = 0;

void onWifiEvent(arduino_event_id_t event, arduino_event_info_t info) {
  if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
    uint16_t r = info.wifi_sta_disconnected.reason;
    if (r != 8) lastReason = r;        // 8 = kita sendiri yang memutus sebelum mencoba lagi
  } else if (event == ARDUINO_EVENT_WIFI_STA_GOT_IP) {
    lastReason = 0;
  }
}

String whyText() {
  String o = bootNote;
  if (!failed) return o;
  const char *t;
  switch (failReason) {
    case 201: t = "WiFi rumah tidak ditemukan. Pastikan 2,4 GHz (bukan 5 GHz), nama persis sama, dan dekat router"; break;
    case 2: case 15: case 202: case 204: t = "Kata sandi WiFi salah, atau sinyal terlalu lemah"; break;
    case 203: case 205: t = "Router menolak sambungan (cek batas perangkat atau filter MAC)"; break;
    case 200: t = "Sinyal WiFi terlalu lemah"; break;
    default: t = "Tidak ada jawaban dari router. Dekatkan ke router lalu coba lagi"; break;
  }
  if (o.length()) o += " | ";
  return o + "Gagal tersambung ke WiFi rumah: " + t + " (kode " + String(failReason) + ")";
}

void setPhase(Phase p) { phase = p; phaseAt = millis(); }

// ---------- Indikator update: buzzer dan kedua LED berkedip bersamaan ----------
void otaBlink() {
  bool on = millis() % 500 < 100;
  buzzer(on);
  digitalWrite(PIN_RED, on);
  digitalWrite(PIN_BLUE, on);
}
void otaBlinkOff() {
  buzzer(false);
  digitalWrite(PIN_RED, LOW);
  digitalWrite(PIN_BLUE, LOW);
  bqHead = bqTail; bqBusy = false;    // buang beep yang tertunda
}

// ---------- OTA lewat Arduino IDE ----------
bool otaStarted = false;
void startOta() {
  if (otaStarted || !otaPass.length()) return;
  ArduinoOTA.setHostname("cookscale");
  ArduinoOTA.setPassword(otaPass.c_str());
  ArduinoOTA.onStart([]() { lastActive = millis(); otaBlink(); });
  ArduinoOTA.onProgress([](unsigned int, unsigned int) { lastActive = millis(); otaBlink(); });
  ArduinoOTA.onEnd([]() { otaBlinkOff(); });
  ArduinoOTA.onError([](ota_error_t) { otaBlinkOff(); });
  ArduinoOTA.begin();
  otaStarted = true;
}

void enterReady() {
  startOta();
  setPhase(READY);
  lastActive = millis();
  beep(150);
}

void startAp() {
  apMode = true;                       // rtcApMode sengaja tidak diubah: AP cadangan tidak boleh menetap
  setPhase(CONNECT);
  WiFi.mode(WIFI_AP);                  // sekaligus mematikan station
  WiFi.softAPConfig(AP_IP, AP_IP, IPAddress(255, 255, 255, 0));
  if (!WiFi.softAP(apName.c_str(), apPass.c_str())) WiFi.softAP("CookScale", "12345678");
#if LOW_TX_POWER
  WiFi.setTxPower(WIFI_POWER_8_5dBm);
#endif
  // Captive portal: HP yang tersambung mengecek internet lewat alamat acak, jawabannya dialihkan ke
  // halaman timbangan, sehingga HP menampilkan notifikasi "masuk ke jaringan WiFi" dan membuka layar timbangan.
  if (dnsOn) dns.stop();
  dns.setErrorReplyCode(DNSReplyCode::NoError);
  dnsOn = dns.start(53, "*", AP_IP);
  Serial.printf("AP \"%s\", buka http://%s (captive portal %s)\n", apName.c_str(), WiFi.softAPIP().toString().c_str(), dnsOn ? "aktif" : "gagal");
}

void startSta() {
  apMode = false; rtcApMode = false;
  if (dnsOn) { dns.stop(); dnsOn = false; }
  setPhase(CONNECT);
  staStart = millis();
  candCount = candI = 0;
  tryUntil = 0;
  attemptNo = 0;
  lastReason = 0; failReason = 0; failed = false;
  WiFi.mode(WIFI_STA);
  WiFi.setHostname("cookscale");
  WiFi.setSleep(false);                // tanpa ini alat sering tidak menjawab saat dicari
  WiFi.setTxPower(lowTx ? WIFI_POWER_8_5dBm : WIFI_POWER_19_5dBm);   // arus puncak rendah saat mencari WiFi
  scanning = netCount > 1;             // pindai hanya jika ada lebih dari satu pilihan
  if (scanning) WiFi.scanNetworks(true);
  else if (netCount == 1) cand[candCount++] = 0;
}

void tryNext() {
  if (candI >= candCount) candI = 0;
  int i = cand[candI++];
  // Putaran genap: pakai daya pancar yang terakhir berhasil. Putaran ganjil: kebalikannya.
  // Board ESP32-C3 SuperMini sering hanya mau tersambung pada daya rendah, board lain pada daya normal.
  bool low = lowTx ^ ((attemptNo / (candCount ? candCount : 1)) % 2 == 1);
  attemptNo++;
  triedLow = low;
  WiFi.disconnect();
  WiFi.config(IPAddress((uint32_t)0), IPAddress((uint32_t)0), IPAddress((uint32_t)0));  // DHCP dulu
  WiFi.setTxPower(low ? WIFI_POWER_8_5dBm : WIFI_POWER_19_5dBm);
  WiFi.begin(netS[i].c_str(), netP[i].c_str());
  WiFi.setTxPower(low ? WIFI_POWER_8_5dBm : WIFI_POWER_19_5dBm);
  uint32_t slot = candCount > 1 ? max<uint32_t>(6000, 24000 / candCount) : STA_SLOT_MS;
  tryUntil = millis() + slot;
  Serial.printf("Mencoba WiFi \"%s\" (percobaan %d, daya %s)\n", netS[i].c_str(), attemptNo, low ? "rendah" : "normal");
}

void wifiTask(uint32_t now) {
  if (phase == FAILBEEP) { if ((int32_t)(now - phaseAt) > 1100) startAp(); return; }
  if (phase != CONNECT) return;
  if (apMode) {
    if ((int32_t)(now - phaseAt) > 2000) { enterReady(); }
    return;
  }
  if (WiFi.status() == WL_CONNECTED) {
    WiFi.setAutoReconnect(true);
    // IP tetap tanpa pengaturan router: ambil jaringan dari DHCP, lalu ganti angka terakhir
    if (IP_AKHIR) {
      IPAddress ip = WiFi.localIP(), gw = WiFi.gatewayIP(), mask = WiFi.subnetMask(), dns = WiFi.dnsIP();
      if (mask[3] == 0 && gw[3] != IP_AKHIR) {
        ip[3] = IP_AKHIR;
        WiFi.config(ip, gw, mask, dns);
      }
    }
    if (lowTx != triedLow) { lowTx = triedLow; pref.putBool("lowtx", lowTx); }   // ingat pengaturan yang berhasil
    MDNS.begin("cookscale");
    MDNS.addService("http", "tcp", 80);
    Serial.printf("Tersambung. Buat QR untuk: http://%s\n", WiFi.localIP().toString().c_str());
    enterReady();
    return;
  }
  if ((int32_t)(now - staStart) > (int32_t)STA_TIMEOUT_MS) {
    failReason = lastReason ? lastReason : 1;
    failed = true;
    Serial.printf("WiFi gagal (status %d, alasan %u, tersimpan %d), pindah ke mode AP\n", (int)WiFi.status(), (unsigned)failReason, netCount);
    beep(1000);
    setPhase(FAILBEEP);
    return;
  }
  if (scanning) {
    int n = WiFi.scanComplete();
    if (n == WIFI_SCAN_RUNNING) return;
    scanning = false;
    for (int i = 0; i < netCount; i++)
      for (int j = 0; j < n; j++)
        if (WiFi.SSID(j) == netS[i]) { cand[candCount++] = i; break; }
    if (!candCount) for (int i = 0; i < netCount; i++) cand[candCount++] = i;   // SSID tersembunyi
    WiFi.scanDelete();
  }
  if (candCount && (int32_t)(now - tryUntil) >= 0) tryNext();
}

// ---------- Deep sleep ----------
void goSleep() {
  Serial.println("Deep sleep");
  Serial.flush();
  WiFi.disconnect(true);
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_OFF);
  digitalWrite(PIN_RED, LOW);
  digitalWrite(PIN_BLUE, LOW);
  buzzer(false);
  digitalWrite(PIN_SCK, HIGH);          // HIGH > 60 us: HX711 power down
  delayMicroseconds(100);
  while (digitalRead(PIN_BTN) == LOW) delay(20);
  delay(50);
  gpio_hold_en((gpio_num_t)PIN_SCK);
  gpio_hold_en((gpio_num_t)PIN_BUZ);
  gpio_deep_sleep_hold_en();
  rtcValid = true;
  esp_deep_sleep_enable_gpio_wakeup(1ULL << PIN_BTN, ESP_GPIO_WAKEUP_GPIO_LOW);
  esp_deep_sleep_start();               // satu-satunya pembangun: tombol
}

// ---------- Web ----------
String jsonStr(const String &s) {
  String o = "\"";
  for (unsigned i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '"' || c == '\\') { o += '\\'; o += c; }
    else if ((uint8_t)c < 32) o += ' ';
    else o += c;
  }
  return o + "\"";
}

void handleData() {
  if (!pageOpen()) { tb.resay(); }       // halaman baru dibuka: bacakan ulang berat saat ini
  lastPoll = millis();
  String net = apMode ? "AP " + apName : WiFi.SSID();
  String j;
  j.reserve(600);
  j += "{\"sl\":" + String(phase == SLEEPING ? 1 : 0);
  j += ",\"w\":" + String(shownG);
  j += ",\"g\":" + String((int)lroundf(grossG));
  j += ",\"st\":" + String(stableW ? 1 : 0);
  j += ",\"ov\":" + String(overload ? 1 : 0);
  j += ",\"err\":" + String(millis() - lastSample > 2000 ? 1 : 0);
  j += ",\"ota\":" + String(otaPass.length() ? 1 : 0);
  j += ",\"hold\":" + String(holdOn ? 1 : 0);
  j += ",\"t\":" + String(rtcTarget);
  j += ",\"sc\":" + String(sc) + ",\"sw\":" + String(swG) + ",\"pc\":" + String(pc) + ",\"oc\":" + String(oc);
  j += ",\"bat\":" + String(battPct) + ",\"v\":" + String(battV, 2);
  j += ",\"vmax\":" + String(vMax, 2) + ",\"vmin\":" + String(vMin, 2);
  j += ",\"why\":" + jsonStr(apMode ? whyText() : String(""));
  j += ",\"u\":" + jsonStr(unitName) + ",\"net\":" + jsonStr(net) + ",\"ap\":" + jsonStr(apName);
  j += ",\"items\":[";
  for (int i = 0; i < rtcItemCount; i++) { if (i) j += ','; j += rtcItems[i]; }
  j += "],\"nets\":[";                  // kata sandi tidak pernah dikirim ke HP
  for (int i = 0; i < netCount; i++) { if (i) j += ','; j += jsonStr(netS[i]); }
  j += "]}";
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", j);
}

void reply(bool ok, const char *msg = "") { server.send(ok ? 200 : 400, "text/plain; charset=utf-8", msg); }

void handleCmd() {
  String c = server.arg("c");
  lastActive = millis();
  if (c == "touch") return reply(true);
  if (c == "tare") { tare(); return reply(true); }
  if (c == "hold") { holdOn = !holdOn; return reply(true); }
  if (c == "clear") { rtcItemCount = 0; return reply(true); }
  if (c == "target") { rtcTarget = constrain((int)server.arg("v").toInt(), 0, 5000); hitDone = false; return reply(true); }
  if (c == "unit") {
    String u = server.arg("v");
    if (u != "g" && u != "kg" && u != "air" && u != "susu") return reply(false);
    unitName = u; pref.putString("unit", u); tb.resay();
    return reply(true);
  }
  static int32_t calZero = 0;
  static bool calReady = false;
  if (c == "cal0") {
    if (!stableW) return reply(false, "Angka belum stabil. Tunggu sebentar, lalu tekan Lanjut.");
    if (zeroSet && fabsf(grossG) > 50) return reply(false, "Piringan masih berisi. Angkat semua beban dulu.");
    calZero = (int32_t)lroundf(tb.winMean); calReady = true;
    return reply(true);
  }
  if (c == "cal") {
    float w = server.arg("w").toFloat();
    float diff = tb.winMean - calZero;
    if (!calReady) return reply(false, "Mulai kalibrasi dari awal.");
    if (!(w >= 100 && w <= 5000)) return reply(false, "Berat acuan harus 100 sampai 5000 gram.");
    if (!stableW) return reply(false, "Angka belum stabil. Tunggu sebentar, lalu simpan.");
    if (fabsf(diff) < 5000) return reply(false, "Beban acuan tidak terdeteksi. Periksa bebannya.");
    cpg = diff / w;
    pref.putFloat("cpg", cpg);
    rtcZero = calZero; rtcTare = 0; tb.clear(); tb.afterTare(); calReady = false;
    return reply(true, "Kalibrasi tersimpan.");
  }
  if (c == "addnet") {
    String s = server.arg("s"), p = server.arg("p");
    if (!s.length() || s.length() > 32) return reply(false, "Isi nama WiFi dulu.");
    if (p.length() && (p.length() < 8 || p.length() > 63)) return reply(false, "Kata sandi minimal 8 karakter.");
    int i = 0;
    while (i < netCount && netS[i] != s) i++;
    if (i == netCount) {
      if (netCount >= MAX_NETS) return reply(false, "Maksimal 5 WiFi. Hapus salah satu dulu.");
      netCount++;
    }
    netS[i] = s; netP[i] = p;
    saveNets();
    if (apMode) {
      restartAt = millis() + 2500;
      return reply(true, "Tersimpan. Timbangan menyala ulang dan mencoba tersambung ke WiFi ini. Sambungkan HP ke WiFi yang sama.");
    }
    return reply(true, "Tersimpan. Dipakai saat timbangan dinyalakan lagi.");
  }
  if (c == "delnet") {
    int i = server.arg("i").toInt();
    if (i < 0 || i >= netCount) return reply(false);
    for (; i < netCount - 1; i++) { netS[i] = netS[i + 1]; netP[i] = netP[i + 1]; }
    netCount--;
    saveNets();
    return reply(true);
  }
  if (c == "ap") {
    String s = server.arg("s"), p = server.arg("p");
    if (!s.length() || s.length() > 32) return reply(false, "Isi nama AP dulu.");
    if (p.length() < 8 || p.length() > 63) return reply(false, "Kata sandi AP minimal 8 karakter.");
    apName = s; apPass = p;
    pref.putString("apn", s); pref.putString("app", p);
    return reply(true, "Tersimpan. Berlaku saat AP dinyalakan lagi.");
  }
  if (c == "otapass") {
    String o = server.arg("o"), p = server.arg("p");
    if (otaPass.length() && o != otaPass) return reply(false, "Kata sandi OTA lama salah.");
    if (p.length() < 8 || p.length() > 63 || p == "12345678") return reply(false, "Minimal 8 karakter dan bukan 12345678.");
    for (unsigned i = 0; i < p.length(); i++)
      if ((uint8_t)p[i] < 33 || (uint8_t)p[i] > 126) return reply(false, "Pakai huruf, angka, atau simbol tanpa spasi.");
    otaPass = p;
    pref.putString("ota", p);
    if (otaStarted) ArduinoOTA.setPassword(p.c_str());
    else if (phase == READY) startOta();
    return reply(true, "Kata sandi OTA tersimpan.");
  }
  if (c == "volt") {
    String ms = server.arg("m");
    float m = ms.toFloat(), hi = server.arg("hi").toFloat(), lo = server.arg("lo").toFloat();
    if (!(lo >= 3.0f && lo <= 3.7f)) return reply(false, "Tegangan 0% harus antara 3,00 dan 3,70 V.");
    if (!(hi >= 3.9f && hi <= 4.2f)) return reply(false, "Tegangan 100% harus antara 3,90 dan 4,20 V.");
    if (ms.length()) {
      float raw = readBattRaw();
      if (raw < 2.5f || !(m / raw >= 0.85f && m / raw <= 1.15f))
        return reply(false, "Angka multimeter terlalu jauh dari pembacaan alat. Periksa lagi.");
      vCal = m / raw;
      pref.putFloat("vcal", vCal);
    }
    vMax = hi; vMin = lo;
    pref.putFloat("vmax", hi); pref.putFloat("vmin", lo);
    updateBatt(true);
    nextBattBeep = millis() + battGap();
    return reply(true, "Kalibrasi baterai tersimpan.");
  }
  if (c == "vreset") {
    vCal = 1; vMax = 4.2f; vMin = 3.3f;
    pref.putFloat("vcal", vCal); pref.putFloat("vmax", vMax); pref.putFloat("vmin", vMin);
    updateBatt(true);
    return reply(true, "Kembali ke bawaan.");
  }
  reply(false);
}

// ---------- OTA lewat web ----------
String upError;
bool upStarted = false;

void handleUpload() {
  HTTPUpload &u = server.upload();
  if (u.status == UPLOAD_FILE_START) {
    upError = "";
    upStarted = false;
    lastActive = millis();
    if (!otaPass.length()) upError = "Buat kata sandi OTA dulu.";
    else if (!server.authenticate("ota", otaPass.c_str())) upError = "Kata sandi OTA salah.";
    else if (battLow()) upError = "Baterai di bawah 20%. Isi daya dulu.";
  } else if (u.status == UPLOAD_FILE_WRITE) {
    lastActive = millis();
    if (upError.length()) return;
    if (!upStarted) {
      // Berkas aplikasi ESP32 punya penanda 0xABCD5432 pada byte ke-32
      static const uint8_t mark[4] = {0x32, 0x54, 0xCD, 0xAB};
      if (u.currentSize < 36 || u.buf[0] != 0xE9 || memcmp(u.buf + 32, mark, 4) != 0 || u.buf[12] != 5) {
        upError = "Berkas bukan program ESP32-C3. Pilih CookScale.ino.bin.";
        return;
      }
      if (!Update.begin(UPDATE_SIZE_UNKNOWN)) { upError = "Tidak bisa memulai update."; return; }
      upStarted = true;
    }
    otaBlink();
    if (Update.write(u.buf, u.currentSize) != u.currentSize) upError = "Gagal menulis. Berkas mungkin terlalu besar.";
  } else if (u.status == UPLOAD_FILE_END) {
    if (!upError.length() && (!upStarted || !Update.end(true))) upError = "Berkas rusak atau tidak lengkap.";
    if (upError.length() && upStarted) Update.abort();
    otaBlinkOff();
  } else if (u.status == UPLOAD_FILE_ABORTED) {
    if (upStarted) Update.abort();
    upError = "Unggahan terputus.";
    otaBlinkOff();
  }
}

void handleUploadDone() {
  bool ok = upStarted && !upError.length();
  server.send(ok ? 200 : 400, "text/plain; charset=utf-8",
              ok ? "Update berhasil. Timbangan menyala ulang, kosongkan piringan."
                 : (upError.length() ? upError.c_str() : "Tidak ada berkas."));
  upStarted = false;
  upError = "";
  if (ok) { delay(1000); ESP.restart(); }
}

// Semua alamat yang tidak dikenal (cek internet Android/iOS/Windows, atau ketikan sembarang) dialihkan ke layar timbangan.
void captiveRedirect() {
  server.sendHeader("Location", String("http://") + AP_IP.toString() + "/", true);
  server.sendHeader("Cache-Control", "no-store");
  server.send(302, "text/plain", "");
}

// Aplikasi diunduh langsung dari timbangan, tanpa internet. Jika APK belum ditanam (build lokal), arahkan ke rilis GitHub.
void sendApk() {
  lastActive = millis();
  if (APK_LEN == 0) {
    server.sendHeader("Location", "https://github.com/BaksoTumpah/CookScale/releases/latest/download/CookScale.apk", true);
    server.send(302, "text/plain", "");
    return;
  }
  server.sendHeader("Content-Disposition", "attachment; filename=\"CookScale.apk\"");
  server.sendHeader("Cache-Control", "no-store");
  server.send_P(200, "application/vnd.android.package-archive", (PGM_P)APK_DATA, APK_LEN);
}

void setupWeb() {
  server.on("/update", HTTP_POST, handleUploadDone, handleUpload);
  server.on("/", HTTP_GET, []() { server.send_P(200, "text/html; charset=utf-8", PAGE); });
  server.on("/data", HTTP_GET, handleData);
  server.on("/cmd", HTTP_POST, handleCmd);
  server.on("/bye", HTTP_POST, []() { lastPoll = 0; reply(true); });
  server.on("/CookScale.apk", HTTP_GET, sendApk);
  server.onNotFound([]() { if (apMode) captiveRedirect(); else reply(false, "Tidak ada"); });
  server.begin();
}

// ---------- LED dan tombol ----------
void ledTask(uint32_t now) {
  bool r = false, b = false;
  bool slow = (now / 600) % 2 == 0;
  bool open = pageOpen();
  if (phase == LAMP) r = b = true;
  else if (phase == CONNECT || phase == FAILBEEP) r = slow;
  else if (phase == READY) {
    if (!apMode && WiFi.status() != WL_CONNECTED) r = slow;
    else if (open) b = true;
    else if (apMode && WiFi.softAPgetStationNum() > 0) b = slow;
    else r = true;
  }
  if (phase != SLEEPING && (int32_t)(blinkUntil - now) > 0) {
    int k = (int32_t)(now - blinkStart) / 80;
    b = open ? (k % 2 == 1) : (k % 2 == 0);
  }
  digitalWrite(PIN_RED, r);
  digitalWrite(PIN_BLUE, b);
}

void buttonTask(uint32_t now) {
  bool down = digitalRead(PIN_BTN) == LOW;
  if (btnIgnore) { if (!down) btnIgnore = false; btnLast = false; return; }
  if (down && !btnLast) btnAt = now;
  if (!down && btnLast) {
    uint32_t d = now - btnAt;
    if (d > 40 && d < 1500) tare();     // tekan singkat = tare
  }
  btnLast = down;
}

// ---------- Setup ----------
void setup() {
  gpio_force_unhold_all();             // ESP32-C3: setelah bangun dari deep sleep SEMUA pin masih terkunci (LED merah/biru ikut beku) sampai dilepas
  wokeUp = esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_GPIO && rtcValid;
  pinMode(PIN_BTN, INPUT_PULLUP);
  bool held = digitalRead(PIN_BTN) == LOW;

  buzzer(false);
  pinMode(PIN_BUZ, OUTPUT);
  pinMode(PIN_SCK, OUTPUT);
  digitalWrite(PIN_SCK, LOW);
  gpio_deep_sleep_hold_dis();
  gpio_hold_dis((gpio_num_t)PIN_SCK);
  gpio_hold_dis((gpio_num_t)PIN_BUZ);
  pinMode(PIN_DT, INPUT_PULLUP);
  pinMode(PIN_RED, OUTPUT);
  pinMode(PIN_BLUE, OUTPUT);

  Serial.begin(115200);
  WiFi.persistent(false);              // sandi WiFi hanya disimpan di pengaturan CookScale
  WiFi.onEvent(onWifiEvent);
  loadSettings();
  {
    esp_reset_reason_t rr = esp_reset_reason();
    bool bad = rr == ESP_RST_PANIC || rr == ESP_RST_INT_WDT || rr == ESP_RST_TASK_WDT || rr == ESP_RST_WDT || rr == ESP_RST_BROWNOUT;
    crashCount = pref.getInt("crash", 0);
    if (bad) { crashCount++; pref.putInt("crash", crashCount); pref.putInt("crr", (int)rr); }
    int cr = pref.getInt("crr", 0);
    Serial.printf("Alasan restart: %d, restart tidak normal berturut-turut: %d\n", (int)rr, crashCount);
    if (crashCount > 0) {
      const char *t = cr == ESP_RST_BROWNOUT ? "daya kurang kuat saat WiFi menyala (brownout). Coba baterai penuh atau kabel daya lain, atau tambah kapasitor 100-470 uF dekat ESP"
                    : cr == ESP_RST_PANIC ? "program error (panic)"
                    : "program macet (watchdog)";
      bootNote = String("Timbangan sempat restart tidak normal ") + crashCount + "x: " + t;
    }
    safeAp = crashCount >= 2;           // dua kali berturut-turut: masuk mode AP agar alasannya bisa dibaca di HP
  }
  updateBatt(true);
  btnIgnore = held;                    // tekan untuk bangun / mode AP tidak dihitung tare
  lastActive = millis();
  if (wokeUp) {
    zeroSet = true;                    // titik nol dan tare tetap dari sebelum tidur
    apMode = rtcApMode || netCount == 0 || safeAp;   // AP cadangan tidak menetap: bangun dari tidur = coba WiFi rumah lagi
    if (apMode) startAp(); else startSta();
  } else {
    rtcApMode = held;                       // ditahan saat daya masuk = mode AP yang menetap
    apMode = held || safeAp;
    rtcValid = false; rtcTare = 0; rtcTarget = 0; rtcItemCount = 0;
    setPhase(LAMP);
    if (battLow()) beep(2000);
    WiFi.mode(apMode ? WIFI_AP : WIFI_STA);    // siapkan jaringan sebelum server
  }
  setupWeb();
  nextBattBeep = millis() + 2000 + (battLow() ? battGap() : 0);
}

// ---------- Loop ----------
void loop() {
  uint32_t now = millis();
  if (dnsOn) dns.processNextRequest();
  server.handleClient();
  if (otaStarted) ArduinoOTA.handle();
  now = millis();
  scaleTask(now);
  wifiTask(now);
  buttonTask(now);
  if (restartAt && (int32_t)(now - restartAt) >= 0) ESP.restart();   // setelah WiFi rumah disimpan di mode AP

  if (phase == LAMP && (int32_t)(now - phaseAt) >= 2000) {
    if (!zeroSet && tb.haveData) { rtcZero = (int32_t)tb.filt; zeroSet = true; }  // piringan harus kosong
    if (apMode || netCount == 0 || safeAp) startAp(); else startSta();   // belum ada WiFi tersimpan atau restart berulang: langsung AP
  }
  if (phase != LAMP && !zeroSet && tb.haveData && tb.rawN > 15) { rtcZero = (int32_t)tb.filt; zeroSet = true; }

  if (!crashCleared && phase == READY && (int32_t)(now - phaseAt) > 8000) {   // sudah stabil: hapus catatan restart tidak normal
    crashCleared = true;
    if (crashCount) { crashCount = 0; pref.putInt("crash", 0); }
  }

  if (now >= nextBattRead) { nextBattRead = now + 2000; updateBatt(false); }
  if (phase == READY && battLow() && (int32_t)(now - nextBattBeep) >= 0) {
    beep(300);
    nextBattBeep = now + battGap();
  }

  // Tidur: beri waktu 1,5 detik agar HP menerima status "tidur"
  if (phase == READY && (int32_t)(now - lastActive) > (int32_t)SLEEP_AFTER_MS) { setPhase(SLEEPING); }
  if (phase == SLEEPING && (int32_t)(now - phaseAt) > 1500) goSleep();

  buzzerTask(millis());
  ledTask(millis());
  delay(2);
}
