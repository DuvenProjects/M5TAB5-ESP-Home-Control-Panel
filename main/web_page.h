// ============================================================================
//  web_page.h  -  Web panel of http://tab5-home.local/
//
//  One self-contained page (no internet needed): status, last fault, event
//  log, firmware update, person detection model, speech models, restart.
//  Data comes from /api/status and /api/events (JSON, ota.cpp); uploads go
//  to /update (HTTPUpdateServer), /model and /voicemodel with a progress bar.
//  Turkish when the panel language is Turkish, English otherwise.
// ============================================================================
#pragma once
#include <pgmspace.h>

static const char WEB_PAGE[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Tab5 Home</title>
<style>
:root{--bg:#0b0b0f;--card:#17171c;--card2:#1f1f26;--line:#2a2a33;--tx:#f2f2f7;--tx2:#9a9aa6;
--acc:#0a84ff;--ok:#30d158;--warn:#ff9f0a;--bad:#ff453a;--r:18px}
@media (prefers-color-scheme:light){:root{--bg:#f2f2f7;--card:#fff;--card2:#f4f4f8;--line:#e2e2e8;--tx:#111114;--tx2:#6b6b76}}
*{box-sizing:border-box}html,body{margin:0}
body{background:var(--bg);color:var(--tx);font:15px/1.45 -apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,Helvetica,Arial,sans-serif;-webkit-font-smoothing:antialiased}
.wrap{max-width:1080px;margin:0 auto;padding:20px 16px 48px}
header{display:flex;align-items:center;gap:14px;margin-bottom:20px}
.logo{width:48px;height:48px;border-radius:14px;background:linear-gradient(135deg,#0a84ff,#5e5ce6);display:grid;place-items:center;flex:none}
.logo svg{width:28px;height:28px;fill:#fff}
h1{font-size:22px;margin:0;font-weight:700;letter-spacing:-.2px}
.sub{color:var(--tx2);font-size:13px}
.hdr-r{margin-left:auto;display:flex;gap:8px;align-items:center}
.pill{display:inline-flex;align-items:center;gap:6px;padding:5px 11px;border-radius:99px;font-size:12.5px;font-weight:600;background:var(--card2);color:var(--tx2);white-space:nowrap}
.pill i{width:8px;height:8px;border-radius:50%;background:var(--tx2)}
.pill.ok{color:var(--ok)}.pill.ok i{background:var(--ok)}
.pill.bad{color:var(--bad)}.pill.bad i{background:var(--bad)}
.grid{display:grid;gap:14px}
.tiles{grid-template-columns:repeat(auto-fill,minmax(160px,1fr));margin-bottom:14px}
.two{grid-template-columns:1fr 1fr}
@media(max-width:760px){.two{grid-template-columns:1fr}}
.card{background:var(--card);border:1px solid var(--line);border-radius:var(--r);padding:18px}
.tile .k{color:var(--tx2);font-size:12.5px;font-weight:600;text-transform:uppercase;letter-spacing:.4px}
.tile .v{font-size:22px;font-weight:700;margin-top:4px;letter-spacing:-.3px}
.tile .s{color:var(--tx2);font-size:12.5px;margin-top:2px}
.meter{height:6px;border-radius:6px;background:var(--card2);margin-top:10px;overflow:hidden}
.meter b{display:block;height:100%;width:0;background:var(--acc);border-radius:6px;transition:width .4s}
h2{font-size:16px;margin:0 0 4px;display:flex;align-items:center;gap:8px}
h2 svg{width:20px;height:20px;fill:var(--acc);flex:none}
.desc{color:var(--tx2);font-size:13.5px;margin:0 0 14px}
pre{background:var(--card2);border-radius:12px;padding:12px 14px;margin:0;font:12.5px/1.5 ui-monospace,SFMono-Regular,Menlo,Consolas,monospace;white-space:pre-wrap;word-break:break-word;max-height:340px;overflow:auto}
.row{display:flex;gap:10px;align-items:center;flex-wrap:wrap}
.btn{border:0;border-radius:12px;padding:10px 16px;font-weight:600;font-size:14px;font-family:inherit;cursor:pointer;background:var(--card2);color:var(--tx);transition:filter .15s,opacity .15s}
.btn:hover{filter:brightness(1.15)}.btn:disabled{opacity:.45;cursor:default;filter:none}
.btn.pri{background:var(--acc);color:#fff}.btn.dan{background:rgba(255,69,58,.15);color:var(--bad)}
.drop{display:block;border:2px dashed var(--line);border-radius:14px;padding:22px 14px;text-align:center;cursor:pointer;transition:border-color .15s,background .15s;color:var(--tx2)}
.drop:hover,.drop.on{border-color:var(--acc);background:rgba(10,132,255,.06)}
.drop svg{width:30px;height:30px;fill:var(--tx2);display:block;margin:0 auto 6px}
.drop .f{color:var(--tx);font-weight:600;word-break:break-all}
.drop input{display:none}
.prog{margin-top:12px;display:none}
.bar{height:10px;border-radius:10px;background:var(--card2);overflow:hidden}
.bar b{display:block;height:100%;width:0;background:linear-gradient(90deg,#0a84ff,#64d2ff);transition:width .2s}
.ptxt{display:flex;justify-content:space-between;font-size:12.5px;color:var(--tx2);margin-top:6px}
.msg{margin-top:12px;font-size:13.5px;padding:10px 12px;border-radius:10px;display:none}
.msg.ok{display:block;background:rgba(48,209,88,.12);color:var(--ok)}
.msg.bad{display:block;background:rgba(255,69,58,.12);color:var(--bad)}
.msg.inf{display:block;background:rgba(10,132,255,.12);color:var(--acc)}
.kv{display:grid;grid-template-columns:auto 1fr;gap:4px 14px;font-size:13.5px;margin-bottom:12px}
.kv span:nth-child(odd){color:var(--tx2)}
.ev{list-style:none;margin:0;padding:0;max-height:360px;overflow:auto}
.ev li{display:flex;gap:10px;padding:8px 2px;border-bottom:1px solid var(--line);font-size:13.5px}
.ev li:last-child{border:0}
.ev .t{color:var(--tx2);font-variant-numeric:tabular-nums;white-space:nowrap;min-width:92px}
.ev .c{font-size:11px;font-weight:700;padding:2px 7px;border-radius:6px;height:fit-content;white-space:nowrap}
.c0{background:rgba(255,69,58,.15);color:var(--bad)}.c1{background:rgba(255,159,10,.15);color:var(--warn)}
.c2{background:rgba(255,214,10,.15);color:#e0b400}.c3{background:rgba(10,132,255,.15);color:var(--acc)}
.c4{background:rgba(191,90,242,.15);color:#bf5af2}.c5{background:rgba(48,209,88,.15);color:var(--ok)}
.mt{margin-top:14px}.hide{display:none!important}
footer{color:var(--tx2);font-size:12px;text-align:center;margin-top:24px}
.ovl{position:fixed;inset:0;background:rgba(0,0,0,.6);display:none;place-items:center;z-index:9;padding:16px}
.ovl .card{max-width:420px;width:100%;text-align:center}
.spin{width:38px;height:38px;border:4px solid var(--line);border-top-color:var(--acc);border-radius:50%;margin:6px auto 14px;animation:sp 1s linear infinite}
@keyframes sp{to{transform:rotate(360deg)}}
</style></head><body><div class="wrap">

<header>
 <div class="logo"><svg viewBox="0 0 24 24"><path d="M12 3 2 11h3v9h5v-6h4v6h5v-9h3z"/></svg></div>
 <div><h1>Tab5 Home</h1><div class="sub" id="hsub">&nbsp;</div></div>
 <div class="hdr-r"><span class="pill" id="online"><i></i><span>…</span></span></div>
</header>

<div class="grid tiles">
 <div class="card tile"><div class="k" data-t="up"></div><div class="v" id="t_up">–</div><div class="s" id="t_up2"></div></div>
 <div class="card tile"><div class="k" lang="en">Wi-Fi</div><div class="v" id="t_wifi">–</div><div class="s" id="t_wifi2"></div></div>
 <div class="card tile"><div class="k">RAM</div><div class="v" id="t_ram">–</div><div class="s" id="t_ram2"></div><div class="meter"><b id="m_ram"></b></div></div>
 <div class="card tile"><div class="k">PSRAM</div><div class="v" id="t_ps">–</div><div class="s" id="t_ps2"></div><div class="meter"><b id="m_ps"></b></div></div>
 <div class="card tile"><div class="k" data-t="fs"></div><div class="v" id="t_fs">–</div><div class="s" id="t_fs2"></div><div class="meter"><b id="m_fs"></b></div></div>
 <div class="card tile"><div class="k" lang="en">Telegram</div><div class="v" id="t_tg" style="font-size:16px">–</div></div>
 <div class="card tile"><div class="k" data-t="app"></div><div class="v" id="t_app">–</div><div class="s" id="t_app2"></div><div class="meter"><b id="m_app"></b></div></div>
</div>

<div class="grid two">
 <div class="card">
  <h2><svg viewBox="0 0 24 24"><path d="M1 21h22L12 2zm12-3h-2v-2h2zm0-4h-2v-4h2z"/></svg><span data-t="fault"></span></h2>
  <p class="desc" data-t="faultd"></p>
  <div class="kv"><span data-t="start"></span><span id="f_reset">–</span><span data-t="count"></span><span id="f_cnt">–</span></div>
  <pre id="f_det">…</pre>
  <div class="row mt"><button class="btn dan" id="b_clr" data-t="clr"></button><button class="btn" id="b_copy" data-t="copy"></button></div>
 </div>
 <div class="card">
  <h2><svg viewBox="0 0 24 24"><path d="M13 3a9 9 0 0 0-9 9H1l4 4 4-4H6a7 7 0 1 1 2.05 4.95l-1.42 1.42A9 9 0 1 0 13 3zm-1 5v5l4.25 2.52.77-1.28-3.52-2.09V8z"/></svg><span data-t="events"></span></h2>
  <p class="desc" data-t="eventsd"></p>
  <ul class="ev" id="evl"><li><span class="t">…</span></li></ul>
 </div>
</div>

<div class="grid two mt">
 <div class="card">
  <h2><svg viewBox="0 0 24 24"><path d="M5 20h14v-2H5zm7-18-5.5 5.5 1.41 1.41L11 5.83V16h2V5.83l3.09 3.08 1.41-1.41z"/></svg><span data-t="fw"></span></h2>
  <p class="desc" data-t="fwd"></p>
  <label class="drop" id="d_fw"><svg viewBox="0 0 24 24"><path d="M19.35 10.04A7.49 7.49 0 0 0 5.35 8.04 5.994 5.994 0 0 0 6 20h13a5 5 0 0 0 .35-9.96zM14 13v4h-4v-4H7l5-5 5 5z"/></svg>
   <div class="f" data-t="pick"></div><div data-t="fwh"></div><input type="file" accept=".bin"></label>
  <div class="prog"><div class="bar"><b></b></div><div class="ptxt"><span class="pa"></span><span class="pb"></span></div></div>
  <div class="msg"></div>
  <div class="row mt"><button class="btn pri" id="u_fw" disabled data-t="upfw"></button></div>
 </div>
 <div class="card">
  <h2><svg viewBox="0 0 24 24"><path d="M12 12a4 4 0 1 0-4-4 4 4 0 0 0 4 4zm0 2c-2.67 0-8 1.34-8 4v2h16v-2c0-2.66-5.33-4-8-4z"/></svg><span data-t="ai"></span></h2>
  <p class="desc" data-t="aid"></p>
  <div class="kv"><span data-t="now"></span><span id="ai_st">–</span></div>
  <label class="drop" id="d_ai"><svg viewBox="0 0 24 24"><path d="M19.35 10.04A7.49 7.49 0 0 0 5.35 8.04 5.994 5.994 0 0 0 6 20h13a5 5 0 0 0 .35-9.96zM14 13v4h-4v-4H7l5-5 5 5z"/></svg>
   <div class="f" data-t="pick"></div><div>pedestrian_detect_pico_s8_v1.espdl</div><input type="file" accept=".espdl"></label>
  <div class="prog"><div class="bar"><b></b></div><div class="ptxt"><span class="pa"></span><span class="pb"></span></div></div>
  <div class="msg"></div>
  <div class="row mt"><button class="btn pri" id="u_ai" disabled data-t="upai"></button></div>
 </div>
</div>

<div class="card mt hide" id="c_vo">
 <h2><svg viewBox="0 0 24 24"><path d="M12 14a3 3 0 0 0 3-3V5a3 3 0 0 0-6 0v6a3 3 0 0 0 3 3zm5.3-3A5.3 5.3 0 0 1 12 16.1 5.3 5.3 0 0 1 6.7 11H5a7 7 0 0 0 6 6.72V21h2v-3.28A7 7 0 0 0 19 11z"/></svg><span data-t="vo"></span></h2>
 <p class="desc" data-t="vod"></p>
 <label class="drop" id="d_vo"><svg viewBox="0 0 24 24"><path d="M19.35 10.04A7.49 7.49 0 0 0 5.35 8.04 5.994 5.994 0 0 0 6 20h13a5 5 0 0 0 .35-9.96zM14 13v4h-4v-4H7l5-5 5 5z"/></svg>
  <div class="f" data-t="pick"></div><div>srmodels.bin</div><input type="file" accept=".bin"></label>
 <div class="prog"><div class="bar"><b></b></div><div class="ptxt"><span class="pa"></span><span class="pb"></span></div></div>
 <div class="msg"></div>
 <div class="row mt"><button class="btn pri" id="u_vo" disabled data-t="upvo"></button></div>
</div>

<div class="card mt">
 <div class="row" style="justify-content:space-between">
  <div><h2><svg viewBox="0 0 24 24"><path d="M13 3h-2v10h2zm4.83 2.17-1.42 1.42A6.92 6.92 0 0 1 19 12a7 7 0 1 1-11.42-5.42L6.17 5.17A8.93 8.93 0 0 0 3 12a9 9 0 0 0 18 0 8.93 8.93 0 0 0-3.17-6.83z"/></svg><span data-t="rst"></span></h2>
  <p class="desc" style="margin:0" data-t="rstd"></p></div>
  <button class="btn dan" id="b_rst" data-t="rstb"></button>
 </div>
</div>

<footer id="foot"></footer>
</div>

<div class="ovl" id="ovl"><div class="card"><div class="spin"></div><h2 style="justify-content:center" id="ovt"></h2><p class="desc" id="ovd" style="margin:0"></p></div></div>

<script>
const L={tr:{up:"Çalışma süresi",fs:"Dosya alanı",app:"Program",fault:"Son arıza",faultd:"Beklenmeyen son yeniden başlatmanın ayrıntıları (watchdog, çökme, güç).",
start:"Bu açılış",count:"Beklenmeyen",clr:"Arıza kaydını sil",copy:"Kopyala",copied:"Kopyalandı",events:"Son olaylar",eventsd:"Cihazın olay kaydından en yeni 60 kayıt.",
fw:"Yazılım güncelleme",fwd:"Arduino IDE: Sketch → Export Compiled Binary (Taslak → Derlenmiş ikili dosyayı dışa aktar). Ardından build klasöründeki .ino.bin dosyasını seçin (merged.bin DEĞİL).",
pick:"Dosya seçin veya buraya sürükleyin",fwh:"main.ino.bin",upfw:"Güncellemeyi yükle",ai:"Kişi algılama modeli",
aid:"ESP-DL yaya modeli (ESP32-P4 sürümü): github.com/espressif/esp-dl → models/pedestrian_detect/models/p4/",now:"Durum",upai:"Modeli yükle",
vo:"Ses modelleri (ESP-SR)",vod:"Sesli komut derlemesi: srmodels.bin dosyası \"model\" bölümüne yazılır.",upvo:"Ses modellerini yükle",
rst:"Yeniden başlat",rstd:"Ayarlar kaydedilir, çıkışlar kapatılır ve panel yeniden başlar.",rstb:"Yeniden başlat",
on:"Çevrimiçi",off:"Bağlantı yok",none:"Kayıt yok",present:"Yüklü",missing:"Yok",free:"boş",of:"/",lowest:"en düşük",
sending:"Gönderiliyor…",ok_fw:"Güncelleme tamam. Panel yeniden başlıyor…",ok_vo:"Ses modelleri yazıldı. Paneli yeniden başlatın.",
e_bin:"Bu bir ESP32 program dosyası değil (.bin, 0xE9 ile başlamalı).",e_merged:"merged.bin seçmeyin: build klasöründeki main.ino.bin dosyasını seçin.",
e_big:"Dosya çok büyük: %a, program yuvası %b. partitions.csv dosyasını büyütün (extras/partitions).",
e_espdl:"Bu bir .espdl model dosyası değil.",e_fs:"Dosya alanında yer yok: %a gerekli, %b boş.",e_net:"Bağlantı kesildi.",
conf_clr:"Arıza kaydı silinsin mi?",conf_rst:"Panel yeniden başlatılsın mı?",conf_fw:"Güncelleme yüklensin mi? Panel sonra yeniden başlar.",
wait:"Panel yeniden başlıyor",waitd:"Bağlantı geri gelince sayfa kendini yeniler.",
d:"g",cat:["ALARM","KLİMA","GÜÇ","SİSTEM","KAMERA","AĞ"],part:"Bölüm",slot:"yuva"},
en:{up:"Uptime",fs:"File space",app:"Firmware",fault:"Last fault",faultd:"Details of the last unexpected restart (watchdog, crash, power).",
start:"This start",count:"Unexpected",clr:"Clear fault record",copy:"Copy",copied:"Copied",events:"Recent events",eventsd:"Newest 60 entries of the device event log.",
fw:"Firmware update",fwd:"Arduino IDE: Sketch → Export Compiled Binary. Then choose the .ino.bin file in the build folder (NOT merged.bin).",
pick:"Choose a file or drop it here",fwh:"main.ino.bin",upfw:"Upload update",ai:"Person detection model",
aid:"ESP-DL pedestrian model (ESP32-P4 version): github.com/espressif/esp-dl → models/pedestrian_detect/models/p4/",now:"Status",upai:"Upload model",
vo:"Speech models (ESP-SR)",vod:"Voice build: srmodels.bin is written to the \"model\" partition.",upvo:"Upload speech models",
rst:"Restart",rstd:"Settings are saved, outputs switched off and the panel restarts.",rstb:"Restart",
on:"Online",off:"Offline",none:"None",present:"Uploaded",missing:"Missing",free:"free",of:"/",lowest:"lowest",
sending:"Uploading…",ok_fw:"Update done. The panel restarts…",ok_vo:"Speech models written. Restart the panel.",
e_bin:"Not an ESP32 firmware file (.bin starting with 0xE9).",e_merged:"Do not use merged.bin: choose main.ino.bin from the build folder.",
e_big:"File too large: %a, firmware slot %b. Use a larger partitions.csv (extras/partitions).",
e_espdl:"Not an .espdl model file.",e_fs:"Not enough file space: %a needed, %b free.",e_net:"Connection lost.",
conf_clr:"Clear the fault record?",conf_rst:"Restart the panel?",conf_fw:"Upload the update? The panel restarts afterwards.",
wait:"Panel is restarting",waitd:"The page reloads when the panel is back.",
d:"d",cat:["ALARM","HVAC","POWER","SYSTEM","CAMERA","NETWORK"],part:"Partition",slot:"slot"}};
let T=L.en,S=null;
const $=i=>document.getElementById(i);
const kb=n=>n>=1048576?(n/1048576).toFixed(2)+" MB":Math.round(n/1024)+" KB";
const esc=s=>String(s).replace(/[&<>"]/g,c=>({"&":"&amp;","<":"&lt;",">":"&gt;",'"':"&quot;"}[c]));
function lang(l){T=L[l]||L.en;document.documentElement.lang=l;document.querySelectorAll("[data-t]").forEach(e=>e.textContent=T[e.dataset.t])}
function meter(id,used,tot){$(id).style.width=(tot?Math.min(100,used*100/tot):0)+"%";$(id).style.background=used/tot>.9?"var(--bad)":used/tot>.75?"var(--warn)":"var(--acc)"}
function online(on){const p=$("online");p.className="pill "+(on?"ok":"bad");p.lastElementChild.textContent=on?T.on:T.off}
async function load(){
 try{
  const r=await fetch("/api/status",{cache:"no-store"});S=await r.json();
  if(!load.done){lang(S.lang);load.done=1}
  online(1);
  $("hsub").textContent="v"+S.v+" · "+S.ip+" · "+S.host+".local";
  const u=S.up,d=Math.floor(u/86400),h=Math.floor(u/3600)%24,m=Math.floor(u/60)%60;
  $("t_up").textContent=(d?d+T.d+" ":"")+h+":"+String(m).padStart(2,"0");$("t_up2").textContent=S.time||"";
  $("t_wifi").textContent=S.rssi+" dBm";$("t_wifi2").textContent=S.ssid;
  $("t_ram").textContent=kb(S.heap);$("t_ram2").textContent=T.free+" · "+T.lowest+" "+kb(S.heapMin);meter("m_ram",S.heapTot-S.heap,S.heapTot);
  $("t_ps").textContent=kb(S.psram);$("t_ps2").textContent=T.free+" "+T.of+" "+kb(S.psramTot);meter("m_ps",S.psramTot-S.psram,S.psramTot);
  if(S.fsTot){$("t_fs").textContent=kb(S.fsTot-S.fsUsed);$("t_fs2").textContent=T.free+" "+T.of+" "+kb(S.fsTot);meter("m_fs",S.fsUsed,S.fsTot)}
  else{$("t_fs").textContent="–";$("t_fs2").textContent="no 'spiffs' partition"}
  $("t_app").textContent=kb(S.appUsed);$("t_app2").textContent=T.slot+" "+kb(S.appSlot)+" · "+S.part;meter("m_app",S.appUsed,S.appSlot);
  $("t_tg").textContent=S.tg||"–";
  $("f_reset").textContent=S.reset;$("f_cnt").textContent=S.faults;
  $("f_det").textContent=S.fault||T.none;$("b_clr").disabled=!S.fault;
  $("ai_st").textContent=(S.model?T.present:T.missing)+" · "+S.ai;
  $("c_vo").classList.toggle("hide",!S.voice);

  $("foot").textContent="Tab5 Home v"+S.v+" · "+S.chip;
 }catch(e){online(0)}
}
async function events(){
 try{const r=await fetch("/api/events",{cache:"no-store"});const a=await r.json();
  $("evl").innerHTML=a.length?a.map(e=>'<li><span class="t">'+esc(e.t)+'</span><span class="c c'+e.c+'">'+esc(T.cat[e.c]||"")+'</span><span>'+esc(e.x)+'</span></li>').join(""):'<li><span class="t">'+T.none+'</span></li>';
 }catch(e){}
}
async function post(u){try{const r=await fetch(u,{method:"POST"});return r.ok}catch(e){return false}}
$("b_clr").onclick=async()=>{if(confirm(T.conf_clr)&&await post("/api/clearfault"))load()};
$("b_copy").onclick=()=>{const t=$("f_det").textContent;(navigator.clipboard?navigator.clipboard.writeText(t):Promise.reject()).then(()=>{$("b_copy").textContent=T.copied;setTimeout(()=>$("b_copy").textContent=T.copy,1500)}).catch(()=>{const r=document.createRange();r.selectNodeContents($("f_det"));getSelection().removeAllRanges();getSelection().addRange(r)})};
$("b_rst").onclick=async()=>{if(confirm(T.conf_rst)){await post("/api/restart");waitBack()}};
function waitBack(){$("ovt").textContent=T.wait;$("ovd").textContent=T.waitd;$("ovl").style.display="grid";
 setTimeout(function p(){fetch("/api/status",{cache:"no-store"}).then(r=>{if(r.ok)location.reload();else setTimeout(p,2000)}).catch(()=>setTimeout(p,2000))},6000)}

function uploader(dropId,btnId,url,field,check,done){
 const dz=$(dropId),card=dz.parentElement,inp=dz.querySelector("input"),btn=$(btnId),
  pr=card.querySelector(".prog"),bar=pr.querySelector("b"),pa=pr.querySelector(".pa"),pb=pr.querySelector(".pb"),msg=card.querySelector(".msg");
 let file=null;
 const say=(c,t)=>{msg.className="msg "+c;msg.textContent=t};
 async function pick(f){file=null;btn.disabled=true;msg.className="msg";if(!f)return;
  dz.querySelector(".f").textContent=f.name+" · "+kb(f.size);
  const head=new Uint8Array(await f.slice(0,4).arrayBuffer());
  const err=check(f,head);if(err){say("bad",err);return}
  file=f;btn.disabled=false}
 inp.onchange=()=>pick(inp.files[0]);
 ["dragenter","dragover"].forEach(e=>dz.addEventListener(e,ev=>{ev.preventDefault();dz.classList.add("on")}));
 ["dragleave","drop"].forEach(e=>dz.addEventListener(e,ev=>{ev.preventDefault();dz.classList.remove("on")}));
 dz.addEventListener("drop",ev=>pick(ev.dataTransfer.files[0]));
 btn.onclick=()=>{if(!file)return;if(url=="/update"&&!confirm(T.conf_fw))return;
  const fd=new FormData();fd.append(field,file,file.name);
  const x=new XMLHttpRequest();x.open("POST",url);
  btn.disabled=true;pr.style.display="block";say("inf",T.sending);const t0=Date.now();
  x.upload.onprogress=e=>{if(!e.lengthComputable)return;const p=e.loaded*100/e.total;bar.style.width=p+"%";
   const s=(Date.now()-t0)/1000,sp=e.loaded/Math.max(s,.1);pa.textContent=Math.floor(p)+" %  ·  "+kb(e.loaded)+" / "+kb(e.total);
   pb.textContent=kb(sp)+"/s"+(p<100?"  ·  "+Math.ceil((e.total-e.loaded)/sp)+" s":"")};
  x.onload=()=>{const t=x.responseText.replace(/<[^>]*>/g,"").trim();
   const ok=x.status==200&&!/error|failed/i.test(t);bar.style.width="100%";
   say(ok?"ok":"bad",ok?(done?done(t):t):t||("HTTP "+x.status));btn.disabled=ok;
   if(ok&&url=="/update")setTimeout(waitBack,1500);else{load();events()}};
  x.onerror=()=>{say("bad",T.e_net);btn.disabled=false};
  x.send(fd)};
}
const fmt=(s,a,b)=>s.replace("%a",a).replace("%b",b);
uploader("d_fw","u_fw","/update","firmware",(f,h)=>{
 if(/merged/i.test(f.name))return T.e_merged;
 if(h[0]!=0xE9)return T.e_bin;
 if(S&&S.appNext&&f.size>S.appNext)return fmt(T.e_big,kb(f.size),kb(S.appNext));
 return ""},()=>T.ok_fw);
uploader("d_ai","u_ai","/model","m",(f,h)=>{
 if(!(h[0]==69&&h[1]==68&&h[2]==76))return T.e_espdl;
 if(S&&S.fsTot){const fr=S.fsTot-S.fsUsed+(S.modelSize||0)-8192;if(f.size>fr)return fmt(T.e_fs,kb(f.size),kb(Math.max(fr,0)))}
 return ""},null);
uploader("d_vo","u_vo","/voicemodel","m",(f,h)=>S&&S.voiceSize&&f.size>S.voiceSize?fmt(T.e_big,kb(f.size),kb(S.voiceSize)):"",()=>T.ok_vo);
load();events();setInterval(load,5000);setInterval(events,15000);
</script></body></html>
)HTML";
