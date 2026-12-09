#pragma once
const char PAGE[] PROGMEM = R"HTML(
<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>TRAX Control</title>
<style>
:root{color-scheme:dark;--bg:#101923;--panel:#182633;--line:#344758;--text:#edf4f8;--muted:#b7c9d6;--accent:#99ddfc;--button:#2c5771}
*{box-sizing:border-box}[hidden]{display:none!important}
body{margin:0;background:var(--bg);color:var(--text);font:16px/1.5 system-ui,sans-serif}
main{max-width:600px;margin:auto;padding:clamp(14px,4vw,30px)}
main:has(#cameraPanel:not([hidden])){max-width:960px}
header,.mode-row,.height-row{display:flex;align-items:center;justify-content:space-between;gap:12px;flex-wrap:wrap}
header{margin-bottom:12px}h1{font-size:1.6rem;margin:0;letter-spacing:.03em}
a{color:var(--accent);text-underline-offset:.2em}
section{background:var(--panel);border:1px solid var(--line);border-radius:14px;padding:clamp(12px,3vw,18px);margin:12px 0}
p{margin:9px 0;color:var(--muted)}#notice{color:var(--text)}
button,select{font:inherit;min-height:44px;border-radius:9px}
button{border:0;background:var(--button);color:var(--text);font-weight:650;touch-action:none;user-select:none;cursor:pointer}
button:disabled{opacity:.45;cursor:default}button:focus-visible,select:focus-visible,input:focus-visible,summary:focus-visible{outline:2px solid var(--accent);outline-offset:3px}
select{padding:0 12px;background:var(--bg);color:var(--text);border:1px solid var(--line)}
.wide{width:100%;margin-top:4px}.stop{background:#a83547}
#crawlGaitRow{margin-top:8px}
.confirm{display:flex;align-items:flex-start;gap:9px}
.confirm input{width:19px;height:19px;flex:none;margin:3px 0 0;accent-color:var(--accent)}
.grid{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:8px;text-align:center}
.grid button{min-height:56px;padding:4px;font-size:clamp(.86rem,3.6vw,1rem)}
.grid [data-dir=f]{grid-column:2;grid-row:1}.grid [data-dir=l]{grid-column:1;grid-row:2}
.grid [data-dir=fl]{grid-column:1;grid-row:1}.grid [data-dir=fr]{grid-column:3;grid-row:1}
.grid #stop{grid-column:2;grid-row:2}.grid [data-dir=r]{grid-column:3;grid-row:2}
.grid [data-dir=b]{grid-column:2;grid-row:3}
.height-row button{flex:1 1 108px}.height-row strong{flex-basis:100%}
#steeringRow{margin-bottom:12px}
.steer-row{display:flex;align-items:center;gap:10px}.steer-row input{flex:1;min-width:0;min-height:34px;accent-color:var(--accent)}
.steer-row button{padding:0 10px}
#connection{color:var(--accent);font-weight:650;margin:0}
#message{color:#ffda9e;margin:8px 0}#message:empty{display:none}
#motionHelp{margin:10px 0 0;text-align:center}
#speedRow{margin-top:14px}#speed{width:100%;accent-color:var(--accent);min-height:30px}
details{margin-top:10px;color:var(--muted)}summary{cursor:pointer}
.trim-row{display:block;margin-top:10px}.trim-row input{display:block;width:100%;min-height:30px;accent-color:var(--accent)}
.hardware{display:flex;gap:8px 16px;flex-wrap:wrap;font-size:.9rem;margin:6px 0}
.camera-actions{display:flex;align-items:center;gap:10px 16px;flex-wrap:wrap;margin-bottom:12px}
.camera-actions button{padding:0 12px}
.drive-view{display:flex;flex-wrap:wrap;gap:12px;align-items:flex-start}
.drive-inputs{flex:1 1 280px;min-width:0}.camera-panel{flex:1 1 310px;min-width:0}
.camera-stage{position:relative;background:#080d11;overflow:hidden;border-radius:9px}
.camera-stage canvas{width:100%;height:auto;display:block}
#cameraOverlay{position:absolute;inset:0;pointer-events:none}
.camera-caption{display:flex;justify-content:space-between;gap:8px;flex-wrap:wrap;font-size:.9rem}
#floorStatus{font-weight:650;color:var(--accent)}
</style></head>
<body><main>
<header><h1>TRAX controller</h1><a href="/calibrate">Servo Setup</a></header>
<p id="connection" role="status">Connecting…</p>
<p id="message" role="status"></p>
<section aria-label="Drive setup">
<div class="mode-row"><label for="mode">Drive mode</label>
<select id="mode"><option value="crawl" selected>Crawl</option><option value="car">Car</option><option value="wheels">Wheels only</option></select></div>
<div id="crawlGaitRow" class="mode-row"><label for="crawlGait">Crawl gait</label>
<select id="crawlGait"><option value="single" selected>Single</option><option value="walk">Walk</option><option value="ripple">Ripple</option><option value="trot">Trot</option></select></div>
<p id="notice">Checking connection…</p>
<p id="crawlCheck"><label class="confirm"><input id="crawlReady" type="checkbox"><span id="clearanceText">Leg horns are secured and TRAX is clear to move.</span></label></p>
<button id="arm" class="wide" disabled>ARM CRAWL</button>
<button id="switchMode" class="wide" hidden disabled>Switch to Car</button>
</section>
<section id="carPanel" aria-label="Ride height" hidden>
<div class="height-row"><strong>Ride height</strong><button id="carHeightHigh" disabled>High</button><button id="carHeightNormal" disabled>Normal</button><button id="carHeightLow" disabled>Low</button></div>
</section>
<section aria-label="Direction controls">
<div class="camera-actions"><button id="cameraToggle" type="button" aria-expanded="false" aria-controls="cameraPanel" disabled>Show camera</button>
<a href="/floor-markers" target="_blank" rel="noopener">Print fourth-floor markers</a></div>
<div class="drive-view">
<div id="cameraPanel" class="camera-panel" hidden>
<div class="camera-stage"><canvas id="cameraView" width="320" height="240" aria-label="Robot camera"></canvas>
<canvas id="cameraOverlay" width="320" height="240" aria-hidden="true"></canvas></div>
<p class="camera-caption"><span id="cameraStatus" role="status"></span><span id="floorStatus" role="status"></span></p>
</div>
<div class="drive-inputs">
<div id="steeringRow">
<p><label for="steering">Steering angle · <strong id="steeringText">Centered</strong></label></p>
<div class="steer-row"><input id="steering" type="range" min="-15" max="15" step="1" value="0" disabled>
<button id="steeringCenter" disabled>Center</button></div>
</div>
<p id="headingPanel"><label class="confirm"><input id="headingHold" type="checkbox" disabled>
<span>Hold heading with MPU6050 <small id="headingStatus"></small></span></label></p>
<div class="grid">
<button data-dir="fl" aria-label="Forward left" disabled>↖ Forward left</button>
<button data-dir="f" aria-label="Forward" disabled>▲ Forward</button>
<button data-dir="fr" aria-label="Forward right" disabled>Forward right ↗</button>
<button data-dir="l" aria-label="Left" disabled>◀ Left</button>
<button id="stop" class="stop">STOP</button>
<button data-dir="r" aria-label="Right" disabled>Right ▶</button>
<button data-dir="b" aria-label="Backward" disabled>▼ Back</button>
</div>
<div id="speedRow"><label for="speed">Speed <strong id="speedText">50%</strong></label><input id="speed" type="range" min="5" max="40" value="20"></div>
<p id="motionHelp">Hold a direction to move. Release to stop.</p>
</div></div>
</section>
<details id="crawlTrimPanel"><summary>Crawl trim</summary>
<label class="trim-row">Forward · <strong id="crawlForwardTrimValue"></strong><input id="crawlForwardTrim" type="range" min="-50" max="50" step="1" value="45" aria-label="Forward crawl trim"></label>
<label class="trim-row">Backward · <strong id="crawlBackwardTrimValue"></strong><input id="crawlBackwardTrim" type="range" min="-30" max="30" step="1" value="6" aria-label="Backward crawl trim"></label>
</details>
<details><summary>Connection details</summary><div class="hardware"><span id="ip">IP —</span><span id="pca">PCA9685 —</span><span id="mpu">MPU6050 —</span><span id="cameraCheck">Camera —</span></div></details>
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
let carPoseSocket=null,carPoseRetryAt=0,carPoseConnectingAt=0,carPoseAckAt=0,carIdleAxle=0;
async function request(path,data,timeout=900){const abort=new AbortController(),timer=setTimeout(()=>abort.abort(),timeout);try{const r=await fetch(path,{method:data?'POST':'GET',body:data?new URLSearchParams(data):undefined,cache:'no-store',signal:abort.signal});const j=await r.json();if(!r.ok){const e=Error(j.error||`HTTP ${r.status}`);e.status=r.status;throw e}return j}finally{clearTimeout(timer)}}
function updateControls(){
  const mode=$('mode').value,car=mode==='car',legs=mode!=='wheels',remoteArmed=online&&status?.armed;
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
  if(online&&!status?.pca){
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
  $('connection').textContent=r.armed?'Armed · '+r.mode+gait+(r.carTestedPulses?' · tested pulses':''):'Connected · disarmed';
  $('ip').textContent='IP '+r.ip;$('pca').textContent='PCA9685 '+(r.pca?'ready':'missing');
  $('mpu').textContent='MPU6050 '+(r.mpu?'responding':'missing');
  const cameraError=r.cameraInitError||r.cameraServerError;
  $('cameraCheck').textContent=r.cameraReady?'Camera ready':cameraError?
    `Camera ${r.cameraInitError?'sensor':'server'} error ${cameraError.toString(16).toUpperCase()}`:'Camera unavailable';
  if($('cameraPanel').hidden){
    $('cameraToggle').disabled=!r.cameraReady;
    $('cameraToggle').textContent=r.cameraReady?'Show camera':'Camera unavailable';
  }
  if(!armed){held=null;rememberOwner('');carIdleAxle=0;resetSteering()}
  if(!armed||r.mode!=='car'||r.throttle||r.steer||(!r.poseChanging&&!r.carReady)){
    closeCarPoseLink();carPoseRetryAt=0;
  }
  updateControls();
}
function failed(e){
  if(legSession()){if((!e?.status||e.status===409)&&++failures<4)return;pauseController();return}
  if(!e.status)failures++;
  // Keep the UI usable through brief HTTP stalls. The firmware watchdog still
  // stops motion if fresh commands genuinely stop arriving.
  if(!e.status&&failures<3){
    $('connection').textContent='Connection delayed · retrying';
    $('message').textContent=e.name==='AbortError'?'Waiting for TRAX to respond…':e.message;
    updateControls();return;
  }
  const wasArmed=armed;held=null;pendingPose=null;armed=false;online=false;lease='';epoch++;closeCarPoseLink();
  $('connection').textContent=e.status?'Connected · controls paused':'Disconnected';
  updateControls();$('message').textContent=e.name==='AbortError'?'Waiting for TRAX to respond…':e.message;
  if(wasArmed)request('/api/stop',{},1000).catch(()=>{})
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
async function recoverSession(myEpoch,car){
  const s=await request('/api/status',undefined,2500);
  if(myEpoch!==epoch)return;
  if(!s.armed||s.lease!==lease){render(s);return}
  status=s;seq=Math.max(seq,s.sequence||0);
  const hold=neutral(s);
  if(car)hold.axle=carIdleAxle;
  const r=await request('/api/drive',hold,1500);
  if(myEpoch===epoch)render(r);
}
async function recoverPaused(){
  if(busy||recovering||!armed||document.hidden)return;
  const myEpoch=epoch;busy=true;
  try{await recoverSession(myEpoch,$('mode').value==='car')}
  catch(e){if(myEpoch===epoch)failed(e)}
  finally{busy=false}
}
function sendCarPoseHeartbeat(){
  if(!status?.carPoseLink||performance.now()<carPoseRetryAt||typeof WebSocket!=='function')return false;
  if(!carPoseSocket){
    const url=new URL('/car-pose',window.location.href);
    url.protocol='ws:';url.port='82';
    let socket;
    try{socket=new WebSocket(url)}catch{carPoseRetryAt=performance.now()+2500;return false}
    carPoseSocket=socket;
    carPoseConnectingAt=performance.now();
    socket.onopen=()=>{
      if(socket!==carPoseSocket||!armed||document.hidden)return;
      carPoseAckAt=performance.now();socket.send(lease);
    };
    socket.onmessage=({data})=>{
      if(socket!==carPoseSocket||!armed)return;
      failures=0;carPoseAckAt=performance.now();
      if(data==='paused'){recoverPaused();return}
      if(data==='ready'&&status?.poseChanging){
        render({...status,poseChanging:false,carReady:true});
      }
    };
    socket.onclose=()=>{
      if(socket!==carPoseSocket)return;
      carPoseSocket=null;carPoseRetryAt=performance.now()+2500;motion();
    };
  }
  if(carPoseSocket.readyState!==WebSocket.OPEN){
    if(performance.now()-carPoseConnectingAt<900)return true;
    closeCarPoseLink();carPoseRetryAt=performance.now()+2500;
    return false;
  }
  if(performance.now()-carPoseAckAt>=1200){
    closeCarPoseLink();carPoseRetryAt=performance.now()+2500;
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
  if((carPoseHeartbeat||carIdleHeartbeat)&&sendCarPoseHeartbeat())return;
  if(!carPoseHeartbeat&&!carIdleHeartbeat)closeCarPoseLink();
  busy=true;
  const timeout=d?700:900;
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
      if(myEpoch!==epoch||!armed||document.hidden)return;
      if(legSession()&&(e.name==='AbortError'||e.name==='TypeError'||e.status===409)){
        if(d||pose){held=null;pendingPose=null;updateControls()}
        if(e.status===409){await recoverSession(myEpoch,car);return}
        const hold=neutral(status);
        if(car)hold.axle=carIdleAxle;
        try{r=await request('/api/drive',hold,1200)}
        catch(retryError){
          if(myEpoch!==epoch)return;
          if(retryError.status===409){await recoverSession(myEpoch,car);return}
          throw retryError;
        }
        if(myEpoch===epoch)render(r);
        return;
      }
      if(e.name!=='AbortError'&&e.name!=='TypeError')throw e;
      held=null;pendingPose=null;recovering=true;
      closeCarPoseLink();updateControls();
      $('message').textContent='Confirming stop…';
      const hold=neutral(status);
      if(car)hold.axle=carIdleAxle;
      r=await request('/api/drive',hold,700);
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
    const r=await request('/api/arm',command,2500);
    if(myEpoch!==epoch)return
    rememberOwner(r.lease);seq=0;render(r);
  }catch(e){
    if(myEpoch===epoch){
      failed(e);
      if(legSession()&&!e.status)setTimeout(poll,150);
    }
  }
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
  polling=true;
  const myEpoch=epoch;
  try{
    let r=await request('/api/status',undefined,2500);
    if(myEpoch!==epoch)return;
    if(lease&&r.armed&&r.mode!=='wheels'&&r.lease===lease){
      seq=Math.max(seq,r.sequence||0);
      r=await request('/api/drive',neutral(r),1500);
      if(myEpoch!==epoch)return;
    }
    render(r);
  }catch(e){
    if(myEpoch!==epoch)return;
    if(!e.status&&(online||legSession())&&++failures<4)return;
    failed(e);
  }
  finally{polling=false}
}
setInterval(poll,800);poll();
window.addEventListener('blur',leaveControls);
document.addEventListener('visibilitychange',()=>{if(document.hidden)leaveControls()});
window.addEventListener('pagehide',()=>{
  if(legSession())leaveControls();
  else if(lease||armPending)navigator.sendBeacon('/api/stop',new URLSearchParams({source:'controller-pagehide'}));
});
</script><script src="/camera.js" defer></script></body></html>
)HTML";
