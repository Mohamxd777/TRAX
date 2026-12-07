#pragma once

const char FLOOR_MARKERS_JS[] PROGMEM = R"FLOORJS(
const floorDictionary='ARUCO_MIP_36h12';
const floorMarkers={104:'Entrance',147:'Hallway',218:'Turn'};
if(typeof document!=='undefined'){
  const dictionary=new AR.Dictionary(floorDictionary);
  const sheets=document.getElementById('markerSheets');
  for(const [id,landmark] of Object.entries(floorMarkers)){
    const sheet=document.createElement('section');
    const title=document.createElement('h2');
    title.textContent=`4th floor · ${landmark} · ${id}`;
    const tag=document.createElement('div');
    tag.innerHTML=dictionary.generateSVG(Number(id));
    sheet.append(title,tag);
    sheets.append(sheet);
  }
  document.getElementById('print').onclick=()=>window.print();
}
)FLOORJS";

const char FLOOR_MARKERS_PAGE[] PROGMEM = R"FLOORHTML(
<!doctype html><html lang="en"><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>TRAX · Fourth-floor markers</title>
<style>
body{font:16px/1.45 system-ui,sans-serif;margin:24px;color:#111;background:#fff}
section{margin:24px 0}svg{display:block;width:min(145mm,100%);height:auto}
button{font:inherit;padding:8px 14px}@media print{body{margin:0}header{display:none}section{break-after:page}section:last-child{break-after:auto}}
</style>
<header><h1>Fourth-floor markers</h1>
<p>Print at actual size in black and white. Keep the white border. Place each marker flat, at camera height, where its label matches the location.</p>
<button id="print">Print markers</button></header>
<div id="markerSheets"></div>
<script src="/aruco.js"></script><script src="/floor-markers.js"></script>
</html>
)FLOORHTML";

const char FLOOR_WORKER_JS[] PROGMEM = R"WORKERJS(
importScripts('/aruco.js','/floor-markers.js');
const detector=new AR.Detector({dictionaryName:floorDictionary,maxHammingDistance:2});
self.onmessage=({data:{width,height,pixels}})=>{
  const markers=detector.detectImage(width,height,new Uint8ClampedArray(pixels))
    .filter(marker=>Object.hasOwn(floorMarkers,marker.id))
    .map(({id,corners})=>({id,corners,landmark:floorMarkers[id]}));
  self.postMessage(markers);
};
)WORKERJS";

const char CAMERA_JS[] PROGMEM = R"CAMERAJS(
(() => {
  const toggle=document.getElementById('cameraToggle');
  const panel=document.getElementById('cameraPanel');
  const status=document.getElementById('cameraStatus');
  const place=document.getElementById('floorStatus');
  const view=document.getElementById('cameraView');
  const overlay=document.getElementById('cameraOverlay');
  const image=view.getContext('2d',{willReadFrequently:true});
  const boxes=overlay.getContext('2d');
  const remote=document.documentElement?.hasAttribute('data-trax-gateway');
  const cameraUrl=new URL(remote?'/frame.jpg':'/stream',window.location.href);
  if(!remote)cameraUrl.port='81';
  const frameTimeoutMs=remote?2200:4500,liveFrameMs=1100,expiredFrameMs=3500;
  const maxJpegBytes=128*1024;
  let open=false,session=0,timer,freshnessTimer,request,detector,detecting=false,detectorFailed=false;
  let lastFrameAt=null,pendingFrame,decoding=false;
  let previous=new Set(),lastSeen='',lastSeenAt=0,lastScanAt=0;

  function clearBoxes(){boxes.clearRect(0,0,overlay.width,overlay.height)}
  function showVideoStatus(text){if(status.textContent!==text)status.textContent=text}
  function updateVideoStatus(){
    clearTimeout(freshnessTimer);
    const age=lastFrameAt===null?Infinity:performance.now()-lastFrameAt;
    if(age>=liveFrameMs){
      previous.clear();lastSeenAt=-Infinity;showPlace();
    }
    if(age>=expiredFrameMs){
      if(lastFrameAt!==null)image.clearRect(0,0,view.width,view.height);
      lastFrameAt=null;
      showVideoStatus('Video unavailable · retrying');
      return;
    }
    const live=age<liveFrameMs;
    showVideoStatus(live?'Live':'Video delayed · last frame');
    freshnessTimer=setTimeout(updateVideoStatus,(live?liveFrameMs:expiredFrameMs)-age);
  }
  function showPlace(){
    const visible=lastSeen&&performance.now()-lastSeenAt<1200;
    if(!visible)clearBoxes();
    place.textContent=detectorFailed?'Floor recognition unavailable':visible?lastSeen:
      lastSeen?`Last seen ${lastSeen}`:'Looking for fourth-floor markers';
  }
  function drawMarkers(markers){
    clearBoxes();
    const confirmed=markers.filter(marker=>previous.has(marker.id));
    previous=new Set(markers.map(marker=>marker.id));
    if(confirmed.length){
      lastSeen=`4th floor · ${confirmed.map(marker=>marker.landmark).join(', ')}`;
      lastSeenAt=performance.now();
    }
    boxes.strokeStyle='#65ffc6';boxes.lineWidth=2;
    for(const {corners} of confirmed){
      boxes.beginPath();boxes.moveTo(corners[0].x,corners[0].y);
      for(const {x,y} of corners.slice(1))boxes.lineTo(x,y);
      boxes.closePath();boxes.stroke();
    }
    showPlace();
  }
  function startDetector(){
    detectorFailed=false;
    try{
      const worker=new Worker('/floor-worker.js');
      detector=worker;
      worker.onmessage=({data})=>{
        if(detector!==worker)return;
        detecting=false;
        if(lastFrameAt!==null&&performance.now()-lastScanAt<liveFrameMs)drawMarkers(data);
      };
      worker.onerror=()=>{
        if(detector!==worker)return;
        worker.terminate();detector=null;detecting=false;detectorFailed=true;showPlace();
      };
    }catch{detectorFailed=true;showPlace()}
  }
  function endSession(){
    session++;clearTimeout(timer);clearTimeout(freshnessTimer);request?.abort();request=null;
    detector?.terminate();detector=null;detecting=false;
    lastFrameAt=null;pendingFrame=null;decoding=false;
    previous.clear();lastSeen='';lastSeenAt=lastScanAt=0;
    clearBoxes();image.clearRect(0,0,view.width,view.height);
  }
  async function displayFrame(current){
    if(decoding||!pendingFrame)return;
    decoding=true;
    const {jpeg,receivedAt}=pendingFrame;pendingFrame=null;
    try{
      const bitmap=await createImageBitmap(new Blob([jpeg],{type:'image/jpeg'}));
      try{
        if(current!==session||performance.now()-receivedAt>=liveFrameMs)return;
        if(view.width!==bitmap.width||view.height!==bitmap.height){
          view.width=overlay.width=bitmap.width;view.height=overlay.height=bitmap.height;
        }
        image.drawImage(bitmap,0,0);
      }finally{bitmap.close()}
      const now=performance.now();
      lastFrameAt=receivedAt;
      updateVideoStatus();
      if(detector&&!detecting&&now-lastScanAt>=250){
        const pixels=image.getImageData(0,0,view.width,view.height).data.buffer;
        detector.postMessage({width:view.width,height:view.height,pixels},[pixels]);
        detecting=true;lastScanAt=now;
      }
      showPlace();
    }catch{
      if(current===session)updateVideoStatus();
    }finally{
      if(current===session){decoding=false;displayFrame(current)}
    }
  }
  async function receiveCamera(current){
    const abort=new AbortController();request=abort;
    let timeout,next=remote?400:0;
    function resetTimeout(){
      clearTimeout(timeout);timeout=setTimeout(()=>abort.abort(),frameTimeoutMs);
    }
    resetTimeout();
    try{
      const response=await fetch(cameraUrl,{cache:'no-store',signal:abort.signal});
      if(current!==session)return;
      if(response.status===429){
        next=remote?2000:250+Math.floor(Math.random()*150);
        if(lastFrameAt===null)showVideoStatus('Camera busy · retrying');
        return;
      }
      if(!response.ok)throw Error('Camera unavailable');
      if(remote){
        const jpeg=new Uint8Array(await response.arrayBuffer());
        if(current!==session)return;
        if(jpeg.length<4||jpeg.length>maxJpegBytes)throw Error('Invalid camera frame length');
        pendingFrame={jpeg,receivedAt:performance.now()};
        displayFrame(current);
        return;
      }
      if(!response.body)throw Error('Camera unavailable');
      const reader=response.body.getReader();
      const header=new Uint8Array(4);
      const size=new DataView(header.buffer);
      let headerBytes=0,jpeg=null,jpegBytes=0,received=false;
      for(;;){
        const {done,value}=await reader.read();
        if(current!==session)return;
        if(done)break;
        let newest=null;
        for(let offset=0;offset<value.length;){
          if(headerBytes<4){
            const count=Math.min(4-headerBytes,value.length-offset);
            header.set(value.subarray(offset,offset+count),headerBytes);
            headerBytes+=count;offset+=count;
            if(headerBytes<4)break;
            const length=size.getUint32(0);
            if(length<4||length>maxJpegBytes)throw Error('Invalid camera frame length');
            jpeg=new Uint8Array(length);
          }
          const count=Math.min(jpeg.length-jpegBytes,value.length-offset);
          jpeg.set(value.subarray(offset,offset+count),jpegBytes);
          jpegBytes+=count;offset+=count;
          if(jpegBytes===jpeg.length){
            newest=jpeg;jpeg=null;headerBytes=jpegBytes=0;
          }
        }
        if(newest){
          received=true;resetTimeout();
          pendingFrame={jpeg:newest,receivedAt:performance.now()};
          displayFrame(current);
        }
      }
      if(!received||headerBytes)throw Error('Incomplete camera stream');
    }catch{
      if(current!==session)return;
      updateVideoStatus();next=remote?2000:600;
    }finally{
      clearTimeout(timeout);abort.abort();
      if(current===session){request=null;timer=setTimeout(()=>receiveCamera(current),next)}
    }
  }
  function startSession(){
    endSession();showVideoStatus('Starting camera…');
    startDetector();showPlace();receiveCamera(session);
  }
  toggle.onclick=()=>{
    open=!open;panel.hidden=!open;
    toggle.textContent=open?'Hide camera':'Show camera';
    toggle.setAttribute('aria-expanded',String(open));
    if(open)startSession();else endSession();
  };
  document.addEventListener('visibilitychange',()=>{
    if(!open)return;
    if(document.hidden)endSession();else startSession();
  });
  window.addEventListener('pagehide',endSession);
  window.addEventListener('pageshow',event=>{if(event.persisted&&open&&!document.hidden)startSession()});
})();
)CAMERAJS";
