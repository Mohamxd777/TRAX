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
  const els=new Map(),timers=new Map(),events={},requests=[],drawn=[];
  let now=1000,job=0,detector,videoStatus=200,frameDelay=300,decodeDelay=0;
  let activeBitmaps=0,activeRequests=0,imageClears=0,remote=false;
  const context={drawImage(bitmap){drawn.push(bitmap.marker)},clearRect(){},beginPath(){},moveTo(){},lineTo(){},closePath(){},stroke(){},
    getImageData(){return {data:new Uint8ClampedArray(320*240*4)}}};
  function el(id){
    const canvas=id==='cameraView'?{...context,clearRect(){imageClears++}}:context;
    if(!els.has(id))els.set(id,{hidden:true,textContent:'',width:320,height:240,getContext:()=>canvas,setAttribute(){}});
    return els.get(id);
  }
  const schedule=(fn,ms)=>{timers.set(++job,{fn,at:now+ms});return job};
  const jpeg=marker=>[0,0,0,4,0xff,0xd8,marker,0xd9];
  const browser={URL,Blob,AbortController,performance:{now:()=>now},
    document:{getElementById:el,documentElement:{hasAttribute:()=>remote},hidden:false,addEventListener:(event,fn)=>events[event]=fn},
    window:{location:{href:'http://192.0.2.71/'},addEventListener:(event,fn)=>events[event]=fn},
    setTimeout:schedule,clearTimeout:id=>timers.delete(id),
    fetch:async(url,options)=>{
      requests.push({url:String(url),options});
      assert.equal(++activeRequests,1,'Keep only one camera stream open');
      const status=videoStatus;
      if(status!==200){activeRequests--;return {ok:false,status}}
      if(remote){
        return {ok:true,status,arrayBuffer:async()=>{
          activeRequests--;
          return Uint8Array.from(jpeg(1).slice(4)).buffer;
        }};
      }
      let index=0,closed=false;
      const chunks=[jpeg(1).slice(0,2),jpeg(1).slice(2,6),jpeg(1).slice(6),[...jpeg(2),...jpeg(3)]];
      function close(){if(!closed){closed=true;activeRequests--}}
      options.signal.addEventListener('abort',close,{once:true});
      return {ok:true,status,body:{getReader:()=>({read:async()=>{
        if(index===chunks.length){close();return {done:true}}
        if(index===3)await new Promise((resolve,reject)=>{
          const id=schedule(resolve,frameDelay);
          options.signal.addEventListener('abort',()=>{timers.delete(id);reject(Error('Aborted'))},{once:true});
        });
        return {done:false,value:Uint8Array.from(chunks[index++])};
      }})}};
    },
    createImageBitmap:async(blob)=>{
      const bytes=new Uint8Array(await blob.arrayBuffer());
      assert.deepEqual(Array.from(bytes.slice(0,2)),[0xff,0xd8]);
      assert.equal(bytes.length,4);
      if(decodeDelay)await new Promise(resolve=>schedule(resolve,decodeDelay));
      activeBitmaps++;
      return {width:320,height:240,marker:bytes[2],close(){activeBitmaps--}};
    },
    Worker:class {
      constructor(url){assert.equal(url,'/floor-worker.js');detector=this;this.sent=0;this.terminated=false}
      postMessage(){this.sent++}
      terminate(){this.terminated=true}
    },
  };
  vm.runInNewContext(cameraAsset('CAMERA_JS'),browser);
  const flush=()=>new Promise(resolve=>setImmediate(resolve));
  async function advance(after){
    const end=now+after;
    while(timers.size){
      const [id,{fn,at}]=[...timers].sort((a,b)=>a[1].at-b[1].at)[0];
      if(at>end)break;
      timers.delete(id);now=at;fn();await flush();
    }
    now=end;
  }
  el('cameraToggle').onclick();await flush();
  assert.equal(el('cameraPanel').hidden,false);
  assert.equal(el('cameraStatus').textContent,'Live');
  assert.equal(requests[0].url,'http://192.0.2.71:81/stream');
  assert.equal(activeBitmaps,0);
  assert.deepEqual(drawn,[1],'Display a JPEG split across reads');
  const found=[{id:104,landmark:'Entrance',corners:[{x:1,y:1},{x:2,y:1},{x:2,y:2},{x:1,y:2}]}];
  assert.equal(detector.sent,1);detector.onmessage({data:found});
  assert.match(el('floorStatus').textContent,/Looking for/);
  await advance(300);assert.equal(detector.sent,2);detector.onmessage({data:found});
  assert(drawn.includes(3)&&!drawn.includes(2),'Render only the newest JPEG from a read');
  assert.equal(el('floorStatus').textContent,'4th floor · Entrance');
  const beforeMiss=imageClears;
  videoStatus=429;await advance(450);
  assert.equal(el('cameraStatus').textContent,'Live');
  assert.equal(imageClears,beforeMiss,'A rate limit must not blank the last frame');
  videoStatus=200;frameDelay=1860;await advance(400);
  await advance(1200);
  assert.equal(el('cameraStatus').textContent,'Video delayed · last frame');
  assert.equal(imageClears,beforeMiss);
  assert.equal(el('floorStatus').textContent,'Last seen 4th floor · Entrance');
  await advance(650);
  assert.equal(el('cameraStatus').textContent,'Live','A late JPEG should restore the preview');
  assert.equal(imageClears,beforeMiss);

  el('cameraToggle').onclick();await flush();
  frameDelay=6000;el('cameraToggle').onclick();await flush();
  const beforeOutage=imageClears;
  await advance(1300);
  assert.equal(el('cameraStatus').textContent,'Video delayed · last frame');
  assert.equal(imageClears,beforeOutage);
  await advance(2300);
  assert.match(el('cameraStatus').textContent,/Video unavailable/);
  assert.equal(imageClears,beforeOutage+1,'A stale picture must be removed');
  frameDelay=300;await advance(1600);
  assert.equal(el('cameraStatus').textContent,'Live');
  browser.document.hidden=true;events.visibilitychange();await flush();
  assert(detector.terminated&&timers.size===0);
  browser.document.hidden=false;events.visibilitychange();await flush();
  assert.equal(el('cameraStatus').textContent,'Live');
  el('cameraToggle').onclick();await flush();
  assert(el('cameraPanel').hidden&&detector.terminated&&timers.size===0);
  assert(requests.every(({url})=>url.endsWith(':81/stream')));

  drawn.length=0;decodeDelay=550;
  el('cameraToggle').onclick();await flush();
  await advance(550);assert.deepEqual(drawn,[1]);
  await advance(550);
  assert.deepEqual(drawn,[1,1],'Keep only the latest frame waiting for a slow decoder');
  el('cameraToggle').onclick();await advance(550);
  assert.deepEqual(drawn,[1,1],'A decode from a closed preview must not draw');
  assert.equal(activeBitmaps,0);
  assert.equal(activeRequests,0);

  remote=true;decodeDelay=0;drawn.length=requests.length=0;
  browser.window.location.href='https://trax-test.example.com/';
  vm.runInNewContext(cameraAsset('CAMERA_JS'),browser);
  el('cameraToggle').onclick();await flush();
  assert.deepEqual(drawn,[1]);
  assert.equal(requests[0].url,'https://trax-test.example.com/frame.jpg');
  await advance(399);assert.equal(requests.length,1);
  videoStatus=503;
  await advance(1);assert.equal(requests.length,2);
  await advance(1999);assert.equal(requests.length,2,'Remote failures give the control link time to recover');
  videoStatus=200;
  await advance(1);assert.deepEqual(drawn,[1,1]);
  el('cameraToggle').onclick();await flush();
  assert.equal(timers.size,0);
  console.log('PASS: marker detection, local streams, remote snapshots, recovery, stale-frame removal and pause');
}

checkCameraControls().catch(error=>{console.error(error);process.exitCode=1});
