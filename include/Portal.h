#pragma once
#include <Arduino.h>
static const char PORTAL[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover"><meta name="theme-color" content="#f8eddd"><title>PocketPal</title>
<style>
:root{--ink:#4b3028;--muted:#795f55;--paper:#fffaf0;--line:#e6d5c2;--pink:#e99194;--green:#6d825b;--cream:#f8eddd}
*{box-sizing:border-box}body{margin:0;background:var(--cream);color:var(--ink);font:16px system-ui,-apple-system,sans-serif}main{max-width:560px;margin:auto;padding:20px 18px max(36px,env(safe-area-inset-bottom))}
header{display:flex;align-items:center;justify-content:space-between;gap:12px;margin:6px 0 20px}.brand{font-size:27px;font-weight:850;letter-spacing:-1.2px}.brand b{color:#b45d69}.status{font-size:12px;color:var(--muted);text-align:right;max-width:140px}.status.error{color:#a13845}
.scene{background:var(--paper);border:1px solid var(--line);border-radius:20px;overflow:hidden;box-shadow:0 4px 0 #e5d2bd}.scenehead{display:flex;align-items:center;justify-content:space-between;padding:14px 16px;gap:8px}.eyebrow{font-size:10px;letter-spacing:1.6px;font-weight:800;color:var(--muted)}.activity{font-size:12px;font-weight:650;text-align:right}.room{position:relative;aspect-ratio:2/1;background:#efdcc5}canvas{display:block;width:100%;height:100%;image-rendering:pixelated}.caption{padding:14px 16px;display:flex;justify-content:space-between;gap:12px;align-items:center}.name{font-size:24px;font-weight:850;letter-spacing:-.8px}.sub{font-size:12px;color:var(--muted);margin-top:3px}.mood{font-size:12px;background:#f9e4df;color:#79464b;padding:7px 10px;border-radius:9px;font-weight:700;white-space:nowrap}
.actions{display:grid;grid-template-columns:repeat(4,1fr);gap:8px;margin:22px 0 0}button{font:inherit;color:var(--ink);cursor:pointer;min-height:48px;border:1px solid #dfc9b5;background:var(--paper);border-radius:12px;padding:10px;font-weight:680}button:active{transform:translateY(2px)}button:disabled{opacity:.45;cursor:default}.actions button{padding:12px 4px 10px;box-shadow:0 3px 0 #dfc9b5;font-size:12px}.actions button span{display:block;font-size:25px;line-height:30px;margin-bottom:2px}.actions button[data-action=pet]{background:#f8dedb;border-color:#e5bcb7;box-shadow:0 3px 0 #e5bcb7}
#notice{min-height:19px;font-size:12px;color:var(--muted);margin:12px 0 24px}h2{font-size:18px;letter-spacing:-.35px;margin:0 0 14px}.panel{border-top:1px solid var(--line);padding:20px 0}.traits{display:grid;grid-template-columns:1fr 1fr;gap:12px;margin:0 0 19px}.trait{background:#f1e1d0;border-radius:12px;padding:12px}.trait strong{display:block;margin-top:4px;font-size:16px}.stat{display:grid;grid-template-columns:1fr auto;gap:6px;margin:12px 0;font-size:13px}.track{grid-column:span 2;height:8px;background:#e8d7c7;border-radius:4px;overflow:hidden}.fill{height:100%;background:var(--green);width:0}.stat:first-child .fill,.stat:last-child .fill{background:#c4777e}
.presence{display:flex;gap:8px}.presence button{flex:1;font-size:13px}.presence button[aria-pressed=true]{background:#e1e7d3;border-color:#a8b58c}.muted{color:var(--muted);font-size:12px;line-height:1.55}details{border-top:1px solid var(--line);padding:18px 0}summary{font-weight:750;cursor:pointer}label{display:block;font-size:13px;font-weight:650;margin:14px 0 6px}input{width:100%;font:inherit;padding:12px;border:1px solid #dfc9b5;border-radius:10px;background:var(--paper);color:var(--ink)}form button{margin-top:12px;width:100%;background:#e5ead6}select{width:100%;font:inherit;padding:12px;border:1px solid #dfc9b5;border-radius:10px;background:var(--paper);color:var(--ink)}#preview{width:100%;margin-top:10px}button:focus-visible,input:focus-visible,summary:focus-visible{outline:3px solid #91634f;outline-offset:3px}footer{font-size:11px;color:var(--muted);margin-top:15px} @media(prefers-reduced-motion:reduce){*{transition:none!important}}
 .workhead{display:flex;align-items:center;justify-content:space-between;gap:8px}.workhead strong{color:#876136;font-size:13px}.workquest,.focusbox{background:#fff5e6;border:1px solid #e6d5c2;border-radius:14px;padding:14px}.workquest strong{display:block;margin:6px 0 10px}.workquest button,.focusbox button{width:100%;margin-top:8px}.workrow{display:flex;gap:8px;align-items:center;padding:10px 0;border-bottom:1px solid #e6d5c2}.workrow>div{flex:1;min-width:0}.workrow small{display:block;color:#795f55}.workrow button{font-size:12px;min-height:40px;padding:7px}.workrow input{width:74px;padding:8px}.weekdays{display:flex;flex-wrap:wrap;gap:6px}.weekdays label{display:flex;align-items:center;gap:2px;margin:0;font-size:12px}.weekdays input{width:auto}.focusTime{font-size:38px;font-weight:800;font-variant-numeric:tabular-nums;text-align:center}h3{font-size:16px;margin-top:24px}button[hidden]{display:none!important}.history{display:flex;gap:3px;flex-wrap:wrap;margin:8px 0}.history button{min-width:22px;min-height:26px;padding:3px;font-size:10px;border-radius:5px;background:#fff5e6}.history button.complete{background:#dce5cb;color:#34492f}.history button:disabled{opacity:.45}.habitExtra{padding:6px 0 10px}.habitExtra summary{font-size:12px;color:#795f55;cursor:pointer}.reminderRow{display:flex;align-items:center;gap:7px;margin-top:8px}.reminderRow input{max-width:120px}.reminderRow button{min-height:40px;font-size:12px}.shoprow{display:flex;gap:8px;align-items:center;padding:10px 0;border-bottom:1px solid #e6d5c2}.shoprow>div{flex:1}.shoprow small{display:block;color:#795f55}.shoprow button{font-size:12px;min-height:40px;padding:7px}.garden-grid{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:6px;margin:8px 0}.garden-bed{padding:8px 5px;text-align:center;background:#f0e5d3;border-radius:8px;min-width:0}.garden-bed strong,.garden-bed small{display:block}.garden-bed button{width:100%;padding:6px;font-size:12px;min-height:40px}.garden-bed small{min-height:30px;color:#795f55;font-size:11px}.world-art{height:44px;width:100%;image-rendering:pixelated}.memory-symbols{display:flex;gap:8px;align-items:center;justify-content:center;margin:10px 0}.memory-symbols button{flex:1;min-width:0;font-size:12px;padding:8px}.memory-symbols span{font-weight:bold;background:#f0e5d3;padding:12px;border-radius:8px}.fish-tank{background:#e0e8df;border:1px solid #b4c5ba;border-radius:10px;padding:8px;margin:8px 0}.fish-tank canvas{width:100%;height:54px;image-rendering:pixelated}.world-caption{font-size:12px;color:#795f55}.haptic-checks{display:grid;gap:8px;margin:12px 0}.haptic-checks label{display:flex;align-items:center;gap:8px;margin:0}.haptic-checks input{width:20px;height:20px;margin:0}.haptic-checks label input{flex:none}#hapticForm input[type=range]{padding:0;width:100%;accent-color:#876136}#hapticStudio button{width:100%;margin-top:8px}#hapticOff{background:#f7e1db;color:#7c4539}.feedback-flash{animation:feedback-flash .36s ease-out}@keyframes feedback-flash{0%{outline:2px solid #c19c70;outline-offset:0}100%{outline:2px solid transparent;outline-offset:5px}}@media(prefers-reduced-motion:reduce){.feedback-flash{animation:none}}.smart-reminder{border:1px solid #c8a977;background:#f7ecd5;padding:12px;border-radius:10px;margin:12px 0}.smart-reminder[hidden]{display:none}.reminder-actions{display:flex;flex-wrap:wrap;gap:6px;margin-top:8px}.reminder-actions button{flex:1;font-size:12px;min-height:40px;padding:6px}#weatherStudio form button{width:100%;margin:6px 0}.motion-status{font-size:13px;font-weight:750;margin:10px 0 7px}.motion-pad{position:relative;width:min(100%,360px);height:132px;margin:8px auto 12px;border:1px solid #d8c6b2;border-radius:12px;background:#f1e1d0;overflow:hidden}.motion-pad::before,.motion-pad::after{content:'';position:absolute;background:#cdb79f}.motion-pad::before{left:50%;top:10px;bottom:10px;width:1px}.motion-pad::after{top:50%;left:10px;right:10px;height:1px}.pad-neutral{position:absolute;left:50%;top:50%;width:58px;height:22px;transform:translate(-50%,-50%);border:1px dashed #a68d75;border-radius:50%;z-index:1}.motion-pad #motionPoint{position:absolute;left:50%;top:50%;width:13px;height:13px;transform:translate(-50%,-50%);border-radius:50%;background:var(--green);border:2px solid var(--paper);z-index:2;transition:left .12s ease-out,top .12s ease-out}.motion-pad #motionPoint[hidden]{display:none}.pad-label{position:absolute;font-size:9px;font-weight:800;letter-spacing:.8px;color:#795f55;z-index:3}.pad-north{top:5px;left:50%;transform:translateX(-50%)}.pad-south{bottom:5px;left:50%;transform:translateX(-50%)}.pad-west{left:7px;top:50%;transform:translateY(-50%)}.pad-east{right:7px;top:50%;transform:translateY(-50%)}.motion-debug{padding:8px 0}.motion-debug summary{font-size:12px;color:var(--muted)}.holdrow{display:flex;align-items:center;gap:8px;margin:8px 0 2px}.holdbar{flex:1;height:8px;background:#f2e5d3;border:1px solid var(--line);border-radius:5px;overflow:hidden}.holdbar div{height:100%;width:0;background:var(--green)}.motion-event{font-size:11px;font-weight:750;background:#e1e7d3;color:#34492f;padding:4px 8px;border-radius:8px;white-space:nowrap}.motion-event[hidden]{display:none}.gestures{list-style:none;padding:0;margin:12px 0 4px;font-size:13px}.gestures li{display:flex;gap:10px;padding:5px 0;border-bottom:1px dashed var(--line)}.gestures b{min-width:104px;color:#876136;font-weight:650}@media (prefers-reduced-motion:reduce){.motion-pad #motionPoint{transition:none}}</style></head><body><main>
<header><div class="brand">pocketpal<b>.</b></div><div id="status" class="status" role="status">Connecting...</div></header>
<section class="scene" aria-label="Rabbit habitat"><div class="scenehead"><div class="eyebrow">THE BURROW</div><div class="activity" id="activity">Waiting for Mochi</div></div><div class="room"><canvas id="room" width="128" height="64" role="img" aria-label="Pixel art rabbit in its habitat"></canvas></div><div class="caption"><div><div class="name" id="petname">Mochi</div><div class="sub" id="growth">A little companion</div></div><span class="mood" id="mood">--</span></div></section>
<div class="actions"><button data-action="feed"><span aria-hidden="true">&#129365;</span>Feed</button><button data-action="pet"><span aria-hidden="true">&#9825;</span>Pet</button><button data-action="play"><span aria-hidden="true">&#9734;</span>Play</button><button data-action="rest"><span aria-hidden="true">&#9790;</span>Rest</button></div><p id="notice" role="status">Your rabbit lives here, even while you're away.</p>
<section class="panel"><h2>A little life</h2><div class="traits"><div class="trait"><span class="eyebrow">PERSONALITY</span><strong id="personality">--</strong></div><div class="trait"><span class="eyebrow">EXPERIENCE</span><strong id="xp">-- XP</strong></div></div><div id="stats"></div></section>
<section class="panel" id="workPanel"><div class="workhead"><h2>Little wins</h2><strong id="wallet">-- coins</strong></div><p class="muted" id="workClock">Connecting to your daily routine...</p><div id="smartReminder" class="smart-reminder" hidden><strong id="workReminder" role="status"></strong><div class="reminder-actions"><button id="reminderOpen" type="button">Open list</button><button id="reminderSnooze" type="button">Snooze 10m</button><button id="reminderDismiss" type="button">Dismiss</button></div></div><div class="workquest"><span class="eyebrow">DAILY QUEST</span><strong id="questLabel">Complete today's habits</strong><button id="questClaim" type="button" disabled>Claim 40 coins + 50 XP</button></div><div class="workquest" style="margin-top:10px"><span class="eyebrow">WEEKLY QUEST</span><strong id="weeklyLabel">Five daily quests</strong><button id="weeklyClaim" type="button" disabled>Claim 100 coins + 150 XP</button></div><h3 id="habitHeading">Habits</h3><div id="habitList"></div><details><summary>Add a habit</summary><form id="habitForm"><label for="habitTitle">Habit name</label><input id="habitTitle" maxlength="24" required placeholder="Read a little"><label for="habitKind">Type</label><select id="habitKind"><option value="0">Yes / no</option><option value="1">Count</option><option value="2">Minutes</option></select><label for="habitTarget">Daily target</label><input id="habitTarget" type="number" min="1" max="9999" value="1" required><label>Days of the week</label><div class="weekdays" id="weekdays"></div><button>Add habit</button></form></details><h3 id="taskHeading">Tasks</h3><p class="muted">Set a one-time reminder for any unfinished task. Due habits use their daily schedules.</p><div id="taskList"></div><form id="taskForm" class="taskform"><label for="taskTitle">New task</label><input id="taskTitle" maxlength="24" required placeholder="Something to do"><button>Add task</button></form><h3>Focus together</h3><div class="focusbox"><div id="focusTime" class="focusTime">25:00</div><label for="focusMinutes">Minutes (1–120)</label><input id="focusMinutes" type="number" min="1" max="120" value="25"><button id="focusStart" type="button">Start focus</button><button id="focusPause" type="button" hidden>Pause</button><button id="focusResume" type="button" hidden>Resume</button><button id="focusCancel" type="button" hidden>Cancel session</button><p id="focusHint" class="muted">Your rabbit reads alongside you while the timer is running.</p><p class="muted">Complete a session to earn 25 coins and 30 XP (up to four per day).</p></div><h3>Adventures</h3><p class="muted">Send your rabbit out exploring. Collect discoveries when it returns.</p><div id="tripList"></div><h3>Kitchen garden</h3><p class="muted">Plant seeds from the meadow, water once to speed growth, and harvest carrots for your rabbit.</p><div id="gardenList"></div><h3>Lake &amp; aquarium</h3><div id="lakeList"></div><h3>Crafting bench</h3><div id="craftList"></div><h3>Clover memory</h3><div id="gameList"></div><h3>Collection bag</h3><div id="bagList"></div><h3>Burrow shop</h3><p class="muted">Spend your earned coins on permanent room decorations.</p><div id="shopList"></div><p id="workNotice" class="muted" role="status"></p></section><section class="panel"><h2>Are you home?</h2><div class="presence"><button data-presence="home" aria-pressed="false">I'm home</button><button data-presence="away" aria-pressed="false">I'm away</button></div><p class="muted" id="presence">Presence is manual; PocketPal cannot detect your iPhone automatically.</p></section>
<details id="weatherStudio"><summary>Weather &amp; location</summary><p class="muted">PocketPal uses Open-Meteo for local conditions and next-hour precipitation probability. Choose a city or manually enter approximate coordinates; no phone location permission is needed. Coordinates are sent to Open-Meteo only after you enable weather.</p><p id="weatherStatus" role="status" class="muted">Weather not configured.</p><form id="weatherForm"><label><input type="checkbox" id="weatherEnabled"> Show weather on PocketPal</label><button type="button" id="weatherIslamabad">Use Islamabad (city centre)</button><label for="weatherLat">Latitude</label><input id="weatherLat" type="number" min="-90" max="90" step="0.0001" value="0" required><label for="weatherLon">Longitude</label><input id="weatherLon" type="number" min="-180" max="180" step="0.0001" value="0" required><button type="submit">Save weather location</button></form><small class="muted">Weather data: <a href="https://open-meteo.com/" target="_blank" rel="noopener">Open-Meteo</a>. No stale conditions are shown as current.</small></details><details id="hapticStudio"><summary>Haptic studio</summary><p class="muted">Tune PocketPal's physical servo feedback. Keep the horn clear, use a stable 5V supply, and stop if the servo heats, stalls or resets the device.</p><div id="hapticStatus" role="status" class="muted">Open to load settings.</div><form id="hapticForm"><div class="haptic-checks"><label><input id="hapticEnabled" type="checkbox"> Enable haptics</label><label><input id="hapticWeb" type="checkbox"> Safari actions</label><label><input id="hapticAmbient" type="checkbox"> Reminder &amp; world alerts</label><label><input id="hapticQuiet" type="checkbox"> Quiet hours for alerts</label><label><input id="hapticInstant" type="checkbox"> Instant press tick (experimental)</label></div><label for="hapticProfile">Feel</label><select id="hapticProfile"><option value="0">Soft</option><option value="1">Balanced</option><option value="2">Expressive</option></select><label for="hapticIntensity">Intensity <output id="hapticIntensityVal">100%</output></label><input id="hapticIntensity" type="range" min="10" max="100" step="5" value="100"><label for="hapticAmplitude">Maximum command displacement <output id="hapticAmplitudeVal">350 µs</output></label><input id="hapticAmplitude" type="range" min="50" max="400" step="25" value="350"><label for="hapticCenter">Neutral pulse width (µs)</label><input id="hapticCenter" type="number" min="1400" max="1600" step="10" value="1500" required><label for="hapticKick">Minimum kick duration</label><select id="hapticKick"><option value="20">20 ms — sharp</option><option value="40">40 ms — pronounced</option><option value="60">60 ms — heavier</option></select><button id="hapticSave" type="submit">Save calibration</button></form><label for="hapticPattern">Pattern preview (uses saved calibration)</label><select id="hapticPattern"></select><button id="hapticPreview" type="button">Feel on PocketPal</button><button id="hapticOff" type="button">Disable immediately</button><p class="muted">Previews are rate-limited and unavailable during focus. Quiet hours follow the device's local night schedule; alerts stay silent until time sync. Navigation stays available.</p></details><details><summary>Animation studio</summary><p class="muted">Preview every animation on the actual OLED without changing pet statistics. Normal life resumes automatically.</p><label for="clipSelect">Motion clip</label><select id="clipSelect" aria-label="Motion clip"></select><button id="preview" type="button">Preview on PocketPal</button></details><details><summary>Rabbit &amp; time settings</summary><form id="profile"><label for="name">Rabbit name</label><input id="name" maxlength="16" pattern="[A-Za-z0-9 -]{1,16}" required value="Mochi"><p class="muted">Save to set the device to your phone's current timezone offset. Network time must be available for the day/night cycle.</p><button>Save profile &amp; local time</button></form></details>
<details><summary>Wi-Fi settings</summary><p class="muted">Only configure on a trusted local network. Credentials stay on your device.</p><form id="wifi"><label for="ssid">Network name (2.4 GHz)</label><input id="ssid" maxlength="32" required><label for="password">Network password</label><input id="password" type="password" maxlength="63" autocomplete="off"><button>Save &amp; reconnect</button></form></details>
<details id="motionStudio"><summary>Motion controls</summary>
<p class="muted">Lean PocketPal to browse. The dot shows the current angle: left/right moves through a list, forward previews or opens, and back returns. The strongest direction wins on a diagonal lean. Return the dot to centre before the next move. Motion never confirms a task, habit, reminder or focus session.</p>
<div id="motionStatus" role="status" class="motion-status">Open to check the sensor.</div>
<div class="motion-pad" id="motionPad" role="img" aria-label="Live motion direction pad">
  <span class="pad-label pad-north">BACK</span><span class="pad-label pad-south">OPEN</span>
  <span class="pad-label pad-west">PREV</span><span class="pad-label pad-east">NEXT</span>
  <span class="pad-neutral" aria-hidden="true"></span><i id="motionPoint" hidden></i>
</div>
<div class="holdrow"><div class="holdbar"><div id="motionHold"></div></div><span id="motionEvent" class="motion-event" hidden></span></div>
<p class="muted" id="motionHoldHint">Lean past the centre zone and hold briefly. Centre again before the next step.</p>
<details class="motion-debug"><summary>Sensor diagnostics</summary><p class="muted" id="motionCounters">--</p><p class="muted" id="motionAngles">Roll -- · Pitch --</p></details>
<form id="motionForm"><label><input id="motionEnabled" type="checkbox"> Use motion input</label><label for="motionSensitivity">Response</label><select id="motionSensitivity"><option value="0">Gentle - a larger lean, slower response</option><option value="1">Balanced - forgiving everyday response</option><option value="2">Quick - smallest lean, fastest response</option></select><button type="submit">Save motion settings</button><button type="button" id="motionRecenter">Set current pose as centre</button></form>
<ul class="gestures"><li><b>Lean left / right</b><span>Move one item. A short centre return unlocks the next step.</span></li><li><b>Lean forward</b><span>Preview or open the selected destination. It never commits an action.</span></li><li><b>Lean back</b><span>Return one level.</span></li><li><b>Diagonal lean</b><span>The strongest axis is used once; the other direction is ignored until you centre.</span></li><li><b>Pick up / set down</b><span>Your rabbit notices and settles. Works during focus too.</span></li><li><b>Focus dial</b><span>Lean left/right to choose duration; the physical button starts the session.</span></li></ul>
<small class="muted">Response is stored separately from your rabbit and productivity save. Expand Sensor diagnostics only when troubleshooting the assembled device.</small></details><details><summary>Physical controls &amp; display</summary><p class="muted">At home: tap to pet; double tap opens the menu; hold opens Focus. Four main areas: Rabbit, Today, World and Device. In menus: tap next, double tap select, hold back to your previous choice. Hold at home for Focus. Menus close after 45 seconds.</p><label for="brightness">OLED brightness</label><select id="brightness"><option value="30">Dim</option><option value="90">Normal</option><option value="180">Bright</option></select><button id="brightnessApply" type="button">Apply brightness</button><p class="muted">Use Safari for typing names, Wi-Fi credentials, habit setup and detailed history.</p></details><footer>PocketPal / Little wins preview · No app or cloud required.</footer></main>
<script>
const $=id=>document.getElementById(id),ctx=$('room').getContext('2d'),palette=['','#4b3028','#fff3df','#ec9299','#eac8af'];
const reduced=matchMedia('(prefers-reduced-motion: reduce)').matches,statNames={happiness:'Happiness',energy:'Energy',fullness:'Fullness',bond:'Friendship'},bars={},sprites=new Map(),loading=new Set();
let state=null,busy=false,reading=false,epoch=0,online=false,poseAt=0,manifest=null,lastImage=null,manifestPending=null;const clipCache=new Map(),clipLoading=new Set();
for(const [key,name] of Object.entries(statNames)){const el=document.createElement('div');el.className='stat';el.innerHTML='<span></span><span></span><div class="track" role="presentation"><div class="fill"></div></div>';el.children[0].textContent=name;$('stats').append(el);bars[key]=el}
const paletteRGB=palette.map(c=>c?[parseInt(c.slice(1,3),16),parseInt(c.slice(3,5),16),parseInt(c.slice(5,7),16)]:null);
const roomCanvas=document.createElement('canvas');roomCanvas.width=128;roomCanvas.height=64;const roomCtx=roomCanvas.getContext('2d');
const frameCache=new Map();let rc=ctx,roomKey='',lastComposite='';
function rect(x,y,w,h,c){rc.fillStyle=c;rc.fillRect(x,y,w,h)}
function tripActive(){return !!(workState&&workState.tripDeadline&&(!workState.utc||workState.tripDeadline>workState.utc+Math.floor((performance.now()-workAt)/1000))&&!workState.focusDeadline)}
// Decode a packed 800-byte frame once into an offscreen canvas; per-frame work
// after that is a single drawImage instead of 1600 fillRect calls.
function frameCanvas(pixels){
    let fc=frameCache.get(pixels);if(fc)return fc;
    fc=document.createElement('canvas');fc.width=40;fc.height=40;
    const fg=fc.getContext('2d'),img=fg.createImageData(40,40),d=img.data;
    for(let p=0;p<1600;p++){const v=pixels.charCodeAt(p>>1)-65,c=p%2?v%5:Math.floor(v/5);if(c){const o=p*4,rgb=paletteRGB[c];d[o]=rgb[0];d[o+1]=rgb[1];d[o+2]=rgb[2];d[o+3]=255}}
    fg.putImageData(img,0,0);frameCache.set(pixels,fc);return fc;
}
function cacheRoom(night,nowMs){
    const trip=tripActive(),key=trip?'trip'+workState.destination:night+'|'+Math.floor((nowMs||0)/420)+'|'+(workState?workState.equipped:0)+'|'+(workState?workState.placed:0);
    if(key===roomKey)return;roomKey=key;
    rc=roomCtx;drawRoom(night,nowMs);rc=ctx;
}
function burrowHeart(x,y,c){
    rect(x,y,2,2,c);rect(x+4,y,2,2,c);rect(x-1,y+2,8,2,c);rect(x,y+4,6,2,c);rect(x+1,y+6,4,1,c);
}
function burrowSparkle(x,y,c){
    rect(x+2,y,1,1,c);rect(x,y+2,1,1,c);rect(x+1,y+1,3,3,c);rect(x+2,y+4,1,1,c);rect(x+4,y+2,1,1,c);
}
function drawRoom(night,nowMs){
    const step=Math.floor((nowMs||0)/420),sway=[0,1,0,-1][step%4],twinkle=step%3!==0;
    if(tripActive()){
        const d=workState.destination;rect(0,0,128,64,d===2?'#777a9d':'#c4d5b5');rect(0,49,128,15,d===2?'#637c91':'#a3b27f');
        for(let x=5;x<128;x+=19){if(d===0){rect(x,40,1,9,'#637951');rect(x-2,37,5,4,'#fff0c2')}else if(d===1){rect(x,30,3,19,'#795f55');rect(x-6,15,15,20,'#67855b')}else rect(x,42+(x%5),12,1,'#c1d3d5')}
        return;
    }

    const wall=night?'#746b80':'#efddc8',floor=night?'#88747d':'#cba386',trim=night?'#4b4055':'#755247';
    const glass=night?'#505873':'#c5dfd2',leaf=night?'#6f8878':'#809a68',pink=night?'#b68192':'#d99091';
    rect(0,0,128,64,wall);
    // Tiny wallpaper flecks frame the rabbit instead of competing with it.
    for(let x=40;x<94;x+=13){rect(x,11,1,1,night?'#c2b4c5':'#d7bfa7');rect(x+1,12,1,1,night?'#c2b4c5':'#d7bfa7')}
    rect(0,48,128,2,trim);rect(0,50,128,14,floor);
    for(let x=12;x<128;x+=25)rect(x,53,1,11,night?'#705c68':'#b68c75');

    // Woven rug, with a stitched edge and a tiny heart.
    rect(28,48,72,6,trim);rect(30,49,68,4,pink);
    rect(33,49,7,1,'#f7e5d1');rect(87,49,7,1,'#f7e5d1');
    burrowHeart(36,47,'#fff2df');burrowHeart(87,47,'#fff2df');

    // Window with curtains and a changing day/night view.
    rect(3,11,33,28,trim);rect(6,14,27,22,'#f4e8d7');rect(8,16,23,18,glass);
    if(night){
        rect(23,17,6,6,'#fff0b6');rect(26,16,5,5,glass);
        rect(11,19,1,1,'#fff0b6');rect(15,23,1,1,'#fff0b6');rect(29,29,1,1,'#fff0b6');
        if(twinkle)burrowSparkle(11,26,'#fff0b6');
    }else{
        rect(23,17,5,5,'#f5cf83');rect(24,15,3,1,'#f5cf83');rect(24,23,3,1,'#f5cf83');
        rect(10,20,6,2,'#fff4df');rect(12,18,4,2,'#fff4df');
        rect(9,29,22,4,leaf);rect(9,30,8,3,'#9bb483');rect(21,28,10,5,'#6f946f');
    }
    rect(18,16,2,18,trim);rect(8,24,23,2,trim);
    rect(5,13,4,21,pink);rect(30,13,4,21,pink);
    rect(5,14,5,4,'#e9aaa3');rect(29,14,5,4,'#e9aaa3');
    rect(6,32,3,2,trim);rect(30,32,3,2,trim);

    // Framed keepsake on the right wall.
    rect(103,11,22,18,trim);rect(105,13,18,14,night?'#a69aad':'#f8ead6');
    burrowHeart(111,17,pink);rect(109,25,11,1,leaf);

    // A leafy windowsill plant gently sways.
    rect(13,38,2,7,trim);
    rect(10+sway,34,5,3,leaf);rect(15+sway,32,5,4,leaf);rect(8+sway,38,5,3,leaf);
    rect(7,44,15,8,trim);rect(9,45,11,6,'#c47f83');rect(10,46,9,1,'#f0c6b6');
    rect(18+sway,31,2,2,'#efb8a1');

    // A soft little bed and a carrot toy at the edge of the rug.
    rect(101,40,26,13,trim);rect(103,42,22,8,'#be8586');rect(104,42,8,4,'#fff0df');
    rect(116,43,7,4,'#d79a96');rect(116,48,7,1,'#805e55');
    const bob=step%4===0?1:0;
    rect(91,45-bob,3,4,'#e99c72');rect(92,43-bob,1,3,leaf);rect(89,49,7,1,trim);

    // Existing unlocks keep their original flags and placements.
    const decor=workState?workState.equipped:0,crafted=workState?workState.placed:0;
    if(decor&1){rect(94,36,2,7,trim);rect(90,42,10,2,trim);rect(89,29,11,7,'#f3cf8a');rect(91,31,7,3,'#fff0c7')}
    if(decor&2){rect(99,13,26,2,trim);rect(99,30,26,2,trim);rect(100,14,2,16,trim);rect(123,14,2,16,trim);
        for(let x=102,i=0;x<121;x+=5,i++)rect(x,18,4,12,['#c9856e',leaf,'#e7b4ae','#a88779'][i%4])}
    if(decor&4){rect(7+sway,36,4,3,'#e98fa2');rect(15+sway,34,4,3,'#f6d28c')}
    if(crafted&1){rect(38,14,8,2,leaf);rect(36,16,2,5,leaf);rect(46,16,2,5,leaf);rect(38,21,8,2,leaf);burrowHeart(39,16,pink)}
    if(crafted&2){rect(22,43,12,3,trim);rect(23,46,2,6,trim);rect(31,46,2,6,trim)}
    if(crafted&4){rect(87,10,11,1,trim);const swing=step%2;rect(89+swing,11,1,8,trim);rect(94-swing,11,1,10,trim);rect(98+swing,11,1,7,trim);rect(88,19,3,2,'#f3ddbf')}

    // Occasional firefly-like glints make the room feel awake without visual noise.
    if(twinkle){burrowSparkle(40,33,night?'#fff0b6':'#d38e91');burrowSparkle(91,31,night?'#fff0b6':'#d38e91')}
}
async function loadManifest(){
    if(manifest)return;
    if(manifestPending)return manifestPending;
    manifestPending=(async()=>{const r=await fetch('/api/animation',{cache:'no-store'});if(!r.ok)throw Error('Animation data unavailable');
    manifest=await r.json();const sel=$('clipSelect');sel.replaceChildren();
    manifest.forEach((c,i)=>{const o=document.createElement('option');o.value=i;o.textContent=c.name;sel.append(o)});})();try{await manifestPending}finally{manifestPending=null}
}
async function loadClip(id){
    if(!manifest||!manifest[id]||clipCache.has(id)||clipLoading.has(id))return;
    clipLoading.add(id);const controller=new AbortController(),timer=setTimeout(()=>controller.abort(),5000);
    try{const r=await fetch('/api/clip?id='+id,{cache:'no-store',signal:controller.signal});if(!r.ok)throw Error();const data=await r.text(),count=manifest[id].steps.length;if(data.length!==count*800||!/^[A-Y]+$/.test(data))throw Error();clipCache.set(id,Array.from({length:count},(_,i)=>data.slice(i*800,(i+1)*800)))}
    catch(e){}finally{clearTimeout(timer);clipLoading.delete(id)}
}
function sampleClip(c,ms){let t=Math.min(Math.max(0,ms),c.total-1);for(let i=0;i<c.steps.length;i++){const k=c.steps[i];if(t<k[1]){const next=c.steps[i+1],travel=k[3]+(next?Math.trunc((next[3]-k[3])*t/k[1]):0),d=next?(next[2]-k[2])*t/k[1]:0,lift=k[2]+Math.sign(d)*Math.floor(Math.abs(d)+0.5);return {i,lift,travel}}t-=k[1]}const k=c.steps[c.steps.length-1];return {i:c.steps.length-1,lift:k[2],travel:k[3]}}
function draw(){
    cacheRoom(state&&state.night,reduced?0:performance.now());
    if(state){
        const c=manifest&&manifest[state.clip],art=clipCache.get(state.clip);
        if(c&&art){
            const t=state.phaseMs+(!reduced&&online?performance.now()-poseAt:0),k=sampleClip(c,t);
            const x=state.from+Math.trunc((state.to-state.from)*k.travel/100);
            lastImage={clip:state.clip,i:k.i,pixels:art[k.i],x,y:12+k.lift,flip:state.flip,lift:k.lift};
        }
    }
    // Composite only when something visual changed; idle rAF ticks do no canvas work.
    const activity=state?state.activity:'';
    const key=roomKey+(lastImage?'|'+lastImage.clip+','+lastImage.i+','+lastImage.x+','+lastImage.y+','+lastImage.flip+','+lastImage.lift+','+activity:'|empty');
    if(key===lastComposite)return;lastComposite=key;
    ctx.drawImage(roomCanvas,0,0);
    if(!lastImage)return;
    const {pixels,x,y,flip,lift}=lastImage;
    if(lift<0){const w=18+lift;rect(x+20-Math.floor(w/2),50,w,1,'#a88779')}
    const fc=frameCanvas(pixels);
    if(flip){ctx.save();ctx.translate(x+40,y);ctx.scale(-1,1);ctx.drawImage(fc,0,0);ctx.restore()}
    else ctx.drawImage(fc,x,y);
    if(activity==='Feeling loved'){const h=x+31;rect(h,8,2,2,'#d27885');rect(h+3,8,2,2,'#d27885');rect(h,10,5,1,'#d27885');rect(h+1,11,3,1,'#d27885');rect(h+2,12,1,1,'#d27885')}
    if(activity==='Sleeping'){ctx.fillStyle='#795b75';ctx.font='7px monospace';ctx.fillText('z Z',x+27,15)}
}
async function api(path,body){
    const controller=new AbortController();const timeout=setTimeout(()=>controller.abort(),8000);
    try{const res=await fetch(path,{method:body?'POST':'GET',headers:body?{'Content-Type':'application/x-www-form-urlencoded','X-PocketPal':'1'}:{},body:body?new URLSearchParams(body):undefined,cache:'no-store',signal:controller.signal});if(!res.ok)throw Error('Device returned '+res.status);return await res.json()}finally{clearTimeout(timeout)}
}


let wxBusy=false,wxLast=0;
const wxLabel=c=>c===0?'Clear':c<=3?'Cloudy':c===45||c===48?'Fog':c>=95?'Thunderstorm':c>=71&&c<=77||c===85||c===86?'Snow':c>=51&&c<=67||c>=80&&c<=82?'Rain':'Unknown';
function showWeather(s,form=false){if(form){$('weatherEnabled').checked=s.enabled;$('weatherLat').value=s.lat;$('weatherLon').value=s.lon}$('weatherStatus').textContent=!s.enabled?'Weather off':s.fresh?wxLabel(s.code)+' · '+s.temp+'°C'+(s.rain<=100?' · '+s.rain+'% precipitation next hour':''):'Waiting for fresh weather / Internet and clock sync';}
async function refreshWeather(form=false){if(wxBusy||document.hidden)return;wxBusy=true;try{const s=await api('/api/weather');showWeather(s,form);if(!s.enabled||s.fresh||Date.now()-wxLast<120000)return;wxLast=Date.now();const url='https://api.open-meteo.com/v1/forecast?latitude='+s.lat+'&longitude='+s.lon+'&current=temperature_2m,weather_code,is_day&hourly=precipitation_probability&forecast_hours=4&timezone=GMT&timeformat=unixtime';const controller=new AbortController();const timer=setTimeout(()=>controller.abort(),7000);try{const response=await fetch(url,{signal:controller.signal,cache:'no-store'});if(!response.ok)return;const d=await response.json(),c=d.current,h=d.hourly,i=h.time.findIndex(t=>t>c.time),rain=i>=0&&Number.isInteger(h.precipitation_probability[i])?h.precipitation_probability[i]:255;if(!Number.isFinite(c.temperature_2m)||!Number.isInteger(c.weather_code))return;showWeather(await api('/api/weather-sync',{generation:s.generation,temp:Math.round(c.temperature_2m)+90,code:c.weather_code,rain,day:c.is_day?1:0}))}finally{clearTimeout(timer)}}catch(e){if(form)$('weatherStatus').textContent='Weather unavailable; check network and device clock.'}finally{wxBusy=false}}
$('weatherStudio').addEventListener('toggle',()=>{if($('weatherStudio').open)refreshWeather(true)});
$('weatherIslamabad').onclick=()=>{$('weatherLat').value='33.6844';$('weatherLon').value='73.0479';$('weatherEnabled').checked=true};
$('weatherForm').onsubmit=async e=>{e.preventDefault();if(wxBusy)return;wxBusy=true;try{const s=await api('/api/weather',{enabled:$('weatherEnabled').checked?1:0,lat:Math.round(Number($('weatherLat').value)*10000)+900000,lon:Math.round(Number($('weatherLon').value)*10000)+1800000});showWeather(s,true);wxLast=0}catch(e){$('weatherStatus').textContent='Location save not confirmed.'}finally{wxBusy=false;refreshWeather()}};
setInterval(()=>refreshWeather(),60000);

let hapticState=null,hapticBusy=false;
const hapticNames=['Off','Tick','Click','Knock','Error','Heartbeat','Celebrate','Soft landing','Munch','Departure','Water','Craft','Fish bite','Focus complete','Reminder'];
for(let i=1;i<hapticNames.length;i++){const o=document.createElement('option');o.value=i;o.textContent=hapticNames[i];$('hapticPattern').append(o)}$('hapticPattern').value='3';
function hapticLabels(){$('hapticIntensityVal').textContent=$('hapticIntensity').value+'%';$('hapticAmplitudeVal').textContent=$('hapticAmplitude').value+' µs'}
$('hapticIntensity').oninput=hapticLabels;$('hapticAmplitude').oninput=hapticLabels;
function showHaptics(s){
    hapticState=s;
    for(const [id,key] of [['Enabled','enabled'],['Web','web'],['Ambient','ambient'],['Quiet','quiet'],['Instant','instant']])$('haptic'+id).checked=s[key];
    for(const [id,key] of [['Intensity','intensity'],['Profile','profile'],['Kick','kick'],['Center','center'],['Amplitude','amplitude']])$('haptic'+id).value=s[key];
    hapticLabels();$('hapticPreview').disabled=!s.ready||!s.enabled;$('hapticStatus').textContent=!s.ready?'Actuator scheduler unavailable':s.enabled?'Enabled · saved settings loaded':'Disabled';
}
async function loadHaptics(){if(hapticBusy)return;hapticBusy=true;try{showHaptics(await api('/api/haptics'))}catch(e){$('hapticStatus').textContent='Settings unavailable; reconnect to PocketPal.'}finally{hapticBusy=false}}
function hapticBody(){const b={};for(const [id,key] of [['Enabled','enabled'],['Web','web'],['Ambient','ambient'],['Quiet','quiet'],['Instant','instant']])b[key]=$('haptic'+id).checked?1:0;for(const [id,key] of [['Intensity','intensity'],['Profile','profile'],['Kick','kick'],['Center','center'],['Amplitude','amplitude']])b[key]=$('haptic'+id).value;return b}
async function saveHaptics(disable=false){if(hapticBusy)return;hapticBusy=true;try{const b=disable?{...(hapticState||await api('/api/haptics')),enabled:false}:hapticBody();for(const k of ['enabled','web','ambient','quiet','instant'])b[k]=b[k]?1:0;showHaptics(await api('/api/haptics',b));$('hapticStatus').textContent=disable?'Haptics disabled.':'Calibration saved. Preview uses these values.'}catch(e){$('hapticStatus').textContent='Change not confirmed; reload settings before retrying.'}finally{hapticBusy=false}}
$('hapticStudio').addEventListener('toggle',()=>{if($('hapticStudio').open)loadHaptics()});
$('hapticForm').onsubmit=e=>{e.preventDefault();saveHaptics()};
$('hapticOff').onclick=()=>saveHaptics(true);
let motionBusy=false,motionTimer=null,motionSnap=null,motionAt=0,motionEvents=0,motionEventTimer=null,motionLastHint='',motionLastPct=-1;
const clampMotion=v=>Math.max(-27,Math.min(27,Number(v)||0));
function drawMotionPad(s){
    const usable=s.ready&&s.enabled&&s.armed;
    const point=$('motionPoint');point.hidden=!usable;
    if(!usable)return;
    const x=50+clampMotion(s.roll)*100/60;
    const y=50-clampMotion(s.pitch)*100/60;
    point.style.left=x+'%';point.style.top=y+'%';
    $('motionPad').setAttribute('aria-label','Live tilt: roll '+s.roll+' degrees, pitch '+s.pitch+' degrees');
}
// Live hold cue between polls: quiet time keeps accruing while the pose holds,
// so the bar and hint animate from the last snapshot instead of stepping 4x/s.
function motionFrame(){
    const s=motionSnap;if(!s)return;
    const still=s.ready&&s.enabled&&s.armed&&s.still>0?s.still+(performance.now()-motionAt):0;
    const rollHot=Math.abs(s.roll)>=s.enter,pitchHot=Math.abs(s.pitch)>=s.enter;
    let pct=0,hint='Lean left or right to browse. Forward opens; back returns.';
    if(!s.ready)hint='No motion sensor detected. Button and touch controls still work.';
    else if(!s.enabled)hint='Motion is off. Turn it on below to use tilt controls.';
    else if(!s.armed){pct=s.need?Math.min(100,s.progress*100/s.need):0;hint='Keep PocketPal resting still while it finds centre ('+s.progress+'/'+s.need+').'}
    else if(!s.navAllowed)hint='Focus is active. Tilt navigation is paused until it ends.';
    else if(s.axisLocked){
        const neutral=(s.neutralFor||0)+(s.neutralFor>0?performance.now()-motionAt:0);
        pct=Math.min(100,neutral*100/100);
        hint='Return the dot to the centre before the next step.';
    }else if(rollHot||pitchHot){
        pct=Math.min(100,still*100/s.settle);
        const useRoll=s.axis===1||(s.axis!==2&&Math.abs(s.roll)>=Math.abs(s.pitch));
        const dir=useRoll?(s.roll>0?'Tilt right':'Tilt left'):(s.pitch>0?'Lean back to return':'Lean forward to open');
        hint=pct>=100?dir+' registered. Centre again to unlock the next move.':dir+' · steady '+Math.round(pct)+'%';
    }
    if(pct!==motionLastPct){motionLastPct=pct;$('motionHold').style.width=pct+'%'}
    if(hint!==motionLastHint){motionLastHint=hint;$('motionHoldHint').textContent=hint}
}
function showMotion(s){
    const first=!motionSnap;motionSnap=s;motionAt=performance.now();
    $('motionEnabled').checked=s.enabled;$('motionSensitivity').value=String(s.sensitivity);
    $('motionStatus').textContent=!s.ready?'Sensor not found · check SDA, SCL, power and ground.'
        :!s.enabled?'Motion input is off.'
        :!s.armed?'Finding centre · keep the device still.'
        :!s.navAllowed?'Paused during focus.'
        :s.axisLocked?'Return to centre to unlock the next move.'
        :'Ready · lean left/right to browse.';
    drawMotionPad(s);
    $('motionCounters').textContent='Samples '+s.samples+' · events '+s.events+' · gated '+s.gated+' · coalesced '+s.coalesced+' · bus faults '+s.faults;
    $('motionAngles').textContent='Roll '+(s.roll>0?'+':'')+s.roll+'° · Pitch '+(s.pitch>0?'+':'')+s.pitch+'°';
    $('motionRecenter').disabled=!s.ready||!s.enabled;
    if(!first&&s.events>motionEvents&&s.event){const chip=$('motionEvent');chip.textContent=s.event+' ✓';chip.hidden=false;clearTimeout(motionEventTimer);motionEventTimer=setTimeout(()=>{chip.hidden=true},1600)}
    motionEvents=s.events;
    motionFrame();
}
async function loadMotion(){if(motionBusy||document.hidden)return;motionBusy=true;try{showMotion(await api('/api/motion'))}catch(e){$('motionStatus').textContent='Motion state unavailable; reconnect to PocketPal.'}finally{motionBusy=false}}
async function saveMotion(){if(motionBusy)return;motionBusy=true;try{showMotion(await api('/api/motion',{enabled:$('motionEnabled').checked?1:0,sensitivity:$('motionSensitivity').value}))}catch(e){$('motionStatus').textContent='Could not save motion settings.'}finally{motionBusy=false}}
// 250 ms while open: the hold window is 180-400 ms, so 1 s polling could never
// show it. The endpoint is a small bounded snapshot; rAF smooths between polls.
$('motionStudio').addEventListener('toggle',()=>{if($('motionStudio').open){loadMotion();motionTimer=setInterval(loadMotion,100)}else{clearInterval(motionTimer);motionTimer=null}});
$('motionForm').onsubmit=e=>{e.preventDefault();saveMotion()};
$('motionRecenter').onclick=async()=>{if(motionBusy)return;motionBusy=true;try{showMotion(await api('/api/motion-recenter',{}))}catch(e){$('motionStatus').textContent='Could not re-centre; is motion input on?'}finally{motionBusy=false}};

$('hapticPreview').onclick=async()=>{if(hapticBusy)return;hapticBusy=true;try{await api('/api/haptic-preview',{effect:$('hapticPattern').value});$('hapticStatus').textContent='Preview requested · safety limits may suppress repeated pulses.'}catch(e){$('hapticStatus').textContent='Preview unavailable. Check settings or pause focus.'}finally{hapticBusy=false}};
let seenFeedback=null;
function showFeedback(s){if(seenFeedback===null){seenFeedback=s.feedbackSerial;return}if(seenFeedback===s.feedbackSerial)return;seenFeedback=s.feedbackSerial;if(!s.feedback)return;$('notice').textContent=s.feedback;const el=$('notice');el.classList.remove('feedback-flash');void el.offsetWidth;el.classList.add('feedback-flash')}

function show(s){
    poseAt=performance.now();showFeedback(s);
    const first=!state;state=s;online=true;
    $('status').classList.toggle('error',s.saveStatus==='error');$('status').textContent=s.saveStatus==='error'?'Save failed':s.saveStatus==='pending'?'Connected / saving':'Connected / saved';
    $('petname').textContent=s.name;$('activity').textContent=s.activity;$('mood').textContent=s.mood;
    $('growth').textContent=s.stage+' / '+Math.floor(s.ageMinutes/1440)+' powered-on days';$('personality').textContent=s.personality;$('xp').textContent=s.xp+' XP';
    if(first)$('name').value=s.name;
    for(const [key,el] of Object.entries(bars)){el.children[1].textContent=s[key]+'%';el.querySelector('.fill').style.width=s[key]+'%'}
    $('presence').textContent='Last reported: '+s.presence+'. Manual signal; expires after 12 hours or restart.';
    for(const b of document.querySelectorAll('[data-presence]'))b.setAttribute('aria-pressed',String(s.presence.toLowerCase()===b.dataset.presence));
    if(manifest)loadClip(s.clip);else loadManifest().then(()=>loadClip(s.clip)).catch(()=>{});
    if(!s.zoneSet)$('notice').textContent='Save your profile to enable the local day/night cycle.';
}
function offline(){online=false;$('status').classList.add('error');$('status').textContent='Disconnected'}
async function refresh(){if(busy||reading)return;reading=true;const generation=epoch;try{const s=await api('/api/state');if(generation===epoch&&!busy)show(s)}catch(e){if(generation===epoch&&!busy)offline()}finally{reading=false}}
const buttons=[...document.querySelectorAll('[data-action],[data-presence]')];
async function mutate(path,body,message){
    if(busy)return;busy=true;++epoch;buttons.forEach(x=>x.disabled=true);
    try{const s=await api(path,body);show(s);$('notice').textContent=s.saveStatus==='error'?'Change applied, but save failed. Keep PocketPal powered on.':message}
    catch(e){$('notice').textContent='Could not complete action. Try again.'}
    finally{busy=false;buttons.forEach(x=>x.disabled=false)}
}
for(const b of buttons)b.addEventListener('click',()=>b.dataset.action?mutate('/api/action',{action:b.dataset.action},'A little moment together.'):mutate('/api/presence',{state:b.dataset.presence},'Presence updated.'));
$('profile').addEventListener('submit',e=>{e.preventDefault();mutate('/api/profile',{name:$('name').value,offset:String(-new Date().getTimezoneOffset())},'Profile saved. Timezone updated.')});
$('wifi').addEventListener('submit',async e=>{e.preventDefault();if(busy)return;busy=true;++epoch;const b=e.target.querySelector('button');b.disabled=true;try{await api('/api/wifi',{ssid:$('ssid').value,password:$('password').value});$('password').value='';$('notice').textContent='Reconnecting. Join your home network and open the OLED address.';offline()}catch(e){$('notice').textContent='Could not save Wi-Fi.';b.disabled=false}finally{busy=false}});
$('preview').addEventListener('click',()=>mutate('/api/preview',{id:$('clipSelect').value},'Preview playing on the OLED.'));
let lastDraw=0;function animate(t){if(!document.hidden&&(!reduced||t-lastDraw>=500)){lastDraw=t;draw()}if(!document.hidden&&$('motionStudio').open)motionFrame();requestAnimationFrame(animate)}
draw();refresh();setInterval(()=>{if(!document.hidden)refresh()},400);requestAnimationFrame(animate);
// Fetch the current clip first; then warm one uncached clip per interval, never fan out.
// 2 s spacing keeps background warming from competing with state polls on the
// single-threaded device server; the active clip is still fetched on demand.
setInterval(()=>{if(document.hidden||busy||!online||!manifest||clipLoading.size)return;const next=manifest.findIndex((_,i)=>!clipCache.has(i));if(next>=0)loadClip(next)},2000);

var workState=null;let workBusy=false,workReading=false,workEpoch=0,workAt=0;
const wnotice=$('workNotice');
for(const [i,d] of ['M','T','W','T','F','S','S'].entries()){const l=document.createElement('label'),c=document.createElement('input');c.type='checkbox';c.checked=true;c.value=1<<i;l.append(c,document.createTextNode(d));$('weekdays').append(l)}
function workButton(label,click,disabled=false){const b=document.createElement('button');b.type='button';b.textContent=label;b.disabled=disabled;b.onclick=click;return b}

let worldSignature='';
const worldNames=['Heart','Carrot','Fish'];
function worldRow(title,detail,button){const r=document.createElement('div'),d=document.createElement('div'),a=document.createElement('strong'),b=document.createElement('small');r.className='shoprow';a.textContent=title;b.textContent=detail;d.append(a,b);r.append(d);if(button)r.append(button);return r}
function readyAt(s,deadline){return !!(s.utc&&deadline&&s.utc>=deadline)}
function renderWorld(s){
    const key=JSON.stringify([s.revision,s.clockReady,s.plots.map(p=>readyAt(s,p.deadline)),readyAt(s,s.fishingDeadline)]);
    if(key===worldSignature)return;worldSignature=key;
    const garden=$('gardenList'),lake=$('lakeList'),craft=$('craftList'),game=$('gameList');
    garden.replaceChildren();lake.replaceChildren();craft.replaceChildren();game.replaceChildren();
    const grid=document.createElement('div');grid.className='garden-grid';
    for(const [i,plot] of s.plots.entries()){
        const bed=document.createElement('div'),title=document.createElement('strong'),canvas=document.createElement('canvas'),meta=document.createElement('small');bed.className='garden-bed';title.textContent='Plot '+(i+1);canvas.width=40;canvas.height=26;canvas.className='world-art';canvas.dataset.plot=i;meta.dataset.plotTimer=i;
        const ready=readyAt(s,plot.deadline),op=!plot.deadline?'plant':ready?'harvest':'water';
        meta.textContent=!plot.deadline?s.items[1]+' seeds available':ready?'Ready to harvest':plot.watered?'Watered':'Growing';
        bed.append(title,canvas,meta,workButton(op==='plant'?'Plant':op==='harvest'?'Harvest':'Water',()=>workMutate(op,{slot:i}),!s.clockReady||(op==='plant'&&!s.items[1])||(op==='water'&&plot.watered)));grid.append(bed)
    }
    garden.append(grid,worldRow('Carrots',s.carrots+' harvested',workButton('Feed rabbit',()=>workMutate('carrotFeed'),!s.carrots)));
    const tank=document.createElement('div'),cv=document.createElement('canvas'),caption=document.createElement('div');tank.className='fish-tank';cv.width=128;cv.height=36;cv.id='fishTank';caption.className='world-caption';caption.textContent=['Minnow','Goldfish','Moon koi'].map((n,i)=>n+' ×'+s.fish[i]).join(' · ');tank.append(cv,caption);
    const ready=readyAt(s,s.fishingDeadline),fishButton=workButton(!s.fishingDeadline?'Cast line':ready?'Reel in':'Waiting',()=>workMutate(s.fishingDeadline?'reel':'cast'),!s.clockReady||!!(s.fishingDeadline&&!ready));
    const row=worldRow('Fishing',!s.fishingDeadline?'Two-minute cast':ready?'A bite!':'Waiting for a bite',fishButton);row.querySelector('small').id='fishTimer';lake.append(row,tank);
    const recipes=[['Flower wreath','2 daisy + 1 reed',s.items[2]>=2&&s.items[7]>=1],['Wooden stool','2 pinecone + 1 acorn',s.items[3]>=2&&s.items[5]>=1],['Shell chime','2 moon shell + 1 reed',s.items[8]>=2&&s.items[7]>=1]];
    for(const [i,r] of recipes.entries()){const bit=1<<i,owned=!!(s.crafted&bit),placed=!!(s.placed&bit);craft.append(worldRow(r[0],owned?(placed?'Placed in burrow':'Owned'):r[1],workButton(owned?(placed?'Remove':'Place'):'Craft',()=>workMutate(owned?'craftToggle':'craft',{slot:i}),!owned&&!r[2])))}
    const phase=s.gamePhase;
    const info=document.createElement('p');info.className='muted';info.textContent=phase===1?'Memorize these three symbols in order.':phase===2?'Repeat the pattern · '+s.gameIndex+'/3 correct':phase===3?'Well done!':phase===4?'Not quite. Try again whenever you like.':'Remember a three-symbol sequence. Up to three rewarded wins per day.';game.append(info);
    if(phase===1||phase===2){const symbols=document.createElement('div');symbols.className='memory-symbols';if(phase===1){for(const i of s.gameSymbols){const tag=document.createElement('span');tag.textContent=worldNames[i];symbols.append(tag)}}else for(const [i,name] of worldNames.entries())symbols.append(workButton(name,()=>workMutate('gameGuess',{slot:i}),!s.clockReady));game.append(symbols);if(phase===1)game.append(workButton('Ready',()=>workMutate('gameRecall'),!s.clockReady));game.append(workButton('Reset',()=>workMutate('gameReset')))}
    else game.append(workButton('Play',()=>workMutate('gameStart'),!s.clockReady));
    const wins=document.createElement('small');wins.className='world-caption';wins.textContent=s.gameWins+'/3 rewarded wins today';game.append(wins);
}
function animateWorld(){
    const s=workState;if(!s||document.hidden)return;
    const now=performance.now(),utc=s.utc?s.utc+Math.floor((now-workAt)/1000):0,reduced=window.matchMedia('(prefers-reduced-motion: reduce)').matches,t=reduced?0:Math.floor(now/350);
    for(const c of document.querySelectorAll('canvas[data-plot]')){
        const i=Number(c.dataset.plot),p=s.plots[i],g=c.getContext('2d');g.clearRect(0,0,40,26);g.fillStyle='#b88c68';g.fillRect(4,18,32,5);g.fillStyle='#795f55';g.fillRect(7,23,26,2);
        if(p.deadline){const r=utc?Math.max(0,p.deadline-utc):600,stage=r===0?3:r<300?2:1;g.fillStyle='#708551';g.fillRect(19,15-stage*3,2,stage*3+3);g.fillRect(13+(t%2),12-stage,7,3);g.fillRect(21,9-stage,6,3);if(stage===3){g.fillStyle='#d38a50';g.fillRect(16,14,8,5);g.fillRect(18,19,4,3)}}
        const label=document.querySelector('[data-plot-timer="'+i+'"]');if(label&&p.deadline)label.textContent=!utc?'Syncing time':utc>=p.deadline?'Ready to harvest':Math.ceil((p.deadline-utc)/60)+' min · '+(p.watered?'watered':'growing');
    }
    const c=$('fishTank');if(c){const g=c.getContext('2d');g.fillStyle='#b7d0c7';g.fillRect(0,0,128,36);g.fillStyle='#ccb69a';g.fillRect(0,31,128,5);for(let i=0;i<3;i++){if(!s.fish[i])continue;let x=18+i*42+(t%5)-2,y=13+i%2*7+(t+i)%3;g.fillStyle=['#688c8f','#d69562','#e8d4b7'][i];g.fillRect(x-5,y-3,10,6);g.fillRect(x-3,y-4,6,8);g.fillRect(x-9,y-4,4,8);g.fillStyle='#4b3028';g.fillRect(x+3,y-1,1,1)}}
    const f=$('fishTimer');if(f&&s.fishingDeadline)f.textContent=!utc?'Syncing time':utc>=s.fishingDeadline?'A bite!':Math.max(0,s.fishingDeadline-utc)+' seconds left';
}

function renderWork(s){
    const changed=!workState||workState.revision!==s.revision||workState.clockReady!==s.clockReady||workState.coins!==s.coins||workState.focusTaskSlot!==s.focusTaskSlot||!!(workState.tripDeadline&&workState.utc>=workState.tripDeadline)!==!!(s.tripDeadline&&s.utc>=s.tripDeadline);
    workState=s;workAt=performance.now();$('wallet').textContent=s.coins+' coins';$('workClock').textContent=s.clockReady?'Your little daily routine. No penalties for missed days.':'Set your timezone in Rabbit & time settings; waiting for network time.';
    $('questLabel').textContent=s.claimed?'Daily quest claimed':s.done+' / '+s.due+' scheduled habits complete';
    $('questClaim').disabled=!s.clockReady||s.claimed||!s.due||s.done!==s.due;
    const active=!!s.focusDeadline,paused=!!s.paused;$('focusStart').hidden=active||paused;$('focusStart').disabled=!s.clockReady;$('focusCancel').hidden=!active&&!paused;$('focusPause').hidden=!active;$('focusPause').disabled=!s.clockReady;$('focusResume').hidden=!paused;$('focusResume').disabled=!s.clockReady;$('focusMinutes').disabled=active||paused;
    $('focusHint').textContent=active?(s.focusTaskSlot>=0?'Working on: '+((s.tasks.find(t=>t.slot===s.focusTaskSlot)||{}).title||'your selected task')+'. Your rabbit is reading alongside you.':'Reading together — your rabbit will keep you company.'):paused?(s.focusTaskSlot>=0?'Paused · '+((s.tasks.find(t=>t.slot===s.focusTaskSlot)||{}).title||'task focus'):'Session paused. Your rabbit is free to relax.'):'Choose “Focus on this” beside a task to make it the session target.';
    $('weeklyLabel').textContent=s.weeklyClaimed?'Weekly quest claimed':s.weeklyDays+' / 5 daily quests claimed this week';$('weeklyClaim').disabled=!s.clockReady||s.weeklyClaimed||s.weeklyDays<5;
    $('smartReminder').hidden=!s.reminder||s.reminderId<0;$('workReminder').textContent=s.reminder?(s.reminderId>=8?'Habit: ':'Task: ')+s.reminder:'';$('preview').disabled=active;
    renderWorld(s);
    if(!changed)return;
    $('habitList').replaceChildren();$('taskList').replaceChildren();
    if(!s.habits.length)$('habitList').textContent='No habits yet. Add one below.';
    for(const h of s.habits){const r=document.createElement('div');r.className='workrow';const desc=document.createElement('div'),title=document.createElement('strong'),meta=document.createElement('small');title.textContent=h.title;meta.textContent=(h.due?h.progress+' / '+h.target+(h.kind===2?' min':''):'Not scheduled today')+' · '+h.streak+' streak';desc.append(title,meta);r.append(desc);
        if(h.kind===0)r.append(workButton(h.progress?'Undo':'Done',()=>workMutate('habitProgress',{slot:h.slot,value:h.progress?0:1}),!s.clockReady||!h.due));
        else{const input=document.createElement('input');input.type='number';input.min=0;input.max=h.target;input.value=h.progress;input.setAttribute('aria-label','Progress for '+h.title);r.append(input,workButton('Save',()=>workMutate('habitProgress',{slot:h.slot,value:input.value}),!s.clockReady||!h.due))}
        r.append(workButton('Remove',()=>{if(confirm('Remove this habit and its history?'))workMutate('habitRemove',{slot:h.slot})}));$('habitList').append(r);
        const extra=document.createElement('details');extra.className='habitExtra';const summary=document.createElement('summary');summary.textContent='14-day history & reminder';extra.append(summary);
        const grid=document.createElement('div');grid.className='history';for(let offset=13;offset>=0;offset--){const bit=1<<offset,due=!!(h.dueHistory&bit),done=!!(h.doneHistory&bit),date=new Date((s.day-offset)*86400000).toISOString().slice(5,10);const b=workButton(done?'✓':due?'·':'–',()=>workMutate('history',{slot:h.slot,offset,value:done?0:1}),!s.clockReady||!due||offset===0);b.title=date+(done?' completed':due?' scheduled':' not recorded');b.setAttribute('aria-label',b.title);if(done)b.className='complete';grid.append(b)}extra.append(grid);
        const legend=document.createElement('small');legend.textContent='Oldest → today. Tap a past scheduled day to correct it; no additional rewards.';extra.append(legend);
        const rr=document.createElement('div');rr.className='reminderRow';const ri=document.createElement('input');ri.type='time';ri.setAttribute('aria-label','Reminder for '+h.title);ri.value=h.reminder<1440?String(Math.floor(h.reminder/60)).padStart(2,'0')+':'+String(h.reminder%60).padStart(2,'0'):'';rr.append(ri,workButton('Set',()=>{if(ri.value){const [hr,min]=ri.value.split(':').map(Number);workMutate('reminder',{slot:h.slot,value:hr*60+min})}}),workButton('Off',()=>workMutate('reminder',{slot:h.slot,value:1440})));extra.append(rr);$('habitList').append(extra);
    }
    if(!s.tasks.length)$('taskList').textContent='Nothing on your list yet.';
    for(const t of s.tasks){const r=document.createElement('div');r.className='workrow';const d=document.createElement('div');d.textContent=(t.done?'✓ ':'')+t.title;r.append(d);if(!t.done)r.append(workButton('Focus on this',()=>workMutate('focusStart',{minutes:$('focusMinutes').value||25,taskSlot:t.slot}),!s.clockReady||active||paused));r.append(workButton(t.done?'Done':'Finish',()=>workMutate('taskFinish',{slot:t.slot}),t.done||!s.clockReady),workButton('Remove',()=>{if(confirm('Remove this task?'))workMutate('taskRemove',{slot:t.slot})}));$('taskList').append(r);
        if(!t.done){const extra=document.createElement('details');extra.className='habitExtra';const summary=document.createElement('summary');summary.textContent=t.remindAt?'Reminder: '+new Date(t.remindAt*1000).toLocaleString():'Schedule reminder';extra.append(summary);const rr=document.createElement('div');rr.className='reminderRow';const input=document.createElement('input');input.type='datetime-local';input.setAttribute('aria-label','Reminder for '+t.title);if(t.remindAt){const d=new Date(t.remindAt*1000);input.value=new Date(d.getTime()-d.getTimezoneOffset()*60000).toISOString().slice(0,16)}rr.append(input,workButton('Set',()=>{const value=Math.floor(new Date(input.value).getTime()/1000);if(Number.isFinite(value)&&value>=s.utc)workMutate('taskReminder',{slot:t.slot,value});else wnotice.textContent='Choose a future reminder time.'},!s.clockReady),workButton('Off',()=>workMutate('taskReminder',{slot:t.slot,value:0})));extra.append(rr);$('taskList').append(extra)}
    }
    $('brightness').value=String(s.brightness);$('tripList').replaceChildren();$('bagList').replaceChildren();
    const destinations=[['Clover Meadow',5,15],['Whispering Woods',15,30],['Moonlight Lake',30,60]],items=['Clover','Carrot seed','Daisy','Pinecone','Mushroom','Acorn','Pebble','Reed','Moon shell'];
    for(const [i,d] of destinations.entries()){if(s.tripDeadline&&s.destination!==i)continue;const r=document.createElement('div'),info=document.createElement('div'),title=document.createElement('strong'),meta=document.createElement('small');r.className='shoprow';title.textContent=d[0];if(s.tripDeadline)meta.id='tripCountdown';meta.textContent=s.tripDeadline?(s.utc>=s.tripDeadline?'Returned with loot!':'Exploring — '+Math.max(0,Math.ceil((s.tripDeadline-s.utc)/60))+' min left'):d[1]+' min · '+d[2]+' coins + discovery';info.append(title,meta);r.append(info,workButton(s.tripDeadline?'Collect':'Explore',()=>s.tripDeadline?workMutate('tripCollect'):workMutate('tripStart',{slot:i}),!s.clockReady||!!(s.tripDeadline&&s.utc<s.tripDeadline)));$('tripList').append(r)}
    for(const [i,name] of items.entries()){const r=document.createElement('div');r.className='workrow';r.textContent=name+' · '+s.items[i];$('bagList').append(r)}
    $('shopList').replaceChildren();for(const [i,item] of [['Cozy lamp',50],['Bookshelf',75],['Flower pot',100]].entries()){const bit=1<<i,owned=!!(s.owned&bit),on=!!(s.equipped&bit),r=document.createElement('div'),d=document.createElement('div'),title=document.createElement('strong'),meta=document.createElement('small');r.className='shoprow';title.textContent=item[0];meta.textContent=owned?(on?'In your burrow':'Owned'):(item[1]+' coins');d.append(title,meta);r.append(d,workButton(owned?(on?'Remove decor':'Place decor'):'Buy',()=>owned?workMutate('equip',{slot:i,value:on?0:1}):workMutate('buy',{slot:i}),!owned&&s.coins<item[1]));$('shopList').append(r)}
}
async function workRefresh(){if(workBusy||workReading||document.hidden)return;workReading=true;const e=workEpoch;try{const s=await api('/api/productivity');if(e===workEpoch&&!workBusy)renderWork(s)}catch(e){wnotice.textContent='Productivity connection unavailable.'}finally{workReading=false}}
async function workMutate(op,args={}){
    if(!workState||workBusy)return false;workBusy=true;++workEpoch;
    try{const s=await api('/api/productivity',{rev:workState.revision,op,...args});renderWork(s);wnotice.textContent=s.saveStatus==='error'?'Change applied in memory, but saving failed. Keep PocketPal powered on.':'Saved.';return true}
    catch(e){wnotice.textContent='Action not confirmed. Refreshing; check the current state before retrying.';return false}
    finally{workBusy=false;workRefresh()}
}
$('reminderOpen').onclick=()=>{if(!workState)return;const el=$(workState.reminderId>=8?'habitHeading':'taskHeading');if(el)el.scrollIntoView({block:'start',behavior:reduced?'auto':'smooth'})};
$('reminderSnooze').onclick=()=>{if(workState&&workState.reminderId>=0)workMutate('reminderSnooze',{slot:workState.reminderId})};
$('reminderDismiss').onclick=()=>{if(workState&&workState.reminderId>=0)workMutate('reminderDismiss',{slot:workState.reminderId})};
$('habitKind').onchange=()=>{$('habitTarget').value=1;$('habitTarget').disabled=$('habitKind').value==='0'};$('habitKind').onchange();
$('habitForm').onsubmit=async e=>{e.preventDefault();const days=[...$('weekdays').querySelectorAll('input:checked')].reduce((n,c)=>n+Number(c.value),0);if(await workMutate('habitAdd',{title:$('habitTitle').value,kind:$('habitKind').value,days,target:$('habitTarget').value}))$('habitTitle').value=''};
$('taskForm').onsubmit=async e=>{e.preventDefault();if(await workMutate('taskAdd',{title:$('taskTitle').value}))$('taskTitle').value=''};
$('questClaim').onclick=()=>workMutate('questClaim');
$('focusStart').onclick=()=>workMutate('focusStart',{minutes:$('focusMinutes').value});
$('brightnessApply').onclick=()=>workMutate('brightness',{value:$('brightness').value});
$('weeklyClaim').onclick=()=>workMutate('weeklyClaim');
$('focusPause').onclick=()=>workMutate('focusPause');$('focusResume').onclick=()=>workMutate('focusResume');
$('focusCancel').onclick=()=>{if(confirm('Cancel this focus session?'))workMutate('focusCancel')};
function updateFocus(){const s=workState;if(!s)return;const trip=$('tripCountdown');if(trip&&s.tripDeadline&&s.utc){const r=Math.max(0,s.tripDeadline-s.utc-Math.floor((performance.now()-workAt)/1000));trip.textContent=r?'Exploring — '+Math.ceil(r/60)+' min left':'Returned with loot!';}const remain=s.focusDeadline?(s.utc?Math.max(0,s.focusDeadline-s.utc-Math.floor((performance.now()-workAt)/1000)):null):s.paused?s.paused:Number($('focusMinutes').value||25)*60;$('focusTime').textContent=remain===null?'Syncing…':String(Math.floor(remain/60)).padStart(2,'0')+':'+String(remain%60).padStart(2,'0')}
workRefresh();setInterval(workRefresh,2500);setInterval(updateFocus,250);setInterval(animateWorld,250);

</script></body></html>)HTML";
