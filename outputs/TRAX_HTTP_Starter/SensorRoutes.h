#pragma once
const char SENSOR_PAGE[] PROGMEM=R"HTML(<!doctype html><html><meta name="viewport" content="width=device-width">
<style>body{background:#182633;color:#edf4f8;font:16px system-ui}button{padding:10px;margin:4px;background:#2c5771;color:white;border:0;border-radius:6px}p{line-height:1.4}</style>
<h2>Obstacle sensors</h2><p>Left IO2, center IO15, right U0R. Use digital outputs at 3.3 V.</p>
<p id="ir">Reading sensors...</p><button data-action="clear">Save clear path</button>
<p>Clear all three sensors, save, then put an obstacle in front of each sensor. Each should change to Detected. Adjust the module's screw for detection distance.</p>
<button data-action="guard">Enable obstacle stop</button><button data-action="unguard">Disable obstacle stop</button>
<h2>MPU6050 and body leveling</h2><button data-action="gyro">Recalibrate heading gyro</button><p id="imu">Reading IMU...</p>
<p>Disarm and support the chassis. Hold each position still before pressing its button.</p>
<button data-action="level">1. Chassis level</button><button data-action="nose">2. Nose tilted up 15–30°</button><button data-action="right">3. Right side tilted up 15–30°</button>
<p>Return to level. Confirm the displayed tilt changes correctly before enabling leveling. Leveling gently adjusts the stationary Car or Crawl stance, up to 8° per leg. Walking retains that correction. Gyro heading hold is available in the controller for straight crawling.</p>
<button data-action="enable">Enable leveling</button><button data-action="disable">Freeze leveling</button>
<p id="message" role="status"></p>
<script>
let busy=false;
async function refresh(action){
 if(busy)return;busy=true;
 try{
 const r=await fetch('/api/sensors',{method:action?'POST':'GET',body:action?new URLSearchParams({action}):undefined,cache:'no-store',signal:AbortSignal.timeout(2500)});
 const s=await r.json();if(!r.ok)throw Error(s.error);
 document.getElementById('ir').textContent=s.ir.map((x,i)=>['Left','Center','Right'][i]+': '+(s.calibrated?(x?'Detected':'Clear'):'Uncalibrated')).join(' | ')+(s.guard?' — obstacle stop enabled':'');
 document.getElementById('imu').textContent=s.imu?'Pitch '+s.pitch+'°, right tilt '+s.roll+'°. Setup step '+s.stage+'/3. '+(s.leveling?'Leveling enabled':'Leveling frozen'):'MPU6050 data unavailable';
 document.getElementById('message').textContent=action?'Saved.':'';
 }catch(e){document.getElementById('message').textContent=e.message}finally{busy=false}
}
document.querySelectorAll('button').forEach(b=>b.onclick=()=>refresh(b.dataset.action));
setInterval(()=>{if(!document.hidden)refresh()},1000);refresh();
</script></html>)HTML";
void setupSensorRoutes(){
  server.on("/sensors",HTTP_GET,[]{server.send_P(200,"text/html",SENSOR_PAGE);});
  const auto handler=[]{
    MotorLock lock;
    if(server.hasArg("action")){
      if(armed||updating||calibrationLease.length()){error(409,"Disarm and finish servo calibration first");return;}
      const String a=server.arg("action");
      bool ok=true;
      if(a=="gyro"){uint8_t address=crawlHeading.address();ok=address!=0;if(ok)crawlHeading.begin(address);}
      else if(a=="clear")ok=sensors.saveClear();
      else if(a=="level"||a=="nose"||a=="right")ok=sensors.teach(a=="level"?0:a=="nose"?1:2);
      else if(a=="enable"){ok=sensors.oriented&&sensors.imuReady&&fabsf(sensors.pitch)<5&&fabsf(sensors.roll)<5;if(ok)sensors.leveling=true;}
      else if(a=="disable")sensors.leveling=false;
      else if(a=="guard"){ok=sensors.irReady;if(ok)sensors.guard=true;}
      else if(a=="unguard")sensors.guard=false;
      else {error(400,"Unknown sensor action");return;}
      if(!ok){error(409,"Hold the required position still and complete the setup in order");return;}
    }
    String json="{\"ir\":["+String(sensors.detected[0]?1:0)+","+String(sensors.detected[1]?1:0)+","+String(sensors.detected[2]?1:0)+
      "],\"calibrated\":"+String(sensors.irReady?"true":"false")+",\"guard\":"+String(sensors.guard?"true":"false")+
      ",\"imu\":"+String(sensors.imuReady?"true":"false")+",\"stage\":"+String(sensors.stage)+
      ",\"pitch\":"+String(sensors.pitch,1)+",\"roll\":"+String(sensors.roll,1)+",\"leveling\":"+String(sensors.leveling?"true":"false")+"}";
    server.sendHeader("Cache-Control","no-store");server.send(200,"application/json",json);
  };
  server.on("/api/sensors",HTTP_GET,handler);
  server.on("/api/sensors",HTTP_POST,handler);
}
