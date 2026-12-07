// Halaman web CookScale (dibuat otomatis dari simulasi final)
#pragma once
const char PAGE[] PROGMEM = R"CS(<!doctype html><html lang="id"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover"><title>CookScale</title><link rel="icon" href="data:,"><style>:root{color-scheme:light}body{margin:0}[hidden]{display:none!important}
.g{display:grid;grid-template-columns:repeat(2,1fr);gap:8px;margin-top:8px}

/* Layout: gaya alat ukur. Angka besar rata kiri, penggaris 0-5 kg, tombol datar; pengaturan di halaman sendiri.
   Netral hitam-putih, kuning hanya untuk jarum dan target. Font sistem: harus jalan tanpa internet. */
:root{--bg:#f1f1ef;--face:#fff;--ink:#161616;--mute:#62625e;--line:#dcdcd7;--mark:#e8a200;--red:#bd271d;--ui:Roboto,system-ui,-apple-system,"Segoe UI",sans-serif}
@media (prefers-color-scheme:dark){:root:not([data-theme="light"]){--bg:#101010;--face:#1b1b1b;--ink:#f0f0ec;--mute:#a2a29c;--line:#333330;--mark:#ffbe1a;--red:#ff6f62;color-scheme:dark}}
:root[data-theme="dark"]{--bg:#101010;--face:#1b1b1b;--ink:#f0f0ec;--mute:#a2a29c;--line:#333330;--mark:#ffbe1a;--red:#ff6f62;color-scheme:dark}
*{box-sizing:border-box}
body{background:var(--bg);color:var(--ink);font:15px/1.45 var(--ui)}
.wrap{max-width:440px;margin:0 auto;padding-block:10px 24px;padding-left:max(16px,env(safe-area-inset-left,0px));padding-right:max(16px,env(safe-area-inset-right,0px))}
button,input{font:inherit;color:inherit}
button{cursor:pointer;border:1px solid var(--line);background:var(--face);border-radius:8px;min-height:48px;padding:8px 12px;font-weight:500;touch-action:manipulation}
button:active{filter:brightness(.92)}
.dl{display:flex;align-items:center;justify-content:center;min-height:48px;margin-top:20px;padding:8px 12px;border:1px solid var(--line);border-radius:8px;background:var(--face);color:var(--ink);font-weight:500;text-decoration:none}
.dl:active{filter:brightness(.92)}.dl:focus-visible{outline:3px solid var(--mark);outline-offset:2px}
button:focus-visible,input:focus-visible{outline:3px solid var(--mark);outline-offset:2px}
button[aria-pressed="true"],.primary{background:var(--ink);border-color:var(--ink);color:var(--bg)}
header{display:flex;align-items:center;gap:8px;min-height:52px}
header>div{flex:1;min-width:0}
h1{font-size:17px;font-weight:600;margin:0}
.sub{color:var(--mute);font-size:13px}
.icon{width:48px;padding:0;display:grid;place-items:center;border:0;background:none}
.icon[aria-pressed="true"]{background:var(--ink);color:var(--bg)}
.icon svg{width:24px;height:24px;fill:none;stroke:currentColor;stroke-width:1.8;stroke-linecap:round;stroke-linejoin:round}
.icon[aria-pressed="false"] .on,.icon[aria-pressed="true"] .off{display:none}
.panel{background:var(--face);border:1px solid var(--line);border-radius:12px;padding:16px;margin-top:6px}
#state{font-size:14px;font-weight:500;display:flex;align-items:center;gap:8px;color:var(--mute)}
#state::before{content:"";width:10px;height:10px;border:2px solid currentColor}
#state.ok{color:var(--ink)}#state.ok::before{background:currentColor}
#state.bad{color:var(--red)}#state.bad::before{background:currentColor}
.num{display:flex;align-items:baseline;justify-content:flex-end;gap:8px;margin:28px 0 24px;flex-wrap:wrap}
#val{font-size:clamp(76px,27vw,112px);font-weight:300;line-height:1;letter-spacing:-.045em;font-variant-numeric:tabular-nums}
#unit{font-size:20px;color:var(--mute);min-width:2.2em}
.over #val,.over #unit{color:var(--red)}
.ruler{position:relative;height:30px;margin:0 6px;border-bottom:1px solid var(--ink);background:repeating-linear-gradient(90deg,var(--ink) 0 1px,transparent 1px 20%) bottom/calc(100% + 1px) 18px no-repeat,repeating-linear-gradient(90deg,var(--mute) 0 1px,transparent 1px 4%) bottom/calc(100% + 1px) 8px no-repeat}
#needle{position:absolute;top:0;bottom:-1px;left:0;width:3px;margin-left:-1px;background:var(--mark)}
#tmark{position:absolute;top:-9px;margin-left:-6px;border:6px solid transparent;border-top-color:var(--mark)}
.scale{display:flex;justify-content:space-between;font-size:12px;color:var(--mute);margin-top:4px;font-variant-numeric:tabular-nums}
.scale span{width:14px;text-align:center}
.main{display:grid;grid-template-columns:1fr 1fr;gap:8px;margin-top:10px}
#tare{grid-column:1/-1;min-height:68px;font-size:19px}
h2{font-size:14px;font-weight:600;margin:24px 0 6px;display:flex;justify-content:space-between;align-items:center;min-height:36px}
.link{border:0;background:none;min-height:36px;padding:4px 6px;text-decoration:underline;font-size:13px}
ul{list-style:none;margin:0;padding:0}
li{display:flex;justify-content:space-between;align-items:center;gap:10px;padding:10px 0;border-bottom:1px solid var(--line);font-variant-numeric:tabular-nums;min-width:0;overflow-wrap:anywhere}
.empty{color:var(--mute);font-size:14px}
.units{display:grid;grid-template-columns:repeat(4,1fr);border:1px solid var(--line);border-radius:8px;overflow:hidden}
.units button{border:0;border-radius:0;padding:4px;font-size:14px}
label{display:block;font-size:13px;color:var(--mute);margin-top:10px}
input{width:100%;min-height:48px;border-radius:8px;border:1px solid var(--line);background:var(--face);color:var(--ink);padding:8px 12px;margin-top:4px}
.full{width:100%;margin-top:10px}
.msg{font-size:13px;margin:8px 0 0;min-height:1.4em}
#web{position:relative}
#offline{position:absolute;inset:-6px;z-index:3;background:var(--bg);display:flex;flex-direction:column;align-items:center;padding:120px 20px;text-align:center;gap:10px}
dialog{width:min(408px,calc(100% - 24px));border:1px solid var(--line);border-radius:12px;background:var(--face);color:var(--ink);padding:18px}
dialog::backdrop{background:rgba(0,0,0,.6)}
dialog h3{margin:0 0 6px;font-size:17px}
dialog .g button{background:var(--face);color:var(--ink)}
dialog .g .primary{background:var(--ink);color:var(--bg)}
</style></head><body>
<div class="wrap">
<main id="web">
<section id="home">
  <header>
    <div><h1>CookScale</h1><div class="sub"><span id="net">Menghubungkan</span>, <span id="bat">baterai ?</span></div></div>
    <button class="icon" id="voice" aria-pressed="false" aria-label="Suara pembacaan"><svg viewBox="0 0 24 24"><path d="M4 9v6h4l5 4V5L8 9z"/><path class="on" d="M16.5 8.5a5 5 0 0 1 0 7M19 6a8.5 8.5 0 0 1 0 12"/><path class="off" d="M17 9.5l5 5M22 9.5l-5 5"/></svg></button>
    <button class="icon" id="gear" aria-label="Pengaturan"><svg viewBox="0 0 24 24"><circle cx="12" cy="12" r="3"/><path d="M19.4 15a1.65 1.65 0 0 0 .33 1.82l.06.06a2 2 0 0 1-2.83 2.83l-.06-.06a1.65 1.65 0 0 0-1.82-.33 1.65 1.65 0 0 0-1 1.51V21a2 2 0 0 1-4 0v-.09A1.65 1.65 0 0 0 9 19.4a1.65 1.65 0 0 0-1.82.33l-.06.06a2 2 0 0 1-2.83-2.83l.06-.06a1.65 1.65 0 0 0 .33-1.82 1.65 1.65 0 0 0-1.51-1H3a2 2 0 0 1 0-4h.09A1.65 1.65 0 0 0 4.6 9a1.65 1.65 0 0 0-.33-1.82l-.06-.06a2 2 0 0 1 2.83-2.83l.06.06a1.65 1.65 0 0 0 1.82.33H9a1.65 1.65 0 0 0 1-1.51V3a2 2 0 0 1 4 0v.09a1.65 1.65 0 0 0 1 1.51 1.65 1.65 0 0 0 1.82-.33l.06-.06a2 2 0 0 1 2.83 2.83l-.06.06a1.65 1.65 0 0 0-.33 1.82V9a1.65 1.65 0 0 0 1.51 1H21a2 2 0 0 1 0 4h-.09a1.65 1.65 0 0 0-1.51 1z"/></svg></button>
  </header>
  <div class="panel" id="panel">
    <div id="state" role="status">Kosong</div>
    <div class="num"><span id="val">0</span><span id="unit">g</span></div>
    <div class="ruler" aria-hidden="true"><i id="tmark" hidden></i><i id="needle"></i></div>
    <div class="scale" aria-hidden="true"><span>0</span><span>1</span><span>2</span><span>3</span><span>4</span><span>5</span></div>
    <div class="sub" style="text-align:right">kg</div>
  </div>
  <div class="main"><button id="tare" class="primary">Tare</button><button id="hold" aria-pressed="false">Hold</button><button id="bTarget">Target</button></div>
  <h2>Bahan tercatat <button class="link" id="clear">Hapus semua</button></h2>
  <ul id="list"><li class="empty">Tekan Tare setelah menimbang bahan untuk mencatatnya.</li></ul>
  <a class="dl" id="dlApp" href="https://github.com/BaksoTumpah/CookScale/releases/latest/download/CookScale.apk" target="_blank" rel="noopener" download>Unduh aplikasi Android</a>
  <div class="sub" style="text-align:center;margin-top:6px">Perlu internet (data seluler atau WiFi rumah). Jika tidak terunduh dari sini, buka halaman ini di Chrome.</div>
</section>

<section id="settings" hidden>
  <header><button class="icon" id="back" aria-label="Kembali"><svg viewBox="0 0 24 24"><path d="M19 12H5M11 6l-6 6 6 6"/></svg></button><div><h1>Pengaturan</h1></div></header>
  <h2>Satuan</h2>
  <div class="units" role="group" aria-label="Satuan">
    <button data-u="g" aria-pressed="true">g</button><button data-u="kg" aria-pressed="false">kg</button>
    <button data-u="air" aria-pressed="false">ml air</button><button data-u="susu" aria-pressed="false">ml susu</button>
  </div>
  <h2>Kalibrasi</h2>
  <div class="sub" id="calS"></div>
  <label id="refL" hidden>Berat beban acuan (gram)<input id="ref" type="number" inputmode="numeric" value="1000"></label>
  <button class="full" id="calN">Mulai kalibrasi</button>
  <h2>Kalibrasi baterai</h2>
  <div class="sub" id="vNow"></div>
  <label>Tegangan di multimeter (V)<input id="vMeas" type="number" inputmode="decimal" step="0.01" placeholder="Contoh: 3.92"></label>
  <label>Tegangan saat 100% (V)<input id="vMax" type="number" inputmode="decimal" step="0.01" value="4.20"></label>
  <label>Tegangan saat 0% (V)<input id="vMin" type="number" inputmode="decimal" step="0.01" value="3.30"></label>
  <button class="full" id="saveV">Simpan kalibrasi baterai</button>
  <button class="full" id="resetV">Kembalikan bawaan</button>
  <p class="msg" id="vS" role="status"></p>
  <h2>WiFi rumah (mode station)</h2>
  <ul id="nets"></ul>
  <div class="sub" id="wWhy"></div>
  <label>Nama WiFi<input id="ssid" maxlength="32" autocomplete="off"></label>
  <label>Kata sandi<input id="pass" type="password" maxlength="63" autocomplete="new-password"></label>
  <button class="full" id="addNet">Tambah WiFi</button>
  <p class="msg" id="wS" role="status"></p>
  <h2>WiFi timbangan (mode AP)</h2>
  <label>Nama AP<input id="apName" maxlength="32" value="CookScale"></label>
  <label>Kata sandi AP (minimal 8 karakter)<input id="apPass" type="password" maxlength="63" autocomplete="new-password" placeholder="Bawaan: 12345678"></label>
  <button class="full" id="saveAp">Simpan AP</button>
  <p class="msg" id="aS" role="status"></p>
  <h2>Update program (OTA)</h2>
  <div class="sub" id="otaS">Buat kata sandi OTA untuk mengaktifkan update tanpa kabel.</div>
  <label id="otaOldL" hidden>Kata sandi OTA lama<input id="otaOld" type="password" maxlength="63" autocomplete="off"></label>
  <label>Kata sandi OTA baru (minimal 8 karakter)<input id="otaNew" type="password" maxlength="63" autocomplete="new-password"></label>
  <button class="full" id="otaSave">Simpan kata sandi OTA</button>
  <p class="msg" id="otaM" role="status"></p>
  <label>Kata sandi OTA<input id="otaPw" type="password" maxlength="63" autocomplete="off"></label>
  <label id="otaFileL">Berkas program (CookScale.ino.bin)<input id="otaFile" type="file" accept=".bin"></label>
  <button class="full" id="otaUp">Unggah program</button>
  <p class="msg" id="otaP" role="status"></p>
</section>
<div id="offline" hidden><h1 id="offT">Menghubungkan</h1><div class="sub" id="offS"></div><button class="primary" id="offB">Coba lagi</button></div>
</main>
</div>

<dialog id="dTarget"><h3>Target berat</h3><div class="sub">Buzzer berbunyi saat berat mencapai target (gram).</div>
  <input id="target" type="number" inputmode="numeric" min="1" max="5000" placeholder="Contoh: 250">
  <div class="g"><button data-x="off">Hapus target</button><button class="primary" data-x="ok">Pasang target</button></div></dialog>
<script>
const $=id=>document.getElementById(id), all=s=>document.querySelectorAll(s);
let D=null,voice=false,seen=null,netsKey='',listKey='',step=0,filled=false,fails=0;
const nf=(v,d)=>v.toLocaleString('id-ID',{minimumFractionDigits:d,maximumFractionDigits:d});
function fmt(g){const u=D?D.u:'g';if(u=='kg')return[nf(g/1000,3),'kilogram','kg'];if(u=='air')return[nf(g,0),'mililiter air','ml'];if(u=='susu')return[nf(g/1.03,0),'mililiter susu','ml'];return[nf(g,0),'gram','g']}
function say(t){if(!voice||!('speechSynthesis' in window))return;const u=new SpeechSynthesisUtterance(t);u.lang='id-ID';speechSynthesis.speak(u)}
async function cmd(c,extra){try{const r=await fetch('/cmd',{method:'POST',body:new URLSearchParams({c,...extra})});return[r.ok,await r.text()]}catch(e){return[false,'Timbangan tidak menjawab. Coba lagi.']}}
function offline(title,sub,btn){$('offline').hidden=false;$('offT').textContent=title;$('offS').textContent=sub;$('offB').hidden=!btn}
function render(){
 if(D.sl){offline('Timbangan tidur','Tekan tombol di alat untuk membangunkan.',false);return}
 $('offline').hidden=true;
 $('net').textContent=D.net;
 const b=D.bat;$('bat').textContent=b<0?'baterai ?':(b<20?'baterai lemah ':'baterai ')+b+'%';$('bat').style.color=b>=0&&b<20?'var(--red)':'';
 $('vNow').textContent=b<0?'Sensor baterai belum terpasang.':'Terbaca sekarang: '+D.v.toFixed(2).replace('.',',')+' V, '+b+'%';
 if(!D.hold){const f=fmt(D.w);$('val').textContent=D.ov?'LEBIH':f[0];$('unit').textContent=D.ov?'maks 5 kg':f[2];$('needle').style.left=Math.max(0,Math.min(5000,D.g))/50+'%'}
 $('panel').classList.toggle('over',!!D.ov);
 const s=$('state'),n=D.w,t=D.t;s.className=D.err||D.ov?'bad':D.hold||(D.st&&Math.abs(n)>=3)?'ok':'';
 s.textContent=D.err?'Sensor tidak terbaca':D.ov?'Angkat beban':D.hold?'Ditahan':!D.st?'Mengukur':Math.abs(n)<3?'Kosong':t&&n>t+5?'Kelebihan '+nf(n-t,0)+' g':t&&n>=t-5?'Pas':t?'Kurang '+nf(t-n,0)+' g':'Stabil';
 $('hold').setAttribute('aria-pressed',!!D.hold);
 $('bTarget').textContent=t?'Target '+nf(t,0)+' g':'Target';$('tmark').hidden=!t;$('tmark').style.left=t/50+'%';
 all('[data-u]').forEach(x=>x.setAttribute('aria-pressed',x.dataset.u==D.u));
 const lk=D.items.join();if(lk!==listKey){listKey=lk;const it=D.items;$('list').innerHTML=it.length?it.map((g,i)=>`<li><span>Bahan ${i+1}</span><strong>${nf(g,0)} g</strong></li>`).join('')+`<li><span>Total</span><strong>${nf(it.reduce((a,c)=>a+c,0),0)} g</strong></li>`:'<li class="empty">Tekan Tare setelah menimbang bahan untuk mencatatnya.</li>'}
 const nk=JSON.stringify(D.nets);if(nk!==netsKey){netsKey=nk;netList()}
 $('wWhy').textContent=D.why||'';
 $('otaOldL').hidden=!D.ota;$('otaS').textContent=D.ota?'OTA aktif. Isi kata sandi lama untuk menggantinya.':'Buat kata sandi OTA untuk mengaktifkan update tanpa kabel.';
 if(!filled){filled=true;$('apName').value=D.ap;$('vMax').value=D.vmax.toFixed(2);$('vMin').value=D.vmin.toFixed(2)}
 /* suara: hanya bacakan kejadian baru */
 if(seen){if(D.sc!=seen.sc){const f=fmt(D.sw);setTimeout(()=>say((D.sw<0?'minus ':'')+f[0].replace('-','')+' '+f[1]),380)}
  if(D.pc!=seen.pc)setTimeout(()=>say('Takaran pas'),1500);if(D.oc!=seen.oc)setTimeout(()=>say('Kelebihan'),1500)}
 seen={sc:D.sc,pc:D.pc,oc:D.oc};
}
function netList(){const u=$('nets');u.textContent='';if(!D.nets.length){u.innerHTML='<li class="empty">Belum ada WiFi tersimpan.</li>';return}
 D.nets.forEach((n,i)=>{const li=document.createElement('li'),t=document.createElement('span'),b=document.createElement('button');t.textContent=n;b.className='link';b.textContent='Hapus';b.onclick=()=>cmd('delnet',{i});li.append(t,b);u.append(li)})}
async function poll(){
 if(!document.hidden&&!uploading){const a=new AbortController(),to=setTimeout(()=>a.abort(),2000);
  try{const r=await fetch('/data',{signal:a.signal,cache:'no-store'});D=await r.json();fails=0;render()}
  catch(e){if(++fails>2){seen=null;if(!D||!D.sl)offline('Terputus dari timbangan','Pastikan timbangan menyala dan HP di WiFi yang sama.',true)}}
  clearTimeout(to)}
 setTimeout(poll,180)}
addEventListener('pagehide',()=>navigator.sendBeacon('/bye'));
document.addEventListener('visibilitychange',()=>{if(document.hidden)navigator.sendBeacon('/bye');else seen=null});
let touched=0;addEventListener('pointerdown',()=>{if(Date.now()-touched>5000){touched=Date.now();cmd('touch')}});

$('offB').onclick=()=>location.reload();
$('tare').onclick=()=>cmd('tare');
$('hold').onclick=()=>cmd('hold');
$('clear').onclick=()=>cmd('clear');
$('voice').onclick=e=>{voice=!voice;e.currentTarget.setAttribute('aria-pressed',voice);if(voice)say('Suara aktif')};
all('[data-u]').forEach(b=>b.onclick=()=>cmd('unit',{v:b.dataset.u}));
$('bTarget').onclick=()=>$('dTarget').showModal();
all('[data-x]').forEach(b=>b.onclick=()=>{if(b.textContent=='Hapus target')cmd('target',{v:0});else if(b.dataset.x=='ok')cmd('target',{v:Math.round(Math.max(0,Math.min(5000,+$('target').value||0)))});$('dTarget').close()});

function cal(msg){$('refL').hidden=step!=2;$('calS').textContent=msg||['Cocokkan angka timbangan dengan beban yang beratnya sudah pasti.','Langkah 1 dari 2. Kosongkan piringan, lalu tekan Lanjut.','Langkah 2 dari 2. Letakkan beban acuan, isi beratnya, lalu simpan.'][step];$('calN').textContent=['Mulai kalibrasi','Lanjut','Simpan kalibrasi'][step]}
$('calN').onclick=async()=>{if(step==0){step=1;return cal()}
 if(step==1){const[ok,m]=await cmd('cal0');if(!ok)return cal(m);step=2;return cal()}
 const[ok,m]=await cmd('cal',{w:$('ref').value});if(ok)step=0;cal(m)};
$('addNet').onclick=async()=>{const[ok,m]=await cmd('addnet',{s:$('ssid').value.trim(),p:$('pass').value});if(ok)$('ssid').value=$('pass').value='';$('wS').textContent=m};
$('saveAp').onclick=async()=>{const[ok,m]=await cmd('ap',{s:$('apName').value.trim(),p:$('apPass').value});if(ok)$('apPass').value='';$('aS').textContent=m};
$('saveV').onclick=async()=>{const[ok,m]=await cmd('volt',{m:$('vMeas').value,hi:$('vMax').value,lo:$('vMin').value});if(ok)$('vMeas').value='';$('vS').textContent=m};
$('resetV').onclick=async()=>{const[ok,m]=await cmd('vreset');if(ok){$('vMax').value='4.20';$('vMin').value='3.30';$('vMeas').value=''}$('vS').textContent=m};
$('otaSave').onclick=async()=>{const[ok,m]=await cmd('otapass',{o:$('otaOld').value,p:$('otaNew').value});if(ok)$('otaOld').value=$('otaNew').value='';$('otaM').textContent=m};
let uploading=false;
$('otaUp').onclick=()=>{const m=t=>$('otaP').textContent=t,f=$('otaFile').files[0],pw=$('otaPw').value;
 if(uploading)return;if(!pw)return m('Isi kata sandi OTA.');if(!f)return m('Pilih berkas .bin dulu.');
 if(!/^[!-~]+$/.test(pw))return m('Kata sandi OTA salah.');
 const x=new XMLHttpRequest(),d=new FormData();d.append('f',f,'firmware.bin');uploading=true;
 x.open('POST','/update');x.setRequestHeader('Authorization','Basic '+btoa('ota:'+pw));
 x.upload.onprogress=e=>{if(e.lengthComputable)m('Mengunggah '+Math.round(e.loaded/e.total*100)+'%. Jangan matikan timbangan.')};
 x.onload=()=>{uploading=false;m(x.responseText)};x.onerror=()=>{uploading=false;m('Unggahan terputus. Coba lagi.')};
 m('Mengunggah. Jangan matikan timbangan.');x.send(d)};
const view=set=>{$('home').hidden=set;$('settings').hidden=!set;step=0;filled=false;cal();scrollTo(0,0)};
$('gear').onclick=()=>view(true);$('back').onclick=()=>view(false);
cal();offline('Menghubungkan','Mengambil data dari timbangan.',false);poll();
</script></body></html>
)CS";
