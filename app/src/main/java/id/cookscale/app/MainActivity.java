package id.cookscale.app;

import android.app.Activity;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.net.ConnectivityManager;
import android.net.LinkAddress;
import android.net.LinkProperties;
import android.net.Network;
import android.net.NetworkCapabilities;
import android.net.Uri;
import android.os.Bundle;
import android.util.Base64;
import android.speech.tts.TextToSpeech;
import android.view.WindowManager;
import android.webkit.JavascriptInterface;
import android.webkit.WebResourceRequest;
import android.webkit.WebSettings;
import android.webkit.WebView;
import android.webkit.WebViewClient;

import org.json.JSONObject;

import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.Inet4Address;
import java.net.Proxy;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.util.LinkedHashSet;
import java.util.Locale;
import java.util.Set;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicReference;

/**
 * Tampilan ada di assets/index.html (sama dengan web).
 * Kelas ini mencari timbangan di WiFi, meneruskan permintaan HTTP, dan membacakan suara.
 */
public class MainActivity extends Activity {
    private WebView web;
    private TextToSpeech tts;
    private SharedPreferences prefs;
    private final ExecutorService io = Executors.newFixedThreadPool(3);
    private final ExecutorService finder = Executors.newSingleThreadExecutor();
    private volatile String host;        // alamat timbangan yang sedang dipakai
    private volatile boolean scanning;
    private volatile int fails;
    private static final int PICK_FIRMWARE = 7;
    private String otaPassword;
    private volatile boolean uploading;

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        prefs = getSharedPreferences("cookscale", MODE_PRIVATE);

        tts = new TextToSpeech(this, status -> {
            if (status == TextToSpeech.SUCCESS) tts.setLanguage(new Locale("id", "ID"));
        });

        web = new WebView(this);
        WebSettings s = web.getSettings();
        s.setJavaScriptEnabled(true);
        s.setAllowFileAccess(false);
        web.addJavascriptInterface(new Bridge(), "Android");
        web.setWebViewClient(new WebViewClient() {
            @Override
            public boolean shouldOverrideUrlLoading(WebView v, WebResourceRequest r) {
                return true;             // tidak pernah membuka halaman luar
            }
        });
        setContentView(web);
        web.loadUrl("file:///android_asset/index.html");
        startScan();
    }

    // ---------- Jaringan ----------
    /** WiFi yang aktif. Dipakai langsung agar mode AP (tanpa internet) tidak lewat data seluler. */
    private Network wifi() {
        ConnectivityManager cm = (ConnectivityManager) getSystemService(Context.CONNECTIVITY_SERVICE);
        for (Network n : cm.getAllNetworks()) {
            NetworkCapabilities c = cm.getNetworkCapabilities(n);
            if (c != null && c.hasTransport(NetworkCapabilities.TRANSPORT_WIFI)
                    && !c.hasTransport(NetworkCapabilities.TRANSPORT_VPN)) return n;
        }
        return null;
    }

    /** Hasil: {kode, isi}. */
    private String[] http(Network net, String ip, String method, String path, String body, int timeout) throws IOException {
        HttpURLConnection c = (HttpURLConnection) net.openConnection(new URL("http://" + ip + path), Proxy.NO_PROXY);
        try {
            c.setConnectTimeout(timeout);
            c.setReadTimeout(timeout);
            c.setUseCaches(false);
            c.setInstanceFollowRedirects(false);
            c.setRequestMethod(method);
            if ("POST".equals(method)) {
                byte[] data = body.getBytes(StandardCharsets.UTF_8);
                c.setDoOutput(true);
                c.setRequestProperty("Content-Type", "application/x-www-form-urlencoded;charset=UTF-8");
                c.setFixedLengthStreamingMode(data.length);
                try (OutputStream o = c.getOutputStream()) { o.write(data); }
            }
            int code = c.getResponseCode();
            InputStream in = code < 400 ? c.getInputStream() : c.getErrorStream();
            ByteArrayOutputStream out = new ByteArrayOutputStream();
            if (in != null) {
                try (InputStream i = in) {
                    byte[] buf = new byte[1024];
                    int n;
                    while ((n = i.read(buf)) > 0 && out.size() < 16384) out.write(buf, 0, n);
                }
            }
            return new String[]{String.valueOf(code), out.toString("UTF-8")};
        } finally {
            c.disconnect();
        }
    }

    // ---------- Pencarian otomatis ----------
    private boolean isCookScale(Network net, String ip, int timeout) {
        try {
            String[] r = http(net, ip, "GET", "/data", "", timeout);
            if (!"200".equals(r[0])) return false;
            JSONObject j = new JSONObject(r[1]);
            return j.has("sl") && j.has("sc") && j.has("bat") && j.has("items") && j.has("nets") && j.has("ap");
        } catch (Exception e) {
            return false;
        }
    }

    private synchronized void startScan() {
        if (scanning) return;
        scanning = true;
        finder.execute(() -> {
            try {
                Network net = wifi();
                if (net == null) return;
                String prefix = null;
                ConnectivityManager cm = (ConnectivityManager) getSystemService(Context.CONNECTIVITY_SERVICE);
                LinkProperties lp = cm.getLinkProperties(net);
                if (lp != null) {
                    for (LinkAddress a : lp.getLinkAddresses()) {
                        if (a.getAddress() instanceof Inet4Address) {
                            String ip = a.getAddress().getHostAddress();
                            prefix = ip.substring(0, ip.lastIndexOf('.') + 1);
                        }
                    }
                }
                // 1) alamat yang paling mungkin
                Set<String> first = new LinkedHashSet<>();
                String last = prefs.getString("host", null);
                if (last != null) first.add(last);
                if (prefix != null) first.add(prefix + "200");
                first.add("192.168.1.200");
                for (String ip : first) {
                    if (isCookScale(net, ip, 2500)) { found(ip); return; }
                }
                // 2) periksa seluruh jaringan
                if (prefix == null) return;
                ExecutorService pool = Executors.newFixedThreadPool(32);
                AtomicReference<String> hit = new AtomicReference<>();
                for (int i = 1; i < 255; i++) {
                    String ip = prefix + i;
                    pool.execute(() -> {
                        if (hit.get() == null && isCookScale(net, ip, 1500)) hit.compareAndSet(null, ip);
                    });
                }
                pool.shutdown();
                try { pool.awaitTermination(25, TimeUnit.SECONDS); } catch (InterruptedException ignored) { }
                pool.shutdownNow();
                if (hit.get() != null) found(hit.get());
            } finally {
                scanning = false;
            }
        });
    }

    private void found(String ip) {
        host = ip;
        fails = 0;
        prefs.edit().putString("host", ip).apply();
    }

    private void answer(int id, int code, String body) {
        runOnUiThread(() -> {
            if (web != null) web.evaluateJavascript("window.__cb(" + id + "," + code + "," + JSONObject.quote(body) + ")", null);
        });
    }

    private void note(String text) {
        runOnUiThread(() -> {
            if (web != null) web.evaluateJavascript("window.__note(" + JSONObject.quote(text) + ")", null);
        });
    }

    // ---------- Update program (OTA) ----------
    private void otaNote(String text) {
        runOnUiThread(() -> {
            if (web != null) web.evaluateJavascript("document.getElementById('otaP').textContent=" + JSONObject.quote(text), null);
        });
    }

    @Override
    protected void onActivityResult(int request, int result, Intent data) {
        super.onActivityResult(request, result, data);
        if (request != PICK_FIRMWARE) return;
        String password = otaPassword;
        otaPassword = null;
        if (result != RESULT_OK || data == null || data.getData() == null || password == null) return;
        Uri file = data.getData();
        uploading = true;
        web.evaluateJavascript("uploading=true", null);
        io.execute(() -> {
            try {
                upload(file, password);
            } catch (Exception e) {
                otaNote("Unggahan terputus. Coba lagi.");
            } finally {
                uploading = false;
                runOnUiThread(() -> { if (web != null) web.evaluateJavascript("uploading=false", null); });
            }
        });
    }

    private void upload(Uri file, String password) throws IOException {
        ByteArrayOutputStream bytes = new ByteArrayOutputStream();
        try (InputStream in = getContentResolver().openInputStream(file)) {
            if (in == null) throw new IOException("berkas");
            byte[] buf = new byte[4096];
            int n;
            while ((n = in.read(buf)) > 0) {
                bytes.write(buf, 0, n);
                if (bytes.size() > 2_000_000) { otaNote("Berkas terlalu besar."); return; }
            }
        }
        Network net = wifi();
        String ip = host;
        if (net == null || ip == null) { otaNote("Timbangan belum tersambung."); return; }
        byte[] body = bytes.toByteArray();
        String edge = "----CookScale" + System.currentTimeMillis();
        byte[] head = ("--" + edge + "\r\nContent-Disposition: form-data; name=\"f\"; filename=\"firmware.bin\"\r\n"
                + "Content-Type: application/octet-stream\r\n\r\n").getBytes(StandardCharsets.UTF_8);
        byte[] tail = ("\r\n--" + edge + "--\r\n").getBytes(StandardCharsets.UTF_8);

        HttpURLConnection c = (HttpURLConnection) net.openConnection(new URL("http://" + ip + "/update"), Proxy.NO_PROXY);
        try {
            c.setConnectTimeout(5000);
            c.setReadTimeout(60000);
            c.setRequestMethod("POST");
            c.setDoOutput(true);
            c.setRequestProperty("Content-Type", "multipart/form-data; boundary=" + edge);
            c.setRequestProperty("Authorization", "Basic "
                    + Base64.encodeToString(("ota:" + password).getBytes(StandardCharsets.UTF_8), Base64.NO_WRAP));
            c.setFixedLengthStreamingMode(head.length + body.length + tail.length);
            try (OutputStream o = c.getOutputStream()) {
                o.write(head);
                int shown = -1;
                for (int at = 0; at < body.length; at += 4096) {
                    o.write(body, at, Math.min(4096, body.length - at));
                    int pct = (int) (100L * at / body.length);
                    if (pct / 5 != shown) { shown = pct / 5; otaNote("Mengunggah " + pct + "%. Jangan matikan timbangan."); }
                }
                o.write(tail);
            }
            InputStream in = c.getResponseCode() < 400 ? c.getInputStream() : c.getErrorStream();
            ByteArrayOutputStream out = new ByteArrayOutputStream();
            if (in != null) {
                try (InputStream i = in) {
                    byte[] buf = new byte[512];
                    int n;
                    while ((n = i.read(buf)) > 0 && out.size() < 2048) out.write(buf, 0, n);
                }
            }
            otaNote(out.toString("UTF-8"));
        } finally {
            c.disconnect();
        }
    }

    // ---------- Jembatan untuk halaman ----------
    private class Bridge {
        @JavascriptInterface
        public void request(int id, String method, String path, String body) {
            if (!path.equals("/data") && !path.equals("/cmd") && !path.equals("/bye")) { answer(id, 0, ""); return; }
            String ip = host;
            if (ip == null) {
                startScan();
                answer(id, 0, "");
                return;
            }
            io.execute(() -> {
                try {
                    Network net = wifi();
                    if (net == null) throw new IOException("tanpa WiFi");
                    String[] r = http(net, ip, method, path, body, 2000);
                    fails = 0;
                    answer(id, Integer.parseInt(r[0]), r[1]);
                } catch (Exception e) {
                    if (!uploading && ++fails >= 6) { host = null; fails = 0; startScan(); }   // mungkin alamat berubah
                    answer(id, 0, "");
                }
            });
        }

        /** Alamat HP di WiFi, untuk membantu mencari penyebab jika timbangan tidak ketemu. */
        @JavascriptInterface
        public String phoneIp() {
            Network net = wifi();
            if (net == null) return "";
            ConnectivityManager cm = (ConnectivityManager) getSystemService(Context.CONNECTIVITY_SERVICE);
            LinkProperties lp = cm.getLinkProperties(net);
            if (lp != null) {
                for (LinkAddress a : lp.getLinkAddresses()) {
                    if (a.getAddress() instanceof Inet4Address) return a.getAddress().getHostAddress();
                }
            }
            return "";
        }

        /** Alamat yang diketik pengguna. Hanya alamat jaringan lokal. */
        @JavascriptInterface
        public void connectTo(String ip) {
            if (!ip.matches("(192\\.168|10\\.\\d{1,3}|172\\.(1[6-9]|2\\d|3[01]))(\\.\\d{1,3}){2}")) {
                note("Alamat tidak valid. Contoh: 192.168.1.200");
                return;
            }
            note("Menghubungi " + ip);
            io.execute(() -> {
                Network net = wifi();
                if (net != null && isCookScale(net, ip, 4000)) {
                    found(ip);
                    note("");
                } else {
                    note("Tidak ada jawaban CookScale dari " + ip);
                }
            });
        }

        @JavascriptInterface
        public void pickFirmware(String password) {
            runOnUiThread(() -> {
                if (uploading) return;
                otaPassword = password;
                Intent pick = new Intent(Intent.ACTION_GET_CONTENT);
                pick.setType("*/*");
                pick.addCategory(Intent.CATEGORY_OPENABLE);
                startActivityForResult(pick, PICK_FIRMWARE);
            });
        }

        @JavascriptInterface
        public boolean searching() { return host == null; }

        @JavascriptInterface
        public boolean hasWifi() { return wifi() != null; }

        @JavascriptInterface
        public void keepAwake(boolean on) {      // layar tetap hidup selama tersambung, mati normal saat timbangan tidur
            runOnUiThread(() -> {
                if (on) getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
                else getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
            });
        }

        @JavascriptInterface
        public void rescan() { host = null; startScan(); }

        @JavascriptInterface
        public void speak(String text) {
            if (tts != null) tts.speak(text, TextToSpeech.QUEUE_ADD, null, "cookscale");
        }
    }

    // ---------- Siklus hidup ----------
    @Override
    protected void onResume() {
        super.onResume();
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        web.onResume();
        if (host == null) startScan();
    }

    @Override
    protected void onPause() {
        String ip = host;
        if (ip != null) io.execute(() -> {          // beri tahu alat: halaman ditutup (LED kembali)
            try {
                Network net = wifi();
                if (net != null) http(net, ip, "POST", "/bye", "", 1000);
            } catch (IOException ignored) { }
        });
        web.onPause();
        super.onPause();
    }

    @Override
    public void onBackPressed() {
        web.evaluateJavascript("(function(){var s=document.getElementById('settings');"
                + "if(s&&!s.hidden){document.getElementById('back').click();return true}return false})()",
                r -> { if (!"true".equals(r)) finish(); });
    }

    @Override
    protected void onDestroy() {
        if (tts != null) tts.shutdown();
        web.destroy();
        web = null;
        io.shutdown();
        finder.shutdownNow();
        super.onDestroy();
    }
}
