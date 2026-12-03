process.chdir(require('path').resolve(__dirname,'..','..'));
const fs=require('fs'),vm=require('vm'),assert=require('assert');
const script=fs.readFileSync('outputs/TRAX_HTTP_Starter/CalibrationPage.h','utf8').match(/<script>([\s\S]*?)<\/script>/)[1];
const elements=new Map(),calls=[],listeners={};
function el(id){if(!elements.has(id))elements.set(id,{value:id==='wheel'||id==='legChannel'?'0':id==='neutral'?'1500':id==='direction'?'-1':id==='strength'?'40':'',checked:false,disabled:false,textContent:''});return elements.get(id)}
el('legChannel').options=Array.from({length:8},(_,i)=>({value:String(i),textContent:`CH${i}`}));
let state={session:'test-session',mask:0,neutral:[1500,1500,1500,1500],direction:[-1,-1,1,1],
  carForward:[2399,2399,544,1300],carBackward:[1300,1300,1900,0]};
let failTest=false,timedDiagnostic=false,legChannel=0,carPreview=false;
const context={console,URLSearchParams,AbortController,setTimeout,clearTimeout,
 document:{getElementById:el,addEventListener:(n,f)=>listeners[n]=f,hidden:false},
 window:{addEventListener:(n,f)=>listeners[n]=f},navigator:{sendBeacon:p=>calls.push({path:p})},
 fetch:async(path,opt)=>{calls.push({path,body:opt.body});if(failTest&&path==='/api/cal/test')throw Error('test response lost');
   if(path==='/api/cal/leg')legChannel=Number(opt.body.get('channel'));
   if(path==='/api/cal/car-drive'){
     carPreview=opt.body.get('command')!=='save';
     return {ok:true,json:async()=>({pulseMs:0})};
   }
   if(path==='/api/cal/diagnostics'&&carPreview){
     carPreview=false;
     return {ok:true,json:async()=>({active:false,endedBy:'timer',carWheelsOff:true})};
   }
   if(path==='/api/cal/test'&&(opt.body.get('diagnostic')==='yes'||opt.body.get('mode')==='wrap')){
     timedDiagnostic=true;
     return {ok:true,json:async()=>({channel:8,pulseUs:2400,pulseMs:0})};
   }
   if(path==='/api/cal/save'){let i=Number(opt.body.get('wheel'));state.mask|=1<<i;state.neutral[i]=Number(opt.body.get('neutral'));state.direction[i]=Number(opt.body.get('dir'))}
   const data=path==='/api/status'?{pca:true}:path==='/api/cal/leg'?
     (opt.body.get('mode')==='crawl-lift'?{pulseMs:0,lowDeg:75,highDeg:135}:{pulseMs:0,lowDeg:20,highDeg:160}):
     path==='/api/cal/diagnostics'&&timedDiagnostic?{channel:8,active:false,endedBy:'timer',currentOff:4096,
       elapsedMs:8000,startOff:492,expectedOffTicks:492,wrapSteps:58}:
     path==='/api/cal/diagnostics'?{channel:legChannel,active:false,endedBy:'timer',currentOff:4096,secondExpectedOff:318,secondReadbackOff:318,
       sweepComplete:true,sweepTravelMs:2000}:structuredClone(state);
   return {ok:true,json:async()=>data};
 }
};vm.createContext(context);vm.runInContext(script,context);
const flush=()=>new Promise(r=>setImmediate(r));
(async()=>{
 await flush();assert(el('neutralTest').disabled);el('start').onclick();await flush();assert.equal(calls.filter(c=>c.path==='/api/cal/start').length,0);
 el('raised').checked=true;el('start').onclick();await flush();assert(!el('neutralTest').disabled);assert.equal(calls.filter(c=>c.path==='/api/cal/test').length,0,'begin must not move wheels');
 assert.equal(el('f1').value,2399);assert.equal(el('b3').value,0);
 const carStartedAt=calls.length;
 el('f2').value='543';await el('carCalForward').onclick();assert.equal(calls.length,carStartedAt);
 el('f2').value='2000';await el('carCalForward').onclick();
 assert.deepEqual(calls.slice(carStartedAt).map(c=>c.path),['/api/cal/car-drive','/api/cal/diagnostics']);
 assert.equal(calls[carStartedAt].body.get('command'),'forward');
 assert.equal(calls[carStartedAt].body.get('f2'),'2000');
 assert(el('message').textContent.includes('Wheel outputs are off'));
 await el('carCalSave').onclick();
 assert.equal(calls.at(-1).body.get('command'),'save');
 assert(el('message').textContent.includes('Car pulses saved'));
 el('legJog').onclick();await flush();assert.equal(calls.filter(c=>c.path==='/api/cal/leg').length,0);
 el('legClear').checked=true;el('legJog').onclick();await flush();assert.equal(calls.at(-1).body.get('mode'),'jog');
 assert.equal(calls.at(-1).body.get('channel'),'0');assert(el('legCenter').disabled);
 await new Promise(r=>setTimeout(r,125));assert(el('message').textContent.includes('Both commands were verified'));
 el('legCenter').onclick();await flush();assert.equal(calls.at(-1).body.get('mode'),'center');
 await new Promise(r=>setTimeout(r,125));assert(el('message').textContent.includes('Switch off servo power'));
 const legCalls=calls.filter(c=>c.path==='/api/cal/leg').length;
 el('legClear').checked=false;
 el('legSweep').onclick();await flush();assert.equal(calls.filter(c=>c.path==='/api/cal/leg').length,legCalls);
 el('legClear').checked=true;el('legSweep').onclick();await flush();
 assert.equal(calls.at(-1).body.get('mode'),'range');assert(!calls.at(-1).body.has('low'));
 assert(el('legChannel').disabled);await new Promise(r=>setTimeout(r,425));assert(el('message').textContent.includes('Commanded 20°–160° in 2.00 seconds'));
 const rearStartedAt=calls.length;
 await el('legSweepRear').onclick();
 assert.equal(calls.length,rearStartedAt,'rear lift tests require clearance confirmation');
 el('rearLiftsClear').checked=true;await el('legSweepRear').onclick();
 const rearRequests=calls.slice(rearStartedAt);
 assert.deepEqual(rearRequests.map(c=>c.path),['/api/cal/leg','/api/cal/diagnostics','/api/cal/leg','/api/cal/diagnostics']);
 assert.deepEqual(rearRequests.filter(c=>c.path==='/api/cal/leg').map(c=>c.body.get('channel')),['4','7']);
 assert(rearRequests.filter(c=>c.path==='/api/cal/leg').every(c=>c.body.get('mode')==='range'));
 assert(el('message').textContent.includes('complete for both rear lifters'));
 const arduinoStartedAt=calls.length;
 await el('legServoWrite').onclick();
 assert.equal(calls.length,arduinoStartedAt,'the Arduino test requires horn removal');
 el('rearRightHornDetached').checked=true;await el('legServoWrite').onclick();
 const arduinoRequests=calls.slice(arduinoStartedAt);
 assert.deepEqual(arduinoRequests.map(c=>c.path),['/api/cal/leg','/api/cal/diagnostics']);
 assert.equal(arduinoRequests[0].body.get('channel'),'7');
 assert.equal(arduinoRequests[0].body.get('mode'),'servo-write');
 assert.equal(arduinoRequests[0].body.get('hornDetached'),'yes');
 assert(el('message').textContent.includes('544, 1472 and 2400 µs'));
 for(const [channel,name] of [['5','front-left'],['7','back-right']]){
   const crawlLiftStartedAt=calls.length;
   el('legChannel').value=channel;el('legChannel').onchange();
   assert(!el('crawlLiftCheck').hidden);
   assert.equal(el('legCrawlLift').textContent,`Test ${name} crawl lift`);
   await el('legCrawlLift').onclick();
   assert.equal(calls.length,crawlLiftStartedAt,'the crawl lift test requires clearance');
   el('legClear').checked=true;await el('legCrawlLift').onclick();
   assert.deepEqual(calls.slice(crawlLiftStartedAt).map(c=>c.path),['/api/cal/leg','/api/cal/diagnostics']);
   assert.equal(calls[crawlLiftStartedAt].body.get('channel'),channel);
   assert.equal(calls[crawlLiftStartedAt].body.get('mode'),'crawl-lift');
   assert(el('message').textContent.includes(`CH${channel} completed 75° → 135° → 75°`));
 }
 el('legChannel').value='0';el('legChannel').onchange();assert(el('crawlLiftCheck').hidden);
 const startedAt=calls.length;
 await el('forwardTimedTest').onclick();
 const diagnosticRequests=calls.slice(startedAt);
 assert.deepEqual(diagnosticRequests.map(c=>c.path),['/api/cal/test','/api/cal/diagnostics']);
 assert.equal(diagnosticRequests[0].body.get('diagnostic'),'yes');
 assert.equal(diagnosticRequests[0].body.get('dir'),'1');
 assert.equal(diagnosticRequests[0].body.get('strength'),'full');
 assert(!diagnosticRequests[0].body.has('hold'));
 assert(el('message').textContent.includes('8-second command complete'));
 const wrapStartedAt=calls.length;
 await el('wheelWrapTest').onclick();
 const wrapRequests=calls.slice(wrapStartedAt);
 assert.deepEqual(wrapRequests.map(c=>c.path),['/api/cal/test','/api/cal/diagnostics']);
 assert.equal(wrapRequests[0].body.get('mode'),'wrap');
 assert(!wrapRequests[0].body.has('hold'));
 assert(el('message').textContent.includes('same direction'));
 for(let i=0;i<4;i++){
   el('wheel').value=String(i);el('wheel').onchange();await el('neutralTest').onclick();
   let c=calls.at(-1);assert.equal(c.path,'/api/cal/test');assert.equal(c.body.get('wheel'),String(i));assert.equal(c.body.get('mode'),'neutral');
   assert.equal(c.body.get('hold'),'yes');assert(el('forwardTest').disabled);
   assert.equal(el('neutralTest').textContent,'End stop-pulse test');
   await el('neutralTest').onclick();assert.equal(calls.at(-1).body.get('action'),'release');
   assert.equal(el('neutralTest').textContent,'Start stop-pulse test');
   const saves=calls.filter(c=>c.path==='/api/cal/save').length;el('save').onclick();await flush();assert.equal(calls.filter(c=>c.path==='/api/cal/save').length,saves,'observations required');
   el('stopped').checked=true;el('strength').value=i===0?'full':'100';
   await el('forwardTest').onclick();
   assert.equal(calls.at(-1).body.get('strength'),i===0?'full':'100');assert.equal(calls.at(-1).body.get('hold'),'yes');
   assert.equal(el('forwardTest').textContent,'Stop forward test');
   assert(el('wheel').disabled);
   if(i===0){
     await new Promise(r=>setTimeout(r,175));
     assert.equal(calls.at(-1).path,'/api/cal/hold');assert.equal(calls.at(-1).body.get('action'),'keep');
   }
   assert(!listeners.blur,'focus changes must not stop wheel tests');
   await el('forwardTest').onclick();
   assert.equal(calls.at(-1).path,'/api/cal/hold');assert.equal(calls.at(-1).body.get('action'),'release');
   assert.equal(el('forwardTest').textContent,'Start forward test');
   assert(!el('wheel').disabled);
   el('forward').checked=true;el('save').onclick();await flush();
 }
 assert(!el('finish').disabled);el('finish').onclick();await flush();assert(el('neutralTest').disabled);assert(el('message').textContent.includes('DISARMED'));
 state.mask=0;el('start').onclick();await flush();failTest=true;const before=calls.filter(c=>c.path==='/api/cal/test').length;el('neutralTest').onclick();await flush();assert(el('neutralTest').disabled);assert.equal(calls.filter(c=>c.path==='/api/cal/test').length,before+1,'never auto-retry wheel pulses');assert(calls.some(c=>c.path==='/api/stop'));
 console.log('PASS: calibration page support confirmation, no automatic motion, explicit single-wheel tests, observation gates, save flow and failure cancellation');
})().catch(e=>{console.error(e);process.exitCode=1});
