process.chdir(require('path').resolve(__dirname,'..','..'));
const fs=require('fs'),vm=require('vm'),assert=require('assert');
const page=fs.readFileSync('outputs/TRAX_HTTP_Starter/Dashboard.h','utf8');
const script=page.match(/<script>([\s\S]*?)<\/script>/)[1];
const els=new Map(),listeners={},intervals=[];
function el(id){if(!els.has(id))els.set(id,{disabled:false,textContent:'',value:'20',dataset:{dir:id},setPointerCapture(){}});return els.get(id)}
el('mode').value='crawl';el('crawlReady').checked=false;
el('cameraPanel').hidden=true;
el('crawlGait').value='ripple';
assert(page.includes('<option value="single" selected>Single</option>'));
el('crawlForwardTrim').value='45';el('crawlBackwardTrim').value='6';
assert(!page.includes('id="carTestPulses"'),'Car uses its saved pulses without a profile checkbox');
const dirs=['f','b','l','r','fl','fr'].map(el),calls=[],timeouts=[];
let state={armed:false,mode:'none',calibrated:false,pca:true,mpu:false,ip:'192.0.2.10',lease:''},fail=false,latency=0,httpError=0,abortedDriveRequests=0,dropArmReply=false;
const context={crypto:require("crypto").webcrypto,console,URL,URLSearchParams,AbortController,performance,setTimeout:(f,ms)=>{timeouts.push(ms);return setTimeout(f,ms)},clearTimeout,
 document:{getElementById:el,querySelectorAll:()=>dirs,addEventListener:(n,f)=>listeners[n]=f,hidden:false},
 window:{location:{href:'http://192.0.2.10/'},addEventListener:(n,f)=>listeners[n]=f},navigator:{sendBeacon:(p)=>calls.push({path:p,beacon:true})},
 setInterval:(fn)=>intervals.push(fn),fetch:async(path,opt)=>{calls.push({path,opt});if(fail)throw Error('offline');
   if(latency)await new Promise((resolve,reject)=>{const timer=setTimeout(resolve,latency);opt.signal.addEventListener('abort',()=>{clearTimeout(timer);const e=Error('aborted');e.name='AbortError';reject(e)},{once:true})});
   if(httpError&&path==='/api/drive')return {ok:false,status:httpError,json:async()=>({error:'lease expired'})};
   if(abortedDriveRequests&&path==='/api/drive'){
     abortedDriveRequests--;
     const error=Error('aborted');error.name='AbortError';throw error;
   }
   if(path==='/api/arm')state={...state,armed:true,lease:'test-lease',mode:opt.body.get('mode'),crawlGait:opt.body.get('gait'),carReady:false,poseChanging:opt.body.get('mode')==='car',carTestedPulses:opt.body.get('mode')==='car'};
   if(path==='/api/arm' && dropArmReply){
     state.lease=opt.body.get('owner');dropArmReply=false;
     throw new TypeError('Lost arm response');
   }
   if(path==='/api/stop')state={...state,armed:false,lease:'',mode:'none',carReady:false,poseChanging:false,throttle:0,steer:0};
   if(path==='/api/drive'){
     state={...state,throttle:Number(opt.body.get('t')),steer:Number(opt.body.get('s'))};
     if(opt.body.has('height'))state.carReady=false;
     if(opt.body.has('gait'))state.crawlGait=opt.body.get('gait');
     if(opt.body.has('mode'))state={...state,mode:opt.body.get('mode'),poseChanging:true,carReady:false,carTestedPulses:opt.body.get('mode')==='car'};
   }
   return {ok:true,json:async()=>({...state})};}
};
vm.createContext(context);vm.runInContext(script,context);
const flush=()=>new Promise(r=>setImmediate(r));
(async()=>{await flush();assert(el('arm').disabled);assert(dirs.every(d=>d.disabled));
 assert(!el('crawlGaitRow').hidden&&!el('crawlGait').disabled);
 assert(!el('steeringRow').hidden&&el('steering').disabled);
 assert(el('cameraToggle').disabled);
 state.cameraInitError=0x105;await vm.runInContext('poll()',context);
 assert.equal(el('cameraCheck').textContent,'Camera sensor error 105');
 state.cameraReady=true;await vm.runInContext('poll()',context);
 assert(!el('cameraToggle').disabled&&el('cameraToggle').textContent==='Show camera');
 assert(!el('headingPanel').hidden&&el('headingHold').disabled);
 state.mpu=state.headingReady=true;await vm.runInContext('poll()',context);
 assert(!el('headingHold').disabled);
 el('headingHold').checked=true;
 el('crawlReady').checked=true;el('crawlReady').onchange();assert(!el('arm').disabled);
 await el('arm').onclick();assert(dirs.every(d=>!d.disabled));
 assert.equal(calls.at(-1).opt.body.get('mode'),'crawl');assert.equal(calls.at(-1).opt.body.get('ready'),'yes');
 assert.equal(calls.at(-1).opt.body.get('gait'),'ripple');
 assert.equal(el('connection').textContent,'Armed · crawl · ripple');assert(el('mode').disabled&&!el('crawlGait').disabled);
 latency=20;const heartbeat=vm.runInContext('motion()',context);latency=0;
 dirs[2].onpointerdown({preventDefault(){},pointerId:1});
 assert.equal(calls.at(-1).opt.body.get('s'),'0');
 await heartbeat;await flush();
 assert.equal(calls.at(-1).opt.body.get('s'),'-20');
 assert(!calls.at(-1).opt.body.has('heading'));
 assert(!calls.at(-1).opt.body.has('crawlTrim'));
 assert(el('switchMode').disabled&&el('crawlGait').disabled);
 dirs[2].onpointerup();await flush();assert(dirs.every(d=>!d.disabled));
 assert.equal(calls.at(-1).opt.body.get('s'),'0');
 for(const [button,value] of [[dirs[0],'45'],[dirs[1],'6']]){
   button.onpointerdown({preventDefault(){},pointerId:1});await flush();
   assert.equal(calls.at(-1).opt.body.get('crawlTrim'),value);
   assert.equal(calls.at(-1).opt.body.get('heading'),'yes');
   button.onpointerup();await flush();
 }
 el('steering').value='-15';el('steering').oninput();await flush();
 assert.equal(el('steeringText').textContent,'Left 15°');
 assert.equal(calls.at(-1).opt.body.get('s'),'0');
 dirs[0].onpointerdown({preventDefault(){},pointerId:1});await flush();
 assert.equal(calls.at(-1).opt.body.get('s'),'-10');
 assert(!calls.at(-1).opt.body.has('heading'));
 assert.equal(calls.at(-1).opt.body.get('crawlTrim'),'45');
 el('steering').value='9';el('steering').oninput();await flush();
 assert.equal(calls.at(-1).opt.body.get('s'),'7');
 dirs[0].onpointerup();await flush();assert.equal(calls.at(-1).opt.body.get('s'),'0');
 dirs[1].onpointerdown({preventDefault(){},pointerId:1});await flush();
 assert.equal(calls.at(-1).opt.body.get('s'),'-7');
 assert.equal(calls.at(-1).opt.body.get('crawlTrim'),'6');
 el('steeringCenter').onclick();await flush();
 assert.equal(el('steeringText').textContent,'Centered');
 assert.equal(calls.at(-1).opt.body.get('s'),'0');
 dirs[1].onpointerup();await flush();
 el('steering').value='9';el('steering').oninput();await flush();
 el('crawlGait').value='trot';el('crawlGait').onchange();await flush();
 assert.equal(calls.at(-1).opt.body.get('gait'),'trot');
 assert.equal(el('connection').textContent,'Armed · crawl · trot');
 el('speed').value='40';el('speed').oninput();assert.equal(el('speedText').textContent,'100%');
 dirs[4].onpointerdown({preventDefault(){},pointerId:1});await flush();
 assert.equal(calls.at(-1).opt.body.get('t'),'40');assert.equal(calls.at(-1).opt.body.get('s'),'-20');
 dirs[4].onpointerup();await flush();el('speed').value='20';
 el('switchMode').onclick();await flush();
 assert.equal(calls.at(-1).opt.body.get('mode'),'car');
 assert(el('crawlTrimPanel').hidden&&el('crawlGaitRow').hidden);
 assert(el('headingPanel').hidden);
 assert.equal(el('switchMode').textContent,'Switch to Crawl');
 assert.equal(el('steeringText').textContent,'Centered');
 assert(el('switchMode').disabled&&el('speed').disabled&&dirs.every(d=>d.disabled));
 state.carReady=true;state.poseChanging=false;await vm.runInContext('motion()',context);assert(dirs.every(d=>!d.disabled));
 for(const [id,level] of [['carHeightHigh','1'],['carHeightNormal','0'],['carHeightLow','-1']]){
   assert(!el(id).disabled);
   el(id).onclick();await flush();
   assert.equal(calls.at(-1).opt.body.get('height'),level);
   assert.equal(calls.at(-1).opt.body.get('t'),'0');
   assert.equal(calls.at(-1).opt.body.get('s'),'0');
   assert(dirs.every(d=>d.disabled));
   assert(el('carHeightHigh').disabled&&el('carHeightLow').disabled);
   state.carReady=true;await vm.runInContext('motion()',context);
   assert(!calls.at(-1).opt.body.has('height'));
 }
 el('steering').value='-9';el('steering').oninput();await flush();
 assert.equal(calls.at(-1).opt.body.get('axle'),'-9');
 assert.equal(calls.at(-1).opt.body.get('t'),'0');
 assert.equal(calls.at(-1).opt.body.get('s'),'0');
 latency=20;dirs[0].onpointerdown({preventDefault(){},pointerId:1});latency=0;
 assert.equal(calls.at(-1).opt.body.get('t'),'40');
 assert.equal(calls.at(-1).opt.body.get('s'),'0');
 assert.equal(calls.at(-1).opt.body.get('axle'),'-9');
 dirs[0].onpointerup();await new Promise(r=>setTimeout(r,40));
 assert.equal(calls.at(-1).path,'/api/drive');assert.equal(calls.at(-1).opt.body.get('t'),'0');
 el('steeringCenter').onclick();await flush();
 assert.equal(calls.at(-1).opt.body.get('axle'),'0');
 dirs[3].onpointerdown({preventDefault(){},pointerId:1});await flush();
 assert.equal(calls.at(-1).opt.body.get('s'),'40');
 assert.equal(calls.at(-1).opt.body.get('axle'),'0');
 dirs[3].onpointerup();await flush();
 assert.equal(calls.at(-1).opt.body.get('axle'),'0');
 assert.equal(el('connection').textContent,'Armed · car · tested pulses');
 for(const [button,angle] of [[dirs[4],'-15'],[dirs[5],'15']]){
   button.onpointerdown({preventDefault(){},pointerId:1});await flush();
   assert.equal(calls.at(-1).opt.body.get('t'),'40');
   assert.equal(calls.at(-1).opt.body.get('s'),'0');
   assert.equal(calls.at(-1).opt.body.get('axle'),angle);
   button.onpointerup();await flush();
 }
 el('switchMode').onclick();await flush();assert.equal(calls.at(-1).opt.body.get('mode'),'crawl');
 assert.equal(calls.at(-1).opt.body.get('gait'),'trot');assert(dirs.every(d=>d.disabled));
 state.poseChanging=false;await vm.runInContext('motion()',context);assert(dirs.every(d=>!d.disabled));
 await el('stop').onclick();assert(dirs.every(d=>d.disabled));
 state.calibrated=false;await vm.runInContext('poll()',context);
 el('mode').value='wheels';el('mode').onchange();assert(el('arm').disabled);
 assert(el('steeringRow').hidden&&el('steering').disabled);
 state.calibrated=true;await vm.runInContext('poll()',context);assert(!el('arm').disabled);
 await el('arm').onclick();assert(dirs.slice(0,4).every(d=>!d.disabled)&&dirs.slice(4).every(d=>d.hidden&&d.disabled));
 assert.equal(calls.at(-1).opt.body.get('mode'),'wheels');
 dirs[0].onpointerdown({preventDefault(){},pointerId:1});await flush();
 let command=calls.findLast(c=>c.path==='/api/drive');assert.equal(command.opt.method,'POST');assert.equal(command.opt.body.get('t'),'20');assert.equal(command.opt.body.get('lease'),'test-lease');
 dirs[0].onpointerup();await flush();assert(dirs.every(d=>d.disabled));
 assert.equal(timeouts[0],2000,'status must tolerate normal Wi-Fi latency');
 await el('arm').onclick();const before=calls.length;await vm.runInContext('poll()',context);assert.equal(calls.length,before,'status polling must stop while armed');
 const droppedStart=calls.length;
 abortedDriveRequests=1;
 dirs[0].onpointerdown({preventDefault(){},pointerId:2});await flush();
 const recovery=calls.slice(droppedStart).filter(c=>c.path==='/api/drive');
 assert(Number(recovery[0].opt.body.get('t'))>0);
 assert.equal(recovery[1].opt.body.get('t'),'0');assert.equal(recovery[1].opt.body.get('s'),'0');
 assert.equal(vm.runInContext('armed && held===null',context),true);
 assert(calls.slice(droppedStart).every(c=>c.path!=='/api/stop'));
 fail=true;await vm.runInContext('motion()',context);assert.equal(el('connection').textContent,'Connection delayed · controls paused');assert(dirs.every(d=>d.disabled));assert.equal(timeouts.at(-2),250,'movement keeps short timeout');
 await vm.runInContext('poll()',context);assert.notEqual(el('connection').textContent,'Disconnected');
 await vm.runInContext('poll()',context);assert.equal(el('connection').textContent,'Disconnected');
 fail=false;state={...state,armed:false,lease:''};latency=700;await vm.runInContext('poll()',context);assert.equal(el('connection').textContent,'Connected · disarmed');assert.equal(el('message').textContent,'');latency=0;
 await el('arm').onclick();httpError=403;await vm.runInContext('motion()',context);assert.equal(el('connection').textContent,'Connected · controls paused');assert(dirs.every(d=>d.disabled));httpError=0;
 const idleCalls=calls.length;listeners.blur();listeners.pagehide();assert.equal(calls.length,idleCalls);
 await vm.runInContext('poll()',context);assert(!el('arm').disabled);
 await el('arm').onclick();listeners.pagehide();assert(calls.at(-1).beacon);
 await el('stop').onclick();
 el('mode').value='car';el('mode').onchange();el('crawlReady').checked=true;el('crawlReady').onchange();
 const carArmStart=calls.length;
 const carArmTimeouts=timeouts.length;
 abortedDriveRequests=1;
 await el('arm').onclick();await flush();
 const [arm,firstPoseHeartbeat,retry]=calls.slice(carArmStart);
 assert.equal(arm.path,'/api/arm');
 assert.deepEqual(calls.slice(carArmStart).map(call=>call.path),['/api/arm','/api/drive','/api/drive']);
 assert.deepEqual(timeouts.slice(carArmTimeouts),[2000,180,180]);
 for(const call of [firstPoseHeartbeat,retry]){
   assert.equal(call.opt.body.get('t'),'0');assert.equal(call.opt.body.get('s'),'0');
 }
 assert.equal(Number(retry.opt.body.get('seq')),Number(firstPoseHeartbeat.opt.body.get('seq'))+1);
 assert.equal(el('connection').textContent,'Armed · car · tested pulses');
 assert(dirs.every(d=>d.disabled));
 const failedPoseStart=calls.length;
 abortedDriveRequests=2;await vm.runInContext('motion()',context);await flush();
 assert.deepEqual(calls.slice(failedPoseStart).map(call=>call.path),['/api/drive','/api/drive']);
 assert.equal(el('connection').textContent,'Checking TRAX');
 state.linkPaused=true;state.resumeToken='after-timeout';
 await vm.runInContext('poll()',context);
 assert.equal(calls.at(-1).opt.body.get('resumeToken'),'after-timeout');
 assert.equal(calls.at(-1).opt.body.get('t'),'0');
 assert.equal(el('connection').textContent,'Armed \u00b7 car \u00b7 tested pulses');
 await el('stop').onclick();
 let socket;
 context.WebSocket=class {
   static OPEN=1;
   constructor(url){socket=this;this.url=String(url);this.readyState=0;this.messages=[]}
   send(message){this.messages.push(message)}
   close(){this.readyState=3;this.onclose?.()}
 };
 state.carPoseLink=true;
 await vm.runInContext('poll()',context);
 await el('arm').onclick();await flush();
 assert.equal(socket.url,'ws://192.0.2.10:82/car-pose');
 socket.readyState=1;socket.onopen();socket.onmessage({data:'posing'});
 const beforeSocketBeat=calls.length;
 await vm.runInContext('motion()',context);
 assert.equal(calls.length,beforeSocketBeat,'The open pose link replaces HTTP heartbeats');
 assert.deepEqual(socket.messages,['test-lease','test-lease']);
 assert(dirs.every(d=>d.disabled));
 state.poseChanging=false;state.carReady=true;socket.onmessage({data:'ready'});await flush();
 assert(dirs.every(d=>!d.disabled));
 assert.equal(socket.readyState,1,'Keep the connection while Car is ready and parked');
 await vm.runInContext('motion()',context);
 assert.equal(calls.length,beforeSocketBeat);
 dirs[0].onpointerdown({preventDefault(){},pointerId:1});await flush();
 assert.equal(calls.at(-1).path,'/api/drive');
 assert.equal(calls.at(-1).opt.body.get('t'),'40');
 assert.equal(socket.readyState,3,'A steering or drive command uses the regular control path');
 dirs[0].onpointerup();await flush();
 assert.equal(calls.at(-1).opt.body.get('t'),'0');
 await el('stop').onclick();
 dropArmReply=true;const startLostArm=calls.length;
 await el('arm').onclick();assert(state.armed);
 assert.equal(el('connection').textContent,'Checking TRAX');
 await vm.runInContext('poll()',context);
 assert.equal(el('arm').textContent,'DISARM');
 assert(calls.slice(startLostArm).every(c=>c.path!=='/api/stop'));
 assert.equal(calls.at(-1).opt.body.get('t'),'0');
 await el('stop').onclick();assert(!state.armed);
 console.log('PASS: crawl and wheel controls, persistent Car pose link, safe HTTP fallback, pause and recovery');
})().catch(e=>{console.error(e);process.exitCode=1});
