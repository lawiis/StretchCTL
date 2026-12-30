#pragma once

// Embedded single-page UI for `stretchctl gui`. UTF-8, no external assets.
namespace stretchctl {

inline const char* kGuiHtml = R"STLHTML(
<!DOCTYPE html>
<html lang="id">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>StretchCTL — Layar Natal 🎄</title>
<link rel="icon" type="image/svg+xml" href="data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'%3E%3Crect width='24' height='24' rx='5' fill='%230b2a1c'/%3E%3Cpath d='M12 2.5 7.2 10h2.6L5.8 16h4.7v4.5h3V16h4.7l-4-6h2.6z' fill='%232f9e6e' stroke='%231a5c40' stroke-width='.8' stroke-linejoin='round'/%3E%3Ccircle cx='12' cy='7.5' r='1' fill='%23e04d5e'/%3E%3Ccircle cx='9.8' cy='13.2' r='1' fill='%23f2c85b'/%3E%3Ccircle cx='14.2' cy='13.2' r='1' fill='%23e04d5e'/%3E%3C/svg%3E">
<style>
  :root{
    /* — palette Natal: pinia malam, cranberry, emas, salju — */
    --night1:#0b2a1c; --night2:#051710; --sky-glow:#16523a;
    --card:rgba(255,255,255,.065); --card2:rgba(255,255,255,.12); --card-hi:rgba(255,255,255,.18);
    --red:#e04d5e; --red-d:#b93244; --red-line:#8f2434;
    --green:#3cb87f; --green-d:#237a54;
    --gold:#f2c85b; --gold-d:#c99b2f;
    --snow:#eef7fb; --text:#f3f8f5; --muted:#aecabb;
    --line:rgba(238,247,251,.16); --line-strong:rgba(238,247,251,.30);
    --err-bg:#47141c; --ok-bg:#0f3826;
    --r-lg:18px; --r-md:12px; --r-sm:9px;
    --shadow:0 8px 28px rgba(0,0,0,.35);
    --dur:.18s; --ease:cubic-bezier(.2,.7,.3,1);
  }
  *{box-sizing:border-box}
  html{scroll-behavior:smooth}
  body{
    margin:0; min-height:100vh; overflow-x:hidden;
    font-family:"Segoe UI Variable Display","Segoe UI",system-ui,-apple-system,sans-serif;
    color:var(--text);
    background:
      radial-gradient(1100px 620px at 75% -12%, var(--sky-glow) 0%, transparent 60%),
      radial-gradient(900px 500px at 10% 0%, rgba(242,200,91,.10) 0%, transparent 55%),
      linear-gradient(180deg, var(--night1) 0%, var(--night2) 100%);
    background-attachment:fixed;
  }
  /* — kanvas salju + bukit salju — */
  #snow{position:fixed;inset:0;pointer-events:none;z-index:0}
  .drift{position:fixed;left:-5%;right:-5%;bottom:-40px;pointer-events:none;z-index:0}
  .drift.back{height:150px;background:rgba(238,247,251,.10);border-radius:50% 50% 0 0;filter:blur(2px)}
  .drift.front{height:105px;bottom:-55px;background:rgba(238,247,251,.18);border-radius:50% 50% 0 0}
  main{position:relative;z-index:1;max-width:1000px;margin:0 auto;padding:26px 18px 90px}
  /* — header — */
  header{text-align:center}
  .brand{display:inline-flex;align-items:center;gap:14px}
  .brand svg{width:44px;height:44px;filter:drop-shadow(0 4px 10px rgba(0,0,0,.45))}
  header h1{margin:0;font-size:clamp(26px,5vw,34px);letter-spacing:.5px}
  header h1 em{font-style:normal;color:var(--gold)}
  .tagline{margin:8px auto 0;max-width:560px;color:var(--muted);font-size:15px;line-height:1.55}
  /* — untaian lampu hias — */
  .lights{position:relative;height:34px;margin:18px 0 6px}
  .lights .wire{position:absolute;left:0;right:0;top:2px;height:12px;
    border-bottom:2px solid rgba(238,247,251,.28);border-radius:0 0 46% 46%}
  .bulbs{position:absolute;inset:0;display:flex;justify-content:space-between;padding:0 4%}
  .bulb{width:12px;height:16px;margin-top:9px;border-radius:45% 45% 50% 50%;
    background:var(--c);box-shadow:0 0 10px 2px var(--c);animation:tw 2.4s var(--i) ease-in-out infinite alternate}
  .bulb::before{content:"";display:block;width:6px;height:4px;margin:0 auto -1px;background:rgba(0,0,0,.35);border-radius:2px}
  @keyframes tw{from{opacity:1}to{opacity:.35;box-shadow:0 0 4px 1px var(--c)}}
  /* — kartu — */
  .card{background:var(--card);border:1px solid var(--line);border-radius:var(--r-lg);
    padding:20px;margin:18px 0;backdrop-filter:blur(8px);-webkit-backdrop-filter:blur(8px);
    box-shadow:var(--shadow)}
  .card h2{margin:0 0 14px;font-size:17px;font-weight:600;display:flex;align-items:center;gap:10px}
  .card h2 .num{display:inline-flex;align-items:center;justify-content:center;flex:none;
    width:26px;height:26px;border-radius:50%;background:var(--red);color:#fff;
    font-size:13px;font-weight:700;box-shadow:0 2px 8px rgba(0,0,0,.35)}
  .hint{color:var(--muted);font-size:13px;line-height:1.55;margin:10px 0 0}
  /* — tombol — */
  button{font:inherit;cursor:pointer;border-radius:var(--r-md);border:1px solid var(--line-strong);
    background:var(--card2);color:var(--text);padding:11px 16px;min-height:44px;
    display:inline-flex;align-items:center;justify-content:center;gap:8px;text-align:left;
    transition:transform var(--dur) var(--ease),background var(--dur),border-color var(--dur),box-shadow var(--dur)}
  button svg{flex:none}
  button:hover{background:var(--card-hi);transform:translateY(-1px)}
  button:active{transform:translateY(0) scale(.98)}
  button:focus-visible{outline:2px solid var(--gold);outline-offset:2px}
  button.primary{background:linear-gradient(180deg,var(--red),var(--red-d));border-color:var(--red-line);
    font-weight:600;color:#fff;text-shadow:0 1px 2px rgba(0,0,0,.3)}
  button.primary:hover{background:linear-gradient(180deg,#ea5b6c,var(--red))}
  button.go{background:linear-gradient(180deg,#45c98d,var(--green));border-color:var(--green-d);
    font-weight:600;color:#06251a}
  button.go:hover{background:linear-gradient(180deg,#55d89b,#3cb87f)}
  button.small{padding:7px 12px;font-size:13px;border-radius:var(--r-sm);min-height:36px}
  button.selected{outline:2px solid var(--gold);outline-offset:1px}
  .stack{display:flex;flex-direction:column;gap:2px;line-height:1.25}
  .stack small{opacity:.75;font-weight:400}
  .row{display:flex;flex-wrap:wrap;gap:10px;align-items:center}
  /* — info monitor — */
  .kv{display:grid;grid-template-columns:auto 1fr;gap:5px 16px;font-size:14px}
  .kv b{color:var(--gold);font-weight:600;white-space:nowrap}
  /* — chip — */
  .chips{display:flex;flex-wrap:wrap;gap:8px}
  .chip{display:inline-flex;align-items:center;gap:8px;padding:8px 14px;border-radius:999px;
    border:1px solid var(--line);background:rgba(255,255,255,.06);font-size:13px;color:var(--text);
    min-height:38px;cursor:pointer;font:inherit;transition:background var(--dur),border-color var(--dur),transform var(--dur) var(--ease)}
  .chip:hover{background:rgba(255,255,255,.15);border-color:var(--line-strong);transform:translateY(-1px)}
  .chip:focus-visible{outline:2px solid var(--gold);outline-offset:2px}
  .chip.stretch{border-color:rgba(224,77,94,.65)}
  .badge{display:inline-block;padding:3px 11px;border-radius:999px;font-size:12px;font-weight:500;
    background:rgba(242,200,91,.14);color:var(--gold);border:1px solid rgba(242,200,91,.4)}
  /* — banner konfirmasi layar berubah — */
  #pending{position:fixed;top:0;left:0;right:0;z-index:5;display:none;justify-content:center}
  #pending .inner{width:100%;max-width:1000px;background:linear-gradient(90deg,#6e1d28,#93293a);
    border:1px solid #c04a58;border-top:none;border-radius:0 0 var(--r-lg) var(--r-lg);padding:14px 18px;
    display:flex;flex-wrap:wrap;gap:12px;align-items:center;justify-content:center;
    box-shadow:0 12px 34px rgba(0,0,0,.55);animation:drop .3s var(--ease)}
  @keyframes drop{from{transform:translateY(-100%)}to{transform:translateY(0)}}
  #pending .count{font-size:24px;font-weight:700;color:var(--gold);min-width:54px;text-align:center;
    font-variant-numeric:tabular-nums}
  /* — toast — */
  #toast{position:fixed;bottom:24px;left:50%;transform:translateX(-50%);z-index:6;display:none;
    background:var(--ok-bg);border:1px solid var(--green);padding:12px 20px;border-radius:var(--r-md);
    max-width:88%;box-shadow:var(--shadow);font-size:14px;line-height:1.5}
  #toast.err{background:var(--err-bg);border-color:var(--red)}
  /* — input — */
  input[type=text]{font:inherit;background:rgba(0,0,0,.28);border:1px solid var(--line-strong);color:var(--text);
    border-radius:10px;padding:10px 13px;min-width:200px;min-height:44px}
  input[type=text]::placeholder{color:var(--muted)}
  input[type=text]:focus-visible{outline:2px solid var(--gold);outline-offset:1px}
  /* — tabel backup — */
  table{width:100%;border-collapse:collapse;font-size:14px}
  td,th{padding:9px 8px;border-bottom:1px solid var(--line);text-align:left}
  th{color:var(--muted);font-weight:600;font-size:13px}
  tr:last-child td{border-bottom:none}
  /* — footer — */
  .footer{text-align:center;color:var(--muted);font-size:12.5px;margin-top:34px;line-height:1.6}
  .footer svg{vertical-align:-3px}
  @media (max-width:560px){
    main{padding:20px 12px 90px}
    .card{padding:16px}
    .row{gap:8px}
    button{width:100%;justify-content:flex-start}
    #pending .inner{justify-content:flex-start}
  }
  @media (prefers-reduced-motion:reduce){
    *,*::before,*::after{animation-duration:.01ms!important;animation-iteration-count:1!important;transition-duration:.01ms!important}
    html{scroll-behavior:auto}
  }
</style>
</head>
<body>
<canvas id="snow" aria-hidden="true"></canvas>
<div class="drift back" aria-hidden="true"></div>
<div class="drift front" aria-hidden="true"></div>

<div id="pending" role="alert">
  <div class="inner">
    <svg width="26" height="26" viewBox="0 0 24 24" fill="none" stroke="#f2c85b" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><rect x="3" y="8" width="18" height="13" rx="2"/><path d="M3 12h18M12 8v13M7.5 8a2.5 2.5 0 0 1 0-5C11 3 12 8 12 8s1-5 4.5-5a2.5 2.5 0 0 1 0 5"/></svg>
    <div style="flex:1;min-width:220px">
      <div style="font-weight:600">Layar berubah! Apakah tampilannya bagus?</div>
      <div id="pendesc" class="hint" style="margin:2px 0 0"></div>
      <div class="hint">Kalau tidak dipilih, pengaturan lama <b>otomatis dipulihkan</b> saat hitungan mundur habis — layar tidak akan rusak permanen.</div>
    </div>
    <div class="count" id="pendcount">15</div>
    <button class="go" onclick="api('/api/keep',{}).then(load)"><svg width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.4" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M20 6 9 17l-5-5"/></svg>Ya, simpan</button>
    <button class="primary" onclick="api('/api/revert',{}).then(load)"><svg width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M9 14 4 9l5-5"/><path d="M4 9h10a6 6 0 0 1 0 12h-3"/></svg>Batalkan</button>
  </div>
</div>

<main>
<header>
  <div class="brand">
    <svg viewBox="0 0 24 24" fill="none" aria-hidden="true">
      <path d="M12 2 6.5 10h3L5 16h4.5v4h5v-4H19l-4.5-6h3z" fill="#2f9e6e" stroke="#1a5c40" stroke-width="1" stroke-linejoin="round"/>
      <circle cx="12" cy="7" r="1.1" fill="#e04d5e"/><circle cx="9.5" cy="13" r="1.1" fill="#f2c85b"/><circle cx="14.5" cy="13" r="1.1" fill="#e04d5e"/>
      <path d="M12 2v0" stroke="#f2c85b" stroke-width="2" stroke-linecap="round"/>
    </svg>
    <h1>Stretch<em>CTL</em></h1>
  </div>
  <p class="tagline">Ubah resolusi &amp; stretch layar tanpa mengetik perintah — aman, bisa dibatalkan. Selamat Natal! 🎄</p>
</header>

<div class="lights" aria-hidden="true">
  <div class="wire"></div>
  <div class="bulbs">
    <span class="bulb" style="--c:#e04d5e;--i:0s"></span><span class="bulb" style="--c:#f2c85b;--i:.3s"></span><span class="bulb" style="--c:#3cb87f;--i:.6s"></span><span class="bulb" style="--c:#eef7fb;--i:.9s"></span><span class="bulb" style="--c:#e04d5e;--i:1.2s"></span><span class="bulb" style="--c:#3cb87f;--i:1.5s"></span><span class="bulb" style="--c:#f2c85b;--i:1.8s"></span><span class="bulb" style="--c:#eef7fb;--i:2.1s"></span>
  </div>
</div>

<section class="card" aria-labelledby="h-mon">
  <h2 id="h-mon"><span class="num">1</span>Pilih monitor yang mau diubah</h2>
  <div class="row" id="monitors"></div>
  <div id="moninfo" style="margin-top:14px"></div>
</section>

<section class="card" aria-labelledby="h-quick">
  <h2 id="h-quick"><span class="num">2</span>Aksi cepat <span class="badge">paling sering dipakai</span></h2>
  <div class="row" style="gap:10px 12px">
    <button class="primary" onclick="quickSet('1280x960','full')">
      <svg width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><rect x="2" y="4" width="20" height="13" rx="2"/><path d="M8 21h8M12 17v4"/></svg>
      <span class="stack">Stretch 4:3 (1280×960)<small>gaming FPS tanpa bar hitam</small></span>
    </button>
    <button class="primary" onclick="quickSet('1440x1080','full')">
      <svg width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><rect x="2" y="4" width="20" height="13" rx="2"/><path d="M8 21h8M12 17v4"/></svg>
      <span class="stack">Stretch 4:3 besar (1440×1080)<small>lebih tajam di 1080p</small></span>
    </button>
    <button onclick="quickSet('1680x1050','full')">
      <svg width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><rect x="2" y="4" width="20" height="13" rx="2"/><path d="M8 21h8M12 17v4"/></svg>
      Stretch 16:10 (1680×1050)
    </button>
    <button class="go" onclick="api('/api/native',{monitor:sel}).then(load)">
      <svg width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M21 12a9 9 0 1 1-2.64-6.36"/><path d="M21 3v6h-6"/></svg>
      <span class="stack">Kembali ke normal<small>resolusi asli monitor</small></span>
    </button>
  </div>
  <p class="hint">"Stretch" = gambar resolusi kecil ditarik memenuhi layar, jadi nggak ada bar hitam kiri-kanan.</p>
</section>

<section class="card" aria-labelledby="h-scale">
  <h2 id="h-scale"><span class="num">3</span>Mode stretch (kalau gambar terlihat aneh)</h2>
  <div class="row" id="scalingbtns"></div>
  <p class="hint">Penuh = tarik ke seluruh layar · Jaga rasio = tidak gepeng · Tengah = ukuran asli di tengah · Bawaan = serahkan ke driver.</p>
</section>

<section class="card" aria-labelledby="h-manual">
  <h2 id="h-manual"><span class="num">4</span>Atau pilih resolusi lain manual</h2>
  <div class="row" style="margin-bottom:12px" role="group" aria-label="Filter rasio layar">
    <button class="small selected" id="f-all" onclick="setFilter('all')">Semua</button>
    <button class="small" id="f-4:3" onclick="setFilter('4:3')">Rasio 4:3</button>
    <button class="small" id="f-16:10" onclick="setFilter('16:10')">Rasio 16:10</button>
    <button class="small" id="f-16:9" onclick="setFilter('16:9')">Rasio 16:9</button>
  </div>
  <div class="chips" id="modes"></div>
  <p class="hint">Klik salah satu. Kalau layarnya jadi jelek, jangan klik apa-apa — 15 detik kemudian semuanya kembali sendiri.</p>
</section>

<section class="card" aria-labelledby="h-prof">
  <h2 id="h-prof"><span class="num">5</span>Simpan sebagai preset (profil)</h2>
  <div class="row">
    <label for="profname" style="display:none">Nama preset</label>
    <input type="text" id="profname" placeholder="nama, misal: gaming" autocomplete="off">
    <button class="go" onclick="saveProfile()">
      <svg width="17" height="17" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M19 21H5a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2h11l5 5v11a2 2 0 0 1-2 2z"/><path d="M17 21v-8H7v8M7 3v5h8"/></svg>
      Simpan settingan layar sekarang
    </button>
  </div>
  <div id="profiles" style="margin-top:12px"></div>
</section>

<section class="card" aria-labelledby="h-back">
  <h2 id="h-back"><span class="num">6</span>Pulihkan keadaan sebelumnya (undo)</h2>
  <div id="backups"></div>
  <p class="hint">StretchCTL menyimpan "foto" pengaturan layar sebelum setiap perubahan. Salah satu bisa dipulihkan kapan saja.</p>
</section>

<p class="footer">StretchCTL • tidak ada data yang dikirim ke internet • semua hanya berjalan di PC kamu
  <svg width="14" height="14" viewBox="0 0 24 24" fill="none" stroke="#aecabb" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M3 10.5 12 3l9 7.5"/><path d="M5 9.5V21h14V9.5"/></svg>
</p>
</main>

<div id="toast" role="status" aria-live="polite"></div>

<script>
let state=null, sel=null, filter='all';
const $=id=>document.getElementById(id);
const MON_SVG='<svg width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><rect x="2" y="4" width="20" height="13" rx="2"/><path d="M8 21h8M12 17v4"/></svg>';
const BOX_SVG='<svg width="14" height="14" viewBox="0 0 24 24" fill="none" stroke="#f2c85b" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><rect x="3" y="8" width="18" height="13" rx="2"/><path d="M3 12h18M12 8v13M7.5 8a2.5 2.5 0 0 1 0-5C11 3 12 8 12 8s1-5 4.5-5a2.5 2.5 0 0 1 0 5"/></svg>';
const DEL_SVG='<svg width="14" height="14" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M3 6h18M8 6V4a1 1 0 0 1 1-1h6a1 1 0 0 1 1 1v2M19 6l-1 14a2 2 0 0 1-2 2H8a2 2 0 0 1-2-2L5 6"/></svg>';
const RESTORE_SVG='<svg width="14" height="14" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M3 12a9 9 0 1 0 2.64-6.36"/><path d="M3 3v6h6"/></svg>';

function toast(msg,err){const t=$('toast');t.textContent=msg;t.className=err?'err':'';t.style.display='block';
  clearTimeout(t._h);t._h=setTimeout(()=>t.style.display='none',err?6000:3500);}

async function api(path,body){
  const r=await fetch(path,body?{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(body)}:undefined);
  const j=await r.json().catch(()=>({ok:false,message:'respon rusak'}));
  if(!r.ok||j.ok===false){toast(j.message||('Gagal ('+r.status+')'),true);if(j.rollback){load();}throw new Error(j.message);}
  if(j.message&&(body!==undefined))toast(j.message);
  return j;
}

function esc(s){return String(s??'').replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]))}

async function load(){
  state=await (await fetch('/api/state')).json();
  state._recv=Date.now()/1000;
  selMonitors();renderMonInfo();renderScaling();renderPending();renderProfiles();renderBackups();loadModes();
}

function selMonitors(){
  const ms=state.monitors||[];
  if(!sel||!ms.some(m=>m.device===sel)) sel=(state.selected&&ms.find(m=>m.device===state.selected)||ms.find(m=>m.primary)||ms[0]||{}).device||null;
  $('monitors').innerHTML=ms.map(m=>
    `<button aria-pressed="${m.device===sel}" class="${m.device===sel?'selected':''}" onclick="pick('${esc(m.device)}')">
      ${MON_SVG}<span class="stack">${esc(m.name)}<small>${m.current} @${m.hz}Hz ${m.primary?'· utama':''}${m.native&&m.native!==m.current?' · asli '+m.native:''}</small></span>
    </button>`).join('')||'Tidak ada monitor terdeteksi';
}
function pick(d){sel=d;selMonitors();renderMonInfo();renderScaling();loadModes();}

function renderMonInfo(){
  const m=(state.monitors||[]).find(x=>x.device===sel);
  if(!m){$('moninfo').innerHTML='';return;}
  $('moninfo').innerHTML=`<div class="kv">
    <b>Monitor</b><span>${esc(m.friendly)} (${esc(m.device)})</span>
    <b>GPU</b><span>${esc(m.gpu)} · ${esc(m.vendor)}</span>
    <b>Resolusi sekarang</b><span>${m.current} @${m.hz}Hz (rasio ${esc(m.aspect)})</span>
    <b>Resolusi asli (native)</b><span>${m.native||'tidak terdeteksi'}</span>
    <b>Mode stretch aktif</b><span>${esc(m.scaling)}</span>
  </div>`;
}

const SCALES=[['full','Penuh (stretch)'],['aspect','Jaga rasio'],['center','Tengah'],['identity','Bawaan driver']];
function renderScaling(){
  const m=(state.monitors||[]).find(x=>x.device===sel);
  $('scalingbtns').innerHTML=SCALES.map(s=>
    `<button aria-pressed="${m&&m.scaling_key===s[0]}" class="${m&&m.scaling_key===s[0]?'selected':''}" onclick="api('/api/scaling',{monitor:sel,mode:'${s[0]}'}).then(load)">${s[1]}</button>`).join('');
}

async function loadModes(){
  const q=filter==='all'?'':'&aspect='+encodeURIComponent(filter);
  const j=await (await fetch('/api/modes?monitor='+encodeURIComponent(sel||'')+q)).json();
  if(j.ok===false)return;
  $('modes').innerHTML=(j.modes||[]).map(md=>
    `<button class="chip ${md.aspect!=='16:9'?'stretch':''}" title="Klik untuk menerapkan"
      onclick="api('/api/set',{monitor:sel,resolution:'${md.w}x${md.h}',scaling:'keep'}).then(load)">
      ${md.w}×${md.h} <small style="color:var(--muted)">${md.aspect} ${md.hz.slice(0,3).join('/')}Hz</small>
    </button>`).join('')||'Tidak ada mode yang cocok';
}
function setFilter(f){filter=f;for(const k of['all','4:3','16:10','16:9'])$('f-'+k).className='small'+(f===k?' selected':'');loadModes();}

function quickSet(res,sc){api('/api/set',{monitor:sel,resolution:res,scaling:sc}).then(load);}

function renderPending(){
  const p=state.pending;
  const el=$('pending');
  if(!p||!p.active){el.style.display='none';return;}
  el.style.display='flex';
  $('pendesc').textContent=p.description||'';
  const left=Math.max(0,Math.ceil(state._recv+p.remaining-Date.now()/1000));
  $('pendcount').textContent=left;
  clearTimeout(renderPending._t);
  if(left>0)renderPending._t=setTimeout(renderPending,1000);
}

async function renderProfiles(){
  const el=$('profiles');
  const list=(state.profiles||[]);
  el.innerHTML=list.length?'<div class="chips">'+list.map(p=>
    `<span class="chip">${BOX_SVG} ${esc(p.name)} <small style="color:var(--muted)">${esc(p.description||'')}</small>
      <button class="small go" onclick="api('/api/profiles/apply',{name:'${esc(p.name)}'})">Pakai</button>
      <button class="small" aria-label="Hapus preset ${esc(p.name)}" onclick="delProfile('${esc(p.name)}')">${DEL_SVG}</button></span>`).join('')+'</div>'
    :'<p class="hint">Belum ada preset tersimpan.</p>';
}
async function saveProfile(){
  const n=$('profname').value.trim();if(!n){toast('Ketik dulu nama preset-nya, misal "gaming"',true);return;}
  await api('/api/profiles/save',{name:n});$('profname').value='';await load();
}
async function delProfile(n){await api('/api/profiles/delete',{name:n});await load();}

function renderBackups(){
  const bs=(state.backups||[]).slice(0,5);
  $('backups').innerHTML=bs.length?'<table><tr><th>Kapan</th><th>Catatan</th><th></th></tr>'+bs.map(b=>
    `<tr><td>${esc(b.created)}</td><td>${esc(b.note)}</td>
     <td><button class="small go" onclick="api('/api/restore',{id:'${esc(b.id)}'}).then(load)">${RESTORE_SVG}Pulihkan</button></td></tr>`).join('')+'</table>'
    :'<p class="hint">Belum ada backup tersimpan.</p>';
}

/* === hujan salju (3 lapis, parallax + cristal besar) === */
const cv=$('snow'),cx=cv.getContext('2d');
const REDUCED=matchMedia('(prefers-reduced-motion: reduce)').matches;
let flakes=[],cw=0,ch=0;
const LAYERS=[{n:34,r:[.8,1.6],s:[.25,.5],o:.4},{n:28,r:[1.6,2.8],s:[.5,.9],o:.65},{n:14,r:[2.8,4.6],s:[.9,1.5],o:.9}];
function sizeCv(){cw=cv.width=innerWidth;ch=cv.height=innerHeight;if(REDUCED)drawFrame(true);}
addEventListener('resize',sizeCv);
function mkFlake(L,y){return{x:Math.random()*cw,y:y??Math.random()*ch,r:L.r[0]+Math.random()*(L.r[1]-L.r[0]),
  sp:L.s[0]+Math.random()*(L.s[1]-L.s[0]),o:L.o,ph:Math.random()*2*Math.PI,amp:.3+Math.random()*.7,cr:L.r[1]>4};}
for(const L of LAYERS)for(let i=0;i<L.n;i++)flakes.push(mkFlake(L));
function drawCrystal(f){
  cx.save();cx.translate(f.x,f.y);cx.rotate(f.ph+f.y/90);cx.globalAlpha=f.o;
  cx.strokeStyle='#fff';cx.lineWidth=1.1;cx.lineCap='round';
  for(let i=0;i<3;i++){cx.beginPath();cx.moveTo(-f.r,0);cx.lineTo(f.r,0);cx.stroke();cx.rotate(Math.PI/3);}
  cx.restore();
}
function drawFrame(step){
  cx.clearRect(0,0,cw,ch);
  for(const f of flakes){
    if(f.cr){drawCrystal(f);}else{cx.globalAlpha=f.o;cx.fillStyle='#fff';cx.beginPath();cx.arc(f.x,f.y,f.r,0,7);cx.fill();}
    if(step){f.y+=f.sp;f.x+=Math.sin(f.ph+f.y/70)*f.amp;
      if(f.y>ch+8){f.y=-8;f.x=Math.random()*cw;}}
  }
  cx.globalAlpha=1;
}
(function loop(){if(!REDUCED){drawFrame(true);requestAnimationFrame(loop);}})();
if(REDUCED)sizeCv();else sizeCv();

load();setInterval(()=>{if(state&&state.pending&&state.pending.active)load();},1500);
</script>
</body>
</html>
)STLHTML";

} // namespace stretchctl
