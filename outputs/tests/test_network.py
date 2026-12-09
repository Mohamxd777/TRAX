from pathlib import Path
import subprocess
root=Path(__file__).resolve().parents[2]
source=(root/'outputs/TRAX_HTTP_Starter/TRAX_HTTP_Starter.ino').read_text(encoding='utf-8-sig')
start=source.index('void networkTick() {');pos=source.index('{',start);end=pos+1;depth=1
while depth:
    if source[end]=='{':depth+=1
    if source[end]=='}':depth-=1
    end+=1
function=source[start:end]
prefix=r'''
#include <cassert>
#include <cstdint>
#include <string>
#include <iostream>
uint32_t now=0;uint32_t millis(){return now;}
struct IP {uint32_t v=0;operator uint32_t()const{return v;}bool operator!=(IP b)const{return v!=b.v;}std::string toString()const{return std::to_string(v);}};
using IPAddress=IP;
constexpr int WL_CONNECTED=3;
struct {int state=0,retries=0;IP ip{0};int status(){return state;}IP localIP(){return ip;}IP gatewayIP(){return {1};}int RSSI(){return -30;}void reconnect(){retries++;}} WiFi;
struct {bool live=false,succeed=true;int starts=0,stops=0;bool listening(){return live;}void begin(){starts++;live=succeed;}void stop(){stops++;live=false;}}server;
struct {int starts=0,stops=0;void begin(){starts++;}void end(){stops++;}}ArduinoOTA;
struct {void addService(const char*,const char*,int){}}MDNS;
struct {void println(const char*){}template<class...T>void printf(const char*,T...){}}Serial;
struct MotorLock {};
struct esp_partition_t {const char*label;uint32_t size;};
const esp_partition_t* esp_ota_get_next_update_partition(void*){static esp_partition_t p{"app1",1310720};return &p;}
bool services=false,pcaReady=false,mpuPresent=false,armed=false,wheelsCalibrated=false;
bool cameraAccepting=false;
void resumeCameraFeed(){cameraAccepting=true;}
void pauseCameraFeed(){cameraAccepting=false;}
bool carPoseLinkListening=false;
void startCarPoseLink(){assert(!carPoseLinkListening);carPoseLinkListening=true;}
void stopCarPoseLink(){assert(!armed);carPoseLinkListening=false;}
IP serviceIP;uint32_t lastServiceTry=0,lastWiFiTry=0,lastLog=0;int disarms=0;
void disarm(){disarms++;armed=false;}
void disarmBecause(const char*){disarm();}
'''
tests=r'''
int main(){
 networkTick();assert(!services&&server.starts==0);
 now=15000;networkTick();assert(WiFi.retries==1);
 now=16000;WiFi.state=3;WiFi.ip={2};server.succeed=false;networkTick();assert(!services&&server.starts==1&&ArduinoOTA.stops==1&&!cameraAccepting);
 now=17999;networkTick();assert(server.starts==1);
 now=18000;server.succeed=true;networkTick();assert(services&&server.live&&server.starts==2&&cameraAccepting&&carPoseLinkListening);
 now=19000;server.live=false;armed=true;networkTick();assert(!services&&!armed&&disarms==1&&!cameraAccepting&&!carPoseLinkListening);
 now=20000;networkTick();assert(services&&server.starts==3);
 now=22000;WiFi.ip={3};armed=true;networkTick();assert(services&&serviceIP.v==3&&!armed&&server.starts==4);
 now=23000;WiFi.state=0;networkTick();assert(!services&&!server.live&&!cameraAccepting&&!carPoseLinkListening);
 now=36999;networkTick();assert(WiFi.retries==1);
 now=37000;networkTick();assert(WiFi.retries==2);
 std::cout<<"PASS: network startup, bind failure retry, listener recovery, IP-change rebind and disconnect/reconnect pacing\n";
}
'''
path=root/'work/test_network.cpp'
path.parent.mkdir(exist_ok=True)
path.write_text(prefix+function+tests)
exe=path.with_suffix('.exe')
subprocess.run(['g++','-std=c++17',str(path),'-o',str(exe)],check=True)
subprocess.run([str(exe)],check=True)
