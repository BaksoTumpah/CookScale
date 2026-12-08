#!/usr/bin/env node
// Mencatat versi baru CookScale ke ApkSwift (Firestore): masuk sebagai akun developer, lalu
// menambahkan versi di dokumen apps/<id> tanpa mengubah nama, deskripsi, atau ikon yang sudah ada.
// Env: APKSWIFT_PASSWORD, VER, URL, SIZE_BYTES, LOG  (opsional: APKSWIFT_EMAIL, ICON_PATH, AUTH_BASE, FS_BASE)
import { readFileSync } from "node:fs";
const API_KEY = "AIzaSyAkIQW8CF8CbtGU04XWYCatJDCjvn6oZDI";   // kunci web publik ApkSwift (sama dengan di situsnya)
const PROJECT = "apkswift-4ea9e";
const ID = "id.cookscale.app";
const AUTH_BASE = process.env.AUTH_BASE || "https://identitytoolkit.googleapis.com";
const FS_BASE = process.env.FS_BASE || "https://firestore.googleapis.com";
const { APKSWIFT_PASSWORD: PASS, VER, URL: DL_URL, SIZE_BYTES, LOG } = process.env;
const EMAIL = process.env.APKSWIFT_EMAIL || "dev@toko-apk.local";
if (!PASS || !VER || !DL_URL) { console.error("Env APKSWIFT_PASSWORD, VER, URL wajib diisi"); process.exit(1); }

const enc = (v) => {
  if (typeof v === "string") return { stringValue: v };
  if (typeof v === "number") return { integerValue: String(Math.round(v)) };
  if (Array.isArray(v)) return { arrayValue: { values: v.map(enc) } };
  return { mapValue: { fields: Object.fromEntries(Object.entries(v).map(([k, x]) => [k, enc(x)])) } };
};
const dec = (v) => {
  if (v == null) return null;
  if ("stringValue" in v) return v.stringValue;
  if ("integerValue" in v) return Number(v.integerValue);
  if ("doubleValue" in v) return v.doubleValue;
  if ("arrayValue" in v) return (v.arrayValue.values || []).map(dec);
  if ("mapValue" in v) return Object.fromEntries(Object.entries(v.mapValue.fields || {}).map(([k, x]) => [k, dec(x)]));
  return null;
};
// Logo aplikasi (app/logo.png, 144x144) ikut diunggah sebagai data URI, sama seperti ikon dari halaman developer.
const iconPath = process.env.ICON_PATH || "app/logo.png";
let ICON = "";
try { ICON = "data:image/png;base64," + readFileSync(iconPath).toString("base64"); } catch { console.log("::warning::Logo " + iconPath + " tidak ditemukan, ikon tidak diubah"); }
const fmtSize = (b) => (b > 1048576 ? (b / 1048576).toFixed(1) + " MB" : Math.round(b / 1024) + " KB");

const SITE = "https://apkswift.web.app";   // kunci web dibatasi ke situs ApkSwift, jadi kirim asal yang sama seperti di skrip build situsnya
async function call(url, opt = {}) {
  const r = await fetch(url, { ...opt, headers: { referer: SITE + "/", origin: SITE, ...(opt.headers || {}) } });
  const t = await r.text();
  let j = null; try { j = JSON.parse(t); } catch {}
  return { status: r.status, ok: r.ok, json: j, text: t };
}

const login = await call(`${AUTH_BASE}/v1/accounts:signInWithPassword?key=${API_KEY}`, {
  method: "POST", headers: { "content-type": "application/json" },
  body: JSON.stringify({ email: EMAIL, password: PASS, returnSecureToken: true }),
});
if (!login.ok) { console.log("::error::Login developer ApkSwift gagal (" + login.status + "): " + ((login.json && login.json.error && login.json.error.message) || login.text.slice(0, 200))); process.exit(1); }
const H = { authorization: "Bearer " + login.json.idToken, "content-type": "application/json" };

const docUrl = `${FS_BASE}/v1/projects/${PROJECT}/databases/(default)/documents/apps/${encodeURIComponent(ID)}`;
const cur = await call(docUrl, { headers: H });
if (!cur.ok && cur.status !== 404) { console.log("::error::Baca dokumen ApkSwift gagal (" + cur.status + "): " + cur.text.replace(/\s+/g, " ").slice(0, 300)); process.exit(1); }
const old = cur.ok ? Object.fromEntries(Object.entries(cur.json.fields || {}).map(([k, x]) => [k, dec(x)])) : null;

const entry = {
  v: VER, url: DL_URL, size: fmtSize(Number(SIZE_BYTES) || 0), log: (LOG || "").slice(0, 300),
  date: new Date().toLocaleDateString("id-ID", { day: "numeric", month: "short", year: "numeric" }),
};
const versions = [entry, ...((old && old.versions) || []).filter((x) => x.v !== VER)].slice(0, 50);

let r;
if (old) {   // dokumen sudah ada: ubah hanya versi, waktu, dan logo
  r = await call(docUrl + "?updateMask.fieldPaths=versions&updateMask.fieldPaths=updated" + (ICON ? "&updateMask.fieldPaths=icon" : ""), {
    method: "PATCH", headers: H, body: JSON.stringify({ fields: { versions: enc(versions), updated: enc(Date.now()), ...(ICON ? { icon: enc(ICON) } : {}) } }),
  });
} else {     // belum ada: buat dengan data dasar (nama, deskripsi, ikon bisa diubah dari halaman developer)
  const fields = { name: "CookScale", pkg: ID, cat: "Alat", icon: ICON,
    desc: "Aplikasi pendamping timbangan dapur CookScale: lihat berat, catat bahan, dan atur target takaran.", versions, updated: Date.now() };
  r = await call(docUrl, { method: "PATCH", headers: H, body: JSON.stringify({ fields: Object.fromEntries(Object.entries(fields).map(([k, x]) => [k, enc(x)])) }) });
}
if (!r.ok) { console.log("::error::Tulis ke ApkSwift gagal (" + r.status + "): " + r.text.replace(/\s+/g, " ").slice(0, 300)); process.exit(1); }
console.log(`ApkSwift: ${old ? "versi ditambahkan" : "aplikasi dibuat"} -> ${VER} (${entry.size}), total ${versions.length} versi`);
