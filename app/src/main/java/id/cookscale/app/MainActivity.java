package id.cookscale.app;

import android.app.Activity;
import android.content.Context;
import android.content.SharedPreferences;
import android.net.ConnectivityManager;
import android.net.LinkAddress;
import android.net.LinkProperties;
import android.net.Network;
import android.net.NetworkCapabilities;
import android.os.Bundle;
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
                    if (isCookScale(net, ip, 1500)) { found(ip); return; }
                }
                // 2) periksa seluruh jaringan
                if (prefix == null) return;
                ExecutorService pool = Executors.newFixedThreadPool(32);
                AtomicReference<String> hit = new AtomicReference<>();
                for (int i = 1; i < 255; i++) {
                    String ip = prefix + i;
                    pool.execute(() -> {
                        if (hit.get() == null && isCookScale(net, ip, 900)) hit.compareAndSet(null, ip);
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
                    if (++fails >= 6) { host = null; fails = 0; startScan(); }   // mungkin alamat berubah
                    answer(id, 0, "");
                }
            });
        }

        @JavascriptInterface
        public boolean searching() { return host == null; }

        @JavascriptInterface
        public boolean hasWifi() { return wifi() != null; }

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
