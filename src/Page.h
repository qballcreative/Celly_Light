// Celly Light - QBall Creative - MIT licence
// The phone control page. Everything runs in the browser; it talks to /api/*.
#pragma once
#include <Arduino.h>

const char PAGE_HTML[] PROGMEM = R"CELLY(<!DOCTYPE html>
<html lang="en"><head>
<meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="apple-mobile-web-app-capable" content="yes"><meta name="theme-color" content="#0d1117">
<title>Celly Light</title>
<style>
:root{--bg:#0d1117;--card:#161b22;--line:#30363d;--text:#e6edf3;--muted:#8b949e;--red:#e5383b;--green:#2ea043}
*{box-sizing:border-box}body{margin:0;font-family:system-ui,-apple-system,sans-serif;background:var(--bg);color:var(--text)}
header{display:flex;justify-content:space-between;align-items:center;padding:14px 16px;position:sticky;top:0;background:var(--bg);z-index:2}
h1{font-size:1.2rem;margin:0}.pill{font-size:.75rem;font-weight:700;padding:4px 10px;border-radius:12px;background:var(--line)}
.pill.on{background:var(--green)}nav{display:flex;overflow-x:auto;gap:6px;padding:0 12px 10px;position:sticky;top:52px;background:var(--bg);z-index:2}
nav button{flex:none;background:var(--card);border:1px solid var(--line);color:var(--muted);padding:8px 14px;border-radius:18px;font-size:.85rem}
nav button.active{color:var(--text);border-color:var(--red)}main{padding:0 12px 40px;max-width:560px;margin:auto}
section{display:none}section.active{display:block}.card{background:var(--card);border:1px solid var(--line);border-radius:12px;padding:14px;margin-bottom:12px}
h2{font-size:1rem;margin:0 0 10px}label{display:block;font-size:.85rem;color:var(--muted);margin:10px 0 4px}
input,select{width:100%;padding:10px;border-radius:8px;border:1px solid var(--line);background:#0d1117;color:var(--text);font-size:1rem}
input[type=checkbox]{width:auto;transform:scale(1.3);margin-right:8px}input[type=color]{height:44px;padding:2px}input[type=range]{padding:0}
.check{display:flex;align-items:center;color:var(--text);font-size:.95rem;margin:12px 0}
button.act{width:100%;padding:14px;border:none;border-radius:10px;font-size:1rem;font-weight:700;background:var(--line);color:var(--text);margin-top:8px}
button.act.primary{background:var(--red)}button.act.go{background:var(--green)}.row{display:flex;gap:8px}.row>*{flex:1}
.muted{color:var(--muted);font-size:.85rem}.big{font-size:1.6rem;font-weight:800;text-align:center;margin:6px 0}
.chips{display:flex;flex-wrap:wrap;gap:6px}.chip{display:flex;align-items:center;gap:6px;padding:6px 6px 6px 12px;border-radius:16px;border:2px solid var(--line);font-weight:700;font-size:.85rem}
.chip.active{border-color:var(--green)}.chip span.x{opacity:.6;padding:0 6px;cursor:pointer}.val{float:right;color:var(--text)}
.list div{display:flex;justify-content:space-between;align-items:center;padding:8px 10px;border:1px solid var(--line);border-radius:8px;margin-top:6px;font-size:.85rem}
#msg{text-align:center;min-height:18px;margin-top:8px}
#pick{position:fixed;inset:0;background:#000a;display:none;align-items:center;justify-content:center;padding:16px;z-index:9}#pick .card{width:100%;max-width:440px}
</style></head><body>
<header><h1 id="devName">🚨 Celly Light</h1><span id="statusPill" class="pill">…</span></header>
<nav id="tabs"></nav>
<main>
<section id="t-now">
 <div class="card"><h2 id="gameTitle">Next game</h2><div class="big" id="gameScore">–</div><div class="muted" id="gameInfo" style="text-align:center"></div>
  <button class="act go" id="btnOn">🚨 Turn On for This Game</button><button class="act" id="btnOff">⏹ Turn Off</button>
  <button class="act" id="btnSync" onclick="post('/api/game?sync=1')">📺 Goal on my TV</button>
  <button class="act go" id="btnGoal" onclick="post('/api/game?goal=1')">🚨 GOAL!</button>
  <div id="msg" class="muted"></div><div id="updNote" class="muted" style="text-align:center;display:none;margin-top:6px;cursor:pointer;text-decoration:underline" onclick="tab('device')"></div></div>
 <div class="card" id="xCard" style="display:none"><h2>👀 Also watching</h2><div id="xList"></div>
  <p class="muted">Goals in these games alert right away, with no broadcast delay. Phone alerts go to your ntfy topic (Alerts tab). Tap a game below to add one (up to <span id="xMax">3</span>).</p></div>
 <div class="card"><h2>★ Your teams today</h2><div id="favToday" class="muted">Loading…</div></div>
 <div class="card"><h2>Other games today</h2><div id="otherToday" class="muted">Loading…</div>
  <p class="muted">Tap any game to turn Celly Light on for it and pick who you're cheering for. Already watching one? Add others under "Also watching" to hear about their goals too.</p></div>
</section>

<div id="pick" onclick="if(event.target===this)closePick()"><div class="card"><h2 id="pickQ" style="text-align:center">Who are you cheering for?</h2>
 <div id="pickHowRow"><label>Watch it as</label><select id="pickHow"><option value="main">Main game (the one on my TV)</option>
  <option value="1">Also watching: quick flash + phone alert</option><option value="0">Also watching: horn + light</option><option value="2">Also watching: phone alert only</option></select></div>
 <div class="row"><button class="act" id="pickA"></button><button class="act" id="pickH"></button></div>
 <button class="act" onclick="closePick()">Cancel</button></div></div>

<section id="t-teams">
 <div class="card"><h2>Primary team</h2><select id="primary"></select>
  <p class="muted">Your home team. Gets the pre-game prompt, and Celly Light goes back to it after every game.</p></div>
 <div class="card"><h2>Other favourites (<span id="favN">0</span>/<span id="favMax">5</span>)</h2><div class="chips" id="favChips"></div>
  <div class="row" style="margin-top:10px"><select id="favAdd"></select><button class="act" style="flex:none;width:auto;margin:0;padding:10px 14px" onclick="addFav()">Add</button></div>
  <p class="muted">Tap 🔔 to get pre-game prompts for that team too (🔕 = off). Removing a favourite deletes its horn.</p></div>
 <div class="card"><h2>Goal horns</h2>
  <label>Team</label><select id="hornTeam"></select>
  <label>Audio file (MP3, M4A, WAV)</label><input type="file" id="hornFile" accept="audio/*">
  <div class="row"><div><label>Start (s)</label><input type="number" id="hornStart" value="0" min="0" step="0.5"></div>
  <div><label>Length (s)</label><input type="number" id="hornLen" value="12" min="2" max="20"></div></div>
  <button class="act primary" id="btnHorn" onclick="uploadHorn()">⬆ Convert &amp; Upload</button><div id="hornMsg" class="muted" style="margin-top:6px"></div>
  <div class="list" id="hornList"></div><p class="muted" id="storage"></p></div>
</section>

<section id="t-light">
 <div class="card"><h2>Goal light</h2>
  <label>Colour</label><select id="goalMode" data-k="goalMode" data-num><option value="0">Classic goal red</option><option value="1">Team primary</option><option value="2">Team secondary</option><option value="3">Team colours (rotating)</option><option value="4">Custom</option></select>
  <div id="goalColorRow"><label>Custom colour</label><input type="color" data-k="goalColor"></div>
  <label>Brightness <span class="val" id="v-brightness"></span></label><input type="range" min="5" max="255" data-k="brightness" data-num>
  <label>Flash speed <span class="val" id="v-flashHz"></span></label><input type="range" min="1" max="10" data-k="flashHz" data-num></div>
 <div class="card"><h2>Idle glow</h2><p class="muted">A soft glow while Celly Light is on and waiting for goals.</p>
  <label class="check"><input type="checkbox" data-k="idleGlow">Idle glow on</label>
  <label>Glow brightness <span class="val" id="v-idleBrightness"></span></label><input type="range" min="1" max="100" data-k="idleBrightness" data-num>
  <label>Glowing LEDs</label><select data-k="idleLeds" data-num><option value="0">All 24 (brightest)</option><option value="4">4 (dimmer, still even)</option><option value="1">1 (dimmest, a soft spot)</option></select>
  <label>Glow colour</label><select data-k="idleMode" data-num id="idleMode"><option value="1">Team primary</option><option value="2">Team secondary</option><option value="3">Team colours</option><option value="4">Custom</option></select>
  <div id="idleColorRow"><label>Custom colour</label><input type="color" data-k="idleColor"></div></div>
 <div class="card"><h2>LED ring</h2><label>Number of LEDs</label><input type="number" min="1" max="60" data-k="pixels" data-num></div>
</section>

<section id="t-sound">
 <div class="card"><h2>Sound</h2>
  <label>Volume <span class="val" id="v-volume"></span></label><input type="range" min="0" max="100" data-k="volume" data-num>
  <label>Celebration length without a horn file <span class="val" id="v-celebrationSec"></span></label><input type="range" min="3" max="30" data-k="celebrationSec" data-num>
  <label class="check"><input type="checkbox" data-k="win">Win celebration (horn + team colours; only when switched on)</label></div>
</section>

<section id="t-alerts">
 <div class="card"><h2>Pre-game prompt</h2>
  <p class="muted">Install the free <b>ntfy</b> app and subscribe to this topic. Before each game your phone asks if you're watching.</p>
  <label>ntfy topic</label><input type="text" data-k="topic" autocapitalize="none" autocorrect="off" spellcheck="false">
  <label>Ask this many minutes before puck drop</label><input type="number" min="5" max="180" data-k="lead" data-num>
  <button class="act" onclick="notifyTest()">🔔 Send test notification</button><div id="ntfyMsg" class="muted" style="margin-top:6px"></div></div>
 <div class="card"><h2>Always on</h2><label class="check"><input type="checkbox" data-k="alwaysOn">Celebrate every game without asking</label></div>
</section>

<section id="t-device">
 <div class="card"><h2>Device</h2><label>Name</label><input type="text" data-k="name" maxlength="31">
  <p class="muted" id="devInfo"></p></div>
 <div class="card"><h2>Game sync</h2>
  <label>Goal trigger</label><select data-k="manual" data-num><option value="0">Auto: the score feed sets it off</option><option value="1">Manual: I press GOAL when I see it</option></select>
  <p class="muted">The NHL score feed can run 15–20 s behind some streams. In <b>Manual</b>, press the light's button or <b>🚨 GOAL!</b> on the Now tab the moment you see a goal: it goes off instantly, and the feed's goal is skipped when it arrives. Goals you don't press still go off from the feed.</p>
  <p class="muted"><b>Tip:</b> or stay on Auto and pause your stream for about 20 s at the start of the game. Your TV is then behind the feed, so the light sees goals first. The delay starts at 0 s each game, so on the first goal the light goes off before your TV: tap <b>📺 Goal on my TV</b> when it shows, and the delay sets itself to match for the rest of the game.</p>
  <label>Broadcast delay <span class="val" id="v-delay"></span></label><input type="range" min="0" max="120" data-k="delay" data-num>
  <label class="check"><input type="checkbox" data-k="zeroDelay">Start each new game at 0 s, then tune it with 📺 Goal on my TV</label>
  <p class="muted">Holds each celebration back to match your TV or stream (streams often run 30–60 s behind). Easiest: during a game, when the goal shows on your TV, tap <b>📺 Goal on my TV</b> on the Now tab, or press the light's button. The delay sets itself.</p></div>
 <div class="card"><h2>Test</h2><div class="row"><button class="act" onclick="post('/api/game?test=goal')">🥅 Goal</button><button class="act" onclick="post('/api/game?test=win')">🏆 Win</button></div>
  <p class="muted">Tests play even when Celly Light is off.</p></div>
 <div class="card"><h2>Firmware</h2><p class="muted" id="fwInfo"></p>
  <div class="row"><button class="act" onclick="fwCheck()">🔄 Check for update</button><button class="act go" id="btnFwInstall" onclick="fwInstall()" style="display:none">⬇ Update now</button></div>
  <div id="fwMsg" class="muted" style="margin-top:6px"></div>
  <details style="margin-top:12px"><summary class="muted">Install from a file instead</summary><input type="file" id="otaFile" accept=".bin"><button class="act" onclick="ota()">⬆ Upload firmware</button><div id="otaMsg" class="muted"></div></details></div>
 <div class="card"><h2>Maintenance</h2><button class="act" onclick="confirmPost('Restart Celly Light?','/api/restart')">↻ Restart</button>
  <button class="act" onclick="confirmPost('Forget WiFi? Celly Light will open the setup hotspot.','/api/wifi-reset')">Forget WiFi</button>
  <p class="muted">Celly Light by QBall Creative · MIT licence</p></div>
</section>
</main>
<script>
const $=id=>document.getElementById(id);
let S=null,TEAMS=[],editing=0;
const TABS=[["now","Now"],["teams","Teams"],["light","Light"],["sound","Sound"],["alerts","Alerts"],["device","Device"]];
TABS.forEach(([k,n],i)=>{const b=document.createElement('button');b.textContent=n;b.onclick=()=>tab(k);b.id='b-'+k;$('tabs').appendChild(b);});
function tab(k){TABS.forEach(([x])=>{$('t-'+x).classList.toggle('active',x===k);$('b-'+x).classList.toggle('active',x===k);});}
tab('now');
const team=c=>TEAMS.find(t=>t.code===c)||{code:c,name:c,primary:'#888'};
async function api(url,opt){const r=await fetch(url,opt);if(!r.ok)throw new Error(await r.text());return r.json();}
async function notifyTest(){const m=$('ntfyMsg');m.textContent='Sending…';try{const s=await api('/api/notify-test',{method:'POST'});render(s);m.textContent=s.message||'';}catch(e){m.textContent='Failed: '+e.message;}}
async function fwCheck(){$('fwMsg').textContent='Checking…';try{render(await api('/api/update-check',{method:'POST'}));}catch(e){$('fwMsg').textContent='Failed: '+e.message;}}
let fwWait=0;
async function fwInstall(){const want=S.update.latest;if(!confirm('Download and install version '+want+'? Celly Light restarts when it\'s done. Keep it plugged in.'))return;
 try{render(await api('/api/update-install',{method:'POST'}));}catch(e){}
 editing=true;$('fwMsg').textContent='Installing '+want+'… about a minute. Keep it plugged in.';let n=0;clearInterval(fwWait);
 fwWait=setInterval(async()=>{n++;try{const s=await api('/api/state');if(s.version===want){clearInterval(fwWait);fwWait=0;editing=false;render(s);$('fwMsg').textContent='Updated to '+want+'.';return;}if(!s.update.busy&&n>2){clearInterval(fwWait);fwWait=0;editing=false;render(s);return;}}catch(e){}
  if(n>60){clearInterval(fwWait);fwWait=0;editing=false;$('fwMsg').textContent='Not back after 3 minutes. Refresh the page; if the version is still old, try again.';}},3000);}
async function post(url){try{render(await api(url,{method:'POST'}));}catch(e){$('msg').textContent=e.message;}}
function confirmPost(q,url){if(confirm(q))fetch(url,{method:'POST'}).then(r=>r.text()).then(t=>alert(t));}
async function refresh(){try{render(await api('/api/state'));}catch(e){$('statusPill').textContent='offline';}}

function render(s){S=s;
 $('devName').textContent='🚨 '+s.name;
 const X=s.extras||[],p=$('statusPill');p.textContent=s.settings.alwaysOn?'ALWAYS ON':(s.on?'ON':X.length?'WATCHING':'OFF');p.classList.toggle('on',s.on||X.length>0);
 renderExtras(X);
 const g=s.game,f=s.on?(s.cheer||s.follow):s.follow;
 if(!g.valid){$('gameTitle').textContent=team(f).name;$('gameScore').textContent='No game found';$('gameInfo').textContent=S.leagueError||'';}
 else{const home=g.home===f,opp=home?g.away:g.home;
  $('gameTitle').textContent=f+(home?' vs ':' @ ')+opp;
  const live=g.state==='live'||g.state==='intermission'||g.state==='final';
  $('gameScore').textContent=live?`${g.away} ${g.awayScore} – ${g.homeScore} ${g.home}`:new Date(g.start*1000).toLocaleString([], {weekday:'short',hour:'numeric',minute:'2-digit'});
  $('gameInfo').textContent={scheduled:'Scheduled',pregame:'Pre-game',live:'Live · P'+g.period,intermission:'Intermission',final:'Final'}[g.state]||'';}
 const ask=!s.settings.alwaysOn;
 $('btnOn').style.display=ask&&!s.on&&g.valid?'':'none';$('btnOff').style.display=ask&&s.on?'':'none';var lv=s.on&&(g.state==='live'||g.state==='intermission');$('btnSync').style.display=lv&&!s.settings.manual?'':'none';$('btnGoal').style.display=lv&&s.settings.manual?'':'none';
 $('msg').textContent=s.message||'';
 // favourites
 const P=s.follow,others=s.favorites.filter(c=>c!==P),maxO=(s.maxFavorites||6)-1;
 const pr=$('primary');if(document.activeElement!==pr){pr.innerHTML='';TEAMS.forEach(t=>pr.add(new Option(t.name,t.code)));pr.value=P;}
 $('favN').textContent=others.length;$('favMax').textContent=maxO;const ch=$('favChips');ch.innerHTML='';
 if(!others.length)ch.textContent='None yet.';
 others.forEach(c=>{const d=document.createElement('div');d.className='chip';d.style.background=team(c).primary+'33';
  const on=(s.prompts||[]).includes(c);
  const b=document.createElement('span');b.textContent=on?'🔔':'🔕';b.style.cursor='pointer';b.title='Pre-game prompts';
  b.onclick=()=>post(`/api/favorites?prompt=${c}&on=${on?0:1}`);
  const l=document.createElement('span');l.textContent=c;
  const x=document.createElement('span');x.className='x';x.textContent='✕';x.onclick=e=>{e.stopPropagation();
   if(confirm('Remove '+team(c).name+'? Its horn will be deleted.'))post('/api/favorites?set='+s.favorites.filter(t=>t!==c).join(','));};
  d.append(b,l,x);ch.appendChild(d);});
 const add=$('favAdd');add.innerHTML='';TEAMS.filter(t=>!s.favorites.includes(t.code)).forEach(t=>add.add(new Option(t.name,t.code)));add.disabled=others.length>=maxO;
 const ht=$('hornTeam'),keep=ht.value||f;ht.innerHTML='';s.favorites.forEach(c=>ht.add(new Option(team(c).name,c)));ht.value=s.favorites.includes(keep)?keep:f;
 const hl=$('hornList');hl.innerHTML='';s.horns.forEach(h=>{const d=document.createElement('div');const t=document.createElement('span');
  t.textContent=`📯 ${h.team} · ${h.sec}s · ${h.kb} KB`;const del=document.createElement('button');del.textContent='🗑';del.className='act';del.style.cssText='width:auto;margin:0;padding:4px 10px';
  del.onclick=()=>{if(confirm('Delete the '+h.team+' horn?'))post('/api/horn-delete?team='+h.team);};d.append(t,del);hl.appendChild(d);});
 $('storage').textContent=`Storage: ${s.storageUsedKB} / ${s.storageTotalKB} KB (about ${Math.max(0,Math.floor((s.storageTotalKB-s.storageUsedKB-16)/((s.hornRate||11025)/512)))} s of horn left, max ${s.hornMaxSec||12} s each)`;
 // settings fields
 if(!editing)document.querySelectorAll('[data-k]').forEach(el=>{const v=s.settings[el.dataset.k];if(v===undefined)return;
  if(el.type==='checkbox')el.checked=v;else el.value=v;showVal(el);});
 $('goalColorRow').style.display=s.settings.goalMode==4?'':'none';$('idleColorRow').style.display=s.settings.idleMode==4?'':'none';
 $('devInfo').textContent=`Version ${s.version} · ${s.ip} · cellylight.local`;
 const u=s.update||{};$('fwInfo').textContent='Installed: v'+s.version+(u.latest?(u.available?' · New: v'+u.latest:' · Latest: v'+u.latest):'');
 $('btnFwInstall').style.display=u.available&&!u.busy?'':'none';$('btnFwInstall').textContent='⬇ Update to v'+(u.latest||'');
 if(u.status&&!fwWait)$('fwMsg').textContent=u.status;
 $('updNote').style.display=u.available?'':'none';$('updNote').textContent='Update available: v'+u.latest+' (Device tab)';}

function showVal(el){const v=$('v-'+el.dataset.k);if(!v)return;const k=el.dataset.k;
 v.textContent=k==='delay'?el.value+' s':k==='celebrationSec'?el.value+' s':k==='flashHz'?el.value+' per second':k==='brightness'?Math.round(el.value/2.55)+'%':el.value+(k==='volume'||k==='idleBrightness'?'%':'');}
let saveT=null;
document.querySelectorAll('[data-k]').forEach(el=>{
 el.addEventListener('input',()=>{editing=1;showVal(el);});
 el.addEventListener('change',()=>{clearTimeout(saveT);saveT=setTimeout(async()=>{
  const k=el.dataset.k;let v=el.type==='checkbox'?el.checked:el.value;if('num' in el.dataset)v=Number(v);
  try{render(await api('/api/settings',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({[k]:v})}));}catch(e){alert(e.message);}
  editing=0;},150);});});
$('primary').onchange=e=>{const c=e.target.value;if(c===S.follow)return;
 if(!S.favorites.includes(c)&&S.favorites.length>=(S.maxFavorites||6)){alert('Favourites are full. Remove one first.');e.target.value=S.follow;return;}
 if(confirm(`Make ${team(c).name} your primary team?`))post('/api/favorites?follow='+c);else e.target.value=S.follow;};
$('btnOn').onclick=()=>{if(S&&S.game.valid)pickSide(S.game);};
// Choose a side for a game (any game, favourite or not), then switch on
function closePick(){$('pick').style.display='none';}
const HOW=['Horn + light','Quick flash + phone','Phone only'];
function renderExtras(X){$('xCard').style.display=X.length?'':'none';$('xMax').textContent=S.maxExtras||3;const L=$('xList');L.innerHTML='';
 X.forEach(x=>{const d=document.createElement('div');d.className='card';d.style.cssText='margin:6px 0;padding:10px;border-color:'+team(x.team).primary;
  const live=x.state==='live'||x.state==='intermission';
  const t=document.createElement('div');t.style.fontWeight='700';
  t.textContent=!x.loaded?`${x.away||''} @ ${x.home||''} · loading…`:live||x.state==='final'?`${x.away} ${x.awayScore} – ${x.homeScore} ${x.home} · ${x.state==='live'?'P'+x.period:x.state==='final'?'Final':'Int'}`:`${x.away} @ ${x.home} · ${new Date(x.start*1000).toLocaleTimeString([],{hour:'numeric',minute:'2-digit'})}`;
  const c=document.createElement('div');c.className='muted';c.textContent='Cheering for '+team(x.team).name;
  const r=document.createElement('div');r.className='row';r.style.marginTop='6px';
  const sel=document.createElement('select');HOW.forEach((h,i)=>sel.add(new Option(h,i)));sel.value=x.alert;
  sel.onchange=()=>post(`/api/game?watch=${x.id}&team=${x.team}&alert=${sel.value}`);
  const rm=document.createElement('button');rm.className='act';rm.textContent='✕ Stop';rm.style.cssText='flex:none;width:auto;margin:0;padding:10px 14px';
  rm.onclick=()=>post('/api/game?unwatch='+x.id).then(loadToday);
  r.append(sel,rm);d.append(t,c,r);L.appendChild(d);});}
// readable text on a team-colour button
function ink(hex){const n=parseInt(hex.slice(1),16),r=n>>16,g=n>>8&255,b=n&255;return (r*299+g*587+b*114)/1000>150?'#111':'#fff';}
function pickSide(g){const fav=c=>S.favorites.includes(c)?' ★':'';
 const X=S.extras||[],xg=X.find(x=>x.id===g.id),isMain=S.on&&S.onFor===g.id,hw=$('pickHow');
 $('pickHowRow').style.display=isMain?'none':'';
 hw.value=xg?String(xg.alert):(S.on&&!isMain&&!S.settings.alwaysOn)?'1':'main';
 $('pickQ').textContent=`${g.away} @ ${g.home}: who are you cheering for?`;
 $('pickA').textContent=team(g.away).name+fav(g.away);$('pickH').textContent=team(g.home).name+fav(g.home);
 [['pickA',g.away],['pickH',g.home]].forEach(([id,c])=>{const b=$(id),col=team(c).primary;b.style.background=col;b.style.color=ink(col);
  b.onclick=()=>{closePick();const h=isMain?'main':hw.value;
   post(h==='main'?`/api/game?on=${g.id}&team=${c}`:`/api/game?watch=${g.id}&team=${c}&alert=${h}`).then(loadToday);tab('now');window.scrollTo({top:0,behavior:'smooth'});};});
 $('pick').style.display='flex';}
let TODAY=[];
async function loadToday(){const fe=$('favToday'),oe=$('otherToday');
 const d=new Date(),ymd=`${d.getFullYear()}-${String(d.getMonth()+1).padStart(2,'0')}-${String(d.getDate()).padStart(2,'0')}`;
 try{TODAY=await api('/api/games?date='+ymd);}catch(e){fe.textContent=oe.textContent=e.message||'Couldn\'t load today\'s games.';return;}
 const isFav=c=>S&&S.favorites.includes(c),fav=c=>isFav(c)?'★':'';
 const rank=g=>(S&&(g.home===S.follow||g.away===S.follow))?0:1;            // primary team's game first
 const games=[...TODAY].sort((a,b)=>rank(a)-rank(b)||a.start-b.start);
 const mine=games.filter(g=>isFav(g.home)||isFav(g.away)),rest=games.filter(g=>!(isFav(g.home)||isFav(g.away)));
 const row=g=>{const b=document.createElement('button');b.className='act';b.style.textAlign='left';
  const live=g.state==='live'||g.state==='intermission',done=g.state==='final';
  const when=live?`${g.awayScore}–${g.homeScore} · ${g.state==='live'?'P'+g.period:'Int'}`:done?`Final ${g.awayScore}–${g.homeScore}`:new Date(g.start*1000).toLocaleTimeString([],{hour:'numeric',minute:'2-digit'});
  const on=S&&S.on&&S.onFor===g.id,xw=S&&(S.extras||[]).some(x=>x.id===g.id);
  b.textContent=`${on?'🚨 ':xw?'👀 ':''}${fav(g.away)}${g.away} @ ${fav(g.home)}${g.home}   ·   ${when}`;
  b.disabled=done;if(done)b.style.opacity=.5;b.onclick=()=>pickSide(g);return b;};
 fe.innerHTML='';oe.innerHTML='';
 if(mine.length)mine.forEach(g=>fe.appendChild(row(g)));else fe.textContent='None of your teams play today.';
 if(rest.length)rest.forEach(g=>oe.appendChild(row(g)));else oe.textContent=TODAY.length?'No other games today.':'No NHL games today.';}
$('btnOff').onclick=()=>post('/api/game?off=1');
function addFav(){const c=$('favAdd').value;if(c&&S.favorites.length<(S.maxFavorites||6))post('/api/favorites?set='+S.favorites.concat([c]).join(','));}

// Horn: decode in the browser, mix to mono, trim, level, 16-bit WAV at the device's rate (22050 or 11025 Hz), upload
async function uploadHorn(){const f=$('hornFile').files[0],t=$('hornTeam').value,m=$('hornMsg');
 if(!f)return m.textContent='Pick an audio file first.';
 const maxS=S.hornMaxSec||12,start=Math.max(0,+$('hornStart').value||0),len=Math.min(maxS,Math.max(2,+$('hornLen').value||maxS));
 $('btnHorn').disabled=true;
 try{m.textContent='Converting…';const AC=window.AudioContext||window.webkitAudioContext,ac=new AC();
  const dec=await new Promise(async(res,rej)=>{const ab=await f.arrayBuffer();const p=ac.decodeAudioData(ab,res,rej);if(p&&p.then)p.then(res,rej);});
  try{ac.close();}catch(e){}
  const sr=dec.sampleRate,out=S.hornRate||11025,ratio=sr/out,s0=Math.floor(start*sr),avail=dec.length-s0;
  if(avail<=0)throw new Error('start is past the end of the clip');
  const n=Math.floor(Math.min(avail,len*sr)/ratio),ch=[];for(let c=0;c<dec.numberOfChannels;c++)ch.push(dec.getChannelData(c));
  const mono=new Float32Array(n);let peak=0;
  for(let i=0;i<n;i++){const a=s0+Math.floor(i*ratio),b=Math.min(dec.length,s0+Math.floor((i+1)*ratio));let sum=0,cnt=0;
   for(let j=a;j<b;j++)for(const d of ch){sum+=d[j];cnt++;}const v=cnt?sum/cnt:0;mono[i]=v;peak=Math.max(peak,Math.abs(v));}
  const gain=peak?0.95/peak:1,fo=Math.min(n,Math.floor(.3*out)),fi=Math.min(n,Math.floor(.01*out));
  const dv=new DataView(new ArrayBuffer(44+n*2)),w=(o,s)=>{for(let i=0;i<s.length;i++)dv.setUint8(o+i,s.charCodeAt(i));};
  w(0,'RIFF');dv.setUint32(4,36+n*2,true);w(8,'WAVE');w(12,'fmt ');dv.setUint32(16,16,true);dv.setUint16(20,1,true);dv.setUint16(22,1,true);
  dv.setUint32(24,out,true);dv.setUint32(28,out*2,true);dv.setUint16(32,2,true);dv.setUint16(34,16,true);w(36,'data');dv.setUint32(40,n*2,true);
  for(let i=0;i<n;i++){let x=mono[i]*gain;if(i<fi)x*=i/fi;if(i>n-fo)x*=(n-i)/fo;dv.setInt16(44+i*2,Math.round(Math.max(-1,Math.min(1,x))*32767),true);}
  const blob=new Blob([dv.buffer],{type:'audio/wav'});m.textContent='Uploading '+Math.round(blob.size/1024)+' KB…';
  const fd=new FormData();fd.append('file',blob,t+'.wav');
  render(await api(`/api/horn?team=${t}&size=${blob.size}`,{method:'POST',body:fd}));m.textContent=t+' horn saved.';
 }catch(e){m.textContent='Failed: '+e.message;}
 $('btnHorn').disabled=false;}

async function ota(){const f=$('otaFile').files[0],m=$('otaMsg');if(!f)return m.textContent='Pick a .bin file.';
 if(!confirm('Install '+f.name+'? Celly Light will restart.'))return;m.textContent='Uploading…';
 const fd=new FormData();fd.append('firmware',f,f.name);
 try{const r=await fetch('/api/update',{method:'POST',body:fd});m.textContent=await r.text();}catch(e){m.textContent='Restarting…';}}

fetch('/api/teams').then(r=>r.json()).then(t=>{TEAMS=t;refresh().then(loadToday);setInterval(()=>{if(!editing)refresh();},5000);setInterval(loadToday,60000);});
</script></body></html>)CELLY";
