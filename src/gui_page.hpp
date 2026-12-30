#pragma once

// Embedded single-page UI for `stretchctl gui`. UTF-8, no external assets.
namespace stretchctl {

inline const char* kGuiHtml = R"STLHTML(
<!DOCTYPE html>
<html lang="id">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>StretchCTL - Layar Natal 🎄</title>
<style>
  :root{
    --bg1:#0a2e22; --bg2:#061b14; --card:rgba(255,255,255,.07); --card2:rgba(255,255,255,.11);
    --red:#e5484d; --red-d:#c9363b; --green:#2f9e6e; --gold:#f5c65d; --snow:#eaf6ff;
    --text:#f2f7f4; --muted:#a9c4b6; --line:rgba(255,255,255,.14);
  }
  *{box-sizing:border-box}
  body{margin:0;font-family:"Segoe UI",system-ui,sans-serif;color:var(--text);
       background:radial-gradient(1200px 700px at 70% -10%, #14503b 0%, var(--bg1) 45%, var(--bg2) 100%);
       min-height:100vh; overflow-x:hidden;}
  #snow{position:fixed;inset:0;pointer-events:none;z-index:0}
  main{position:relative;z-index:1;max-width:980px;margin:0 auto;padding:24px 18px 60px}
  header{text-align:center;margin-bottom:8px}
  header h1{margin:0;font-size:30px;letter-spacing:.5px}
  header p{margin:6px 0 0;color:var(--muted)}
  .garland{height:10px;margin:14px 0 22px;border-radius:6px;
    background:repeating-linear-gradient(90deg,var(--red) 0 26px,var(--green) 26px 52px,var(--gold) 52px 78px,var(--snow) 78px 104px);
    box-shadow:0 2px 10px rgba(0,0,0,.35);opacity:.9}
  .card{background:var(--card);border:1px solid var(--line);border-radius:16px;padding:18px;margin:16px 0;
        backdrop-filter:blur(6px);box-shadow:0 6px 24px rgba(0,0,0,.25)}
  .card h2{margin:0 0 12px;font-size:18px}
  .hint{color:var(--muted);font-size:13px;margin:8px 0 0}
  button{font:inherit;cursor:pointer;border-radius:12px;border:1px solid var(--line);
         background:var(--card2);color:var(--text);padding:10px 16px;transition:transform .08s, background .15s}
  button:hover{transform:translateY(-1px);background:rgba(255,255,255,.18)}
  button.primary{background:linear-gradient(180deg,var(--red),var(--red-d));border-color:#a32c31;font-weight:600}
  button.go{background:linear-gradient(180deg,#37b57e,var(--green));border-color:#237a54;font-weight:600}
  button.small{padding:6px 10px;font-size:13px;border-radius:9px}
  button.selected{outline:2px solid var(--gold)}
  .row{display:flex;flex-wrap:wrap;gap:10px;align-items:center}
  .kv{display:grid;grid-template-columns:auto 1fr;gap:4px 14px;font-size:14px}
  .kv b{color:var(--gold);font-weight:600}
  .chips{display:flex;flex-wrap:wrap;gap:8px}
  .chip{padding:7px 12px;border-radius:999px;border:1px solid var(--line);background:rgba(255,255,255,.06);font-size:13px}
  .chip:hover{background:rgba(255,255,255,.15)}
  .chip.stretch{border-color:rgba(229,72,77,.6)}
  .badge{display:inline-block;padding:2px 10px;border-radius:999px;font-size:12px;background:rgba(245,198,93,.16);color:var(--gold);border:1px solid rgba(245,198,93,.4)}
  #pending{position:fixed;top:0;left:0;right:0;z-index:5;display:none;justify-content:center}
  #pending .inner{margin-top:0;width:100%;max-width:980px;background:linear-gradient(90deg,#7a1f24,#a32c31);
    border:1px solid #d0484e;border-top:none;border-radius:0 0 16px 16px;padding:14px 18px;
    display:flex;flex-wrap:wrap;gap:12px;align-items:center;justify-content:center;box-shadow:0 10px 30px rgba(0,0,0,.5)}
  #pending .count{font-size:22px;font-weight:700;color:var(--gold);min-width:52px;text-align:center}
  #toast{position:fixed;bottom:22px;left:50%;transform:translateX(-50%);z-index:6;display:none;
         background:#123f2e;border:1px solid var(--green);padding:12px 20px;border-radius:12px;max-width:88%}
  #toast.err{background:#4a1518;border-color:var(--red)}
  input[type=text]{font:inherit;background:rgba(0,0,0,.25);border:1px solid var(--line);color:var(--text);
                   border-radius:10px;padding:9px 12px;min-width:200px}
  table{width:100%;border-collapse:collapse;font-size:14px}
  td,th{padding:7px 8px;border-bottom:1px solid var(--line);text-align:left}
  th{color:var(--muted);font-weight:600}
  .footer{text-align:center;color:var(--muted);font-size:12px;margin-top:26px}
</style>
</head>
<body>
<canvas id="snow"></canvas>

<div id="pending"><div class="inner">
  <span style="font-size:22px">🎁</span>
  <div style="flex:1;min-width:220px">
    <div style="font-weight:600">Layar berubah! Apakah tampilannya bagus?</div>
    <div id="pendesc" class="hint" style="margin:0"></div>
    <div class="hint">Kalau tidak dipilih, pengaturan lama <b>otomatis dipulihkan</b> saat hitungan mundur habis — layar tidak akan rusak permanen. 😉</div>
  </div>
  <div class="count" id="pendcount">15</div>
  <button class="go" onclick="api('/api/keep',{}).then(load)">✅ Ya, simpan</button>
  <button class="primary" onclick="api('/api/revert',{}).then(load)">↩️ Batalkan</button>
</div></div>

<main>
<header>
  <h1>🎄 StretchCTL <span style="font-size:20px">🎅</span></h1>
  <p>Ubah resolusi &amp; stretch layar tanpa mengetik perintah — aman, bisa dibatalkan</p>
</header>
<div class="garland"></div>

<div class="card">
  <h2>1️⃣ Pilih monitor yang mau diubah</h2>
  <div class="row" id="monitors"></div>
  <div id="moninfo" style="margin-top:14px"></div>
</div>

<div class="card">
  <h2>2️⃣ Aksi cepat <span class="badge">paling sering dipakai</span></h2>
  <div class="row">
    <button class="primary" onclick="quickSet('1280x960','full')">🎯 Stretch 4:3 (1280×960)<br><small>gaming FPS tanpa bar hitam</small></button>
    <button class="primary" onclick="quickSet('1440x1080','full')">🎯 Stretch 4:3 besar (1440×1080)<br><small>lebih tajam di 1080p</small></button>
    <button onclick="quickSet('1680x1050','full')">🖥️ Stretch 16:10 (1680×1050)</button>
    <button class="go" onclick="api('/api/native',{monitor:sel}).then(load)">🔄 Kembali ke normal<br><small>resolusi asli monitor</small></button>
  </div>
  <p class="hint">"Stretch" = gambar resolusi kecil ditarik memenuhi layar, jadi nggak ada bar hitam kiri-kanan.</p>
</div>

<div class="card">
  <h2>3️⃣ Mode stretch (kalau gambar terlihat aneh)</h2>
  <div class="row" id="scalingbtns"></div>
  <p class="hint">Penuh = tarik ke seluruh layar · Jaga rasio = tidak gepeng · Tengah = ukuran asli di tengah · Bawaan = serahkan ke driver.</p>
</div>

<div class="card">
  <h2>4️⃣ Atau pilih resolusi lain manual</h2>
  <div class="row" style="margin-bottom:10px">
    <button class="small selected" id="f-all" onclick="setFilter('all')">Semua</button>
    <button class="small" id="f-4:3" onclick="setFilter('4:3')">Rasio 4:3</button>
    <button class="small" id="f-16:10" onclick="setFilter('16:10')">Rasio 16:10</button>
    <button class="small" id="f-16:9" onclick="setFilter('16:9')">Rasio 16:9</button>
  </div>
  <div class="chips" id="modes"></div>
  <p class="hint">Klik salah satu. Kalau layarnya jadi jelek, jangan klik apa-apa — 15 detik kemudian semuanya kembali sendiri.</p>
</div>

<div class="card">
  <h2>5️⃣ Simpan sebagai preset (profil)</h2>
  <div class="row">
    <input type="text" id="profname" placeholder="nama, misal: gaming">
    <button class="go" onclick="saveProfile()">💾 Simpan settingan layar sekarang</button>
  </div>
  <div id="profiles" style="margin-top:12px"></div>
</div>

<div class="card">
  <h2>6️⃣ Pulihkan keadaan sebelumnya (undo)</h2>
  <div id="backups"></div>
  <p class="hint">StretchCTL menyimpan "foto" pengaturan layar sebelum setiap perubahan. Salah satu bisa dipulihkan kapan saja.</p>
</div>

<p class="footer">StretchCTL • tidak ada data yang dikirim ke internet • semua hanya berjalan di PC kamu 🏠</p>
</main>

<div id="toast"></div>

<script>
let state=null, sel=null, filter='all';
const $=id=>document.getElementById(id);

function toast(msg,err){const t=$('toast');t.textContent=msg;t.className=err?'err':'';t.style.display='block';
  clearTimeout(t._h);t._h=setTimeout(()=>t.style.display='none',err?6000:3500);}

async function api(path,body){
  const r=await fetch(path,body?{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(body)}:undefined);
  const j=await r.json().catch(()=>({ok:false,message:'respon rusak'}));
  if(!r.ok||j.ok===false){toast(j.message||('Gagal ('+r.status+')'),true);if(j.rollback){load();}throw new Error(j.message);}
  if(j.message&&(body!==undefined))toast(j.message);
  return j;
}

function esc(s){return String(s??'').replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]))}

async function load(){
  state=await (await fetch('/api/state')).json();
  state._recv=Date.now()/1000;
  selMonitors();renderMonInfo();renderScaling();renderPending();renderProfiles();renderBackups();loadModes();
}

function selMonitors(){
  const ms=state.monitors||[];
  if(!sel||!ms.some(m=>m.device===sel)) sel=(state.selected&&ms.find(m=>m.device===state.selected)||ms.find(m=>m.primary)||ms[0]||{}).device||null;
  $('monitors').innerHTML=ms.map(m=>
    `<button class="${m.device===sel?'selected':''}" onclick="pick('${esc(m.device)}')">
      🖥️ ${esc(m.name)}<br><small>${m.current} @${m.hz}Hz ${m.primary?'· utama':''}${m.native&&m.native!==m.current?' · asli '+m.native:''}</small>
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
    `<button class="${m&&m.scaling_key===s[0]?'selected':''}" onclick="api('/api/scaling',{monitor:sel,mode:'${s[0]}'}).then(load)">${s[1]}</button>`).join('');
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
    `<span class="chip">📦 ${esc(p.name)} <small style="color:var(--muted)">${esc(p.description||'')}</small>
      <button class="small go" onclick="api('/api/profiles/apply',{name:'${esc(p.name)}'})">Pakai</button>
      <button class="small" onclick="delProfile('${esc(p.name)}')">🗑️</button></span>`).join('')+'</div>'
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
     <td><button class="small go" onclick="api('/api/restore',{id:'${esc(b.id)}'}).then(load)">Pulihkan</button></td></tr>`).join('')+'</table>'
    :'<p class="hint">Belum ada backup tersimpan.</p>';
}

/* === snowfall === */
const cv=$('snow'),cx=cv.getContext('2d');let flakes=[];
function sizeCv(){cv.width=innerWidth;cv.height=innerHeight;}
addEventListener('resize',sizeCv);sizeCv();
for(let i=0;i<90;i++)flakes.push({x:Math.random()*cv.width,y:Math.random()*cv.height,r:1+Math.random()*3.2,s:.4+Math.random()*1.1,d:Math.random()*2*Math.PI});
(function snow(){cx.clearRect(0,0,cv.width,cv.height);cx.fillStyle='rgba(255,255,255,.85)';
  for(const f of flakes){cx.beginPath();cx.arc(f.x,f.y,f.r,0,7);cx.fill();
    f.y+=f.s;f.x+=Math.sin(f.d+f.y/60)*.5;if(f.y>cv.height+6){f.y=-6;f.x=Math.random()*cv.width;}}
  requestAnimationFrame(snow)})();

load();setInterval(()=>{if(state&&state.pending&&state.pending.active)load();},1500);
</script>
</body>
</html>
)STLHTML";

} // namespace stretchctl
