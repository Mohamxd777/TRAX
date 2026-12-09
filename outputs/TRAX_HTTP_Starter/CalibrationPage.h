#pragma once
const char CAL_PAGE[] PROGMEM=R"HTML(
<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>TRAX Servo Setup</title>
<style>
:root{color-scheme:dark;--bg:#101923;--panel:#182633;--line:#344758;--text:#edf4f8;--muted:#b7c9d6;--accent:#99ddfc;--button:#2c5771}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--text);font:16px/1.5 system-ui,sans-serif}
main{max-width:680px;margin:auto;padding:clamp(14px,4vw,30px)}h1{font-size:1.6rem;margin:0}h2{font-size:1.23rem;margin:0}h3{font-size:1.02rem;margin:15px 0 8px}
a{color:var(--accent);text-underline-offset:.2em}header,.row,.setup-actions{display:flex;align-items:center;gap:8px;flex-wrap:wrap}
header,.setup-actions{justify-content:space-between}.row{margin:8px 0}.row>*{flex:1 1 100px;min-width:0}
p{color:var(--muted);margin:8px 0;line-height:1.45}.panel{background:var(--panel);border:1px solid var(--line);border-radius:14px;padding:clamp(12px,3vw,18px);margin:12px 0}
button,select,input[type=number]{min-height:44px;border-radius:9px;font:inherit}
button{padding:7px 11px;border:0;background:var(--button);color:var(--text);font-weight:650;cursor:pointer}
button:disabled{opacity:.45;cursor:default}button:focus-visible,select:focus-visible,input:focus-visible,summary:focus-visible{outline:2px solid var(--accent);outline-offset:3px}
input[type=number],select{padding:5px 8px;border:1px solid var(--line);background:var(--bg);color:var(--text)}
select,.field input[type=number]{display:block;width:100%;margin-top:4px}
label{display:block;margin:8px 0}.confirm{display:flex;align-items:flex-start;gap:9px}
.confirm input{width:19px;height:19px;flex:none;margin:3px 0 0;accent-color:var(--accent)}
strong,summary,th{font-weight:650}summary{cursor:pointer;font-size:1.05rem}
details[open]>summary{margin-bottom:10px}details.more{border-top:1px solid var(--line);margin:12px 0;padding-top:12px}
.session-bar{position:sticky;top:4px;z-index:3;display:flex;align-items:flex-start;gap:9px;justify-content:space-between;background:var(--bg);padding:6px 0}
#message{margin:0;color:#ffda9e;white-space:pre-wrap;font-size:.92rem}#message:empty{display:none}
.stop{background:#a83547;margin-left:auto;flex:none}.primary{background:#a3ddf5;color:#112330}
.drive-pulses{width:100%;table-layout:fixed;border-spacing:4px 5px;text-align:left;font-size:clamp(.79rem,3.3vw,.95rem)}
.drive-pulses thead th:first-child{width:38%}.drive-pulses small{display:block;color:var(--muted);font-weight:400}
.drive-pulses input{width:100%;font-variant-numeric:tabular-nums}
#hardware{margin:0;font-size:.9rem}#finderResult:empty,#finderNotes:empty{display:none}
</style></head><body><main>
<header><h1>Servo Setup</h1><a href="/">← Controller</a></header>
<section class="panel" aria-label="Calibration session">
<label class="confirm"><input id="raised" type="checkbox"> The chassis is supported and all wheels are off the ground.</label>
<p>Keep fingers and cables clear of moving joints.</p>
<div class="setup-actions"><button id="start" class="primary">Begin calibration</button><p id="hardware">Checking PCA9685…</p></div>
</section>
<div class="session-bar"><p id="message" role="status" aria-live="polite"></p><button id="stop" class="stop">Stop calibration</button></div>
<section class="panel" aria-labelledby="carHeading">
<h2 id="carHeading">Car drive calibration</h2>
<p>Test a direction for two seconds. Adjust a pulse and repeat. Enter 0 to turn a wheel off for that direction.</p>
<table class="drive-pulses"><thead><tr><th scope="col">Wheel</th><th scope="col">Forward (µs)</th><th scope="col">Backward (µs)</th></tr></thead><tbody>
<tr><th scope="row">Back left <small>CH8</small></th><td><input id="f0" aria-label="Back left forward" type="number" min="0" max="2400"></td><td><input id="b0" aria-label="Back left backward" type="number" min="0" max="2400"></td></tr>
<tr><th scope="row">Front left <small>CH9</small></th><td><input id="f1" aria-label="Front left forward" type="number" min="0" max="2400"></td><td><input id="b1" aria-label="Front left backward" type="number" min="0" max="2400"></td></tr>
<tr><th scope="row">Front right <small>CH10</small></th><td><input id="f2" aria-label="Front right forward" type="number" min="0" max="2400"></td><td><input id="b2" aria-label="Front right backward" type="number" min="0" max="2400"></td></tr>
<tr><th scope="row">Back right <small>CH11</small></th><td><input id="f3" aria-label="Back right forward" type="number" min="0" max="2400"></td><td><input id="b3" aria-label="Back right backward" type="number" min="0" max="2400"></td></tr>
</tbody></table>
<div class="row"><button id="carCalForward" disabled>Test Forward</button><button id="carCalBack" disabled>Test Back</button><button id="carCalLeft" disabled>Test Left</button><button id="carCalRight" disabled>Test Right</button></div>
<button id="carCalSave" class="primary" disabled>Save Car pulses</button>
</section>
<details class="panel">
<summary>Individual wheel setup</summary>
<label>Wheel<select id="wheel"><option value="0">Back left · CH8</option><option value="1">Front left · CH9</option><option value="2">Front right · CH10</option><option value="3">Back right · CH11</option></select></label>
<h3>Wheel pulse finder</h3>
<p>Each pulse runs for three seconds. Observe the direction or check for a stop.</p>
<div class="row"><button id="finderLow" disabled>Test 1300 µs</button><button id="finderMiddle" disabled>Test 1500 µs</button><button id="finderHigh" disabled>Test 1700 µs</button></div>
<div class="row"><label class="field">Pulse (µs)<input id="finderPulse" type="number" min="544" max="2400" value="1100"></label><label class="field">Step (µs)<input id="finderStep" type="number" min="1" max="500" value="50"></label></div>
<div class="row"><button id="finderPrev" disabled>Previous pulse</button><button id="finderTest" disabled>Test this pulse</button><button id="finderNext" disabled>Next pulse</button></div>
<p id="finderResult" role="status"></p>
<div class="row"><button id="finderForward" disabled>Record forward</button><button id="finderBackward" disabled>Record backward</button><button id="finderStill" disabled>Record still</button></div>
<p id="finderNotes"></p>
<button id="finderUse" disabled>Confirm these three pulses</button>
<details class="more"><summary>Stop and direction calibration</summary>
<label class="field">Stop pulse (µs)<input id="neutral" type="number" min="1200" max="1900" step="1" value="1500"></label>
<div class="row"><button id="minus" disabled>−2 µs</button><button id="neutralTest" disabled>Start stop-pulse test</button><button id="plus" disabled>+2 µs</button></div>
<label class="confirm"><input id="stopped" type="checkbox"> The wheel stays still during the stop-pulse test.</label>
<label>Forward direction<select id="direction"><option value="-1">Lower pulse</option><option value="1">Higher pulse</option></select></label>
<label>Test strength<select id="strength"><option value="40">Gentle · 40 µs</option><option value="100">Stronger · 100 µs</option><option value="full">Full signal · 544 / 2400 µs</option></select></label>
<button id="forwardTest" disabled>Start forward test</button>
<label class="confirm"><input id="forward" type="checkbox"> The wheel moves forward during the test.</label>
<button id="save" disabled>Confirm this wheel</button>
</details>
<details class="more"><summary>Wheel diagnostics</summary>
<div class="row"><button id="forwardTimedTest" disabled>8-second check · 2400 µs</button><button id="wheelWrapTest" disabled>Try continuous rotation · 8 seconds</button></div>
</details>
<p id="progress">No wheels confirmed.</p>
<button id="finish" disabled>Save all four wheels</button>
</details>
<details class="panel" id="leg-setup">
<summary>Leg setup and tests</summary>
<label>Leg servo channel<select id="legChannel">
<option value="0">CH0 · back-left rotation</option><option value="1">CH1 · front-left rotation</option>
<option value="2">CH2 · front-right rotation</option><option value="3">CH3 · back-right rotation</option>
<option value="4">CH4 · back-left lift</option><option value="5">CH5 · front-left lift</option>
<option value="6">CH6 · front-right lift</option><option value="7">CH7 · back-right lift</option>
</select></label>
<label class="confirm"><input id="legClear" type="checkbox"> This joint is unloaded and can move freely.</label>
<div class="row"><button id="legJog" disabled>Test joint</button><button id="legCenter" disabled>Center for horn fitting</button><button id="legSweep" disabled>Test working range</button></div>
<p id="crawlLiftCheck" hidden><button id="legCrawlLift" disabled>Test crawl lift</button></p>
<p>Rotation tests use 20°–160° and lift tests use 30°–150°. Switch off servo power before fitting horns.</p>
<h3>All leg joints</h3>
<label class="confirm"><input id="allLegsClear" type="checkbox"> All eight leg joints are unloaded and can move freely.</label>
<div class="row"><button id="legCenterAll" disabled>Center all lifters and rotators</button><button id="legSweepAll" disabled>Test all joints one by one</button></div>
<p>The full sequence takes about 40 seconds.</p>
<h3>Rear lifters</h3>
<label class="confirm"><input id="rearLiftsClear" type="checkbox"> Both rear lifters have room for the full sweep.</label>
<button id="legSweepRear" disabled>Test both rear lifters</button>
<details class="more"><summary>CH7 Arduino test</summary>
<label class="confirm"><input id="rearRightHornDetached" type="checkbox"> The CH7 horn is removed and the shaft can turn freely.</label>
<button id="legServoWrite" disabled>Repeat Arduino test on CH7</button>
</details>
</details>
<details class="panel"><summary>IR sensors and MPU6050</summary><p><a href="/sensors">Open sensor setup</a></p></details>
<script>
const $=id=>document.getElementById(id),actions=['save','minus','plus','legJog','legCenter','legCenterAll','legSweep','legSweepAll','legSweepRear','legServoWrite','forwardTimedTest','wheelWrapTest','finderPrev','finderTest','finderNext','finderLow','finderMiddle','finderHigh'];
const carCommands={carCalForward:'forward',carCalBack:'backward',carCalLeft:'left',carCalRight:'right',carCalSave:'save'};
const carPulseFields=['f0','b0','f1','b1','f2','b2','f3','b3'];
const wheelTestButtons={neutral:$('neutralTest'),forward:$('forwardTest')};
let session='',seq=0,mask=0,busy=false,epoch=0,neutral=[1500,1500,1500,1500],direction=[-1,-1,1,1];
let wheelRun=null;
let finderReading=null;
const finderNotes=Array.from({length:4},()=>({}));
const finderChoices=Array.from({length:4},()=>({}));
async function api(path,data,timeout=2500){const a=new AbortController(),timer=setTimeout(()=>a.abort(),timeout);try{const r=await fetch(path,{method:data?'POST':'GET',body:data?new URLSearchParams(data):undefined,cache:'no-store',signal:a.signal});const j=await r.json();if(!r.ok)throw Error(j.error||`HTTP ${r.status}`);return j}finally{clearTimeout(timer)}}
function controls(){
  const locked=busy||!!wheelRun;
  actions.forEach(id=>$(id).disabled=!session||locked);
  const liftChannel=$('legChannel').value;
  const crawlLift=liftChannel==='5'||liftChannel==='7';
  $('crawlLiftCheck').hidden=!crawlLift;
  $('legCrawlLift').disabled=!session||locked||!crawlLift;
  $('legCrawlLift').textContent=liftChannel==='7'?'Test back-right crawl lift':'Test front-left crawl lift';
  [...Object.keys(carCommands),...carPulseFields].forEach(id=>$(id).disabled=!session||locked);
  ['finderForward','finderBackward','finderStill'].forEach(id=>$(id).disabled=!session||locked||!finderReading);
  const picked=finderChoices[Number($('wheel').value)];
  $('finderUse').disabled=!session||locked||!(picked.forward&&picked.backward&&picked.still);
  for(const [mode,button] of Object.entries(wheelTestButtons)){
    button.disabled=!session||busy||!!(wheelRun&&wheelRun.mode!==mode);
  }
  wheelTestButtons.neutral.textContent=wheelRun?.mode==='neutral'?'End stop-pulse test':'Start stop-pulse test';
  wheelTestButtons.forward.textContent=wheelRun?.mode==='forward'?'Stop forward test':'Start forward test';
  $('finish').disabled=!session||locked||mask!==15;$('start').disabled=locked||!!session;
  ['wheel','neutral','direction','strength','legChannel'].forEach(id=>$(id).disabled=locked);
  $('progress').textContent=['Back left','Front left','Front right','Back right'].map((n,i)=>(mask&(1<<i)?'✓ ':'○ ')+n).join(' · ');
}
function selectWheel(){const i=Number($('wheel').value);$('neutral').value=neutral[i];$('direction').value=direction[i];$('stopped').checked=$('forward').checked=false;finderReading=null;$('finderResult').textContent='';showFinderNotes();controls()}
function changed(){mask&=~(1<<Number($('wheel').value));$('stopped').checked=$('forward').checked=false;controls()}
function clearWheelRun(){if(wheelRun){clearTimeout(wheelRun.timer);wheelRun=null}}
async function cancel(source='calibration-cancel'){clearWheelRun();epoch++;session='';mask=0;controls();$('message').textContent='Calibration cancelled. Outputs off requested.';try{await api('/api/stop',{source})}catch(e){$('message').textContent='STOP could not reach TRAX. Keep clear until motion stops. Switch off servo power if needed.'}}
async function action(fn){if(busy||wheelRun)return;busy=true;controls();const e=epoch;try{await fn(e)}catch(err){if(e===epoch){await cancel('calibration-request-error');$('message').textContent=err.name==='AbortError'?'Response timed out. Calibration cancelled; start a new session.':err.message}}finally{busy=false;controls()}}
$('start').onclick=()=>{if(!$('raised').checked){$('message').textContent='Support the chassis and confirm all wheels are clear first.';return}action(async e=>{const r=await api('/api/cal/start',{raised:'yes'});if(e!==epoch){api('/api/stop',{source:'calibration-cancel'}).catch(()=>{});return}session=r.session;seq=0;mask=r.mask;neutral=r.neutral;direction=r.direction;for(let i=0;i<4;i++){finderNotes[i]={};finderChoices[i]={};$('f'+i).value=r.carForward[i];$('b'+i).value=r.carBackward[i]}selectWheel();$('message').textContent='Session started. Choose a joint or wheel test.'})};
for(const [id,command] of Object.entries(carCommands)){
  $(id).onclick=()=>{
    if(!session||document.hidden)return;
    const pulses={};
    for(const field of carPulseFields){
      const raw=$(field).value,us=Number(raw);
      if(raw===''||!Number.isInteger(us)||(us!==0&&(us<544||us>2400))){
        $('message').textContent='Enter 0 for off or a whole-number pulse from 544 to 2400 µs.';
        return;
      }
      pulses[field]=us;
    }
    return action(async e=>{
      const r=await api('/api/cal/car-drive',{session,seq:++seq,command,...pulses});
      if(e!==epoch)return;
      if(command==='save'){
        $('message').textContent='Car pulses saved. Cancel calibration before arming Car mode.';
        return;
      }
      $('message').textContent=`Testing ${command} for two seconds. Watch both sides.`;
      await new Promise(resolve=>setTimeout(resolve,r.pulseMs+150));
      if(e!==epoch)return;
      const audit=await api('/api/cal/diagnostics');
      if(e!==epoch)return;
      if(audit.active||audit.endedBy!=='timer'||!audit.carWheelsOff)throw Error('Car test interrupted.');
      $('message').textContent=`Test complete. Wheel outputs are off. Adjust the pulses and test again, or save.`;
    });
  };
}
function values(){const wheel=Number($('wheel').value),n=Number($('neutral').value),d=Number($('direction').value);if(!Number.isInteger(n)||n<1200||n>1900)throw Error('Stop pulse must be 1200–1900 µs');return {session,wheel,neutral:n,dir:d,strength:$('strength').value}}
function scheduleKeep(run){run.timer=setTimeout(()=>keepWheelTest(run),150)}
async function keepWheelTest(run){
  if(wheelRun!==run)return;
  try{
    await api('/api/cal/hold',{session:run.session,action:'keep',seq:++seq},900);
    if(wheelRun===run)scheduleKeep(run);
  }catch(e){if(wheelRun===run)await cancel('calibration-request-error')}
}
async function startWheelTest(mode){
  if(wheelTestButtons[mode].disabled||wheelRun||document.hidden)return;
  const run={session,mode,timer:null};
  wheelRun=run;controls();
  try{
    const v=values();
    mask&=~(1<<v.wheel);
    const r=await api('/api/cal/test',{...v,mode,hold:'yes',seq:++seq},900);
    if(wheelRun!==run)return;
    const observation=mode==='neutral'?'Check if the wheel stays still.':'Check which way the wheel turns.';
    $('message').textContent=`CH${r.channel} is receiving ${r.pulseUs} µs. ${observation}`;
    scheduleKeep(run);
  }catch(e){if(wheelRun===run){await cancel('calibration-request-error');$('message').textContent=e.message}}
}
function stopWheelTest(){
  if(!wheelRun)return;
  const run=wheelRun;
  clearWheelRun();
  return action(async e=>{
    await api('/api/cal/hold',{session:run.session,action:'release',seq:++seq},900);
    if(e===epoch)$('message').textContent=run.mode==='neutral'?
      'Stop-pulse test ended. Confirm only if the wheel stayed still.':
      'Forward test ended. Confirm the direction you observed.';
  });
}
for(const [mode,button] of Object.entries(wheelTestButtons)){
  button.onclick=()=>wheelRun?.mode===mode?stopWheelTest():startWheelTest(mode);
}
function testTimedWheel(wrap){return action(async e=>{
  if(!session||document.hidden)return;
  const v=values();
  const r=await api('/api/cal/test',{...v,dir:1,strength:'full',mode:wrap?'wrap':'forward',
    diagnostic:wrap?'':'yes',seq:++seq});
  if(e!==epoch)return;
  if(!wrap)mask&=~(1<<v.wheel);
  $('message').textContent=wrap?`CH${r.channel}: trying consecutive turns for 8 seconds.`:
    `CH${r.channel}: running the 8-second check at ${r.pulseUs} µs.`;
  await new Promise(resolve=>setTimeout(resolve,r.pulseMs+100));
  if(e!==epoch)return;
  const p=await api('/api/cal/diagnostics');
  if(e!==epoch)return;
  const complete=p.channel===r.channel&&!p.active&&p.endedBy==='timer'&&
    p.elapsedMs>=r.pulseMs&&p.startOff===p.expectedOffTicks&&p.currentOff===4096&&
    (!wrap||p.wrapSteps>12);
  $('message').textContent=!complete?`CH${r.channel}: check did not complete (${p.endedBy}).`:
    wrap?`CH${r.channel}: test complete. Did the wheel keep turning in the same direction?`:
    `CH${r.channel}: 8-second command complete. Did the wheel keep spinning?`;
})}
$('forwardTimedTest').onclick=()=>testTimedWheel(false);
$('wheelWrapTest').onclick=()=>testTimedWheel(true);
function showFinderNotes(){
  $('finderNotes').textContent=Object.entries(finderNotes[Number($('wheel').value)])
    .map(([pulse,motion])=>`${pulse} µs ${motion}`).join(' · ');
}
function testFinder(delta,preset){
  if(!session||busy||wheelRun||document.hidden)return;
  const selected=preset??Number($('finderPulse').value),step=Number($('finderStep').value);
  if(!Number.isInteger(selected)||selected<544||selected>2400||(delta&&(!Number.isInteger(step)||step<1||step>500))){
    $('finderResult').textContent='Enter a pulse of 544–2400 µs and a step of 1–500 µs.';return;
  }
  const pulse=Math.max(544,Math.min(2400,selected+(delta?step*delta:0)));
  const wheel=Number($('wheel').value);
  $('finderPulse').value=pulse;
  finderReading=null;
  action(async e=>{
    const result=await api('/api/cal/test',{session,wheel,pulse,mode:'pulse',seq:++seq});
    if(e!==epoch)return;
    $('finderResult').textContent=`CH${result.channel} is testing ${pulse} µs…`;
    await new Promise(resolve=>setTimeout(resolve,result.pulseMs+150));
    if(e!==epoch)return;
    const audit=await api('/api/cal/diagnostics');
    if(e!==epoch)return;
    if(audit.channel!==result.channel||audit.pulseUs!==pulse||audit.active||
       audit.endedBy!=='timer'||audit.startOff!==audit.expectedOffTicks||audit.currentOff!==4096){
      throw Error('Pulse test interrupted. Start a new session before retrying.');
    }
    finderReading={wheel,pulse};
    $('finderResult').textContent=`CH${result.channel} finished ${pulse} µs. Record how it moved.`;
  });
}
for(const [id,delta] of [['finderPrev',-1],['finderTest',0],['finderNext',1]])$(id).onclick=()=>testFinder(delta);
for(const [id,pulse] of [['finderLow',1300],['finderMiddle',1500],['finderHigh',1700]])$(id).onclick=()=>testFinder(0,pulse);
for(const [id,motion] of [['finderForward','forward'],['finderBackward','backward'],['finderStill','still']]){
  $(id).onclick=()=>{
    if(!finderReading)return;
    const {wheel,pulse}=finderReading;
    const picked=finderChoices[wheel];
    const previous=finderNotes[wheel][pulse];
    if(picked[previous]===pulse)delete picked[previous];
    finderNotes[wheel][pulse]=motion;picked[motion]=pulse;showFinderNotes();controls();
  };
}
$('finderUse').onclick=()=>action(async e=>{
  const wheel=Number($('wheel').value);
  const {forward:forwardPulse,backward:reversePulse,still}=finderChoices[wheel];
  if(still<1200||still>1900||Math.min(forwardPulse,reversePulse)<1100||Math.max(forwardPulse,reversePulse)>2000||
     !(Math.min(forwardPulse,reversePulse)<still&&Math.max(forwardPulse,reversePulse)>still)){
    $('finderResult').textContent='Choose a still pulse from 1200–1900 µs and a pulse for each direction on either side, within 1100–2000 µs.';return;
  }
  const r=await api('/api/cal/save',{session,wheel,neutral:still,dir:forwardPulse>still?1:-1,
    forwardPulse,reversePulse,stopped:'yes',forward:'yes'});
  if(e!==epoch)return;
  mask=r.mask;neutral=r.neutral;direction=r.direction;
  $('finderResult').textContent='Wheel confirmed. Select the next wheel above.';
});
async function runLegTest(mode,channel,e,label){
  if(e!==epoch||document.hidden)return;
  const command={session,mode,clear:'yes',seq:++seq};
  if(mode!=='center-all')command.channel=channel;
  if(mode==='servo-write')command.hornDetached='yes';
  const result=await api('/api/cal/leg',command);
  if(e!==epoch)return;
  $('message').textContent=label;
  const sweep=mode==='range';
  const deadline=Date.now()+result.pulseMs+1000;
  let audit;
  do {
    await new Promise(resolve=>setTimeout(resolve,sweep?400:result.pulseMs+100));
    if(e!==epoch)return;
    audit=await api('/api/cal/diagnostics');
  } while(sweep&&audit.active&&Date.now()<deadline&&e===epoch);
  if(e===epoch)return {result,audit};
}
function legTestFinished(audit,channel){
  return audit.channel===channel&&!audit.active&&audit.endedBy==='timer'&&audit.currentOff===4096;
}
function testLeg(mode){
  const allLegs=mode==='center-all';
  if(document.hidden)return;
  if(!$(allLegs?'allLegsClear':'legClear').checked){$('message').textContent=allLegs?'Confirm all eight joints can move freely first.':'Confirm the joint can move freely first.';return}
  const channel=Number($('legChannel').value);
  const sweep=mode==='range';
  action(async e=>{
    const label=allLegs?'Centering all four lifters and all four rotators…':
      `CH${channel} ${sweep?'working range test':mode==='center'?'centering':'joint test'} in progress…`;
    const run=await runLegTest(mode,channel,e,label);
    if(!run||e!==epoch)return;
    const {result,audit}=run;
    if(allLegs){
      const finished=audit.allLegs&&audit.allLegsOff&&!audit.active&&audit.endedBy==='timer'&&audit.elapsedMs>=result.pulseMs;
      $('message').textContent=finished?'All eight center commands complete. Switch off servo power before fitting the horns.':
        `Centering could not be verified (${audit.endedBy}). Press STOP before retrying.`;
      return;
    }
    const verified=sweep?audit.sweepComplete:
      mode==='center'||(audit.secondExpectedOff>0&&audit.secondReadbackOff===audit.secondExpectedOff);
    const finished=legTestFinished(audit,channel)&&verified;
    if(!finished){$('message').textContent=`CH${channel} test could not be verified (${audit.endedBy}). Press STOP before retrying.`;return}
    $('message').textContent=sweep?`CH${channel} test complete. Commanded ${result.lowDeg}°–${result.highDeg}° in ${(audit.sweepTravelMs/1000).toFixed(2)} seconds, then returned to 90° and switched off.`:mode==='center'
      ?`CH${channel} center command complete. Switch off servo power before fitting the horn.`
      :`CH${channel} test complete. Both commands were verified at the PCA9685. Did the shaft move?`;
  });
}
function testLegRanges(joints,clearanceId,group){
  if(document.hidden)return;
  if(!$(clearanceId).checked){$('message').textContent=`Confirm ${group} have room for the full sweep first.`;return}
  return action(async e=>{
    for(const [index,joint] of joints.entries()){
      const channel=Number(joint.value);
      const run=await runLegTest('range',channel,e,`Testing ${joint.textContent} (${index+1}/${joints.length})…`);
      if(!run||e!==epoch)return;
      if(!legTestFinished(run.audit,channel)||!run.audit.sweepComplete){
        throw Error(`CH${channel} sweep could not be verified (${run.audit.endedBy}). The sequence stopped.`);
      }
    }
    $('message').textContent=`Working-range commands complete for ${group}. The leg outputs are off.`;
  });
}
$('legJog').onclick=()=>testLeg('jog');
$('legCenter').onclick=()=>testLeg('center');
$('legCenterAll').onclick=()=>testLeg('center-all');
$('legSweep').onclick=()=>testLeg('range');
$('legSweepAll').onclick=()=>testLegRanges(Array.from($('legChannel').options),'allLegsClear','all eight joints');
$('legSweepRear').onclick=()=>testLegRanges(
  Array.from($('legChannel').options).filter(joint=>joint.value==='4'||joint.value==='7'),
  'rearLiftsClear','both rear lifters');
$('legCrawlLift').onclick=()=>{
  const channel=Number($('legChannel').value);
  if(document.hidden||(channel!==5&&channel!==7))return;
  if(!$('legClear').checked){
    $('message').textContent='Confirm the selected lift joint can move freely first.';
    return;
  }
  return action(async e=>{
    const run=await runLegTest('crawl-lift',channel,e,`CH${channel} crawl lift test. Watch the wheel on the middle step.`);
    if(run&&e===epoch){
      if(!legTestFinished(run.audit,channel))throw Error(`CH${channel} crawl lift test was interrupted.`);
      const {lowDeg,highDeg}=run.result;
      $('message').textContent=`CH${channel} completed ${lowDeg}° → ${highDeg}° → ${lowDeg}°. Did the wheel rise on the middle step?`;
    }
  });
};
$('legServoWrite').onclick=()=>{
  if(document.hidden)return;
  if(!$('rearRightHornDetached').checked){
    $('message').textContent='Remove the CH7 horn and confirm the shaft can turn freely first.';
    return;
  }
  return action(async e=>{
    const run=await runLegTest('servo-write',7,e,'CH7 Arduino test in progress. Watch the shaft for three steps.');
    if(run&&e===epoch){
      if(!legTestFinished(run.audit,7))throw Error('CH7 Arduino test was interrupted.');
      $('message').textContent='CH7 completed 544, 1472 and 2400 µs for one second each. The output is off.';
    }
  });
};
$('legChannel').onchange=()=>{$('legClear').checked=false;controls()};
$('save').onclick=()=>{if(!$('stopped').checked||!$('forward').checked){$('message').textContent='Test and confirm both stop and forward direction first.';return}action(async e=>{const v=values(),r=await api('/api/cal/save',{...v,stopped:'yes',forward:'yes'});if(e!==epoch)return;mask=r.mask;neutral=r.neutral;direction=r.direction;$('message').textContent='Wheel confirmed. Select the next wheel.'})};
$('finish').onclick=()=>action(async e=>{await api('/api/cal/finish',{session});if(e!==epoch)return;session='';$('message').textContent='Calibration saved. Wheel driving is enabled, but TRAX is DISARMED. Return to the controller.'});
$('minus').onclick=()=>{$('neutral').value=Math.max(1200,Number($('neutral').value)-2);changed()};$('plus').onclick=()=>{$('neutral').value=Math.min(1900,Number($('neutral').value)+2);changed()};$('neutral').oninput=changed;$('direction').onchange=changed;$('wheel').onchange=selectWheel;$('stop').onclick=()=>cancel();
document.addEventListener('visibilitychange',()=>{if(document.hidden&&session)cancel('calibration-hidden')});window.addEventListener('pagehide',()=>{if(session)navigator.sendBeacon('/api/stop',new URLSearchParams({source:'calibration-pagehide'}))});
api('/api/status').then(r=>{$('hardware').textContent=r.pca?'PCA9685 detected.':'PCA9685 missing — calibration cannot start.'}).catch(()=>{$('hardware').textContent='Cannot reach TRAX. Reload when connected.'});controls();
</script></main></body></html>
)HTML";
