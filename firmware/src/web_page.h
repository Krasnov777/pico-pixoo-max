// The configuration page, served from flash by web_server.cpp.
//
// One self-contained file (no external fonts, scripts or styles) so it also
// works over the setup hotspot without internet. Same CRT look as PET-PC:
// scanlines, phosphor glow, green/amber/white. Every tab is a column of
// cards; settings rows put the label on the left and the control on the
// right (stacked on phones). The LIVE tab mirrors the panel from /api/frame.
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
.screen{max-width:920px;margin:0 auto;padding:16px 16px 96px;animation:on .6s ease-out}
@keyframes on{0%{transform:scale(.55,.004);filter:brightness(5)}35%{transform:scale(1,.004);filter:brightness(3)}100%{transform:none;filter:none}}
/* header: title + status chips + phosphor */
header{display:flex;flex-wrap:wrap;gap:10px 16px;align-items:center;justify-content:space-between;border-bottom:1px dashed var(--line);padding-bottom:12px;margin-bottom:14px}
.title{font-size:20px;letter-spacing:.12em;font-weight:bold;white-space:nowrap}
.cur{display:inline-block;width:.6em;height:1.05em;background:var(--fg);vertical-align:-3px;margin-left:4px;animation:blink 1.1s steps(1) infinite}
@keyframes blink{50%{opacity:0}}
.chips{display:flex;flex-wrap:wrap;gap:6px;font-size:12px;flex:1;justify-content:flex-end}
.chip{border:1px solid var(--line);padding:1px 8px;color:var(--dim);white-space:nowrap}.chip b{color:var(--fg);font-weight:normal}
.chip.bad{background:var(--fg);border-color:var(--fg);color:var(--bg);text-shadow:none}.chip.bad b{color:var(--bg)}
.prefs{display:flex;gap:4px;align-items:center;font-size:11px;color:var(--dim)}.prefs button{padding:1px 6px;font-size:11px}
.banner{border:1px solid var(--fg);background:var(--fg);color:var(--bg);text-shadow:none;padding:8px 12px;margin-bottom:14px;display:none}
nav{display:grid;grid-template-columns:repeat(5,1fr);gap:6px;margin-bottom:16px}nav button{padding:9px 4px}
/* controls */
button,select,input{font:inherit;color:inherit}
button{background:transparent;color:var(--fg);border:1px solid var(--fg);border-radius:0;padding:6px 12px;cursor:pointer;text-transform:uppercase;letter-spacing:.05em;text-shadow:inherit}
button:hover:not(:disabled),button.on{background:var(--fg);color:var(--bg);text-shadow:none}
button:disabled{opacity:.35;cursor:not-allowed}
button.ghost{border-color:var(--dim);color:var(--dim)}
input[type=text],input[type=number],input[type=password],select{width:100%;background:var(--bg);color:var(--fg);border:1px solid var(--dim);border-radius:0;padding:7px 8px;outline:none}
input:focus,select:focus{border-color:var(--fg);box-shadow:0 0 6px var(--glow)}
input::placeholder{color:var(--dim);opacity:.7}
input[type=checkbox]{-webkit-appearance:none;appearance:none;width:18px;height:18px;margin:0;flex:none;border:1px solid var(--fg);background:var(--bg);cursor:pointer;display:grid;place-content:center}
input[type=checkbox]:checked{background:var(--fg);box-shadow:0 0 6px var(--glow)}
input[type=checkbox]:checked::after{content:"✓";color:var(--bg);font-size:13px;line-height:1;text-shadow:none}
input[type=range]{width:100%;accent-color:var(--fg)}
label.chk{display:flex;gap:10px;align-items:center;cursor:pointer}
.tab{display:none}.tab.show{display:block;animation:wipe .3s steps(12)}
@keyframes wipe{from{clip-path:inset(0 0 100% 0)}to{clip-path:inset(0 0 0 0)}}
/* cards and settings rows */
.card{border:1px solid var(--line);background:var(--panel);padding:14px 16px 2px;margin-bottom:14px;scroll-margin-top:12px}
.card h2{font-size:14px;margin:0 0 4px;letter-spacing:.12em}.card h2::before{content:"■ "}
.intro{color:var(--dim);font-size:13px;margin:0 0 14px}
.f{display:grid;grid-template-columns:180px minmax(0,1fr);gap:4px 16px;align-items:center;margin:0 0 12px}
.f>.help,.f>.full{grid-column:2}
.help{color:var(--dim);font-size:13px;margin:0}
.u{display:flex;align-items:center;gap:8px;max-width:190px}.u input{min-width:0}.u span{color:var(--dim);font-size:13px}
.pair{display:grid;grid-template-columns:minmax(0,1fr) 150px;gap:8px}.pair .u{max-width:none}
.trio{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:8px}.trio label{font-size:12px;color:var(--dim)}
.range{display:flex;gap:12px;align-items:center}.range output{min-width:5ch;text-align:right}
.acts{display:flex;flex-wrap:wrap;gap:8px;align-items:center}
.sep{border:0;border-top:1px dashed var(--line);margin:4px 0 14px}
/* LIVE */
.live{display:grid;grid-template-columns:minmax(0,1fr) 300px;gap:14px;align-items:start}
.mon{padding:16px;border:1px solid var(--line);border-radius:14px;background:#000;box-shadow:inset 0 0 24px rgba(0,0,0,.9),0 0 18px var(--glow);max-width:520px;width:100%;margin:0 auto}
canvas{width:100%;aspect-ratio:1;display:block;image-rendering:pixelated}
.grid2{display:grid;grid-template-columns:1fr 1fr;gap:6px;margin-bottom:12px}
.now{font-size:13px;color:var(--dim);margin:0 0 12px}.now b{color:var(--fg);font-weight:normal}
/* GAMES */
.seg{display:grid;grid-template-columns:repeat(4,1fr);gap:6px;margin-bottom:12px}
.play{display:flex;gap:28px;justify-content:center;align-items:center;flex-wrap:wrap;margin:6px 0 16px}
.pad{display:grid;grid-template-columns:repeat(3,68px);grid-auto-rows:58px;gap:6px;touch-action:manipulation;user-select:none;-webkit-user-select:none}
.pad button{font-size:22px;padding:0}
.score{border:1px solid var(--line);background:#000;padding:10px 18px;min-width:150px;text-align:center}
.score .lbl{font-size:11px;color:var(--dim);letter-spacing:.1em}.score .big{font-size:28px;letter-spacing:.08em;line-height:1.2}
.score .who{font-size:12px;margin-top:6px;color:var(--dim)}
/* DISPLAY: rotation table */
.rot{display:grid;grid-template-columns:minmax(0,1fr) 150px;gap:10px;align-items:center;padding:6px 0;border-top:1px dashed var(--line)}
.rot.hd{border-top:0;padding-top:0;font-size:12px;color:var(--dim)}
/* GIFS */
.meter{height:8px;border:1px solid var(--dim);margin:2px 0 6px}.meter i{display:block;height:100%;width:0;background:var(--fg);box-shadow:0 0 6px var(--glow)}
.drop{display:block;border:2px dashed var(--dim);padding:18px;text-align:center;margin:0 0 14px;cursor:pointer}
.drop.over{border-color:var(--fg);box-shadow:0 0 10px var(--glow)}
.gifs{display:grid;grid-template-columns:repeat(auto-fill,minmax(124px,1fr));gap:10px;margin-bottom:14px}
.gif{border:1px solid var(--line);background:var(--bg);padding:8px;text-align:center}
.gif img{width:96px;height:96px;image-rendering:pixelated;background:#000;display:block;margin:0 auto 6px}
.gif .n{font-size:13px;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}.gif .s{font-size:11px;color:var(--dim)}
.gif button{padding:2px 8px;font-size:12px;margin:4px 2px 0}
.gif.on{border-color:var(--fg);box-shadow:0 0 8px var(--glow)}
/* SYSTEM */
.jump{display:flex;flex-wrap:wrap;gap:6px;margin-bottom:14px}.jump button{font-size:12px;padding:3px 9px;border-color:var(--dim)}
.kv{display:grid;grid-template-columns:repeat(auto-fill,minmax(260px,1fr));gap:0 20px;margin-bottom:12px}
.kv div{display:flex;justify-content:space-between;gap:10px;border-bottom:1px dashed var(--line);padding:4px 0;font-size:14px}.kv span{color:var(--dim)}.kv b{font-weight:normal;text-align:right;word-break:break-word}
.ex{display:grid;grid-template-columns:76px minmax(0,1fr) minmax(0,1fr) 100px;gap:6px;align-items:center;margin-bottom:6px}
.ex.hd{font-size:12px;color:var(--dim);margin-bottom:2px}
.ex .v{font-size:13px;color:var(--dim);overflow:hidden;text-overflow:ellipsis;white-space:nowrap;text-align:right}
/* save bar */
.bar{position:fixed;left:0;right:0;bottom:0;z-index:30;background:var(--bg);border-top:1px solid var(--dim);padding:10px 16px}
.bar .in{max-width:920px;margin:0 auto;display:flex;gap:10px;align-items:center}
#msg{flex:1;color:var(--dim);font-size:13px;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}#msg.dirty{color:var(--fg)}
#msg.bad{color:var(--bg);background:var(--fg);padding:1px 6px;text-shadow:none;flex:0 1 auto;margin-right:auto}
@media (max-width:760px){.live{grid-template-columns:1fr}}
@media (max-width:620px){
 .f{grid-template-columns:1fr}.f>.help,.f>.full{grid-column:1}.f>.sp{display:none}
 nav button{font-size:12px;padding:8px 2px;letter-spacing:0}
 .chips{justify-content:flex-start}
 .ex{grid-template-columns:76px minmax(0,1fr);grid-template-areas:"l v" "t t" "h h";padding-bottom:8px;border-bottom:1px dashed var(--line)}
 .ex.hd{display:none}.ex .l{grid-area:l}.ex .t{grid-area:t}.ex .h{grid-area:h}.ex .v{grid-area:v}
 .pair{grid-template-columns:minmax(0,1fr) 110px}
}
@media (prefers-reduced-motion:reduce){*{animation:none!important}}
</style></head>
<body><div class="screen">
<header>
 <div class="title">PIXOO-MAX<span class="cur"></span></div>
 <div class="chips" id="chips"><span class="chip">LOADING…</span></div>
 <div class="prefs">PAGE <button data-ph="green">GRN</button><button data-ph="amber">AMB</button><button data-ph="white">WHT</button></div>
</header>
<div class="banner" id="safe">SAFE MODE: the device restarted several times in a row, so only Wi-Fi, this page and OTA updates run. Wait 2 minutes, then restart it from SYSTEM → DEVICE.</div>
<nav id="tabs"></nav>
<main>

<section class="tab" id="t-live">
 <div class="live">
  <div class="mon"><canvas id="led" width="320" height="320"></canvas></div>
  <div>
   <div class="card">
    <h2>SHOW NOW</h2>
    <p class="intro">Jumps to a screen and keeps it for its time (DISPLAY → ROTATION), then the rotation goes on.</p>
    <div class="grid2" id="scrbtns"></div>
    <p class="now" id="nowline">NOW: <b>--</b></p>
   </div>
  </div>
 </div>
</section>

<section class="tab" id="t-games">
 <div class="card">
  <h2>PICK A GAME</h2>
  <p class="intro">The panel plays all four on its own. Press any arrow to take over; after 15 s without a key the computer plays again.</p>
  <div class="seg" id="gamebtns"></div>
  <p class="now" id="gamehelp"></p>
  <div class="play">
   <div class="pad"><span></span><button data-dir="up">▲</button><span></span><button data-dir="left">◀</button><span></span><button data-dir="right">▶</button><span></span><button data-dir="down">▼</button><span></span></div>
   <div class="score"><div class="lbl">SCORE</div><div class="big" id="gs">--</div><div class="lbl">HI</div><div class="big" id="ghi">--</div><div class="who" id="gwho">COMPUTER PLAYS</div></div>
  </div>
  <p class="intro">Keyboard: arrows or WASD while this tab is open. There is no panel mirror here on purpose: the device spends its time on the game, so watch the panel itself.</p>
 </div>
</section>

<section class="tab" id="t-display">
 <div class="card">
  <h2>BRIGHTNESS</h2>
  <div class="f"><label>Brightness</label><div class="range"><input type="range" min="0" max="30" data-k="display.bright" id="br_live"><output id="brv">--</output></div>
   <p class="help">Applied while you drag; Save keeps it. 0 is the dimmest step, 30 the brightest.</p></div>
  <div class="f"><label>Night window</label><div class="trio">
    <div><label>From hour</label><input type="number" min="0" max="23" data-k="display.night_from" data-n></div>
    <div><label>To hour</label><input type="number" min="0" max="23" data-k="display.night_to" data-n></div>
    <div><label>Brightness</label><input type="number" min="0" max="30" data-k="display.night_bright" data-n></div></div>
   <p class="help">Between these hours the panel uses the night brightness (0 = off). The same hour twice = no night window. Notifications still light it up.</p></div>
 </div>
 <div class="card">
  <h2>LOOK</h2>
  <div class="f"><label>Theme</label><select data-k="display.theme" data-n><option value="0">Green phosphor</option><option value="1">Amber phosphor</option><option value="2">White phosphor</option><option value="3">Full colour</option><option value="4">Custom colour</option></select>
   <p class="help">Phosphor themes tint everything in one colour, like an old monitor. Full colour shows the icons in their own colours. Custom colour tints the clock, climate and game screens in a colour you pick; GIFs keep theirs.</p></div>
  <div class="f" id="colrow"><label>Colour</label><div class="acts"><input type="color" data-k="display.color" id="tintc" style="width:64px;height:36px;padding:2px;background:var(--bg);border:1px solid var(--dim)"><span class="help" id="tinthex"></span></div>
   <p class="help">Shown on the panel as you pick (saved right away). Bright, saturated colours work best.</p></div>
  <div class="f"><span class="sp"></span><label class="chk"><input type="checkbox" data-k="display.scanlines">Scanlines (every other LED row dimmer, CRT feel)</label></div>
  <div class="f"><span class="sp"></span><label class="chk"><input type="checkbox" data-k="display.secbar">Seconds bar on the clock</label></div>
  <div class="f"><span class="sp"></span><label class="chk"><input type="checkbox" data-k="time.h24">24-hour clock</label></div>
 </div>
 <div class="card">
  <h2>ROTATION</h2>
  <p class="intro">Which screens take turns, and how long each stays up. CLIMATE splits its time over its pages (outside + rooms); GIFS changes GIF every “seconds per GIF” (GIFS tab).</p>
  <div class="rot hd"><span>SCREEN</span><span>SECONDS</span></div>
  <div id="scrrot"></div>
  <p class="now" id="cycle" style="margin-top:8px"></p>
 </div>
</section>

<section class="tab" id="t-gifs">
 <div class="card">
  <h2>PLAYBACK</h2>
  <div class="f"><label>Seconds per GIF</label><div class="u"><input type="number" min="3" max="300" data-k="display.gif_s" data-n><span>s</span></div></div>
  <div class="f"><span class="sp"></span><label class="chk"><input type="checkbox" data-k="display.gif_tint">Tint GIFs with the phosphor colour</label></div>
  <p class="intro">From Home Assistant, <code>POST /api/gifs/play?name=NAME&amp;s=10</code> shows one GIF right now (a <code>rest_command</code> with the web login).</p>
 </div>
 <div class="card">
  <h2>LIBRARY</h2>
  <p class="intro">32×32 pixel art looks best; any GIF up to 480×480 is scaled down (Divoom 320×320 exports work).</p>
  <div class="meter"><i id="gifmeter"></i></div>
  <p class="help" id="gifbudget" style="margin-bottom:12px"></p>
  <label class="drop" id="drop">DROP GIFS HERE OR CLICK TO PICK<input type="file" id="gifin" accept="image/gif" multiple hidden></label>
  <div class="gifs" id="giflist"></div>
 </div>
</section>

<section class="tab" id="t-sys">
 <div class="jump" id="jump"></div>
 <div class="card" id="c-status">
  <h2>STATUS</h2>
  <div class="kv" id="sys"></div>
 </div>
 <div class="card" id="c-ha">
  <h2>HOME ASSISTANT</h2>
  <p class="intro">Token: in Home Assistant, your profile → Security → Long-lived access tokens → Create token. A non-admin user just for devices is a good idea.</p>
  <div class="f"><label>URL</label><input type="text" data-k="ha.url" placeholder="http://homeassistant.local:8123"><p class="help">With the port. https works too.</p></div>
  <div class="f"><label>Token</label><input type="password" data-k="ha.token" id="tok" autocomplete="off"><p class="help" id="tokhelp"></p></div>
  <div class="f"><span class="sp"></span><div class="acts"><button id="hatest">Test connection</button><span class="help" id="hares"></span></div></div>
  <hr class="sep">
  <div class="f"><label>Weather</label><input type="text" data-k="ha.weather" placeholder="weather.forecast_home"><p class="help">Condition (icon on the clock), temperature, humidity.</p></div>
  <div class="f"><label>Outside temperature</label><input type="text" data-k="ha.temp" placeholder="sensor.outside_temperature"><p class="help" id="ov0">Empty = from the weather entity.</p></div>
  <div class="f"><label>Outside humidity</label><input type="text" data-k="ha.hum" placeholder="sensor.outside_humidity"><p class="help" id="ov1">Empty = from the weather entity.</p></div>
  <div class="f"><label>Refresh every</label><div class="u"><input type="number" min="10" max="3600" data-k="ha.poll_s" data-n><span>s</span></div><p class="help">One full round of the weather and room sensors.</p></div>
 </div>
 <div class="card" id="c-rooms">
  <h2>CLIMATE ROOMS</h2>
  <p class="intro">Up to four rooms, one page each after OUTSIDE. The label is up to 4 characters (the panel is 32 pixels wide); humidity is optional.</p>
  <div class="ex hd"><span>LABEL</span><span>TEMPERATURE</span><span>HUMIDITY</span><span style="text-align:right">NOW</span></div>
  <div id="rooms"></div>
  <div style="height:10px"></div>
 </div>
 <div class="card" id="c-notify">
  <h2>NOTIFICATIONS</h2>
  <p class="intro">Two binary sensors, checked every 2–3 seconds. The panel lights up (at least half brightness, also at night) with an animation, for the seconds set here.</p>
  <div class="f"><label>Doorbell</label><div class="pair"><input type="text" data-k="notify.bell" placeholder="binary_sensor.doorbell_visitor"><div class="u"><input type="number" min="3" max="120" data-k="notify.bell_s" data-n><span>s</span></div></div><p class="help">Rings when it turns on.</p></div>
  <div class="f"><label>Door</label><div class="pair"><input type="text" data-k="notify.door" placeholder="binary_sensor.front_door"><div class="u"><input type="number" min="2" max="120" data-k="notify.door_s" data-n><span>s</span></div></div><p class="help">On = open.</p></div>
  <div class="f"><span class="sp"></span><label class="chk"><input type="checkbox" data-k="notify.closed">Also show when the door closes</label></div>
 </div>
 <div class="card" id="c-time">
  <h2>TIME</h2>
  <div class="f"><label>Time zone</label><select id="tzsel"></select></div>
  <div class="f"><label>TZ string</label><input type="text" data-k="time.tz" id="tz"><p class="help">A POSIX TZ string; pick from the list above or type your own.</p></div>
  <div class="f"><label>Time server</label><input type="text" data-k="time.ntp"></div>
 </div>
 <div class="card" id="c-wifi">
  <h2>WI-FI</h2>
  <div class="f"><label>Network (2.4 GHz)</label><input type="text" data-k="wifi.ssid"></div>
  <div class="f"><label>Password</label><input type="password" data-k="wifi.pass" id="wpass" autocomplete="off"><p class="help" id="wpasshelp"></p></div>
  <div class="f"><label>Device name</label><input type="text" data-k="wifi.host"><p class="help">Sent to the router as the DHCP host name. Open this page by IP (.local names don't cross VLANs).</p></div>
 </div>
 <div class="card" id="c-device">
  <h2>DEVICE</h2>
  <div class="f"><label>Restart</label><div class="acts"><button id="restart">Restart</button><span class="help">Settings and GIFs stay.</span></div></div>
  <div class="f"><label>Factory reset</label><div class="acts"><button id="reset" class="ghost">Erase everything</button><span class="help">Settings and Wi-Fi are erased; the device comes back as a hotspot.</span></div></div>
 </div>
</section>
</main></div>
<div class="bar"><div class="in"><span id="msg"></span><button id="undo" class="ghost" disabled>Discard</button><button id="save" disabled>Save</button></div></div>

<script>
const $=s=>document.querySelector(s),$$=s=>[...document.querySelectorAll(s)];
const TABS=[["live","LIVE"],["games","GAMES"],["display","DISPLAY"],["gifs","GIFS"],["sys","SYSTEM"]];
const SCREENS=["CLOCK","CLIMATE","GIFS","SNAKE","BLOCKS","SHOOTER","MAZE"];
const JUMP=[["status","STATUS"],["ha","HOME ASSISTANT"],["rooms","ROOMS"],["notify","NOTIFICATIONS"],["time","TIME"],["wifi","WI-FI"],["device","DEVICE"]];
const TZ=[["Amsterdam / Berlin / Paris","CET-1CEST,M3.5.0,M10.5.0/3"],["London / Lisbon","GMT0BST,M3.5.0/1,M10.5.0"],["Helsinki / Kyiv","EET-2EEST,M3.5.0/3,M10.5.0/4"],["Moscow","MSK-3"],["New York","EST5EDT,M3.10.0,M11.1.0"],["Chicago","CST6CDT,M3.10.0,M11.1.0"],["Los Angeles","PST8PDT,M3.10.0,M11.1.0"],["Tokyo","JST-9"],["UTC","UTC0"]];
let cfg=null,dirty=false;
const get=(o,p)=>p.split(".").reduce((a,k)=>a==null?a:a[k],o);
const set=(o,p,v)=>{const ks=p.split(".");let a=o;ks.slice(0,-1).forEach(k=>a=a[k]=a[k]||{});a[ks.at(-1)]=v};
const esc=s=>String(s??"").replace(/[&<>"]/g,c=>({"&":"&amp;","<":"&lt;",">":"&gt;",'"':"&quot;"}[c]));
function msg(t,bad){const m=$("#msg");m.textContent=t;m.className=bad?"bad":dirty?"dirty":""}
// tabs (old #ha/#time/#net links land on SYSTEM)
TABS.forEach(([id,name])=>{const b=document.createElement("button");b.textContent=name;b.onclick=()=>tab(id);b.id="b-"+id;$("#tabs").append(b)});
function tab(id){if(!TABS.some(t=>t[0]==id))id=["ha","time","net"].includes(id)?"sys":"live";
 $$(".tab").forEach(t=>t.classList.toggle("show",t.id=="t-"+id));$$("nav button").forEach(b=>b.classList.toggle("on",b.id=="b-"+id));history.replaceState(null,"","#"+id);if(id=="gifs")gifs()}
JUMP.forEach(([id,name])=>{const b=document.createElement("button");b.textContent=name;b.onclick=()=>$("#c-"+id).scrollIntoView({behavior:"smooth"});$("#jump").append(b)});
// page phosphor (this browser only)
function ph(p){document.documentElement.dataset.ph=p;localStorage.ph=p;$$("[data-ph]").forEach(b=>b.classList.toggle("on",b.dataset.ph==p))}
$$("[data-ph]").forEach(b=>b.onclick=()=>ph(b.dataset.ph));ph(localStorage.ph||"green");
// screen buttons (LIVE) + rotation rows (DISPLAY)
SCREENS.forEach((s,i)=>{const b=document.createElement("button");b.textContent=s;b.dataset.scr=i;b.onclick=()=>api("/api/screen?n="+i,"POST").then(()=>{msg("showing "+s);setTimeout(state,300)});$("#scrbtns").append(b);
 const d=document.createElement("div");d.className="rot";d.innerHTML=`<label class="chk"><input type="checkbox" data-k="display.rotation.${i}.on">${s}</label><div class="u"><input type="number" min="5" max="3600" data-k="display.rotation.${i}.s" data-n><span>s</span></div>`;$("#scrrot").append(d)});
for(let i=0;i<4;i++){const d=document.createElement("div");d.className="ex";d.innerHTML=`<input class="l" type="text" maxlength="4" data-k="ha.rooms.${i}.label" placeholder="LIV"><input class="t" type="text" data-k="ha.rooms.${i}.temp" placeholder="sensor.living_temperature"><input class="h" type="text" data-k="ha.rooms.${i}.hum" placeholder="sensor.living_humidity"><span class="v" id="xv${i}">--</span>`;$("#rooms").append(d)}
TZ.forEach(([n,v])=>$("#tzsel").append(new Option(n,v)));$("#tzsel").append(new Option("Custom…",""));
$("#tzsel").onchange=e=>{if(e.target.value){$("#tz").value=e.target.value;change()}};
$("#tz").addEventListener("input",()=>{const m=TZ.find(t=>t[1]==$("#tz").value);$("#tzsel").value=m?m[1]:""});
async function api(u,m,b){const r=await fetch(u,{method:m||"GET",headers:b?{"Content-Type":"application/json"}:{},body:b?JSON.stringify(b):undefined});if(!r.ok)throw new Error("HTTP "+r.status);return r.headers.get("content-type")?.includes("json")?r.json():r.text()}
function fill(){
 $$("[data-k]").forEach(el=>{let v=get(cfg,el.dataset.k);if(el.type=="checkbox")el.checked=!!v;else el.value=v??""});
 $("#tokhelp").textContent=cfg.ha.token_set?"A token is saved. Leave empty to keep it.":"No token saved yet.";
 $("#wpasshelp").textContent=cfg.wifi.pass_set?"A password is saved. Leave empty to keep it.":"";
 const m=TZ.find(t=>t[1]==cfg.time.tz);$("#tzsel").value=m?m[1]:"";colrow();brv();cycle();
}
function collect(){const o={};$$("[data-k]").forEach(el=>{let v=el.type=="checkbox"?el.checked:el.value;if(el.dataset.n!==undefined||el.type=="range"||el.type=="number")v=+v;set(o,el.dataset.k,v)});
 o.ha.rooms=[0,1,2,3].map(i=>o.ha.rooms[i]);o.display.rotation=SCREENS.map((_,i)=>o.display.rotation[i]);return o}
function clean(){dirty=false;$("#save").disabled=$("#undo").disabled=true}
function change(){dirty=true;$("#save").disabled=$("#undo").disabled=false;msg("unsaved changes")}
$$("[data-k]").forEach(el=>el.addEventListener("input",change));
addEventListener("beforeunload",e=>{if(dirty){e.preventDefault();e.returnValue=""}});
// brightness: live on the panel, number next to the slider
function brv(){$("#brv").textContent=$("#br_live").value+"/30"}
$("#br_live").addEventListener("input",e=>{brv();api("/api/brightness?v="+e.target.value,"POST").catch(()=>{})});
// rotation: total cycle length
function cycle(){let t=0,n=0;SCREENS.forEach((_,i)=>{if($(`[data-k="display.rotation.${i}.on"]`).checked){t+=+$(`[data-k="display.rotation.${i}.s"]`).value||0;n++}});
 $("#cycle").innerHTML=n?`FULL CYCLE: <b>${n} screen(s), ${Math.floor(t/60)}:${String(t%60).padStart(2,"0")}</b>`:"<b>No screen selected: the clock stays up.</b>"}
$("#scrrot").addEventListener("input",cycle);
// custom colour: picker only for that theme, previewed live on the panel
const themeSel=$('[data-k="display.theme"]');
function colrow(){$("#colrow").style.display=themeSel.value=="4"?"":"none";$("#tinthex").textContent=$("#tintc").value.toUpperCase()}
themeSel.addEventListener("input",colrow);
let tintT=0;$("#tintc").addEventListener("input",e=>{colrow();clearTimeout(tintT);tintT=setTimeout(()=>api("/api/config","POST",{display:{theme:4,color:e.target.value}}).then(r=>{cfg.display=r.config.display}).catch(()=>{}),250)});
$("#save").onclick=async()=>{const p=collect();if(cfg.wifi.ssid!=p.wifi.ssid||p.wifi.pass){if(!confirm("Changing Wi-Fi restarts the device and it joins the new network. Continue?"))return}
 try{const r=await api("/api/config","POST",p);cfg=r.config;fill();clean();msg(r.restart?"saved, restarting…":"saved")}catch(e){msg("?SAVE ERROR "+e.message,1)}};
$("#undo").onclick=()=>{fill();clean();api("/api/brightness?v="+cfg.display.bright,"POST").catch(()=>{});msg("changes discarded")};
$("#hatest").onclick=async()=>{$("#hares").textContent="testing…";try{const p=collect();await api("/api/config","POST",{ha:p.ha});const r=await api("/api/ha/test","POST");$("#hares").textContent=r.code==200?"OK, token accepted":"failed: "+(r.code==401?"token rejected":r.code<0?"unreachable":"HTTP "+r.code)}catch(e){$("#hares").textContent="error "+e.message}};
$("#restart").onclick=()=>confirm("Restart now?")&&api("/api/restart","POST").then(()=>msg("restarting…"));
$("#reset").onclick=()=>confirm("Erase all settings (Wi-Fi too)? The device comes back as a hotspot.")&&api("/api/reset","POST").then(()=>msg("reset, restarting…"));
// games: picker, arrow pad, keyboard
let game=localStorage.game||"snake";
const GAMES={snake:"Arrows steer the snake.",blocks:"◀ ▶ move, ▲ turns the shape, ▼ drops it.",shooter:"◀ ▶ move the ship, ▲ rapid fire for 3 s, ▼ stops. It fires on its own.",maze:"▲ steps forward, ◀ ▶ turn, ▼ turns around. Grab the gold, find the green door before the bar runs out."};
function score(r,me){$("#gs").textContent=r.score??"--";$("#ghi").textContent=r.best??"--";$("#gwho").textContent=me?"YOU PLAY":"COMPUTER PLAYS"}
function pick(g){if(!GAMES[g])g="snake";game=localStorage.game=g;$$("[data-game]").forEach(b=>b.classList.toggle("on",b.dataset.game==g));$("#gamehelp").textContent=GAMES[g];score({},false)}
Object.keys(GAMES).forEach(g=>{const b=document.createElement("button");b.textContent=g.toUpperCase();b.dataset.game=g;b.onclick=()=>pick(g);$("#gamebtns").append(b)});pick(game);
let lastKey=0;
function play(d){api(`/api/game?game=${game}&dir=${d}`,"POST").then(r=>score(r,true)).catch(()=>{})}
$$("[data-dir]").forEach(b=>b.addEventListener("pointerdown",e=>{e.preventDefault();play(b.dataset.dir)}));
const KEYS={ArrowUp:"up",ArrowDown:"down",ArrowLeft:"left",ArrowRight:"right",w:"up",s:"down",a:"left",d:"right",W:"up",S:"down",A:"left",D:"right"};
document.addEventListener("keydown",e=>{if(!$("#t-games").classList.contains("show")||/INPUT|SELECT|TEXTAREA/.test(document.activeElement.tagName))return;const d=KEYS[e.key];if(d){e.preventDefault();const now=Date.now();if(e.repeat&&(game=="snake"||now-lastKey<90))return;lastKey=now;play(d)}});
// gif library
const kb=n=>(n/1024).toFixed(1)+" KB";
async function gifs(){try{const r=await api("/api/gifs");r.files.sort((a,b)=>a.name.localeCompare(b.name));
 const used=r.files.reduce((a,f)=>a+f.size,0);$("#gifmeter").style.width=(used+r.budget_left?100*used/(used+r.budget_left):0)+"%";
 $("#gifbudget").textContent=`${r.files.length} GIF(s), ${kb(used)} used, ${kb(r.budget_left)} free (the rest of the flash is kept for updates).`;
 $("#giflist").innerHTML=r.files.map(f=>`<div class="gif${f.name==r.current?" on":""}"><img src="/api/gifs/file?name=${encodeURIComponent(f.name)}" alt="" loading="lazy"><div class="n" title="${esc(f.name)}">${esc(f.name)}</div><div class="s">${kb(f.size)}</div><button data-play="${esc(f.name)}">PLAY</button><button data-del="${esc(f.name)}" class="ghost">DEL</button></div>`).join("")||'<p class="help">No GIFs yet.</p>';
 $$("[data-play]").forEach(b=>b.onclick=()=>api("/api/gifs/play?s=20&name="+encodeURIComponent(b.dataset.play),"POST").then(()=>{msg("playing "+b.dataset.play);setTimeout(gifs,500)}));
 $$("[data-del]").forEach(b=>b.onclick=()=>confirm("Delete "+b.dataset.del+"?")&&api("/api/gifs/delete?name="+encodeURIComponent(b.dataset.del),"POST").then(gifs));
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
// live panel mirror
const ctx=$("#led").getContext("2d");
async function frame(){if(!$("#t-live").classList.contains("show"))return;try{const h=await api("/api/frame");ctx.fillStyle="#000";ctx.fillRect(0,0,320,320);
 for(let i=0;i<1024;i++){const r=parseInt(h.substr(i*6,2),16),g=parseInt(h.substr(i*6+2,2),16),b=parseInt(h.substr(i*6+4,2),16);if(!(r|g|b))continue;
  const x=(i%32)*10+5,y=(i>>5)*10+5;ctx.fillStyle=`rgb(${r},${g},${b})`;ctx.shadowColor=ctx.fillStyle;ctx.shadowBlur=6;ctx.beginPath();ctx.arc(x,y,4,0,7);ctx.fill()}}catch(e){}}
(async function loop(){await frame();setTimeout(loop,400)})();
// device state: header chips, LIVE "now", SYSTEM status, room values
const chip=(k,v,bad)=>`<span class="chip${bad?" bad":""}">${k} <b>${esc(v)}</b></span>`;
async function state(){try{const s=await api("/api/state");
 const haok=/^ok/i.test(s.ha);
 $("#chips").innerHTML=chip("",s.time||"--:--")+chip("WIFI",s.wifi=="hotspot"?"HOTSPOT":(s.rssi?s.rssi+" dBm":"--"),s.wifi=="hotspot")+chip("HA",haok?"OK":s.ha,!haok)+chip("PANEL",s.panel_ok?"OK":"NO LINK",!s.panel_ok);
 $("#safe").style.display=s.safe_mode?"block":"none";
 const cur=SCREENS[s.screen]??"--";$$("[data-scr]").forEach(b=>b.classList.toggle("on",+b.dataset.scr===s.screen));
 $("#nowline").innerHTML="NOW: <b>"+(s.streaming?"STREAM (from tools/stream.py)":s.game&&s.game.playing?s.game.playing.toUpperCase()+", PLAYED FROM THIS PAGE":cur)+"</b>";
 $("#sys").innerHTML=[["Firmware",s.version],["Uptime",Math.floor(s.uptime/3600)+" h "+Math.floor(s.uptime/60)%60+" min"],["Wi-Fi",s.wifi+(s.rssi?" · "+s.rssi+" dBm":"")],["Address",s.ip],["Name",s.host],["Home Assistant",s.ha+(s.ha_ms?" · "+s.ha_ms+" ms":"")],["Panel",(s.panel_ok?"link ok":"no reply")+" · "+s.frames+" frames"],["Free memory",Math.round(s.heap/1024)+" KB"],["Mode",s.safe_mode?"SAFE MODE":"normal"]].map(r=>`<div><span>${r[0]}</span><b>${esc(r[1])}</b></div>`).join("");
 if(s.game&&s.game.playing)score(s.game,true);
 if(s.out){$("#ov0").textContent="Now: "+s.out[0]+". Empty = from the weather entity.";$("#ov1").textContent="Now: "+s.out[1]+". Empty = from the weather entity."}
 (s.rooms||[]).forEach((v,i)=>{const e=$("#xv"+i);if(e)e.textContent=v.filter(x=>x!="--").join(" ")||"--"});
}catch(e){$("#chips").innerHTML=chip("","DEVICE NOT RESPONDING",1)}}
setInterval(state,3000);
(async()=>{try{cfg=await api("/api/config");fill();msg("")}catch(e){msg("?LOAD ERROR",1)}state();tab((location.hash||"#live").slice(1))})();
</script></body></html>)HTML";
