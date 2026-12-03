process.chdir(require('path').resolve(__dirname,'..','..'));
const fs=require('fs'),vm=require('vm'),assert=require('assert');
const page=fs.readFileSync('outputs/TRAX_HTTP_Starter/Dashboard.h','utf8');
const script=page.match(/<script>([\s\S]*?)<\/script>/)[1];
const els=new Map(),listeners={},intervals=[];
function el(id){if(!els.has(id))els.set(id,{disabled:false,textContent:'',value:'20',dataset:{dir:id},setPointerCapture(){}});return els.get(id)}
el('mode').value='crawl';el('crawlReady').checked=false;
el('crawlForwardTrim').value='45';el('crawlBackwardTrim').value='6';
assert(!page.includes('id="carTestPulses"'),'Car uses its saved pulses without a profile checkbox');
const dirs=['f','b','l','r'].map(el),calls=[],timeouts=[];
let state={armed:false,mode:'none',calibrated:false,pca:true,mpu:false,ip:'192.0.2.10',lease:''},fail=false,latency=0,httpError=0;
const context={console,URLSearchParams,AbortController,setTimeout:(f,ms)=>{timeouts.push(ms);return setTimeout(f,ms)},clearTimeout,
 document:{getElementById:el,querySelectorAll:()=>dirs,addEventListener:(n,f)=>listeners[n]=f,hidden:false},
 window:{addEventListener:(n,f)=>listeners[n]=f},navigator:{sendBeacon:(p)=>calls.push({path:p,beacon:true})},
 setInterval:(fn)=>intervals.push(fn),fetch:async(path,opt)=>{calls.push({path,opt});if(fail)throw Error('offline');
   if(latency)await new Promise((resolve,reject)=>{const timer=setTimeout(resolve,latency);opt.signal.addEventListener('abort',()=>{clearTimeout(timer);const e=Error('aborted');e.name='AbortError';reject(e)},{once:true})});
   if(httpError&&path==='/api/drive')return {ok:false,status:httpError,json:async()=>({error:'lease expired'})};
   if(path==='/api/arm')state={...state,armed:true,lease:'test-lease',mode:opt.body.get('mode'),carReady:false,carTestedPulses:opt.body.get('mode')==='car'};
   if(path==='/api/stop')state={...state,armed:false,lease:'',mode:'none',carReady:false};
   if(path==='/api/drive'&&opt.body.has('height'))state={...state,carReady:false};
   return {ok:true,json:async()=>({...state})};}
};
vm.createContext(context);vm.runInContext(script,context);
const flush=()=>new Promise(r=>setImmediate(r));
(async()=>{await flush();assert(el('arm').disabled);assert(dirs.every(d=>d.disabled));
 el('crawlReady').checked=true;el('crawlReady').onchange();assert(!el('arm').disabled);
 await el('arm').onclick();assert(dirs.every(d=>!d.disabled));
 assert.equal(calls.at(-1).opt.body.get('mode'),'crawl');assert.equal(calls.at(-1).opt.body.get('ready'),'yes');
 assert.equal(el('connection').textContent,'Armed · crawl');assert(el('mode').disabled);
 latency=20;const heartbeat=vm.runInContext('motion()',context);latency=0;
 dirs[2].onpointerdown({preventDefault(){},pointerId:1});
 assert.equal(calls.at(-1).opt.body.get('s'),'0');
 await heartbeat;await flush();
 assert.equal(calls.at(-1).opt.body.get('s'),'-20');
 assert(!calls.at(-1).opt.body.has('crawlTrim'));
 dirs[2].onpointerup();await flush();assert(dirs.every(d=>d.disabled));
 for(const [button,value] of [[dirs[0],'45'],[dirs[1],'6']]){
   await el('arm').onclick();
   button.onpointerdown({preventDefault(){},pointerId:1});await flush();
   assert.equal(calls.at(-1).opt.body.get('crawlTrim'),value);
   button.onpointerup();await flush();
 }
 el('mode').value='car';el('mode').onchange();
 assert(el('crawlTrimPanel').hidden);
 assert(el('arm').disabled&&el('speed').disabled&&el('clearanceText').textContent.includes('All wheels are raised'));
 assert.equal(el('arm').textContent,'ARM CAR');
 el('crawlReady').checked=true;el('crawlReady').onchange();await el('arm').onclick();
 assert.equal(calls.at(-1).opt.body.get('mode'),'car');
 assert(!calls.at(-1).opt.body.has('testPulses')&&dirs.every(d=>d.disabled));
 state.carReady=true;await vm.runInContext('motion()',context);assert(dirs.every(d=>!d.disabled));
 for(const [id,level] of [['carHeightHigh','1'],['carHeightLow','-1']]){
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
 latency=20;dirs[0].onpointerdown({preventDefault(){},pointerId:1});latency=0;
 assert.equal(calls.at(-1).opt.body.get('t'),'20');
 dirs[0].onpointerup();await new Promise(r=>setTimeout(r,40));
 assert.equal(calls.at(-1).path,'/api/drive');assert.equal(calls.at(-1).opt.body.get('t'),'0');
 assert.equal(el('connection').textContent,'Armed · car · tested pulses');
 await el('stop').onclick();assert(dirs.every(d=>d.disabled));
 state.calibrated=false;await vm.runInContext('poll()',context);
 el('mode').value='wheels';el('mode').onchange();assert(el('arm').disabled);
 state.calibrated=true;await vm.runInContext('poll()',context);assert(!el('arm').disabled);
 await el('arm').onclick();assert(dirs.every(d=>!d.disabled));
 assert.equal(calls.at(-1).opt.body.get('mode'),'wheels');
 dirs[0].onpointerdown({preventDefault(){},pointerId:1});await flush();
 let command=calls.findLast(c=>c.path==='/api/drive');assert.equal(command.opt.method,'POST');assert.equal(command.opt.body.get('t'),'20');assert.equal(command.opt.body.get('lease'),'test-lease');
 dirs[0].onpointerup();await flush();assert(dirs.every(d=>d.disabled));
 assert.equal(timeouts[0],2000,'status must tolerate normal Wi-Fi latency');
 await el('arm').onclick();const before=calls.length;await vm.runInContext('poll()',context);assert.equal(calls.length,before,'status polling must stop while armed');
 fail=true;await vm.runInContext('motion()',context);assert.equal(el('connection').textContent,'Connection delayed · controls paused');assert(dirs.every(d=>d.disabled));assert.equal(timeouts.at(-2),450,'movement keeps short timeout');
 await vm.runInContext('poll()',context);assert.notEqual(el('connection').textContent,'Disconnected');
 await vm.runInContext('poll()',context);assert.equal(el('connection').textContent,'Disconnected');
 fail=false;state={...state,armed:false,lease:''};latency=700;await vm.runInContext('poll()',context);assert.equal(el('connection').textContent,'Connected · disarmed');assert.equal(el('message').textContent,'');latency=0;
 await el('arm').onclick();httpError=403;await vm.runInContext('motion()',context);assert.equal(el('connection').textContent,'Connected · controls paused');assert(dirs.every(d=>d.disabled));httpError=0;
 const idleCalls=calls.length;listeners.blur();listeners.pagehide();assert.equal(calls.length,idleCalls);
 await vm.runInContext('poll()',context);assert(!el('arm').disabled);
 await el('arm').onclick();listeners.pagehide();assert(calls.at(-1).beacon);
 console.log('PASS: crawl and wheel controls, separate status/control deadlines, no armed polling, safe pause and recovery');
})().catch(e=>{console.error(e);process.exitCode=1});
