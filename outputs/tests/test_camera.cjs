const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const vm=require('node:vm');

const sketch=path.join(__dirname,'..','TRAX_HTTP_Starter');
function asset(file,name){
  const header=fs.readFileSync(path.join(sketch,file),'utf8');
  const pattern=new RegExp(`const char ${name}\\[\\] PROGMEM = R"([A-Z]+)\\(([\\s\\S]*?)\\)\\1";`);
  return header.match(pattern)[2];
}
const cameraAsset=name=>asset('CameraPage.h',name);

// Rasterize the same SVGs the operator prints and check the actual browser detector.
let detections;
const worker=vm.createContext({postMessage:markers=>{detections=markers}});
worker.self=worker;
worker.importScripts=(...urls)=>{
  const scripts={
    '/aruco.js':asset('FloorDetectorVendor.h','FLOOR_DETECTOR_VENDOR'),
    '/floor-markers.js':cameraAsset('FLOOR_MARKERS_JS'),
  };
  for(const url of urls)vm.runInContext(scripts[url],worker);
};
vm.runInContext(cameraAsset('FLOOR_WORKER_JS'),worker);
function detectPrintedMarker(id){
  const width=320,height=240;
  const rgba=new Uint8ClampedArray(width*height*4).fill(255);
  const svg=vm.runInContext(`detector.dictionary.generateSVG(${id})`,worker);
  const rectangles=svg.matchAll(/<rect x="(\d+)" y="(\d+)" width="(\d+)" height="(\d+)" fill="(white|black)"\/>/g);
  for(const [,rx,ry,rw,rh,fill] of rectangles){
    for(let y=0;y<Number(rh)*10;y++)for(let x=0;x<Number(rw)*10;x++){
      const index=((40+Number(ry)*10+y)*width+80+Number(rx)*10+x)*4;
      rgba.fill(fill==='white'?255:0,index,index+3);
    }
  }
  worker.onmessage({data:{width,height,pixels:rgba.buffer}});
  return Array.from(detections,({id,landmark})=>[id,landmark]);
}
for(const [id,label] of [[104,'Entrance'],[147,'Hallway'],[218,'Turn']]){
  assert.deepEqual(detectPrintedMarker(id),[[id,label]]);
}
assert.deepEqual(detectPrintedMarker(0),[],'Ignore markers outside the fourth-floor set');

async function checkCameraControls(){
  const els=new Map(),timers=new Map(),events={},requests=[];
  let now=1000,job=0,detector,videoUnavailable=false;
  let activeBitmaps=0;
  const context={drawImage(){},clearRect(){},beginPath(){},moveTo(){},lineTo(){},closePath(){},stroke(){},
    getImageData(){return {data:new Uint8ClampedArray(320*240*4)}}};
  function el(id){
    if(!els.has(id))els.set(id,{hidden:true,textContent:'',width:320,height:240,getContext:()=>context,setAttribute(){}});
    return els.get(id);
  }
  const browser={URL,AbortController,performance:{now:()=>now},
    document:{getElementById:el,hidden:false,addEventListener:(event,fn)=>events[event]=fn},
    window:{location:{href:'http://192.0.2.71/'},addEventListener:(event,fn)=>events[event]=fn},
    setTimeout:(fn,ms)=>{timers.set(++job,{fn,ms});return job},clearTimeout:id=>timers.delete(id),
    fetch:async(url,options)=>{
      requests.push({url:String(url),options});
      return {ok:!videoUnavailable,blob:async()=>({})};
    },
    createImageBitmap:async()=>{
      activeBitmaps++;
      return {width:320,height:240,close(){activeBitmaps--}};
    },
    Worker:class {
      constructor(url){assert.equal(url,'/floor-worker.js');detector=this;this.sent=0;this.terminated=false}
      postMessage(){this.sent++}
      terminate(){this.terminated=true}
    },
  };
  vm.runInNewContext(cameraAsset('CAMERA_JS'),browser);
  const flush=()=>new Promise(resolve=>setImmediate(resolve));
  async function nextFrame(after=300){
    assert.equal(timers.size,1,'Keep only one scheduled frame');
    const [id,{fn}]=timers.entries().next().value;
    timers.delete(id);now+=after;fn();await flush();
  }
  el('cameraToggle').onclick();await flush();
  assert.equal(el('cameraPanel').hidden,false);
  assert.equal(el('cameraStatus').textContent,'Live');
  assert.equal(requests[0].url,'http://192.0.2.71:81/frame.jpg');
  assert.equal(activeBitmaps,0);
  const found=[{id:104,landmark:'Entrance',corners:[{x:1,y:1},{x:2,y:1},{x:2,y:2},{x:1,y:2}]}];
  assert.equal(detector.sent,1);detector.onmessage({data:found});
  assert.match(el('floorStatus').textContent,/Looking for/);
  await nextFrame();assert.equal(detector.sent,2);detector.onmessage({data:found});
  assert.equal(el('floorStatus').textContent,'4th floor · Entrance');
  await nextFrame(1400);detector.onmessage({data:[]});
  assert.equal(el('floorStatus').textContent,'Last seen 4th floor · Entrance');
  videoUnavailable=true;await nextFrame();
  assert.match(el('cameraStatus').textContent,/Video unavailable/);
  browser.document.hidden=true;events.visibilitychange();
  assert(detector.terminated&&timers.size===0);
  browser.document.hidden=false;videoUnavailable=false;events.visibilitychange();await flush();
  assert.equal(el('cameraStatus').textContent,'Live');
  el('cameraToggle').onclick();assert(el('cameraPanel').hidden&&detector.terminated&&timers.size===0);
  assert(requests.every(({url})=>url.endsWith(':81/frame.jpg')));
  console.log('PASS: printed marker recognition, unknown-tag rejection, separate video port, camera pause and frame cleanup');
}

checkCameraControls().catch(error=>{console.error(error);process.exitCode=1});
