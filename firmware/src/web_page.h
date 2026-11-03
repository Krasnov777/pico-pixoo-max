// The configuration page, served from flash by web_server.cpp.
//
// One self-contained file (no external fonts, scripts or styles) so it also
// works over the setup hotspot without internet. Same CRT look as PET-PC:
// scanlines, phosphor glow, green/amber/white. The LIVE tab mirrors the
// 32x32 panel from /api/frame.
#pragma once

static const char INDEX_HTML[] = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>PIXOO</title>
<style>
:root{--fg:#3dff72;--dim:#1c8f40;--bg:#040704;--panel:#08110a;--line:#15361d;--glow:rgba(61,255,114,.5)}
[data-ph=amber]{--fg:#ffb31a;--dim:#a8740c;--bg:#070500;--panel:#110c02;--line:#3a2906;--glow:rgba(255,179,26,.45)}
[data-ph=white]{--fg:#e6eeff;--dim:#8891a5;--bg:#05060a;--panel:#0c0e14;--line:#262b38;--glow:rgba(220,232,255,.35)}
*{box-sizing:border-box}html{background:var(--bg)}
body{margin:0;min-height:100vh;background:var(--bg);color:var(--fg);font:15px/1.5 ui-monospace,"SF Mono",Menlo,Consolas,monospace;text-shadow:0 0 4px var(--glow)}
body::before{content:"";position:fixed;inset:0;pointer-events:none;z-index:40;background:repeating-linear-gradient(to bottom,transparent 0 2px,rgba(0,0,0,.28) 2px 3px)}
body::after{content:"";position:fixed;inset:0;pointer-events:none;z-index:41;background:radial-gradient(ellipse at center,transparent 55%,rgba(0,0,0,.6) 100%)}
.screen{max-width:760px;margin:0 auto;padding:18px 16px 96px;animation:on .6s ease-out}
@keyframes on{0%{transform:scale(.55,.004);filter:brightness(5)}35%{transform:scale(1,.004);filter:brightness(3)}100%{transform:none;filter:none}}
header{border-bottom:1px dashed var(--line);padding-bottom:10px;margin-bottom:12px}
.title{font-size:20px;letter-spacing:.12em;font-weight:bold}
.cur{display:inline-block;width:.6em;height:1.05em;background:var(--fg);vertical-align:-3px;margin-left:2px;animation:blink 1.1s steps(1) infinite}
@keyframes blink{50%{opacity:0}}
.status{color:var(--dim);font-size:13px;word-break:break-word}
.prefs{float:right;font-size:12px;color:var(--dim)}.prefs button{padding:1px 6px;margin-left:4px;font-size:12px}
nav{display:flex;flex-wrap:wrap;gap:6px;margin-bottom:14px}
button,select,input{font:inherit;color:inherit}
button{background:transparent;color:var(--fg);border:1px solid var(--fg);border-radius:0;padding:6px 12px;cursor:pointer;text-transform:uppercase;letter-spacing:.05em;text-shadow:inherit}
button:hover:not(:disabled),button.on{background:var(--fg);color:var(--bg);text-shadow:none}
button:disabled{opacity:.35;cursor:not-allowed}
.tab{display:none}.tab.show{display:block;animation:wipe .3s steps(12)}
@keyframes wipe{from{clip-path:inset(0 0 100% 0)}to{clip-path:inset(0 0 0 0)}}
h2{font-size:15px;margin:22px 0 6px;letter-spacing:.1em}h2:first-child{margin-top:4px}h2::before{content:"■ "}
.intro{color:var(--dim);margin:0 0 12px}
.f{margin:0 0 14px;padding-left:10px;border-left:2px solid transparent}
label{display:block;margin-bottom:3px}label.chk{display:flex;gap:8px;align-items:baseline;cursor:pointer}
input[type=text],input[type=number],input[type=password],select{width:100%;background:var(--bg);color:var(--fg);border:1px solid var(--dim);border-radius:0;padding:7px 8px;outline:none}
input:focus,select:focus{border-color:var(--fg);box-shadow:0 0 6px var(--glow)}
input[type=checkbox]{accent-color:var(--fg);width:16px;height:16px;margin:0}
input[type=range]{width:100%;accent-color:var(--fg)}
input::placeholder{color:var(--dim);opacity:.7}
.help{color:var(--dim);font-size:13px;margin:4px 0 0}
.row{display:flex;gap:10px;flex-wrap:wrap}.row>*{flex:1;min-width:130px}
.mon{max-width:420px;margin:0 auto 14px;padding:16px;border:1px solid var(--line);border-radius:14px;background:#000;box-shadow:inset 0 0 24px rgba(0,0,0,.9),0 0 18px var(--glow)}
canvas{width:100%;aspect-ratio:1;display:block;image-rendering:pixelated}
.center{text-align:center}
table{border-collapse:collapse;width:100%}td{padding:3px 8px 3px 0;vertical-align:top}td:first-child{color:var(--dim);white-space:nowrap;width:1%}
.ex{display:grid;grid-template-columns:.8fr 2fr 2fr 1.1fr;gap:6px;align-items:center;margin-bottom:6px}
.rot{display:grid;grid-template-columns:1.4fr 1fr;gap:10px;align-items:center;margin-bottom:6px;max-width:420px}
.ex .v{font-size:13px;color:var(--dim);overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.bar{position:fixed;left:0;right:0;bottom:0;z-index:30;background:var(--bg);border-top:1px solid var(--dim);padding:10px 16px;display:flex;gap:10px;align-items:center;justify-content:center;flex-wrap:wrap}
#msg.bad{background:var(--fg);color:var(--bg);padding:1px 6px;text-shadow:none}
.gifs{display:grid;grid-template-columns:repeat(auto-fill,minmax(120px,1fr));gap:10px}
.gif{border:1px solid var(--line);background:var(--panel);padding:8px;text-align:center}
.gif img{width:96px;height:96px;image-rendering:pixelated;background:#000;display:block;margin:0 auto 6px}
.gif .n{font-size:13px;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.gif .s{font-size:11px;color:var(--dim)}
.gif button{padding:2px 8px;font-size:12px;margin:4px 2px 0}
.gif.on{border-color:var(--fg);box-shadow:0 0 8px var(--glow)}
.pad{display:grid;grid-template-columns:repeat(3,64px);grid-auto-rows:52px;gap:6px;justify-content:center;margin:10px 0 4px;touch-action:manipulation;user-select:none}
.pad button{font-size:20px;padding:0}.pad .sc{display:flex;white-space:pre-line;align-items:center;justify-content:center;font-size:12px;color:var(--dim);text-align:center;line-height:1.2}
.drop{border:2px dashed var(--dim);padding:18px;text-align:center;margin-bottom:12px;cursor:pointer}
.drop.over{border-color:var(--fg);box-shadow:0 0 10px var(--glow)}
@media (prefers-reduced-motion:reduce){*{animation:none!important}}
</style></head>
<body><div class="screen">
<header>
 <div class="prefs">PHOSPHOR <button data-ph="green">GRN</button><button data-ph="amber">AMB</button><button data-ph="white">WHT</button></div>
 <div class="title">*** PIXOO-MAX ***</div>
 <div>READY.<span class="cur"></span></div>
 <div class="status" id="status">LOADING...</div>
</header>
<nav id="tabs"></nav>
<main>
<section class="tab" id="t-live">
 <div class="mon"><canvas id="led" width="320" height="320"></canvas></div>
 <div class="center" id="scrbtns"></div>
 <h2>GAMES</h2>
 <div class="center" id="gamebtns"></div>
 <p class="intro" id="gamehelp"></p>
 <div class="pad"><span></span><button data-dir="up">▲</button><span></span><button data-dir="left">◀</button><span class="sc" id="gscore"></span><button data-dir="right">▶</button><span></span><button data-dir="down">▼</button><span></span></div>
 <h2>BRIGHTNESS</h2>
 <div class="f"><input type="range" min="0" max="30" data-k="display.bright" id="br_live"><p class="help">0 is the panel's dimmest step, 30 its brightest. Applied immediately; Save keeps it.</p></div>
 <h2>NOTIFICATION TEST</h2>
 <p class="intro">What the panel shows when the doorbell rings or the door opens/closes (set up under HOME ASSISTANT).</p>
 <div class="f"><button data-ev="doorbell">Doorbell</button> <button data-ev="open">Door open</button> <button data-ev="closed">Door closed</button> <button id="n_clear">Clear</button></div>
</section>

<section class="tab" id="t-display">
 <h2>LOOK</h2>
 <div class="f"><label>Theme</label><select data-k="display.theme" data-n><option value="0">Green phosphor</option><option value="1">Amber phosphor</option><option value="2">White phosphor</option><option value="3">Full colour</option><option value="4">Custom colour</option></select>
  <p class="help">Phosphor themes tint everything in one colour, like an old monitor. Full colour shows the icons in their own colours. Custom colour tints the clock and climate screens in a colour you pick; GIFs keep theirs.</p></div>
 <div class="f" id="colrow"><label>Colour</label><div class="row" style="align-items:center"><input type="color" data-k="display.color" id="tintc" style="flex:0 0 64px;min-width:64px;height:38px;padding:2px;background:var(--bg);border:1px solid var(--dim)"><span class="help" id="tinthex" style="flex:1"></span></div>
  <p class="help">Shown on the panel as you pick (saved right away). Bright, saturated colours work best; dark ones make the panel dim.</p></div>
 <div class="f"><label class="chk"><input type="checkbox" data-k="display.scanlines">Scanlines</label><p class="help">Every other LED row slightly dimmer, for a CRT feel.</p></div>
 <div class="f"><label class="chk"><input type="checkbox" data-k="display.secbar">Seconds bar on the clock</label></div>
 <div class="f"><label class="chk"><input type="checkbox" data-k="time.h24">24-hour clock</label></div>
 <h2>SCREENS</h2>
 <p class="intro">Which screens take turns, and for how long each stays up. CLIMATE splits its time over its pages (outside + rooms).</p>
 <div class="rot"><span class="help">SCREEN</span><span class="help">SECONDS</span></div>
 <div id="scrrot"></div>
 <h2>NIGHT</h2>
 <p class="intro">Between these hours the panel drops to the night brightness. Same hour twice = no night window.</p>
 <div class="row">
  <div class="f"><label>From (hour)</label><input type="number" min="0" max="23" data-k="display.night_from" data-n></div>
  <div class="f"><label>To (hour)</label><input type="number" min="0" max="23" data-k="display.night_to" data-n></div>
  <div class="f"><label>Night brightness</label><input type="number" min="0" max="30" data-k="display.night_bright" data-n><p class="help">0 switches the panel off.</p></div>
 </div>
</section>

<section class="tab" id="t-ha">
 <h2>CONNECTION</h2>
 <p class="intro">In Home Assistant: your profile → Security → Long-lived access tokens → Create token.</p>
 <div class="f"><label>Home Assistant URL</label><input type="text" data-k="ha.url" placeholder="http://homeassistant.local:8123"><p class="help">With the port. https works too.</p></div>
 <div class="f"><label>Token</label><input type="password" data-k="ha.token" id="tok" autocomplete="off"><p class="help" id="tokhelp"></p></div>
 <div class="f"><button id="hatest">Test connection</button> <span id="hares"></span></div>
 <h2>ENTITIES</h2>
 <div class="f"><label>Weather</label><input type="text" data-k="ha.weather" placeholder="weather.forecast_home"><p class="help">A weather entity: condition (icon on the clock), temperature, humidity.</p></div>
 <div class="row">
  <div class="f"><label>Outside temperature</label><input type="text" data-k="ha.temp" placeholder="sensor.outside_temperature"><p class="help">Empty = from the weather entity.</p></div>
  <div class="f"><label>Outside humidity</label><input type="text" data-k="ha.hum" placeholder="sensor.outside_humidity"><p class="help">Empty = from the weather entity.</p></div>
 </div>
 <div class="f"><label>Refresh every (s)</label><input type="number" min="10" max="3600" data-k="ha.poll_s" data-n><p class="help">One full round of the sensors above and below, spread over this time.</p></div>
 <h2>CLIMATE SCREEN</h2>
 <p class="intro">Up to four rooms, one page each after OUTSIDE. The label is up to 4 characters (the panel is 32 pixels wide). Humidity is optional.</p>
 <div class="ex"><span class="help">LABEL</span><span class="help">TEMPERATURE</span><span class="help">HUMIDITY</span><span class="help">NOW</span></div>
 <div id="rooms"></div>
 <h2>NOTIFICATIONS</h2>
 <p class="intro">Two binary sensors, checked every 2–3 seconds. The panel lights up (at least half brightness, also at night) with an animation.</p>
 <div class="row">
  <div class="f"><label>Doorbell</label><input type="text" data-k="notify.bell" placeholder="binary_sensor.doorbell_visitor"><p class="help">Rings when it turns on.</p></div>
  <div class="f"><label>Seconds</label><input type="number" min="3" max="120" data-k="notify.bell_s" data-n></div>
 </div>
 <div class="row">
  <div class="f"><label>Door</label><input type="text" data-k="notify.door" placeholder="binary_sensor.front_door"><p class="help">On = open.</p></div>
  <div class="f"><label>Seconds</label><input type="number" min="2" max="120" data-k="notify.door_s" data-n></div>
 </div>
 <div class="f"><label class="chk"><input type="checkbox" data-k="notify.closed">Also show when the door closes</label></div>
</section>

<section class="tab" id="t-gifs">
 <h2>GIF LIBRARY</h2>
 <p class="intro">Animated GIFs for the GIFS screen. 32×32 pixel art looks best; any GIF up to 480×480 is scaled down (Divoom 320×320 exports work). Shown in full colour unless “Tint GIFs” is on.</p>
 <label class="drop" id="drop">DROP GIFS HERE OR CLICK TO PICK<input type="file" id="gifin" accept="image/gif" multiple hidden></label>
 <p class="help" id="gifbudget"></p>
 <div class="gifs" id="giflist"></div>
 <h2>PLAYBACK</h2>
 <div class="row">
  <div class="f"><label>Seconds per GIF</label><input type="number" min="3" max="300" data-k="display.gif_s" data-n></div>
  <div class="f"><label class="chk" style="margin-top:28px"><input type="checkbox" data-k="display.gif_tint">Tint GIFs with the phosphor colour</label></div>
 </div>
 <p class="help">The GIFS screen (DISPLAY → SCREENS) plays the next GIF every “Seconds per GIF” while it's up. From Home Assistant: <code>POST /api/gifs/play?name=NAME&amp;s=10</code> shows one GIF right now (a <code>rest_command</code> with the web login).</p>
</section>

<section class="tab" id="t-time">
 <h2>TIME</h2>
 <div class="f"><label>Time zone</label><select id="tzsel"></select>
  <input type="text" data-k="time.tz" id="tz" style="margin-top:6px"><p class="help">A POSIX TZ string; pick from the list or type your own.</p></div>
 <div class="f"><label>Time server</label><input type="text" data-k="time.ntp"></div>
</section>

<section class="tab" id="t-net">
 <h2>WIFI</h2>
 <div class="f"><label>Network (2.4 GHz)</label><input type="text" data-k="wifi.ssid"></div>
 <div class="f"><label>Password</label><input type="password" data-k="wifi.pass" id="wpass" autocomplete="off"><p class="help" id="wpasshelp"></p></div>
 <div class="f"><label>Device name</label><input type="text" data-k="wifi.host"><p class="help">Sent to the router as the DHCP host name. Open the page by IP (mDNS is off: .local names don't cross VLANs).</p></div>
</section>

<section class="tab" id="t-sys">
 <h2>STATUS</h2>
 <table id="sys"></table>
 <h2>ACTIONS</h2>
 <div class="f"><button id="restart">Restart</button> <button id="reset">Factory reset</button></div>
</section>
</main></div>
<div class="bar"><span id="msg"></span><button id="save" disabled>Save</button></div>

<script>
const $=s=>document.querySelector(s),$$=s=>[...document.querySelectorAll(s)];
const TABS=[["live","LIVE"],["display","DISPLAY"],["gifs","GIFS"],["ha","HOME ASSISTANT"],["time","TIME"],["net","NETWORK"],["sys","SYSTEM"]];
const SCREENS=["CLOCK","CLIMATE","GIFS","SNAKE","BLOCKS","SHOOTER"];
const TZ=[["Amsterdam / Berlin / Paris","CET-1CEST,M3.5.0,M10.5.0/3"],["London / Lisbon","GMT0BST,M3.5.0/1,M10.5.0"],["Helsinki / Kyiv","EET-2EEST,M3.5.0/3,M10.5.0/4"],["Moscow","MSK-3"],["New York","EST5EDT,M3.10.0,M11.1.0"],["Chicago","CST6CDT,M3.10.0,M11.1.0"],["Los Angeles","PST8PDT,M3.10.0,M11.1.0"],["Tokyo","JST-9"],["UTC","UTC0"]];
let cfg=null,dirty=false;
const get=(o,p)=>p.split(".").reduce((a,k)=>a==null?a:a[k],o);
const set=(o,p,v)=>{const ks=p.split(".");let a=o;ks.slice(0,-1).forEach(k=>a=a[k]=a[k]||{});a[ks.at(-1)]=v};
function msg(t,bad){const m=$("#msg");m.textContent=t;m.className=bad?"bad":""}
// tabs
TABS.forEach(([id,name],i)=>{const b=document.createElement("button");b.textContent=name;b.onclick=()=>tab(id);b.id="b-"+id;$("#tabs").append(b)});
function tab(id){$$(".tab").forEach(t=>t.classList.toggle("show",t.id=="t-"+id));$$("nav button").forEach(b=>b.classList.toggle("on",b.id=="b-"+id));location.hash=id}
// phosphor
function ph(p){document.documentElement.dataset.ph=p;localStorage.ph=p}
$$("[data-ph]").forEach(b=>b.onclick=()=>ph(b.dataset.ph));ph(localStorage.ph||"green");
// screen buttons + checkboxes
SCREENS.forEach((s,i)=>{const b=document.createElement("button");b.textContent=s;b.onclick=()=>api("/api/screen?n="+i,"POST");$("#scrbtns").append(b," ");
 const d=document.createElement("div");d.className="rot";d.innerHTML=`<label class="chk"><input type="checkbox" data-k="display.rotation.${i}.on">${s}</label><input type="number" min="5" max="3600" data-k="display.rotation.${i}.s" data-n>`;$("#scrrot").append(d)});
for(let i=0;i<4;i++){const d=document.createElement("div");d.className="ex";d.innerHTML=`<input type="text" maxlength="4" data-k="ha.rooms.${i}.label" placeholder="LIV"><input type="text" data-k="ha.rooms.${i}.temp" placeholder="sensor.living_temperature"><input type="text" data-k="ha.rooms.${i}.hum" placeholder="sensor.living_humidity"><span class="v" id="xv${i}">--</span>`;$("#rooms").append(d)}
TZ.forEach(([n,v])=>{const o=document.createElement("option");o.value=v;o.textContent=n;$("#tzsel").append(o)});
$("#tzsel").append(new Option("Custom…",""));
$("#tzsel").onchange=e=>{if(e.target.value){$("#tz").value=e.target.value;change()}};
async function api(u,m,b){const r=await fetch(u,{method:m||"GET",headers:b?{"Content-Type":"application/json"}:{},body:b?JSON.stringify(b):undefined});if(!r.ok)throw new Error("HTTP "+r.status);return r.headers.get("content-type")?.includes("json")?r.json():r.text()}
function fill(){
 $$("[data-k]").forEach(el=>{let v=get(cfg,el.dataset.k);if(el.type=="checkbox")el.checked=!!v;else el.value=v??""});
 $("#tokhelp").textContent=cfg.ha.token_set?"A token is saved. Leave empty to keep it.":"No token saved yet.";
 $("#wpasshelp").textContent=cfg.wifi.pass_set?"A password is saved. Leave empty to keep it.":"";
 const m=TZ.find(t=>t[1]==cfg.time.tz);$("#tzsel").value=m?m[1]:"";colrow();
}
function collect(){const o={};$$("[data-k]").forEach(el=>{let v=el.type=="checkbox"?el.checked:el.value;if(el.dataset.n!==undefined||el.type=="range"||el.type=="number")v=+v;set(o,el.dataset.k,v)});
 o.ha.rooms=[0,1,2,3].map(i=>o.ha.rooms[i]);o.display.rotation=SCREENS.map((_,i)=>o.display.rotation[i]);return o}
function change(){dirty=true;$("#save").disabled=false;msg("unsaved changes")}
$$("[data-k]").forEach(el=>el.addEventListener("input",change));
// custom colour: show the picker only for that theme, preview live on the panel
const themeSel=$('[data-k="display.theme"]');
function colrow(){$("#colrow").style.display=themeSel.value=="4"?"":"none";$("#tinthex").textContent=$("#tintc").value.toUpperCase()}
themeSel.addEventListener("input",colrow);
let tintT=0;$("#tintc").addEventListener("input",e=>{colrow();clearTimeout(tintT);tintT=setTimeout(()=>api("/api/config","POST",{display:{theme:4,color:e.target.value}}).then(r=>{cfg.display=r.config.display}).catch(()=>{}),250)});
$("#br_live").addEventListener("input",e=>api("/api/brightness?v="+e.target.value,"POST").catch(()=>{}));
$("#save").onclick=async()=>{const p=collect();if(cfg.wifi.ssid!=p.wifi.ssid||p.wifi.pass){if(!confirm("Changing WiFi restarts the device and it joins the new network. Continue?"))return}
 try{const r=await api("/api/config","POST",p);cfg=r.config;fill();dirty=false;$("#save").disabled=true;msg(r.restart?"saved, restarting…":"saved")}catch(e){msg("?SAVE ERROR "+e.message,1)}};
$("#hatest").onclick=async()=>{$("#hares").textContent="testing…";try{const p=collect();await api("/api/config","POST",{ha:p.ha});const r=await api("/api/ha/test","POST");$("#hares").textContent=r.code==200?"OK, token accepted":"failed: "+(r.code==401?"token rejected":r.code<0?"unreachable":"HTTP "+r.code)}catch(e){$("#hares").textContent="error "+e.message}};
$("#restart").onclick=()=>confirm("Restart now?")&&api("/api/restart","POST").then(()=>msg("restarting…"));
$("#reset").onclick=()=>confirm("Erase all settings (WiFi too)? The device comes back as a hotspot.")&&api("/api/reset","POST").then(()=>msg("reset, restarting…"));
// snake: arrow pad + keyboard; the mirror runs at 10 fps while playing
let playUntil=0,game=localStorage.game||"snake";
const GAMES={snake:"Arrows steer the snake.",blocks:"◀ ▶ move, ▲ turns the shape, ▼ drops it.",shooter:"◀ ▶ move the ship, ▲ rapid fire for 3 s, ▼ stops. It fires on its own."};
function pick(g){game=localStorage.game=g;$$("[data-game]").forEach(b=>b.classList.toggle("on",b.dataset.game==g));
 $("#gamehelp").textContent=GAMES[g]+" The first key takes the game over from the computer (the panel switches to it; the mirror above pauses so the device can spend its time on the game: watch the panel). After 15 s without a key the computer plays again.";$("#gscore").textContent=""}
Object.keys(GAMES).forEach(g=>{const b=document.createElement("button");b.textContent=g.toUpperCase();b.dataset.game=g;b.onclick=()=>pick(g);$("#gamebtns").append(b," ")});pick(game);
let lastKey=0;
function play(d){if(Date.now()>=playUntil)paused();playUntil=Date.now()+20000;api(`/api/game?game=${game}&dir=${d}`,"POST").then(r=>{$("#gscore").textContent=`SCORE ${r.score}\nHI ${r.best}`}).catch(()=>{})}
$$("[data-dir]").forEach(b=>b.addEventListener("pointerdown",e=>{e.preventDefault();play(b.dataset.dir)}));
const KEYS={ArrowUp:"up",ArrowDown:"down",ArrowLeft:"left",ArrowRight:"right",w:"up",s:"down",a:"left",d:"right",W:"up",S:"down",A:"left",D:"right"};
document.addEventListener("keydown",e=>{if(!$("#t-live").classList.contains("show")||/INPUT|SELECT|TEXTAREA/.test(document.activeElement.tagName))return;const d=KEYS[e.key];if(d){e.preventDefault();const now=Date.now();if(e.repeat&&(game=="snake"||now-lastKey<90))return;lastKey=now;play(d)}});
// notification test
$$("[data-ev]").forEach(b=>b.onclick=()=>api("/api/notify?event="+b.dataset.ev,"POST").then(()=>msg("notification shown")).catch(e=>msg("?NOTIFY ERROR "+e.message,1)));
$("#n_clear").onclick=()=>api("/api/notify?clear=1","POST");
// gif library
const kb=n=>(n/1024).toFixed(1)+" KB";
async function gifs(){try{const r=await api("/api/gifs");r.files.sort((a,b)=>a.name.localeCompare(b.name));
 $("#gifbudget").textContent=`${r.files.length} GIF(s), ${kb(r.budget_left)} left for more (the rest is kept free for updates).`;
 $("#giflist").innerHTML=r.files.map(f=>`<div class="gif${f.name==r.current?" on":""}"><img src="/api/gifs/file?name=${encodeURIComponent(f.name)}" alt=""><div class="n">${f.name}</div><div class="s">${kb(f.size)}</div><button data-play="${f.name}">PLAY</button><button data-del="${f.name}">DEL</button></div>`).join("")||'<p class="help">No GIFs yet.</p>';
 $$("[data-play]").forEach(b=>b.onclick=()=>api("/api/gifs/play?s=20&name="+b.dataset.play,"POST").then(()=>{msg("playing "+b.dataset.play);setTimeout(gifs,500)}));
 $$("[data-del]").forEach(b=>b.onclick=()=>confirm("Delete "+b.dataset.del+"?")&&api("/api/gifs/delete?name="+b.dataset.del,"POST").then(gifs));
}catch(e){$("#gifbudget").textContent="?LOAD ERROR "+e.message}}
async function upload(files){for(const f of files){
 const h=new Uint8Array(await f.slice(0,10).arrayBuffer());
 if(String.fromCharCode(...h.slice(0,4))!="GIF8"){msg("?NOT A GIF: "+f.name,1);continue}
 const w=h[6]|h[7]<<8,ht=h[8]|h[9]<<8;if(w>480||ht>480){msg(`?TOO BIG: ${f.name} is ${w}x${ht}, max 480x480`,1);continue}
 msg(`uploading ${f.name} (${w}x${ht}, ${kb(f.size)})…`);
 const fd=new FormData();fd.append("file",f,f.name);
 const r=await fetch("/api/gifs",{method:"POST",body:fd});const j=await r.json().catch(()=>({}));
 if(!r.ok){msg(`?UPLOAD ERROR ${f.name}: ${j.error||r.status}`,1);break}
 msg("uploaded "+j.name)}
 gifs()}
$("#gifin").onchange=e=>upload([...e.target.files]);
const dz=$("#drop");dz.ondragover=e=>{e.preventDefault();dz.classList.add("over")};dz.ondragleave=()=>dz.classList.remove("over");
dz.ondrop=e=>{e.preventDefault();dz.classList.remove("over");upload([...e.dataTransfer.files])};
$("#b-gifs").addEventListener("click",gifs);
// live panel
const ctx=$("#led").getContext("2d");
async function frame(){if(!$("#t-live").classList.contains("show"))return;try{const h=await api("/api/frame");ctx.fillStyle="#000";ctx.fillRect(0,0,320,320);
 for(let i=0;i<1024;i++){const r=parseInt(h.substr(i*6,2),16),g=parseInt(h.substr(i*6+2,2),16),b=parseInt(h.substr(i*6+4,2),16);if(!(r|g|b))continue;
  const x=(i%32)*10+5,y=(i>>5)*10+5;ctx.fillStyle=`rgb(${r},${g},${b})`;ctx.shadowColor=ctx.fillStyle;ctx.shadowBlur=6;ctx.beginPath();ctx.arc(x,y,4,0,7);ctx.fill()}}catch(e){}}
// While a game is played from here the mirror stops: every /api/frame costs the device time it needs for the game.
function paused(){ctx.fillStyle="#000";ctx.fillRect(0,0,320,320);ctx.shadowBlur=0;ctx.fillStyle=getComputedStyle(document.body).color;ctx.font="bold 22px ui-monospace,monospace";ctx.textAlign="center";ctx.fillText("PLAYING",160,150);ctx.font="14px ui-monospace,monospace";ctx.fillText("watch the panel",160,180)}
(async function loop(){if(Date.now()>=playUntil)await frame();setTimeout(loop,400)})();
async function state(){try{const s=await api("/api/state");
 $("#status").textContent=`${s.time||"--:--"} · ${s.wifi} ${s.ip} · HA ${s.ha} · PANEL ${s.panel_ok?"OK":"NO LINK"}`;
 $("#sys").innerHTML=[["Firmware",s.version],["Uptime",Math.floor(s.uptime/60)+" min"],["WiFi",s.wifi+" "+(s.rssi?s.rssi+" dBm":"")],["Address",s.ip+" / "+s.host+".local"],["Home Assistant",s.ha],["Panel",(s.panel_ok?"link ok":"no reply")+", "+s.frames+" frames"],["HA request",s.ha_ms+" ms"],["Free memory",s.heap+" bytes"],["Mode",s.safe_mode?"SAFE MODE (crash loop detected: only web + OTA run)":"normal"]].map(r=>`<tr><td>${r[0]}</td><td>${r[1]}</td></tr>`).join("");
 if(s.game&&s.game.playing)$("#gscore").textContent=`SCORE ${s.game.score}\nHI ${s.game.best}`;
 (s.rooms||[]).forEach((v,i)=>{const e=$("#xv"+i);if(e)e.textContent=v.filter(x=>x!="--").join(" ")||"--"});}catch(e){$("#status").textContent="?DEVICE NOT RESPONDING"}}
setInterval(state,3000);
(async()=>{try{cfg=await api("/api/config");fill();msg("")}catch(e){msg("?LOAD ERROR",1)}state();tab((location.hash||"#live").slice(1));if(location.hash=="#gifs")gifs()})();
</script></body></html>)HTML";
