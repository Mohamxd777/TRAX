#pragma once
const char PAGE[] PROGMEM = R"HTML(
<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>TRAX Control</title>
<style>
:root{color-scheme:light;--bg:#edf3fc;--panel:#fff;--line:#cad8ec;--text:#10294c;--muted:#45617f;--accent:#1955ad;--button:#edf4ff;--navy:#103878;--yellow:#ffdb4d;--radius:15px}
*{box-sizing:border-box}[hidden]{display:none!important}
body{margin:0;background:var(--bg);color:var(--text);font:16px/1.5 system-ui,sans-serif;accent-color:var(--accent)}
main{max-width:1160px;margin:auto;padding:clamp(12px,3vw,32px)}
header,.mode-row,.height-row,.drive-header{display:flex;align-items:center;justify-content:space-between;gap:8px 12px;flex-wrap:wrap}
header{background:var(--navy);color:#fff;padding:10px clamp(12px,3vw,22px);border-radius:var(--radius)}
header form{margin:0}
header a{color:#fff}
header :is(a,button):focus-visible{outline-color:var(--yellow)}
header nav{margin-inline-start:auto}
header nav a{display:inline-flex;min-height:44px;align-items:center;font-size:.9rem;font-weight:650}
h1,h2,h3{line-height:1.2;letter-spacing:-.025em;margin:0}
h1{font-size:1.85rem;font-weight:800}h2{font-size:1.15rem}
a{color:var(--accent);text-underline-offset:.2em}
.workspace{display:grid;grid-template-columns:minmax(0,1fr);gap:12px;margin:12px 0;align-items:start}
.workspace>*{min-width:0}
.panel,.utilities{background:var(--panel);border:1px solid var(--line);border-radius:var(--radius)}
.panel{padding:clamp(12px,3vw,22px);box-shadow:0 4px 14px #143c7910}
.setup{grid-area:setup}.drive{grid-area:drive}.utilities{grid-area:utilities}
.workspace{grid-template-areas:"setup" "drive" "utilities"}
.panel+.panel{margin-top:12px}
.setup h2{margin-bottom:10px}
.drive-header{margin-bottom:12px}
p{margin:9px 0;color:var(--muted)}#notice{color:var(--text)}
button,select{font:inherit;min-height:44px;border-radius:10px}
button{border:1px solid var(--line);background:var(--button);color:var(--text);font-weight:650;padding:0 12px;cursor:pointer}
button:hover:not(:disabled){border-color:var(--accent)}
button:disabled{opacity:.52;cursor:default}
:is(button,select,input,summary,a,h3):focus-visible{outline:2px solid var(--accent);outline-offset:3px}
select{padding:0 12px;background:var(--button);color:var(--text);border:1px solid var(--line)}
.mode-row select{width:9rem;max-width:100%}
.wide{width:100%;margin-top:4px}
#arm{background:var(--yellow);color:var(--text);border-color:#c29b15}
.stop{background:#ac253c;border-color:#ac253c;color:#fff;letter-spacing:.04em}
.stop:hover:not(:disabled){border-color:#74172a;background:#981f34}
#crawlGaitRow{margin-top:8px}
.confirm{display:flex;align-items:flex-start;gap:9px}
.confirm input{width:19px;height:19px;flex:none;margin:3px 0 0;accent-color:var(--accent)}
.grid{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:6px;text-align:center}
.grid button{display:grid;place-content:center;justify-items:center;gap:3px;min-height:60px;line-height:1.1;padding:5px;font-size:.85rem;touch-action:none;user-select:none}
.grid button[data-dir]::before{content:"";width:17px;height:17px;background:currentColor;clip-path:polygon(50% 5%,95% 50%,83% 62%,58% 37%,58% 95%,42% 95%,42% 37%,17% 62%,5% 50%);transform:rotate(var(--direction,0deg))}
.grid .stop::before{content:"";width:12px;height:12px;margin:2px;background:currentColor;border-radius:2px}
.grid button[data-dir]:enabled{background:var(--accent);border-color:var(--accent);color:#fff}
.grid button[data-dir]:hover:enabled,.grid button[data-dir]:active:enabled{background:var(--navy);border-color:var(--navy)}
.grid button.stop:active{background:#7c2430}
.grid [data-dir=fl]{--direction:-45deg}.grid [data-dir=fr]{--direction:45deg}
.grid [data-dir=l]{--direction:-90deg}.grid [data-dir=r]{--direction:90deg}
.grid [data-dir=b]{--direction:180deg}
.grid [data-dir=f]{grid-column:2;grid-row:1}.grid [data-dir=l]{grid-column:1;grid-row:2}
.grid [data-dir=fl]{grid-column:1;grid-row:1}.grid [data-dir=fr]{grid-column:3;grid-row:1}
.grid #stop{grid-column:2;grid-row:2}.grid [data-dir=r]{grid-column:3;grid-row:2}
.grid [data-dir=b]{grid-column:2;grid-row:3}
.height-row button{flex:1 1 108px}.height-row strong{flex-basis:100%}
#steeringRow{margin-bottom:12px}
.steer-row{display:flex;align-items:center;gap:10px}.steer-row input{flex:1;min-width:0;min-height:34px;accent-color:var(--accent)}
.steer-row button{padding:0 10px}
#connection{display:inline-flex;align-items:center;gap:7px;background:#ffffff19;color:#fff;border-radius:20px;padding:4px 9px;margin:0;font-size:.78rem;font-weight:650;line-height:1.35}
#connection::before{content:"";flex:none;width:7px;height:7px;border-radius:50%;background:#b9cde9}
#connection[data-state=ready]::before{background:#fff}
#connection[data-state=armed]{background:var(--yellow);color:var(--text)}
#connection[data-state=armed]::before{background:var(--navy)}
#message,#irNotice{background:#fff2aa;color:#553d05;border-radius:8px;margin:8px 0;padding:8px 12px}
#message:empty{display:none}
#motionHelp{margin:10px 0 0;font-size:.92rem}
#speedRow{margin-top:14px}#speed{width:100%;accent-color:var(--accent);min-height:30px}
details{color:var(--muted)}
summary{cursor:pointer;min-height:44px;align-content:center;color:var(--text);font-size:.9rem;font-weight:650}
summary:hover{color:var(--accent)}
.tools{padding:0 14px}
.tools:not([hidden])~.tools{border-top:1px solid var(--line)}
.tools[hidden]+.tools{border-top:0}
.tools[open]{padding-bottom:12px}
.trim-row{display:block;margin-top:10px}.trim-row input{display:block;width:100%;min-height:30px;accent-color:var(--accent)}
.hardware{display:flex;gap:8px 16px;flex-wrap:wrap;font-size:.9rem;margin:6px 0}
.camera-actions{display:flex;align-items:center;gap:10px 16px;flex-wrap:wrap;margin-bottom:12px}
.camera-actions button{padding:0 12px}
.drive-view{display:grid;gap:14px;align-items:start}
.drive-inputs,.camera-panel{min-width:0}
.drive-inputs{width:min(100%,460px);margin-inline:auto}
.camera-stage{position:relative;background:#080d11;overflow:hidden;border-radius:10px;width:min(100%,260px);margin-inline:auto}
.camera-stage canvas{width:100%;height:auto;display:block}
#cameraOverlay{position:absolute;inset:0;pointer-events:none}
.camera-caption{display:flex;justify-content:space-between;gap:8px;flex-wrap:wrap;font-size:.9rem}
#floorStatus{font-weight:650;color:var(--accent)}
.recording{border-top:1px solid var(--line);margin-top:12px;padding-top:12px}
.recording h3{font-size:1rem;margin-bottom:10px}
#trainingLabel{font:inherit;min-height:44px;max-width:100%;width:16em;padding:0 8px}
@media(max-width:519px){
  header{display:grid;grid-template-columns:minmax(0,1fr) auto;gap:0 10px}
  header nav{grid-area:1/2}
  header form{grid-area:2/2}
  #connection{justify-self:start}
  .grid button{font-size:.8rem}
}
@media(min-width:760px){
  .workspace{grid-template-columns:minmax(254px,1fr) minmax(0,2.3fr);grid-template-rows:auto 1fr;grid-template-areas:"setup drive" "utilities drive";gap:14px}
  .grid button{min-height:68px}
}
@media(min-width:960px){
  .drive-view:has(.camera-panel:not([hidden])){grid-template-columns:repeat(2,minmax(0,1fr))}
  .camera-stage{width:100%}
}
</style></head>
<body><main>
<header>
<h1>TRAX</h1>
<p id="connection" role="status">Connecting…</p>
<nav aria-label="Dashboard"><a href="/calibrate">Servo Setup</a></nav>
</header>
<p id="message" role="status"></p>
<div class="workspace">
<div class="setup">
<section class="panel" aria-labelledby="setupHeading">
<h2 id="setupHeading">Drive setup</h2>
<div class="mode-row"><label for="mode">Drive mode</label>
<select id="mode"><option value="crawl" selected>Crawl</option><option value="car">Car</option><option value="wheels">Wheels only</option></select></div>
<div id="crawlGaitRow" class="mode-row"><label for="crawlGait">Crawl gait</label>
<select id="crawlGait"><option value="single" selected>Single</option><option value="walk">Walk</option><option value="ripple">Ripple</option><option value="trot">Trot</option></select></div>
<p id="notice">Checking connection…</p>
<p id="crawlCheck"><label class="confirm"><input id="crawlReady" type="checkbox"><span id="clearanceText">Leg horns are secured and TRAX is clear to move.</span></label></p>
<button id="arm" class="wide" disabled>ARM CRAWL</button>
<button id="switchMode" class="wide" hidden disabled>Switch to Car</button>
</section>
<section class="panel" id="carPanel" aria-label="Ride height" hidden>
<div class="height-row"><strong>Ride height</strong><button id="carHeightHigh" disabled>High</button><button id="carHeightNormal" disabled>Normal</button><button id="carHeightLow" disabled>Low</button></div>
</section>
</div>
<section class="panel drive" aria-labelledby="driveHeading">
<div class="drive-header">
<h2 id="driveHeading">Drive controls</h2>
<button id="cameraToggle" type="button" aria-expanded="false" aria-controls="cameraPanel" disabled>Show camera</button>
</div>
<div class="drive-view">
<div id="cameraPanel" class="camera-panel" hidden>
<div class="camera-stage"><canvas id="cameraView" width="320" height="240" aria-label="Robot camera"></canvas>
<canvas id="cameraOverlay" width="320" height="240" aria-hidden="true"></canvas></div>
<p class="camera-caption"><span id="cameraStatus" role="status"></span><span id="floorStatus" role="status"></span></p>
</div>
<div class="drive-inputs">
<div class="grid">
<button data-dir="fl" aria-label="Forward left" disabled>Forward left</button>
<button data-dir="f" aria-label="Forward" disabled>Forward</button>
<button data-dir="fr" aria-label="Forward right" disabled>Forward right</button>
<button data-dir="l" aria-label="Left" disabled>Left</button>
<button id="stop" class="stop">STOP</button>
<button data-dir="r" aria-label="Right" disabled>Right</button>
<button data-dir="b" aria-label="Backward" disabled>Back</button>
</div>
<p id="motionHelp">Hold a direction to move. Release to stop.</p>
<p id="irNotice" role="status" hidden></p>
<div id="steeringRow">
<p><label for="steering">Steering angle · <strong id="steeringText">Centered</strong></label></p>
<div class="steer-row"><input id="steering" type="range" min="-15" max="15" step="1" value="0" disabled>
<button id="steeringCenter" disabled>Center</button></div>
</div>
<p id="headingPanel"><label class="confirm"><input id="headingHold" type="checkbox" disabled>
<span>Hold heading with MPU6050 <small id="headingStatus"></small></span></label></p>
<div id="speedRow"><label for="speed">Speed <strong id="speedText">50%</strong></label><input id="speed" type="range" min="5" max="40" value="20"></div>
</div></div>
</section>
<div class="utilities">
<details class="tools" id="crawlTrimPanel"><summary>Crawl trim</summary>
<label class="trim-row">Forward · <strong id="crawlForwardTrimValue"></strong><input id="crawlForwardTrim" type="range" min="-50" max="50" step="1" value="45" aria-label="Forward crawl trim"></label>
<label class="trim-row">Backward · <strong id="crawlBackwardTrimValue"></strong><input id="crawlBackwardTrim" type="range" min="-30" max="30" step="1" value="6" aria-label="Backward crawl trim"></label>
</details>
<details class="tools"><summary>Camera tools</summary>
<a href="/floor-markers" target="_blank" rel="noopener">Print fourth-floor markers</a>
<!-- floor recording -->
</details>
<details class="tools"><summary>Connection details</summary><div class="hardware"><span id="ip">IP —</span><span id="pca">PCA9685 —</span><span id="mpu">MPU6050 —</span><span id="cameraCheck">Camera —</span><span id="carPulseCheck" hidden>Car is using tested pulses</span></div>
<p id="irStatus">IR GPIO readings unavailable</p>
</details>
</div>
</div>
</main>
<script>
const $=id=>document.getElementById(id),buttons=[...document.querySelectorAll('[data-dir]')];
let held=null,armed=false,online=false,lease='',seq=0,busy=false,polling=false,epoch=0,failures=0,armPending=false,status=null;
let pendingPose=null,recovering=false;
try{lease=sessionStorage.getItem('trax.owner')||''}catch{}
function rememberOwner(value){
  lease=value;
  try{sessionStorage.setItem('trax.owner',value)}catch{}
}
function legSession(){return !!lease&&$('mode').value!=='wheels'}
function neutral(r){return {lease,seq:++seq,t:0,s:0,resumeToken:r?.resumeToken||''}}
function pauseController(){
  epoch++;held=null;pendingPose=null;armed=false;online=false;closeCarPoseLink();
  $('connection').textContent='Checking TRAX';updateControls();
}
function leaveControls(){
  if(!lease&&!armPending)return;
  if(!legSession()){stop();return}
  pauseController();
  navigator.sendBeacon('/api/drive',new URLSearchParams(neutral(status)));
}
let carPoseSocket=null,carPoseLinkFailed=false,carPoseAckAt=0,carIdleAxle=0;
let cameraRead=null,pollAfterCamera=false;
window.traxCameraLink={
  start(abort){
    if(!online||polling||busy||armPending||status?.poseChanging||cameraRead)return 0;
    cameraRead=abort;
    return armed||status?.armed?350:1400;
  },
  finish(abort){
    if(cameraRead!==abort)return;
    cameraRead=null;
    if(pollAfterCamera){pollAfterCamera=false;poll()}
  }
};
async function request(path,data,timeout=450){
  if(data&&path!=='/api/drive'){pollAfterCamera=false;cameraRead?.abort()}
  const abort=new AbortController(),timer=setTimeout(()=>abort.abort(),timeout);
  try{const r=await fetch(path,{method:data?'POST':'GET',body:data?new URLSearchParams(data):undefined,cache:'no-store',signal:abort.signal});const j=await r.json();if(!r.ok){const e=Error(j.error||`HTTP ${r.status}`);e.status=r.status;throw e}return j}finally{clearTimeout(timer)}
}
function updateControls(){
  if(!online){
    $('irStatus').textContent='IR GPIO readings unavailable';
    $('irNotice').hidden=true;
    $('carPulseCheck').hidden=true;
  }
  const mode=$('mode').value,car=mode==='car',legs=mode!=='wheels',remoteArmed=online&&status?.armed;
  $('connection').dataset.state=remoteArmed?'armed':online?'ready':'offline';
  const calibrated=!!status?.calibrated;
  const canDrive=armed&&!recovering&&!pendingPose&&!status?.poseChanging&&(!car||status?.carReady);
  const canSetPose=canDrive&&!held&&!status.throttle&&!status.steer&&!status.crawlSettling;
  $('carHeightHigh').disabled=$('carHeightNormal').disabled=$('carHeightLow').disabled=!car||!canSetPose;
  $('steeringRow').hidden=!legs;
  $('steering').disabled=$('steeringCenter').disabled=!legs||!canDrive;
  $('mode').disabled=!!remoteArmed||armPending||!!lease;
  $('crawlGaitRow').hidden=mode!=='crawl';
  $('crawlGait').disabled=armPending||(remoteArmed&&(!armed||!canSetPose));
  $('switchMode').hidden=!armed||!legs;
  $('switchMode').disabled=!canSetPose;
  $('switchMode').textContent=car?'Switch to Crawl':'Switch to Car';
  $('crawlCheck').hidden=!legs;
  $('clearanceText').textContent='Leg horns are secured and TRAX is clear to move.';
  $('carPanel').hidden=!car;
  $('crawlTrimPanel').hidden=mode!=='crawl';
  $('headingPanel').hidden=mode!=='crawl';
  $('headingHold').disabled=!online||!status?.headingReady||!!status?.poseChanging;
  $('headingStatus').textContent=status?.headingActive?'· Active':status?.headingReady?'· Ready':
    status?.mpu?'· Keep TRAX still while disarmed':'· Unavailable';
  $('speed').disabled=car;
  $('speedRow').hidden=car;
  $('crawlReady').disabled=!!remoteArmed||armPending;
  if(!online){
    $('notice').textContent='Controls will be available when TRAX responds.';
  }else if(!status?.pca){
    $('notice').textContent='PCA9685 unavailable. Check the connection before arming.';
  }else if(armed&&status?.poseChanging){
    $('notice').textContent=car?'Setting Car pose…':'Setting Crawl stance…';
  }else if(car){
    if(armed&&!status?.carReady)$('notice').textContent='Adjusting ride height…';
    else $('notice').textContent=armed?'Car ready. Hold a direction to drive.':'Arming aligns the legs for wheel drive.';
  }else{
    $('notice').textContent=legs?'Arming sets the crawl stance. Hold a direction to crawl.':
      calibrated?'Wheel calibration is saved.':'Calibrate wheels to enable wheel drive.';
  }
  $('arm').disabled=!online||armPending||(!armed&&(remoteArmed||!status?.pca||
    (legs?!$('crawlReady').checked:!calibrated)));
  $('arm').textContent=armed?'DISARM':car?'ARM CAR':legs?'ARM CRAWL':'ARM WHEELS';
  $('motionHelp').textContent=legs?'Set the steering angle for Forward or Back. Hold Left or Right to turn in place.':
    'Hold a direction to move. Release to disarm.';
  buttons.forEach(b=>{b.hidden=!legs&&b.dataset.dir.length===2;b.disabled=!canDrive||b.hidden});
}
function render(r){
  failures=0;online=true;status=r;$('message').textContent='';
  armed=!!(r.armed&&lease&&r.lease===lease);
  if(armed){
    if($('mode').value!==r.mode){resetSteering();carIdleAxle=0}
    $('mode').value=r.mode;
    if(r.crawlGait)$('crawlGait').value=r.crawlGait;
  }
  const gait=r.mode==='crawl'&&r.crawlGait?' · '+r.crawlGait:'';
  $('connection').textContent=r.armed?'Armed · '+r.mode+gait:'Connected · disarmed';
  $('carPulseCheck').hidden=!(r.armed&&r.carTestedPulses);
  $('ip').textContent='IP '+r.ip;$('pca').textContent='PCA9685 '+(r.pca?'ready':'missing');
  $('mpu').textContent='MPU6050 '+(r.mpu?'responding':'missing');
  const irLevel=value=>value===0?'LOW':value===1?'HIGH':'unavailable';
  $('irStatus').textContent=`IR Front (GPIO 15): ${irLevel(r.irGpio15)} | Left (GPIO 3): ${irLevel(r.irGpio3)} | Right (GPIO 2): ${irLevel(r.irGpio2)}`;
  const irStop={ir_front:'front sensor',ir_left:'left sensor',ir_right:'right sensor',ir_both_sides:'both side sensors'}[r.lastCarStop];
  let irNotice='';
  if(r.armed&&r.mode==='car'){
    if(irStop)irNotice=(r.irPaused?'Car paused by the ':'Last stop triggered by the ')+irStop;
    else if(r.carLaneAssist)irNotice='Obstacle detected. Steering '+(r.carLaneAssist>0?'right':'left');
  }
  if($('irNotice').textContent!==irNotice)$('irNotice').textContent=irNotice;
  $('irNotice').hidden=!irNotice;
  if(r.irPaused){
    held=null;pendingPose=null;carIdleAxle=0;
    resetSteering();
    closeCarPoseLink();
  }
  const cameraError=r.cameraInitError||r.cameraServerError;
  $('cameraCheck').textContent=r.cameraReady?'Camera ready':cameraError?
    `Camera ${r.cameraInitError?'sensor':'server'} error ${cameraError.toString(16).toUpperCase()}`:'Camera unavailable';
  if($('cameraPanel').hidden){
    $('cameraToggle').disabled=!r.cameraReady;
    $('cameraToggle').textContent=r.cameraReady?'Show camera':'Camera unavailable';
  }
  if(!armed){held=null;rememberOwner('');carIdleAxle=0;resetSteering()}
  if(!armed||r.mode!=='car'||r.throttle||r.steer||(!r.poseChanging&&!r.carReady)){
    closeCarPoseLink();carPoseLinkFailed=false;
  }
  updateControls();
}
function failed(e){
  pollAfterCamera=false;cameraRead?.abort();
  const unreachable=!e.status||e.status===502||e.status===504;
  failures=unreachable?failures+1:0;
  if(legSession()){pauseController();return}
  const wasArmed=armed;
  held=null;pendingPose=null;armed=false;online=false;rememberOwner('');epoch++;
  closeCarPoseLink();updateControls();
  if(wasArmed)request('/api/stop',{},1000).catch(()=>{});
  $('connection').textContent=failures>=3?'Disconnected':unreachable?
    'Connection delayed · controls paused':e.status===401?'Sign-in required':'Connected · controls paused';
  $('message').textContent=e.name==='AbortError'?'Waiting for TRAX to respond…':e.message;
}
async function stop(source='controller-stop'){
  held=null;pendingPose=null;rememberOwner('');armed=false;closeCarPoseLink();
  const myEpoch=++epoch;updateControls();
  try{const r=await request('/api/stop',{source},1000);if(myEpoch===epoch)render(r)}
  catch(e){if(myEpoch===epoch)failed(e)}
}
function closeCarPoseLink(){
  const socket=carPoseSocket;carPoseSocket=null;
  if(socket)socket.close();
}
function sendCarPoseHeartbeat(){
  if(!status?.carPoseLink||carPoseLinkFailed||typeof WebSocket!=='function')return false;
  if(!carPoseSocket){
    const url=new URL('/car-pose',window.location.href);
    url.protocol=url.protocol==='https:'?'wss:':'ws:';
    if(!document.documentElement?.hasAttribute('data-trax-gateway'))url.port='82';
    let socket;
    try{socket=new WebSocket(url)}catch{carPoseLinkFailed=true;return false}
    carPoseSocket=socket;
    socket.onopen=()=>{
      if(socket!==carPoseSocket||!armed||document.hidden)return;
      carPoseAckAt=performance.now();socket.send(lease);
    };
    socket.onmessage=({data})=>{
      if(socket!==carPoseSocket||!armed)return;
      carPoseAckAt=performance.now();
      if(data==='ready'&&status?.poseChanging){
        render({...status,poseChanging:false,carReady:true});
      }
    };
    socket.onclose=()=>{
      if(socket!==carPoseSocket)return;
      carPoseSocket=null;carPoseLinkFailed=true;motion();
    };
  }
  if(carPoseSocket.readyState!==WebSocket.OPEN)return false;
  if(performance.now()-carPoseAckAt>=350){
    // Fall back while there is still time for a neutral HTTP heartbeat.
    carPoseLinkFailed=true;
    closeCarPoseLink();
    return false;
  }else if(!carPoseSocket.bufferedAmount){
    carPoseSocket.send(lease);
  }
  return true;
}
async function motion(){
  if(!armed||busy||document.hidden)return;
  const mode=$('mode').value,car=mode==='car';
  const myEpoch=epoch,v=car?40:Number($('speed').value),d=held,pose=pendingPose;
  const carPoseHeartbeat=car&&status?.poseChanging&&!d&&!pose;
  const carIdleHeartbeat=car&&status?.carReady&&!status.throttle&&!status.steer&&
    !d&&!pose&&Number($('steering').value)===carIdleAxle;
  if(!status?.irPaused&&(carPoseHeartbeat||carIdleHeartbeat)&&sendCarPoseHeartbeat())return;
  busy=true;
  // The motor watchdog runs independently of the browser's reply timeout.
  const timeout=d?550:1200;
  try{
    const curve=d==='fl'?-1:d==='fr'?1:0;
    const angle=Number($('steering').value);
    const command={lease,resumeToken:status?.resumeToken||'',seq:++seq,t:d==='f'||curve?v:d==='b'?-v:0,s:d==='r'?v:d==='l'?-v:0};
    if(car){
      command.axle=curve?curve*15:command.s?0:angle;
    }else if(curve)command.s=curve*Math.round(v/2);
    if(mode==='crawl'&&(d==='f'||d==='b')){
      if(angle){
        // The gait ignores steering commands with magnitude below 3.
        const steerMagnitude=3+Math.round((Math.round(v/2)-3)*Math.abs(angle)/15);
        command.s=Math.sign(command.t)*Math.sign(angle)*steerMagnitude;
      }
      command.crawlTrim=$(d==='f'?'crawlForwardTrim':'crawlBackwardTrim').value;
      if(!angle&&$('headingHold').checked&&status?.headingReady)command.heading='yes';
    }
    if(pose)Object.assign(command,pose);
    let r;
    try{r=await request('/api/drive',command,timeout)}
    catch(e){
      if(e.name!=='AbortError'&&e.name!=='TypeError')throw e;
      if(myEpoch!==epoch||!armed||document.hidden)return;
      held=null;pendingPose=null;recovering=true;
      closeCarPoseLink();updateControls();
      $('message').textContent='Confirming stop…';
      const hold=neutral(status);
      if(car)hold.axle=carIdleAxle;
      r=await request('/api/drive',hold,1200);
      if(myEpoch===epoch){
        recovering=false;render(r);
        if(armed)$('message').textContent='Stopped. Press a direction to drive.';
      }
      return;
    }
    if(myEpoch===epoch&&(!carPoseHeartbeat||status?.poseChanging||!r.poseChanging)){
      if(pose)pendingPose=null;
      if(r.mode==='car')carIdleAxle=command.axle??0;
      render(r);
    }
  }catch(e){if(myEpoch===epoch)failed(e)}
  finally{
    recovering=false;busy=false;
    if(armed&&(myEpoch!==epoch||held!==d||pendingPose))motion();
  }
}
function releaseDirection(){
  if(!held)return;
  if($('mode').value==='wheels')stop();
  else{held=null;updateControls();motion()}
}
for(const b of buttons){
  b.onpointerdown=e=>{if(b.disabled||held)return;e.preventDefault();held=b.dataset.dir;b.setPointerCapture(e.pointerId);updateControls();motion()};
  b.onpointerup=releaseDirection;
  b.onpointercancel=b.onlostpointercapture=()=>{if(held)releaseDirection()};
}
for(const [id,height] of [['carHeightHigh',1],['carHeightNormal',0],['carHeightLow',-1]]){
  $(id).onclick=()=>{if(!$(id).disabled)setPose({height})};
}
$('switchMode').onclick=()=>{
  if($('switchMode').disabled)return;
  setPose($('mode').value==='car'?{mode:'crawl',gait:$('crawlGait').value}:{mode:'car'});
};
$('crawlGait').onchange=()=>{
  if(armed&&!$('crawlGait').disabled)setPose({gait:$('crawlGait').value});
};
function showSteering(){
  const angle=Number($('steering').value);
  $('steeringText').textContent=angle===0?'Centered':`${angle<0?'Left':'Right'} ${Math.abs(angle)}°`;
}
function resetSteering(){$('steering').value=0;showSteering()}
$('steering').oninput=()=>{showSteering();motion()};
$('steeringCenter').onclick=()=>{resetSteering();motion()};
$('headingHold').onchange=()=>motion();
function setPose(command){
  pendingPose=command;
  updateControls();
  motion();
}
$('stop').onclick=()=>stop();
$('crawlReady').onchange=updateControls;
$('mode').onchange=()=>{
  if($('mode').value==='car')$('crawlReady').checked=false;
  updateControls();
};
$('arm').onclick=async()=>{
  if(armed){await stop();return}
  if($('arm').disabled)return;
  const myEpoch=++epoch,mode=$('mode').value;
  armPending=true;updateControls();
  try{
    const command={mode,ready:$('crawlReady').checked?'yes':''};
    if(mode!=='wheels'){
      const bytes=crypto.getRandomValues(new Uint8Array(16));
      command.owner=Array.from(bytes,b=>b.toString(16).padStart(2,'0')).join('');
      rememberOwner(command.owner);
    }
    if(mode==='crawl')command.gait=$('crawlGait').value;
    const r=await request('/api/arm',command,mode==='car'?2000:1000);
    if(myEpoch!==epoch)return
    rememberOwner(r.lease);seq=0;render(r);
  }catch(e){if(myEpoch===epoch)failed(e)}
  finally{
    armPending=false;updateControls();
    if(armed&&mode==='car'&&myEpoch===epoch)motion();
  }
};
$('speed').oninput=()=>{$('speedText').textContent=Math.round(Number($('speed').value)*2.5)+'%'};
for(const id of ['crawlForwardTrim','crawlBackwardTrim']){
  const slider=$(id),key='trax.'+id;
  try{
    const stored=localStorage.getItem(key);
    const value=Number(stored);
    if(stored!==null&&Number.isInteger(value)&&value>=Number(slider.min)&&value<=Number(slider.max))slider.value=value;
  }catch{}
  const show=()=>{
    const trim=Number(slider.value);
    $(id+'Value').textContent=trim===0?'Balanced':`Shorten ${trim>0?'left':'right'} ${Math.abs(trim)}%`;
  };
  show();
  slider.oninput=()=>{
    show();
    try{localStorage.setItem(key,slider.value)}catch{}
  };
}
setInterval(motion,150);
async function poll(){
  if(polling||busy||armed||armPending||document.hidden)return;
  if(cameraRead){pollAfterCamera=true;return}
  polling=true;
  const myEpoch=epoch;
  try{
    let r=await request('/api/status',undefined,2000);
    if(myEpoch!==epoch)return;
    if(lease&&r.armed&&r.mode!=='wheels'&&r.lease===lease){
      seq=Math.max(seq,r.sequence||0);
      r=await request('/api/drive',neutral(r),450);
      if(myEpoch!==epoch)return;
    }
    render(r);
  }catch(e){
    if(myEpoch!==epoch)return;
    if(!lease && !status?.armed && online && !e.status && failures===0){
      failures=1;online=false;updateControls();
      $('message').textContent='Checking controller status…';
    }else failed(e);
  }
  finally{polling=false}
}
setInterval(poll,800);poll();
window.addEventListener('blur',leaveControls);
document.addEventListener('visibilitychange',()=>{if(document.hidden)leaveControls();else poll()});
window.addEventListener('pagehide',()=>{
  if(legSession())leaveControls();
  else if(lease||armPending)navigator.sendBeacon('/api/stop',new URLSearchParams({source:'controller-pagehide'}));
});
</script><script src="/camera.js" defer></script></body></html>
)HTML";
