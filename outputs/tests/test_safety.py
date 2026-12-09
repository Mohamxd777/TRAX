from pathlib import Path
import subprocess

root=Path(__file__).resolve().parents[2]
source=(root/'outputs/TRAX_HTTP_Starter/TRAX_HTTP_Starter.ino').read_text(encoding='utf-8-sig')
car_yaw_base=next(line+'\n' for line in source.splitlines() if line.startswith('constexpr int CAR_YAW_BASE['))
def function(name):
    import re
    m=re.search(r'^(?:bool|int|void|const char\*) '+name+r'\([^\n]*\) \{',source,re.M)
    start=m.start(); pos=source.index('{',start); level=1; end=pos+1
    while level:
        if source[end]=='{':level+=1
        if source[end]=='}':level-=1
        end+=1
    return source[start:end]

prefix=r'''
#include <cassert>
#include <cstdint>
#include <string>
#include <vector>
#include <cstdlib>
#include <iostream>
#include <algorithm>
#include <map>
#include <functional>
#include <cstring>
using String=std::string;
template<class T> T constrain(T v,T a,T b){return std::clamp(v,a,b);}
uint32_t now=0; uint32_t millis(){return now;}
struct MotorLock {};
struct Preferences {
 bool failWrite=false;std::vector<unsigned char> bytes,carBytes;
 bool begin(const char*,bool){return true;}
 std::vector<unsigned char>& stored(const char* key){return std::strcmp(key,"car-pulses")==0?carBytes:bytes;}
 size_t getBytesLength(const char* key){return stored(key).size();}
 size_t getBytes(const char* key,void* out,size_t n){auto& data=stored(key);if(n!=data.size())return 0;memcpy(out,data.data(),n);return n;}
 size_t putBytes(const char* key,const void* data,size_t n){if(failWrite)return 0;stored(key).assign((const unsigned char*)data,(const unsigned char*)data+n);return n;}
};
struct { void println(const char*){} template<class...T>void printf(const char*,T...){} } Serial;
constexpr int WL_CONNECTED=3;
struct {int connection=3; int status(){return connection;}} WiFi;
struct {bool found=false,mpuFound=false,fail=false;int address=0,off=0,reg=0,mpuReg=0;std::vector<int>tx;
 std::map<int,int>regs{{0,0x20},{1,4},{0xFE,121}},mpuRegs{{0x75,0x68}};
 void beginTransmission(int a){address=a;tx.clear();}
 void write(int v){tx.push_back(v);if(tx.size()==5&&tx[0]==0xFA&&v==0x10)off++;}
 int endTransmission(bool=true){
   if(address==0x68){
     if(fail||!mpuFound)return 1;
     if(!tx.empty()){mpuReg=tx[0];for(size_t i=1;i<tx.size();i++)mpuRegs[mpuReg+int(i)-1]=tx[i];}
     return 0;
   }
   if(address!=0x40||fail||!found)return 1;if(!tx.empty())reg=tx[0];
   for(size_t i=1;i<tx.size();i++){regs[reg+int(i)-1]=tx[i];if(reg==0xFA)for(int ch=0;ch<16;ch++)regs[6+4*ch+int(i)-1]=tx[i];}return 0;}
 int requestFrom(uint8_t a,uint8_t count){return !fail&&(a==0x68?mpuFound:a==0x40&&found)?count:0;}
 int read(){return address==0x68?mpuRegs[mpuReg++]:regs[reg];}
 void setMpuWord(int r,int16_t v){mpuRegs[r]=uint16_t(v)>>8;mpuRegs[r+1]=uint16_t(v)&255;}
 void setChannel(int ch,int on,int tick){regs[6+4*ch]=on&255;regs[7+4*ch]=on>>8;regs[8+4*ch]=tick&255;regs[9+4*ch]=tick>>8;}
} Wire;
struct {bool beginOK=true;int begins=0;bool writeFail=false;std::vector<int> channels,ticks;
 bool begin(){begins++;return beginOK;}void setPWMFreq(int){}int readPrescale(){return 121;}
 int setPWM(int ch,int on,int tick){channels.push_back(ch);ticks.push_back(tick);if(!writeFail)Wire.setChannel(ch,on,tick);return writeFail?1:0;}} pwm;
constexpr uint32_t COMMAND_TIMEOUT_MS=600;
constexpr uint32_t CRAWL_UPDATE_MS=30;
constexpr int CRAWL_SETTLE_STEP_DEG=9;
constexpr uint32_t CAR_CENTER_STEP_MS=240;
constexpr uint32_t POSE_STEP_MS[3]={180,150,180};
constexpr uint8_t CAR_POSE_STEPS=12;
constexpr uint32_t CAR_STEERING_STEP_MS=25;
constexpr int CAR_STEERING_MAX_DEG=15;
'''+car_yaw_base+r'''
constexpr int CAR_LOW_HEIGHT_OFFSET_DEG=-24;
constexpr uint32_t CAR_HEIGHT_STEP_MS=50,CAR_HEIGHT_SETTLE_MS=200;
constexpr int CAR_HEIGHT_STEP_DEG=6,POSE_LIFT_OFFSET_DEG=-45;
bool pcaReady=false,mpuPresent=false,armed=false,updating=false;
bool crawlArmed=false,crawlMoving=false,crawlParking=false;
bool crawlHoldHeading=false;
int crawlStraightTrim=0;
bool carArmed=false,carReady=false;
bool poseChanging=false,carHeightChanging=false;
bool carTestedPulses=false;
const char* lastCarStop="none";
bool irPaused=false;
uint8_t lastCarStoppedJoint=0,lastCarStoppedStep=0;
uint8_t carPoseStep=0;
uint8_t carCenterChannel=0;
uint32_t carPoseAt=0;
int carSteeringOffset=0;
int carYaw[4]={};
uint8_t carNextSteerLeg=0;
int carHeightLevel=0;
int carLiftOffset=0;
uint32_t carHeightAt=0;
uint32_t crawlPoseAt=0;
int crawlAngles[8]={};
int legPrescale=0;
constexpr int LOW=0;
int irLevel[16]={1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1};
int digitalRead(int pin){return irLevel[pin];}
int throttle=0,steer=0;uint32_t lastCommand=0,sequence=0;String lease,resumeToken;bool linkPaused=false;bool applyDrive(int);
constexpr int HTTP_GET=0,HTTP_POST=1,HEX=16; const char* PAGE="dashboard";
const char *CAMERA_JS="camera",*FLOOR_MARKERS_PAGE="markers",*FLOOR_MARKERS_JS="labels",*FLOOR_WORKER_JS="worker",*FLOOR_DETECTOR_VENDOR="detector";
unsigned esp_random(){static unsigned i=100;return ++i;}
struct Server {std::map<std::string,std::function<void()>> routes;std::map<std::string,String> args;int code=0;
 void on(const char*p,int method,std::function<void()> fn){routes[std::to_string(method)+p]=fn;}
 void onNotFound(std::function<void()>fn){routes["fallback"]=fn;}
 void send_P(int c,const char*,const char*){code=c;}
 void sendHeader(const char*,const char*){}
 void send(int c,const char*,const String&){code=c;}
 bool hasArg(const char*k){return args.count(k);}String arg(const char*k){return hasArg(k)?args.at(k):String{};}
 void call(const char*p,int method=HTTP_POST){auto k=std::to_string(method)+p;code=0;routes[routes.count(k)?k:"fallback"]();}
} server;
void reply(){server.code=200;}void error(int c,const char*){server.code=c;}
'''
tests=r'''
int main(){
 loadWheelCalibration();
 const auto ticksAt=[](int us){return (us*25+61)/122;};
 pcaReady=true;
 for(int pin : {15,3,2}) {
   armed=carArmed=true;throttle=pin==15?20:0;steer=pin==3?-20:pin==2?20:0;
   irLevel[pin]=LOW;
   assert(pauseForIrObstacle()&&armed&&carArmed&&irPaused&&throttle==0&&steer==0);
   assert(std::string(lastCarStop)==(pin==15?"ir_front":pin==3?"ir_left":"ir_right"));
   irLevel[pin]=1;
   assert(!pauseForIrObstacle()&&armed&&irPaused);
   disarm();
 }
 armed=carArmed=true;throttle=-20;irLevel[2]=LOW;
 assert(!pauseForIrObstacle()&&armed&&throttle==-20);
 irLevel[2]=1;disarm();
 armed=carArmed=carReady=true;
 throttle=20;carSteeringOffset=4;
 irLevel[3]=LOW;
 assert(carLaneAssist()==8&&!pauseForIrObstacle()&&throttle==20);
 carSteeringTick(CAR_STEERING_STEP_MS);
 assert(carYaw[0]==CAR_YAW_BASE[0]+8);
 irLevel[3]=1;irLevel[2]=LOW;
 assert(carLaneAssist()==-8&&!pauseForIrObstacle()&&throttle==20);
 carSteeringTick(2*CAR_STEERING_STEP_MS);
 assert(carYaw[1]==CAR_YAW_BASE[1]+8);
 irLevel[2]=1;
 assert(carLaneAssist()==0&&carSteeringOffset==4);
 carSteeringTick(3*CAR_STEERING_STEP_MS);
 assert(carYaw[2]==CAR_YAW_BASE[2]-4);
 irLevel[3]=irLevel[2]=LOW;
 assert(carLaneAssist()==0&&pauseForIrObstacle()&&irPaused&&throttle==0);
 assert(std::string(lastCarStop)=="ir_both_sides");
 irLevel[3]=irLevel[2]=1;disarm();
 pwm.channels.clear();pwm.ticks.clear();
 armed=false;throttle=20;assert(!applyDrive(0));assert(pwm.channels.empty());
 armed=true;lease="old";lastCommand=100;now=699;safetyTick();assert(armed);
 now=700;safetyTick();assert(!armed&&lease.empty()&&throttle==0&&Wire.off>0);
 armed=true;lastCommand=UINT32_MAX-100;now=499;safetyTick();assert(!armed);
 armed=true;lastCommand=now;WiFi.connection=0;safetyTick();assert(!armed);WiFi.connection=3;
 armed=true;updating=true;safetyTick();assert(!armed);updating=false;
 pcaReady=false;Wire.found=false;probeBus();assert(!pcaReady&&!mpuPresent);
 Wire.found=true;probeBus();assert(pcaReady&&pwm.begins==1);probeBus();assert(pwm.begins==1);
 armed=true;lease="lease";Wire.found=false;probeBus();assert(!armed&&!pcaReady&&lease.empty());
 Wire.found=true;probeBus();assert(pcaReady&&pwm.begins==2);
 armed=true;throttle=40;steer=40;
 if(WHEELS_CALIBRATED){assert(applyDrive(0));assert(pwm.channels.size()==4);
   for(auto ch:pwm.channels)assert(ch>=8&&ch<=11);
   assert(pwm.ticks[0]==ticksAt(WHEEL_DRIVE_REFERENCE_US-40)&&pwm.ticks[1]==pwm.ticks[0]);
   assert(pwm.ticks[2]==4096&&pwm.ticks[3]==4096);
   throttle=5;steer=0;assert(applyDrive(0));
   assert(pwm.ticks[4]==ticksAt(WHEEL_MEASURED_LOW_US)&&pwm.ticks[5]==pwm.ticks[4]);
   assert(pwm.ticks[6]==ticksAt(WHEEL_MEASURED_HIGH_US)&&pwm.ticks[7]==pwm.ticks[6]);
   throttle=-5;assert(applyDrive(0));
   assert(pwm.ticks[8]==ticksAt(WHEEL_MEASURED_HIGH_US)&&pwm.ticks[9]==pwm.ticks[8]);
   assert(pwm.ticks[10]==ticksAt(WHEEL_MEASURED_LOW_US)&&pwm.ticks[11]==pwm.ticks[10]);
   pwm.writeFail=true;assert(!applyDrive(0));assert(!armed&&!pcaReady);
 }else{assert(!applyDrive(0));assert(pwm.channels.empty());}
 pwm.writeFail=false;pcaReady=true;Wire.found=true;disarm();setupRoutes();
 for(const char* path:{"/camera.js","/floor-markers","/floor-markers.js","/floor-worker.js","/aruco.js"}){
   server.call(path,HTTP_GET);assert(server.code==200&&!armed);
 }
 server.call("/api/arm",HTTP_GET);assert(server.code==404&&!armed);
 server.call("/api/arm");
 if(!WHEELS_CALIBRATED){assert(server.code==423&&!armed);}
 else{
   assert(server.code==200&&armed);String oldLease=lease;
   server.args={{"t","20"},{"s","0"},{"seq","1"},{"lease",lease}};
   server.call("/api/drive");assert(server.code==200&&throttle==20);
   server.call("/api/drive");assert(server.code==409);
   server.args["seq"]="2";server.args["t"]="bad";server.call("/api/drive");assert(server.code==400&&!armed);
   server.call("/api/arm");server.args={{"t","20"},{"s","0"},{"seq","1"},{"lease",lease}};
   oldLease=lease;server.call("/api/stop");assert(server.code==200&&!armed);
   server.call("/api/drive");assert(server.code==403&&!armed);
   server.call("/api/arm");assert(lease!=oldLease);
   server.args["lease"]=lease;now+=600;server.call("/api/drive");assert(server.code==403&&!armed);
 }
 disarm();pcaReady=true;
 const bool savedCalibration=wheelsCalibrated;wheelsCalibrated=false;
 int angles[8],reverseAngles[8];
 CrawlGait forward,reverse,rightTurn,leftTurn;
 constexpr int stanceAngles[4]={105,75,105,75};
 forward.pose(0,0,0,angles);
 const int stanceYaw[4]={90,102,90,90};
 for(int leg=0;leg<4;leg++)assert(angles[leg]==stanceYaw[leg]&&angles[4+leg]==stanceAngles[leg]);
 forward.pose(30,40,0,angles);
 assert(fabsf(forward.forward-0.09f)<0.00001f&&fabsf(forward.phase-0.005625f)<0.00001f);
 forward=CrawlGait{};
 bool lifted[4]={};
 for(int frame=0;frame<160;frame++){
   forward.pose(30,40,0,angles);reverse.pose(30,-40,0,reverseAngles);
   int swingCount=0;
   for(int leg=0;leg<4;leg++){
     assert(abs(angles[leg]-stanceYaw[leg])<=50);
     assert(angles[leg]+reverseAngles[leg]==2*stanceYaw[leg]);
     assert(angles[4+leg]==reverseAngles[4+leg]);
     const int lift=angles[4+leg]-stanceAngles[leg];
     assert(abs(lift)<=((leg==1||leg==3)?60:45)&&lift*(leg%2?1:-1)>=0);
     if(lift){lifted[leg]=true;swingCount++;}
   }
   assert(swingCount<=1);
 }
 for(bool moved:lifted)assert(moved);
 constexpr float swingStart[4]={0.25f,0.0f,0.75f,0.5f};
 for(int command:{40,-40}){
   for(int leg=0;leg<4;leg++){
     CrawlGait stepGait;
     stepGait.forward=CrawlGait::normalizedInput(command);
     const auto sample=[&](float progress){
       stepGait.phase=swingStart[leg]+0.25f*progress;
       stepGait.pose(0,command,0,angles);
       return angles[leg];
     };
     const int initialYaw=sample(0.0f);
     assert(angles[leg+4]==stanceAngles[leg]);
     assert(sample(0.18f)==initialYaw);
     assert(abs(angles[leg+4]-stanceAngles[leg])>=25);
     const int midYaw=sample(0.50f);
     assert(midYaw==stanceYaw[leg]&&abs(angles[leg+4]-stanceAngles[leg])==((leg==1||leg==3)?60:45));
     const int returnYaw=sample(0.82f);
     assert(abs(angles[leg+4]-stanceAngles[leg])>=25);
     const int finalYaw=sample(1.0f);
     assert(angles[leg+4]==stanceAngles[leg]);
     assert(returnYaw==finalYaw&&initialYaw+finalYaw==2*midYaw&&abs(finalYaw-initialYaw)==100);
   }
 }
 // Sample each quarter-cycle's midpoint. Bits correspond to BL, FL, FR, BR.
 const int expectedSwing[4][2][4]={
   {{2,1,8,4},{4,8,1,2}}, // Single
   {{2,1,8,4},{4,8,1,2}}, // Walk follows Single in the reference code.
   {{8,1,2,4},{1,8,4,2}}, // Ripple
   {{10,10,5,5},{5,5,10,10}}, // Trot
 };
 for(int pattern=0;pattern<4;pattern++){
   CrawlGait fast{CRAWL_PATTERNS[pattern]},slow{CRAWL_PATTERNS[pattern]};
   fast.forward=1.0f;
   slow.forward=CrawlGait::normalizedInput(10);
   fast.pose(100,40,0,angles);slow.pose(100,10,0,angles);
   const float swingSeconds=0.1f*fast.pattern->swing/fast.phase;
   assert(fabsf(swingSeconds-(pattern==2?0.32f:0.40f))<0.00001f&&slow.phase>0&&slow.phase<fast.phase);
   for(int reversed=0;reversed<2;reversed++){
     CrawlGait gait{CRAWL_PATTERNS[pattern]};
     gait.turn=reversed?-1.0f:0.0f;
     gait.reverseSwing=reversed;
     for(int quarter=0;quarter<4;quarter++){
       gait.phase=0.125f+0.25f*quarter;
       gait.pose(0,40,reversed?40:0,angles);
       int swingMask=0;
       for(int leg=0;leg<4;leg++)if(angles[leg+4]!=stanceAngles[leg])swingMask|=1<<leg;
       assert(swingMask==expectedSwing[pattern][reversed][quarter]);
     }
   }
 }
 for(int command:{40,-40}){
   CrawlGait baseline,trimmed,turning,turningTrimmed;
   int baseAngles[8],trimAngles[8],turnAngles[8],turnTrimAngles[8];
   bool shortened=false,turnShortened=false;
   for(int frame=0;frame<36;frame++){
     baseline.pose(30,command,0,baseAngles);
     trimmed.pose(30,command,0,trimAngles,command>0?CRAWL_FORWARD_TRIM:CRAWL_BACKWARD_TRIM);
     assert(baseline.phase==trimmed.phase);
     for(int ch=0;ch<8;ch++){
       if(ch<2){
         const int baseOffset=abs(baseAngles[ch]-stanceYaw[ch]);
         const int trimOffset=abs(trimAngles[ch]-stanceYaw[ch]);
         assert(trimOffset<=baseOffset);
         shortened|=trimOffset<baseOffset;
       }else assert(baseAngles[ch]==trimAngles[ch]);
     }
     turning.pose(30,command,20,turnAngles);
     turningTrimmed.pose(30,command,20,turnTrimAngles,-CRAWL_MAX_BACKWARD_TRIM);
     assert(turning.phase==turningTrimmed.phase);
     for(int ch=0;ch<8;ch++){
       if(ch==2||ch==3){
         const int turnOffset=abs(turnAngles[ch]-stanceYaw[ch]);
         const int trimOffset=abs(turnTrimAngles[ch]-stanceYaw[ch]);
         assert(trimOffset<=turnOffset);
         turnShortened|=trimOffset<turnOffset;
       }else assert(turnAngles[ch]==turnTrimAngles[ch]);
     }
   }
   assert(shortened&&turnShortened);
 }
 rightTurn.pose(0,0,0,angles);leftTurn.pose(0,0,0,angles);
 rightTurn.pose(30,0,40,angles);leftTurn.pose(30,0,-40,angles);
 assert(rightTurn.reverseSwing&&!leftTurn.reverseSwing);
 assert(fabsf(rightTurn.phase-leftTurn.phase-0.25f)<0.00001f);
 server.args={{"mode","crawl"}};pwm.channels.clear();pwm.ticks.clear();
 server.call("/api/arm");assert(server.code==400&&!armed&&pwm.channels.empty());
 server.args["ready"]="yes";
 server.args["gait"]="unknown";server.call("/api/arm");
 assert(server.code==400&&!armed&&pwm.channels.empty());
 for(const auto& pattern:CRAWL_PATTERNS){
   server.args["gait"]=pattern.name;server.call("/api/arm");
   assert(server.code==200&&armed&&crawlArmed&&crawlGait.pattern==&pattern);
   server.call("/api/stop");
 }
 pwm.channels.clear();pwm.ticks.clear();server.args.erase("gait");server.call("/api/arm");
 assert(server.code==200&&armed&&crawlArmed&&crawlGait.pattern==&CRAWL_PATTERNS[0]&&pwm.channels.size()==8);
 for (int i=0;i<8;i++){
   const int angle=i<4?stanceYaw[i]:stanceAngles[i-4];
   assert(pwm.channels[i]==i&&pwm.ticks[i]==(legAnglePulseUs(angle)*25+61)/122);
 }
 server.args={{"t","20"},{"s","0"},{"seq","1"},{"lease",lease}};
 const auto commandAt=now;
 server.call("/api/drive");assert(server.code==200&&throttle==20&&crawlStraightTrim==CRAWL_FORWARD_TRIM);
 assert(now==commandAt&&crawlMoving&&pwm.channels.size()==16);
 assert(pwm.ticks[9]==(legAnglePulseUs(stanceYaw[1])*25+61)/122);
 server.call("/api/drive");assert(server.code==409);
 for(int i=0;i<16;i++){now+=30;safetyTick();}
 assert(crawlMoving&&pwm.channels.size()>8);
 assert(std::any_of(pwm.ticks.end()-8,pwm.ticks.end()-4,[](int tick){return tick!=307;}));
 for(int ch:pwm.channels)assert(ch>=0&&ch<8);
 for(int ch=8;ch<12;ch++)assert(readPCAWord(0x08+4*ch)==4096);
 now=lastCommand+COMMAND_TIMEOUT_MS;safetyTick();assert(armed&&crawlArmed&&linkPaused&&throttle==0&&steer==0);
 server.args["seq"]="2";server.call("/api/drive");assert(server.code==409);
 server.args["resumeToken"]=resumeToken;server.call("/api/drive");assert(server.code==409);
 server.args["t"]="0";server.args["s"]="0";server.call("/api/drive");assert(server.code==200&&!linkPaused);
 server.call("/api/stop");assert(!armed);
 server.args={{"mode","crawl"},{"ready","yes"}};server.call("/api/arm");assert(server.code==200);
 server.args={{"t","-20"},{"s","0"},{"seq","1"},{"lease",lease}};server.call("/api/drive");
 assert(server.code==200&&crawlStraightTrim==CRAWL_BACKWARD_TRIM);
 server.args["s"]="8";server.args["seq"]="2";server.call("/api/drive");
 assert(server.code==200&&steer==8&&crawlStraightTrim==0);
 server.args["crawlTrim"]="-8";server.args["seq"]="3";server.call("/api/drive");
 assert(server.code==200&&steer==8&&crawlStraightTrim==-8);
 pwm.writeFail=true;now+=30;safetyTick();assert(!armed&&!crawlArmed&&!pcaReady);
 pwm.writeFail=false;probeBus();assert(pcaReady);
 server.args={{"mode","car"}};pwm.channels.clear();pwm.ticks.clear();
 server.call("/api/arm");assert(server.code==400&&!armed&&pwm.channels.empty());
 const int poseChannels[12]={6,2,6,7,3,7,4,0,4,5,1,5};
 const int poseAngles[12]={45,130,90,135,43,90,45,140,90,135,62,90};
 for (bool calibrated:{false,true}) {
   wheelsCalibrated=calibrated;
   pwm.channels.clear();pwm.ticks.clear();
   server.args={{"mode","car"},{"ready","yes"},{"testPulses","no"}};server.call("/api/arm");
   assert(server.code==200&&armed&&carArmed&&!carReady&&pwm.channels.empty());
   for(int channel=0;channel<8;channel++){
     now+=CAR_CENTER_STEP_MS-1;safetyTick();
     assert(pwm.channels.size()==unsigned(channel)&&!carReady);
     now++;lastCommand=now;safetyTick();
     assert(pwm.channels.size()==unsigned(channel+1)&&pwm.channels.back()==channel);
     assert(pwm.ticks.back()==ticksAt(LEG_CENTER_US));
   }
   for(int step=0;step<CAR_POSE_STEPS;step++){
     now+=POSE_STEP_MS[(step+2)%3]-1;safetyTick();
     assert(!carReady&&pwm.channels.size()==unsigned(8+step));
     now++;safetyTick();
     assert(!carReady&&pwm.channels.size()==unsigned(9+step));
     assert(pwm.channels.back()==poseChannels[step]&&pwm.ticks.back()==ticksAt(legAnglePulseUs(poseAngles[step])));
     server.args={{"t","20"},{"s","0"},{"seq",std::to_string(step+1)},{"lease",lease}};
     server.call("/api/drive");assert(server.code==200&&throttle==0&&steer==0);
     for(int ch=8;ch<12;ch++)assert(readPCAWord(0x08+4*ch)==4096);
   }
   now+=POSE_STEP_MS[2];safetyTick();assert(carReady);
   assert(std::strcmp(keepCarPoseAlive(lease.c_str()),"ready")==0&&lastCommand==now);
   server.args["seq"]="13";server.call("/api/drive");assert(server.code==200);
   if(calibrated){
     assert(throttle==20&&pwm.channels.size()==24);
     assert(!keepCarPoseAlive(lease.c_str()));
     assert(pwm.channels[20]==8&&pwm.ticks[20]==ticksAt(WHEEL_DRIVE_REFERENCE_US-17));
     assert(pwm.channels[22]==10&&pwm.ticks[22]==ticksAt(WHEEL_DRIVE_REFERENCE_US+20));
     server.args["seq"]="14";server.args["t"]="0";server.args["s"]="20";
     server.call("/api/drive");assert(server.code==200&&steer==20);
     for(int i=24;i<28;i++)assert(pwm.ticks[i]==ticksAt(WHEEL_DRIVE_REFERENCE_US-20));
     server.args["seq"]="15";server.args["s"]="-20";
     server.call("/api/drive");assert(server.code==200&&steer==-20);
     for(int i=28;i<32;i++)assert(pwm.ticks[i]==ticksAt(WHEEL_DRIVE_REFERENCE_US+20));
     server.args["seq"]="16";server.args["s"]="0";server.args["t"]="-20";
     server.call("/api/drive");assert(server.code==200&&throttle==-20);
     assert(pwm.ticks[32]==ticksAt(WHEEL_DRIVE_REFERENCE_US+17));
     assert(pwm.ticks[34]==ticksAt(WHEEL_DRIVE_REFERENCE_US-20));
     server.args["seq"]="17";server.args["t"]="0";
     server.call("/api/drive");assert(server.code==200&&armed&&carReady);
     for(int i=36;i<40;i++)assert(pwm.ticks[i]==4096);
     server.args["seq"]="18";server.args["t"]="20";server.args["trim"]="-30";
     server.call("/api/drive");assert(server.code==200);
     assert(pwm.ticks[40]==ticksAt(WHEEL_DRIVE_REFERENCE_US-20));
     assert(pwm.ticks[42]==ticksAt(WHEEL_DRIVE_REFERENCE_US+14));
     if(useMeasuredWheelPulses){
       server.args["seq"]="19";server.args["t"]="5";server.args["trim"]="50";
       server.call("/api/drive");assert(server.code==200);
       assert(pwm.ticks[44]==ticksAt(WHEEL_MEASURED_LOW_US));
       assert(pwm.ticks[46]==ticksAt(WHEEL_MEASURED_HIGH_US+5));
     }
   } else {
     assert(throttle==0&&pwm.channels.size()==20);
   }
   server.args={{"t","0"},{"s","0"},{"seq","20"},{"lease",lease},{"height","1"}};
   if (calibrated) {
     const auto writes=pwm.channels.size();
     server.call("/api/drive");assert(server.code==409&&pwm.channels.size()==writes);
     server.args.erase("height");
     server.call("/api/drive");assert(server.code==200&&throttle==0);
     server.args["seq"]="21";server.args["height"]="1";
   }
   int heightSequence=21;
   if(!calibrated)heightSequence=20;
   for (int height:{1,-1,0}) {
     const auto writes=pwm.channels.size();
     server.args["seq"]=std::to_string(heightSequence++);
     server.args["height"]=std::to_string(height);
     server.call("/api/drive");assert(server.code==200&&carHeightLevel==height&&!carDriveReady());
     assert(pwm.channels.size()==writes);
     server.args.erase("height");server.args["t"]="20";server.args["seq"]=std::to_string(heightSequence++);
     server.call("/api/drive");assert(server.code==200&&throttle==0&&pwm.channels.size()==writes);
     const int offset=height>0?60:height<0?-24:0;
     while(carLiftOffset!=offset){
       const auto previous=carLiftOffset;
       now+=CAR_HEIGHT_STEP_MS;lastCommand=now;safetyTick();
       assert(abs(carLiftOffset-previous)==CAR_HEIGHT_STEP_DEG&&!carDriveReady());
     }
     for(int leg=0;leg<4;leg++){
       assert(readPCAWord(0x08+4*(leg+4))==ticksAt(legAnglePulseUs(90+(leg%2?-1:1)*offset)));
       assert(readPCAWord(0x08+4*(leg+8))==4096);
     }
     now+=CAR_HEIGHT_SETTLE_MS;safetyTick();
     assert(carDriveReady());
     server.args["t"]="0";
   }
   server.call("/api/stop");assert(server.code==200&&!armed&&!carArmed&&!carReady);
   for(int ch=0;ch<16;ch++)assert(readPCAWord(0x08+4*ch)==4096);
 }
 wheelsCalibrated=false;
 server.args={{"mode","car"},{"ready","yes"}};
 server.call("/api/arm");assert(server.code==200&&carArmed&&carTestedPulses);
 carReady=true;poseChanging=false;carCenterChannel=8;
 server.args={{"t","5"},{"s","0"},{"seq","1"},{"lease",lease},{"trim","50"}};
 server.call("/api/drive");assert(server.code==200);
 assert(readPCAWord(0x08+4*8)==ticksAt(2399)&&readPCAWord(0x08+4*9)==ticksAt(2399));
 assert(readPCAWord(0x08+4*10)==ticksAt(544)&&readPCAWord(0x08+4*11)==ticksAt(1300));
 server.args["t"]="-40";server.args["seq"]="2";
 server.call("/api/drive");assert(server.code==200);
 assert(readPCAWord(0x08+4*8)==ticksAt(1300)&&readPCAWord(0x08+4*9)==ticksAt(1300));
 assert(readPCAWord(0x08+4*10)==ticksAt(1900)&&readPCAWord(0x08+4*11)==4096);
 server.args["t"]="0";server.args["seq"]="3";
 server.call("/api/drive");assert(server.code==200);
 for(int ch=8;ch<12;ch++)assert(readPCAWord(0x08+4*ch)==4096);
 server.args["t"]="40";server.args["s"]="0";server.args["axle"]="15";server.args["seq"]="4";
 server.call("/api/drive");assert(server.code==200&&carSteeringOffset==15);
 assert(readPCAWord(0x08+4*8)==ticksAt(2399)&&readPCAWord(0x08+4*9)==ticksAt(2399));
 assert(readPCAWord(0x08+4*10)==ticksAt(544)&&readPCAWord(0x08+4*11)==ticksAt(1300));
 const int rightYaw[4]={155,47,115,58};
 const auto steeringWrites=pwm.channels.size();
 now+=CAR_STEERING_STEP_MS-1;safetyTick();assert(pwm.channels.size()==steeringWrites);
 now++;safetyTick();
 for(int leg=0;leg<4;leg++){
   assert(pwm.channels.size()==steeringWrites+leg+1);
   assert(pwm.channels.back()==leg&&pwm.ticks.back()==ticksAt(legAnglePulseUs(rightYaw[leg])));
   if(leg<3){now+=CAR_STEERING_STEP_MS;safetyTick();}
 }
 server.args["t"]="0";server.args["s"]="40";server.args["seq"]="5";
 server.call("/api/drive");assert(server.code==200&&carSteeringOffset==0);
 for(int ch=8;ch<12;ch++)assert(readPCAWord(0x08+4*ch)==4096);
 for(int leg=0;leg<4;leg++){
   now+=CAR_STEERING_STEP_MS;safetyTick();
   assert(readPCAWord(0x08+4*leg)==ticksAt(legAnglePulseUs(CAR_YAW_BASE[leg])));
 }
 server.args["seq"]="6";server.call("/api/drive");assert(server.code==200&&steer==40);
 assert(readPCAWord(0x08+4*8)==ticksAt(2399)&&readPCAWord(0x08+4*9)==ticksAt(2399));
 assert(readPCAWord(0x08+4*10)==ticksAt(1900)&&readPCAWord(0x08+4*11)==4096);
 server.args["seq"]="7";server.args["s"]="-40";server.call("/api/drive");assert(server.code==200&&steer==-40);
 assert(readPCAWord(0x08+4*8)==ticksAt(1300)&&readPCAWord(0x08+4*9)==ticksAt(1300));
 assert(readPCAWord(0x08+4*10)==ticksAt(544)&&readPCAWord(0x08+4*11)==ticksAt(1300));
 server.call("/api/stop");assert(!carTestedPulses);
 server.args={{"mode","car"},{"ready","yes"}};server.call("/api/arm");assert(server.code==200);
 now+=CAR_CENTER_STEP_MS;safetyTick();assert(carCenterChannel==1&&!carReady);
 const auto poseWrites=pwm.channels.size();
 const auto armCommandAt=lastCommand;
 assert(!keepCarPoseAlive("unrelated-lease")&&lastCommand==armCommandAt);
 assert(std::strcmp(keepCarPoseAlive(lease.c_str()),"posing")==0&&lastCommand==now);
 assert(throttle==0&&steer==0&&pwm.channels.size()==poseWrites);
 now=lastCommand+COMMAND_TIMEOUT_MS;safetyTick();
 assert(armed&&linkPaused&&poseChanging);
 WiFi.connection=0;
 for(int step=0;step<50&&!carReady;step++){now+=1000;safetyTick();}
 assert(armed&&carReady&&throttle==0&&steer==0);
 WiFi.connection=3;
 server.args={{"t","0"},{"s","0"},{"seq","1"},{"lease",lease},{"resumeToken",resumeToken}};
 server.call("/api/drive");assert(server.code==200&&!linkPaused);
 server.args["t"]="20";server.args["seq"]="2";server.call("/api/drive");assert(server.code==200&&throttle==20);
 now+=600;safetyTick();assert(armed&&carReady&&linkPaused&&throttle==0);
 for(int i=0;i<4;i++)assert(readPCAWord(0x08+4*WHEEL_CH[i])==4096);
 server.call("/api/stop");assert(!armed);
 server.args={{"mode","crawl"},{"ready","yes"}};server.call("/api/arm");assert(server.code==200);
 const String switchLease=lease;
 server.args={{"t","20"},{"s","0"},{"seq","1"},{"lease",switchLease}};
 server.call("/api/drive");assert(server.code==200);
 for(int i=0;i<10;i++){now+=CRAWL_UPDATE_MS;safetyTick();}
 server.args["t"]="0";server.args["seq"]="2";server.args["mode"]="car";
 server.call("/api/drive");assert(server.code==409&&!poseChanging&&crawlArmed);
 server.args.erase("mode");server.call("/api/drive");assert(server.code==200&&crawlMoving);
 for(int i=0;i<16&&crawlParking;i++){
   bool hasLiftedFoot=false;
   for(int ch=4;ch<8;ch++)hasLiftedFoot|=crawlAngles[ch]!=crawlStanceAngle(ch);
   const auto writes=pwm.channels.size();
   now+=CRAWL_UPDATE_MS;safetyTick();
   if(hasLiftedFoot)for(size_t k=writes;k<pwm.channels.size();k++)assert(pwm.channels[k]>=4&&pwm.channels[k]<8);
 }
 assert(!crawlMoving&&armed);
 for(int ch=0;ch<8;ch++)assert(readPCAWord(0x08+4*ch)==ticksAt(legAnglePulseUs(crawlStanceAngle(ch))));
 server.args["seq"]="3";server.args["gait"]="trot";server.call("/api/drive");
 assert(server.code==200&&crawlGait.pattern==findCrawlPattern("trot"));
 server.args.erase("gait");server.args["seq"]="4";server.args["mode"]="car";
 server.call("/api/drive");assert(server.code==200&&poseChanging&&carArmed&&lease==switchLease);
 const auto verifyTransition=[&](const int (&channels)[12],const int (&angles)[12]){
   for(int step=0;step<CAR_POSE_STEPS;step++){
     now+=POSE_STEP_MS[(step+2)%3];lastCommand=now;safetyTick();
     assert(poseChanging&&carPoseStep==step+1&&pwm.channels.back()==channels[step]);
     assert(pwm.ticks.back()==ticksAt(legAnglePulseUs(angles[step])));
     for(int ch=8;ch<12;ch++)assert(readPCAWord(0x08+4*ch)==4096);
   }
   now+=POSE_STEP_MS[2];safetyTick();assert(!poseChanging&&lease==switchLease);
 };
 verifyTransition(poseChannels,poseAngles);assert(carDriveReady());
 server.args["seq"]="5";server.args["mode"]="crawl";server.args["gait"]="ripple";
 server.call("/api/drive");assert(server.code==200&&poseChanging&&crawlArmed&&lease==switchLease);
 const int returnChannels[12]={5,1,5,4,0,4,7,3,7,6,2,6};
 const int returnAngles[12]={135,102,75,45,90,105,135,90,75,45,90,105};
 verifyTransition(returnChannels,returnAngles);
 assert(crawlGait.pattern==findCrawlPattern("ripple")&&throttle==0&&steer==0);
 server.args["seq"]="6";server.args["mode"]="car";server.args.erase("gait");
 server.call("/api/drive");assert(server.code==200&&poseChanging);
 server.call("/api/stop");assert(!armed&&!poseChanging);
 server.args["seq"]="7";server.call("/api/drive");assert(server.code==403);
 for(int ch=0;ch<16;ch++)assert(readPCAWord(0x08+4*ch)==4096);
 wheelsCalibrated=savedCalibration;
 for(const char* direction:{"-40","40"}){
   server.args={{"mode","crawl"},{"ready","yes"},{"gait","ripple"}};
   server.call("/api/arm");assert(server.code==200);
   server.args={{"t","0"},{"s",direction},{"seq","1"},{"lease",lease}};
   server.call("/api/drive");assert(server.code==200);
   assert(crawlGait.pattern==findCrawlPattern("ripple")&&crawlGait.pivotPattern==findCrawlPattern("trot"));
   now+=CRAWL_UPDATE_MS;safetyTick();assert(crawlGait.reverseSwing==(direction[0]!='-'));
   for(int ch=8;ch<12;ch++)assert(readPCAWord(0x08+4*ch)==4096);
   server.call("/api/stop");
 }
 server.args.clear();server.call("/api/cal/start");assert(server.code==400);
 server.args={{"raised","yes"}};server.call("/api/cal/start");assert(server.code==200&&calibrationLease.length());
 assert(!armed&&!calibrationPulse);server.call("/api/arm");assert(server.code==409||server.code==423);
 String token=calibrationLease;server.args={{"session",token},{"wheel","0"},{"neutral","1500"},{"dir","-1"},{"seq","1"},{"mode","neutral"}};
 pwm.channels.clear();server.call("/api/cal/test");assert(server.code==200&&calibrationPulse&&pwm.channels.size()==1&&pwm.channels[0]==8);
 assert(calAudit.channel==8&&calAudit.startOff==calAudit.expectedOffTicks&&calAudit.startOn==0&&calAudit.prescale==121);
 now+=1999;safetyTick();assert(calibrationPulse);now++;int offBefore=Wire.off;safetyTick();assert(!calibrationPulse&&Wire.off>offBefore&&calibrationLease==token);
 assert(calAudit.elapsedMs==2000&&std::string(calAudit.endedBy)=="timer"&&readPCAWord(0x08+4*8)==4096);
 server.call("/api/cal/test");assert(server.code==409&&!calibrationPulse);
 server.args["seq"]="2";server.args["neutral"]="2100";server.call("/api/cal/test");assert(server.code==400);
 server.args={{"session",token},{"wheel","0"},{"neutral","1500"},{"dir","-1"},{"stopped","yes"},{"forward","yes"}};
 server.call("/api/cal/save");assert(server.code==409&&calibrationMask==0);
 server.args={{"session",token},{"wheel","0"},{"neutral","1500"},{"dir","-1"},{"seq","2"},{"mode","forward"},{"strength","100"}};
 server.call("/api/cal/test");assert(server.code==200&&pwm.channels.back()==8&&pwm.ticks.back()>=286&&pwm.ticks.back()<=288);
 server.args["strength"]="200";server.args["seq"]="3";server.call("/api/cal/test");assert(server.code==400);
 server.call("/api/stop");server.args={{"session",token},{"wheel","0"},{"neutral","1500"},{"dir","-1"},{"seq","3"},{"mode","neutral"}};
 assert(std::string(calAudit.endedBy)=="http_stop");
 server.call("/api/cal/test");assert(server.code==403&&!calibrationPulse);
 server.args={{"raised","yes"}};server.call("/api/cal/start");token=calibrationLease;
 server.args={{"session",token},{"wheel","0"},{"neutral","1500"},{"dir","-1"},{"seq","1"},
              {"mode","forward"},{"hold","yes"},{"strength","100"}};
 const auto heldTest=server.args;
 server.call("/api/cal/test");assert(server.code==200&&calibrationPulse&&calibrationWheelHeld);
 const auto heldWrites=pwm.channels.size();
 const int heldOff=Wire.off;
 for(int keep=2;keep<=7;keep++){
   now+=400;safetyTick();assert(calibrationPulse);
   server.args={{"session",token},{"seq",std::to_string(keep)},{"action","keep"}};
   server.call("/api/cal/hold");assert(server.code==200&&pwm.channels.size()==heldWrites&&Wire.off==heldOff);
 }
 assert(now-calibrationPulseAt>CAL_PULSE_MS);
 for(int ch=0;ch<16;ch++)assert(ch==8||readPCAWord(0x08+4*ch)==4096);
 server.args["seq"]="8";server.args["action"]="release";
 server.call("/api/cal/hold");assert(server.code==200&&!calibrationPulse&&calibrationLease==token);
 assert(readPCAWord(0x08+4*8)==4096&&std::string(calAudit.endedBy)=="hold_released");
 server.args["action"]="keep";server.args["seq"]="9";server.call("/api/cal/hold");
 assert(server.code==409&&!calibrationPulse);
 server.args=heldTest;server.args["seq"]="9";server.call("/api/cal/test");
 assert(server.code==200&&calibrationWheelHeld);
 now+=WHEEL_TEST_KEEPALIVE_MS-1;safetyTick();assert(calibrationPulse);
 now++;safetyTick();assert(!calibrationPulse&&!calibrationWheelHeld&&readPCAWord(0x08+4*8)==4096);
 assert(std::string(calAudit.endedBy)=="hold_timeout");
 server.args={{"session",token},{"seq","12"},{"action","release"}};
 server.call("/api/cal/hold");assert(server.code==200);
 server.args=heldTest;server.args["seq"]="11";server.call("/api/cal/test");
 assert(server.code==409&&!calibrationPulse);
 for(int dir:{1,-1}){
   server.args={{"session",token},{"wheel","1"},{"neutral","1500"},{"dir",std::to_string(dir)},
                {"seq",std::to_string(calibrationSequence+1)},{"mode","forward"},{"strength","full"},{"hold","yes"}};
   server.call("/api/cal/test");assert(server.code==200&&calibrationWheelHeld&&pwm.channels.back()==9);
   assert(calAudit.pulseUs==(dir>0?2400:544)&&calAudit.startOff==(dir>0?492:111));
   for(int ch=0;ch<16;ch++)assert(ch==9||readPCAWord(0x08+4*ch)==4096);
   server.args={{"session",token},{"seq",std::to_string(calibrationSequence+1)},{"action","release"}};
   server.call("/api/cal/hold");assert(server.code==200&&!calibrationPulse&&readPCAWord(0x08+4*9)==4096);
 }
 server.args=heldTest;server.args["mode"]="neutral";server.args["seq"]=std::to_string(calibrationSequence+1);
 server.call("/api/cal/test");assert(server.code==200&&calibrationWheelHeld&&calAudit.pulseUs==1500);
 for(int keep=0;keep<6;keep++){
   now+=400;safetyTick();assert(calibrationWheelHeld);
   server.args={{"session",token},{"seq",std::to_string(calibrationSequence+1)},{"action","keep"}};
   server.call("/api/cal/hold");assert(server.code==200);
   assert(readPCAWord(0x08+4*8)==307);
 }
 assert(now-calibrationPulseAt>CAL_PULSE_MS);
 server.args["action"]="release";server.args["seq"]=std::to_string(calibrationSequence+1);
 server.call("/api/cal/hold");assert(server.code==200&&!calibrationPulse&&readPCAWord(0x08+4*8)==4096);
 server.args={{"session",token},{"wheel","0"},{"neutral","1500"},{"dir","1"},
              {"seq",std::to_string(calibrationSequence+1)},{"mode","forward"},{"strength","full"},
              {"diagnostic","yes"}};
 server.call("/api/cal/test");
 assert(server.code==200&&calibrationPulse&&!calibrationWheelHeld&&calAudit.pulseUs==2400);
 assert(calibrationPulseLimitMs==WHEEL_DIAGNOSTIC_MS&&readPCAWord(0x08+4*8)==492);
 now+=WHEEL_DIAGNOSTIC_MS-1;safetyTick();
 assert(calibrationPulse&&readPCAWord(0x08+4*8)==492);
 now++;safetyTick();
 assert(!calibrationPulse&&readPCAWord(0x08+4*8)==4096&&calAudit.elapsedMs==WHEEL_DIAGNOSTIC_MS);
 assert(std::string(calAudit.endedBy)=="timer");
 const int testedBeforeWrap=forwardTested[0],directionBeforeWrap=forwardDirection[0];
 server.args={{"session",token},{"wheel","0"},{"neutral","1500"},{"dir","1"},
              {"seq",std::to_string(calibrationSequence+1)},{"mode","wrap"}};
 server.call("/api/cal/test");
 assert(server.code==200&&calibrationWheelWrap&&!calibrationWheelHeld&&calAudit.wrapSteps==1);
 const auto wrapWrites=pwm.channels.size();
 const int offBeforeWrap=Wire.off;
 for(int step=1;step<=WHEEL_WRAP_STEPS;step++){
   now+=WHEEL_WRAP_STEP_MS;safetyTick();
   assert(calibrationWheelWrap&&calAudit.wrapSteps==step+1&&calAudit.wrapPulseUs==wheelWrapPulseUs(step));
   assert(pwm.channels.size()==wrapWrites+step&&pwm.channels.back()==8&&Wire.off==offBeforeWrap);
   assert(readPCAWord(0x08+4*8)==(calAudit.wrapPulseUs*25+61)/122);
 }
 assert(calAudit.wrapPulseUs==wheelWrapPulseUs(0));
 assert(forwardTested[0]==testedBeforeWrap&&forwardDirection[0]==directionBeforeWrap);
 now=calibrationPulseAt+WHEEL_DIAGNOSTIC_MS;safetyTick();
 assert(!calibrationPulse&&!calibrationWheelWrap&&readPCAWord(0x08+4*8)==4096&&calAudit.elapsedMs==8000);
 server.call("/api/stop");
 server.args={{"raised","yes"}};server.call("/api/cal/start");token=calibrationLease;
 server.args={{"session",token}};server.call("/api/cal/finish");assert(server.code==409);
 int calSeq=0;
 for(int i=0;i<4;i++){
   auto n=std::to_string(i==0?1786:1500+i*2),dir=std::to_string(i<2?-1:1);
   server.args={{"session",token},{"wheel",std::to_string(i)},{"neutral",n},{"dir",dir},{"seq",std::to_string(++calSeq)},{"mode","neutral"}};
   server.call("/api/cal/test");assert(server.code==200&&pwm.channels.back()==8+i);
   server.args["mode"]="forward";server.args["seq"]=std::to_string(++calSeq);server.call("/api/cal/test");assert(server.code==200);
   server.args["stopped"]="yes";server.args["forward"]="yes";server.call("/api/cal/save");assert(server.code==200&&!calibrationPulse);
 }
 assert(calibrationMask==15);server.args={{"session",token}};wheelStorage.failWrite=true;
 bool beforeCal=wheelsCalibrated;server.call("/api/cal/finish");assert(server.code==507&&wheelsCalibrated==beforeCal&&!armed&&calibrationLease.empty());
 // Recover an explicitly completed staging session to test successful persistence.
 wheelStorage.failWrite=false;calibrationLease="complete";calibrationTouched=calibrationStarted=now;server.args={{"session",calibrationLease}};
 server.call("/api/cal/finish");assert(server.code==200&&wheelsCalibrated&&!armed&&!calibrationPulse);
 wheelsCalibrated=false;wheelNeutral[1]=1500;loadWheelCalibration();
 assert(wheelsCalibrated&&!useMeasuredWheelPulses&&wheelNeutral[0]==1786&&wheelNeutral[1]==1502&&wheelNeutral[3]==1506);
 pwm.channels.clear();pwm.ticks.clear();armed=true;throttle=steer=0;lastCommand=now;
 assert(applyDrive(0));for(auto tick:pwm.ticks)assert(tick==4096);
 throttle=5;assert(applyDrive(0));assert(pwm.ticks[4]==ticksAt(1786+5*wheelDirection[0]));disarm();
 auto validStorage=wheelStorage.bytes;wheelStorage.bytes[12]=0;wheelsCalibrated=false;loadWheelCalibration();
 assert(wheelsCalibrated==WHEELS_CALIBRATED&&useMeasuredWheelPulses==WHEELS_CALIBRATED);
 wheelStorage.bytes=validStorage;loadWheelCalibration();assert(wheelsCalibrated&&!useMeasuredWheelPulses);
 server.args={{"raised","yes"}};server.call("/api/cal/start");token=calibrationLease;WiFi.connection=0;safetyTick();assert(calibrationLease.empty()&&!calibrationPulse);WiFi.connection=3;
 server.args={{"raised","yes"}};server.call("/api/cal/start");now+=CAL_SESSION_MS;safetyTick();assert(calibrationLease.empty());
 server.args={{"raised","yes"}};server.call("/api/cal/start");updating=true;safetyTick();assert(calibrationLease.empty()&&!calibrationPulse);updating=false;
 server.args={{"raised","yes"}};server.call("/api/cal/start");now+=898500;calibrationTouched=now;auto channelsBefore=pwm.channels.size();
 server.args={{"session",calibrationLease},{"wheel","0"},{"neutral","1500"},{"dir","-1"},{"seq","1"},{"mode","forward"}};
 server.call("/api/cal/test");assert(server.code==403&&!calibrationPulse&&calibrationLease.empty()&&pwm.channels.size()==channelsBefore);
 calibrationPulse=true;calibrationPulseAt=now;now+=893;server.args={{"source","calibration-hidden"}};server.call("/api/stop");
 assert(calAudit.elapsedMs==893&&std::string(calAudit.endedBy)=="calibration_page_hidden");
 for(auto channel:pwm.channels)assert(channel>=8&&channel<=11);
 server.args={{"raised","yes"}};server.call("/api/cal/start");assert(server.code==200);
 server.args={{"session",calibrationLease},{"channel","0"},{"seq","1"},{"mode","jog"}};
 const auto beforeLeg=pwm.channels.size();
 server.call("/api/cal/leg");assert(server.code==400&&pwm.channels.size()==beforeLeg);
 server.args["clear"]="yes";server.args["channel"]="8";
 server.call("/api/cal/leg");assert(server.code==400&&pwm.channels.size()==beforeLeg);
 server.args["channel"]="0";server.call("/api/cal/leg");
 assert(server.code==200&&calibrationPulse&&legJogPending&&pwm.channels.back()==0&&calAudit.pulseUs==1450);
 assert(calibrationPulseLimitMs==900&&calAudit.startOff==297&&readPCAWord(0x08+4*8)==4096);
 server.args["seq"]="2";server.call("/api/cal/leg");assert(server.code==409&&pwm.channels.size()==beforeLeg+1);
 now+=450;safetyTick();assert(calAudit.secondPulseUs==1550&&calAudit.secondReadbackOff==318&&pwm.channels.back()==0);
 now+=450;safetyTick();assert(!calibrationPulse&&calAudit.elapsedMs==900&&readPCAWord(0x08)==4096);
 server.args["mode"]="center";server.args["channel"]="7";server.call("/api/cal/leg");
 assert(server.code==200&&calibrationPulse&&!legJogPending&&calAudit.pulseUs==1500&&pwm.channels.back()==7);
 now+=1999;safetyTick();assert(calibrationPulse);now++;safetyTick();
 assert(!calibrationPulse&&calAudit.elapsedMs==2000&&readPCAWord(0x08+4*7)==4096);
 server.args["mode"]="jog";server.args["seq"]="3";server.call("/api/cal/leg");assert(server.code==200);
 const auto beforeStop=pwm.channels.size();server.call("/api/stop");now+=1000;safetyTick();
 assert(!calibrationPulse&&!legJogPending&&pwm.channels.size()==beforeStop&&readPCAWord(0x08+4*7)==4096);
 server.args={{"raised","yes"}};server.call("/api/cal/start");assert(server.code==200);
 server.args={{"session",calibrationLease},{"channel","0"},{"seq","1"},{"mode","sweep"},{"clear","yes"},{"low","500"},{"high","2500"},{"hornDetached","yes"}};
 const auto beforeSweep=pwm.channels.size();
 server.call("/api/cal/leg");assert(server.code==400&&pwm.channels.size()==beforeSweep);
 // Even if a client sends the old endpoints with the new action, the firmware owns the range.
 server.args["mode"]="range";server.call("/api/cal/leg");
 assert(server.code==200&&calibrationPulse&&calAudit.sweepPulseUs==1500);
 while(calibrationPulse&&uint32_t(now-calibrationPulseAt)<6000){now+=10;safetyTick();assert(pwm.channels.back()==0&&readPCAWord(0x08+4*8)==4096);}
 assert(calAudit.sweepMinReachedUs==731&&calAudit.sweepMaxReachedUs==2269&&calAudit.sweepPulseUs==1500);
 assert(!calibrationPulse&&calAudit.sweepComplete&&calAudit.sweepTravelMs>=2000&&calAudit.sweepTravelMs<2020&&readPCAWord(0x08)==4096);
 server.args["seq"]="2";server.call("/api/cal/leg");assert(server.code==200);
 now+=60;safetyTick();const auto beforeSweepStop=pwm.channels.size();server.call("/api/stop");
 now+=1000;safetyTick();assert(!calibrationPulse&&!calAudit.sweepComplete&&pwm.channels.size()==beforeSweepStop);
 server.args={{"raised","yes"}};server.call("/api/cal/start");assert(server.code==200);
 for(int channel:{4,7}){
   server.args={{"session",calibrationLease},{"channel",std::to_string(channel)},
                {"seq",channel==4?"1":"2"},{"mode","range"},{"clear","yes"}};
   server.call("/api/cal/leg");assert(server.code==200);
   now+=20;safetyTick();
   assert(channel==4?calAudit.sweepPulseUs<LEG_CENTER_US:calAudit.sweepPulseUs>LEG_CENTER_US);
   while(calibrationPulse&&uint32_t(now-calibrationPulseAt)<6000){now+=10;safetyTick();assert(pwm.channels.back()==channel);}
   assert(!calibrationPulse&&calAudit.sweepComplete&&calAudit.sweepMinReachedUs==841&&calAudit.sweepMaxReachedUs==2159&&calAudit.sweepTravelMs>=2000&&calAudit.sweepTravelMs<2020);
 }
 server.args={{"session",calibrationLease},{"wheel","0"},{"seq","3"},{"mode","pulse"},{"pulse","543"}};
 server.call("/api/cal/test");assert(server.code==400&&!calibrationPulse);
 const auto recordedNeutral=neutralTested[0],recordedForward=forwardTested[0];
 for(int pulse:{544,2400}){
   server.args["pulse"]=std::to_string(pulse);
   server.call("/api/cal/test");assert(server.code==200&&calibrationPulse&&pwm.channels.back()==8);
   assert(calAudit.rawWheelPulse&&calAudit.pulseUs==pulse&&calAudit.startOff==ticksAt(pulse));
   for(int ch=9;ch<12;ch++)assert(readPCAWord(0x08+4*ch)==4096);
   const auto rawCommand=server.args;
   server.args={{"session",calibrationLease},{"wheel","1"},{"seq","5"},{"mode","neutral"},{"neutral","1500"},{"dir","1"}};
   server.call("/api/cal/test");assert(server.code==409&&calibrationPulse&&pwm.channels.back()==8);
   now+=2999;safetyTick();assert(calibrationPulse);
   ++now;safetyTick();assert(!calibrationPulse&&readPCAWord(0x08+4*8)==4096);
   assert(neutralTested[0]==recordedNeutral&&forwardTested[0]==recordedForward);
   server.args=rawCommand;server.args["seq"]="4";
 }
 const auto rawSession=calibrationLease;
 server.args={{"session",rawSession},{"wheel","0"},{"neutral","1500"},{"dir","-1"},{"stopped","yes"},
              {"forward","yes"},{"forwardPulse","1300"},{"reversePulse","1700"}};
 const auto rawConfirmation=server.args;
 server.call("/api/cal/save");assert(server.code==409);
 int rawSequence=4;
 for(int pulse:{1300,1500,1700}){
   server.args={{"session",rawSession},{"wheel","0"},{"mode","pulse"},{"pulse",std::to_string(pulse)},
                {"seq",std::to_string(++rawSequence)}};
   server.call("/api/cal/test");assert(server.code==200);
   now+=3000;safetyTick();assert(!calibrationPulse);
 }
 server.args=rawConfirmation;
 server.call("/api/cal/save");assert(server.code==200&&trialLow[0]==1300&&trialHigh[0]==1700);
 calibrationMask=15; // The three other wheels use the legacy calibration path.
 server.args={{"session",rawSession}};
 server.call("/api/cal/finish");assert(server.code==200&&!armed);
 loadWheelCalibration();assert(wheelLow[0]==1300&&wheelHigh[0]==1700&&wheelDirection[0]==-1);
 armed=true;throttle=40;steer=0;
 assert(applyDrive(0)&&readPCAWord(0x08+4*8)==ticksAt(1300));
 throttle=-40;assert(applyDrive(0)&&readPCAWord(0x08+4*8)==ticksAt(1700));
 disarm();
 server.args={{"raised","yes"}};server.call("/api/cal/start");assert(server.code==200);
 server.args={{"session",calibrationLease},{"channel","7"},{"seq","1"},{"mode","servo-write"},{"clear","yes"}};
 server.call("/api/cal/leg");assert(server.code==400&&!calibrationPulse);
 server.args["hornDetached"]="yes";server.args["channel"]="4";
 server.call("/api/cal/leg");assert(server.code==400&&!calibrationPulse);
 server.args["channel"]="7";
 server.call("/api/cal/leg");assert(server.code==200&&calibrationPulse&&legPositionStep==1);
 for(int pulse:{544,1472,2400}){
   assert(readPCAWord(0x08+4*7)==ticksAt(pulse));
   for(int ch=0;ch<16;ch++)if(ch!=7)assert(readPCAWord(0x08+4*ch)==4096);
   now+=999;safetyTick();assert(readPCAWord(0x08+4*7)==ticksAt(pulse));
   ++now;safetyTick();
 }
 assert(!calibrationPulse&&!legPositionTest&&std::string(calAudit.endedBy)=="timer");
 assert(readPCAWord(0x08+4*7)==4096);
 server.args["mode"]="crawl-lift";server.args["seq"]="2";server.args["channel"]="6";
 server.call("/api/cal/leg");assert(server.code==400&&!calibrationPulse);
 server.args.erase("hornDetached");
 for(int channel:{5,7}){
   server.args["channel"]=std::to_string(channel);server.args["seq"]=channel==5?"2":"3";
   server.call("/api/cal/leg");assert(server.code==200&&calibrationPulse&&legPositionStep==1);
   for(int angle:{75,135,75}){
     assert(readPCAWord(0x08+4*channel)==ticksAt(legAnglePulseUs(angle)));
     for(int ch=0;ch<16;ch++)if(ch!=channel)assert(readPCAWord(0x08+4*ch)==4096);
     now+=LEG_POSITION_STEP_MS;safetyTick();
   }
   assert(!calibrationPulse&&!legPositionTest&&std::string(calAudit.endedBy)=="timer");
   assert(readPCAWord(0x08+4*channel)==4096);
 }
 server.args={{"session",calibrationLease},{"seq","4"},{"command","left"},
              {"f0","2399"},{"f1","2399"},{"f2","2000"},{"f3","1300"},
              {"b0","1300"},{"b1","1300"},{"b2","1900"},{"b3","0"}};
 server.call("/api/cal/car-drive");assert(server.code==200&&calibrationPulse&&calAudit.carDriveTest);
 assert(readPCAWord(0x08+4*8)==ticksAt(1300)&&readPCAWord(0x08+4*9)==ticksAt(1300));
 assert(readPCAWord(0x08+4*10)==ticksAt(2000)&&readPCAWord(0x08+4*11)==ticksAt(1300));
 for(int ch=0;ch<8;ch++)assert(readPCAWord(0x08+4*ch)==4096);
 server.args["command"]="save";server.args["seq"]="5";
 server.call("/api/cal/car-drive");assert(server.code==409);
 now+=CAL_PULSE_MS;safetyTick();
 assert(!calibrationPulse&&std::string(calAudit.endedBy)=="timer");
 for(int ch=8;ch<12;ch++)assert(readPCAWord(0x08+4*ch)==4096);
 server.args["f2"]="543";server.call("/api/cal/car-drive");assert(server.code==400);
 server.args["f2"]="2000";
 const auto previousWheelBytes=wheelStorage.bytes;
 wheelStorage.failWrite=true;
 server.call("/api/cal/car-drive");assert(server.code==507&&carPulses.forward[2]==544);
 wheelStorage.failWrite=false;server.args["seq"]="6";
 server.call("/api/cal/car-drive");assert(server.code==200&&carPulses.forward[2]==2000);
 assert(wheelStorage.bytes==previousWheelBytes);
 carPulses=DEFAULT_CAR_PULSES;loadWheelCalibration();assert(carPulses.forward[2]==2000);
 disarm();
 server.args={{"mode","car"},{"ready","yes"}};
 server.call("/api/arm");assert(server.code==200&&carTestedPulses);
 carReady=true;poseChanging=false;carCenterChannel=8;throttle=20;assert(applyDrive(0));
 assert(readPCAWord(0x08+4*10)==ticksAt(2000));
 disarm();
 // Mount the mock sensor sideways. Its X axis points up and its gyro has a 2 °/s bias.
 Wire.mpuFound=true;Wire.setMpuWord(0x3B,16384);Wire.setMpuWord(0x43,262);
 probeBus();assert(mpuPresent&&crawlHeading.address()==0x68&&!crawlHeading.ready());
 assert(Wire.mpuRegs[0x6B]==1&&Wire.mpuRegs[0x1A]==3);
 for(int i=0;i<47;i++){now+=25;safetyTick();}
 assert(!crawlHeading.ready());now+=25;safetyTick();assert(crawlHeading.ready());
 server.args={{"mode","crawl"},{"ready","yes"},{"gait","ripple"}};
 server.call("/api/arm");assert(server.code==200);
 server.args={{"t","40"},{"s","0"},{"seq","1"},{"lease",lease},{"heading","yes"}};
 server.call("/api/drive");assert(server.code==200&&crawlHeading.active()&&!crawlGait.pivotPattern);
 now+=30;safetyTick();assert(fabsf(crawlHeading.correction(now))<0.00001f);
 Wire.setMpuWord(0x43,2882); // Leftward yaw at 20 °/s after subtracting the bias.
 now+=30;safetyTick();assert(crawlHeading.correction(now)<-0.05f&&!crawlGait.reverseSwing);
 server.args["s"]="15";server.args["seq"]="2";server.call("/api/drive");
 assert(server.code==200&&!crawlHoldHeading&&!crawlHeading.active());
 server.args["s"]="0";server.args["seq"]="3";server.call("/api/drive");
 now+=30;safetyTick();assert(crawlHeading.active());
 Wire.mpuFound=false;now+=30;safetyTick();assert(armed&&!crawlHeading.ready()&&!crawlHeading.active());
 server.call("/api/stop");assert(!armed);
 std::cout<<"PASS: motor safety, HTTP routes, calibration isolation/expiry/cancel, confirmation gates and persistence; default calibrated="<<WHEELS_CALIBRATED<<"\n";
}
'''
cal=(root/'outputs/TRAX_HTTP_Starter/Calibration.h').read_text().replace('#pragma once','')
wheel=(root/'outputs/TRAX_HTTP_Starter/WheelCalibration.h').read_text().replace('#pragma once','').replace('#include <Preferences.h>','')
wheel+='\nconstexpr int CAR_HIGH_HEIGHT_OFFSET_DEG=LEG_LIFT_MAX_DEG-LEG_CENTER_DEG;\n'
crawl=(root/'outputs/TRAX_HTTP_Starter/CrawlGait.h').read_text().replace('#pragma once','')+'\nCrawlGait crawlGait;\n'
crawl+=(root/'outputs/TRAX_HTTP_Starter/CrawlHeading.h').read_text().replace('#pragma once','')+'\nCrawlHeading crawlHeading;\n'
audit=(root/'outputs/TRAX_HTTP_Starter/CalibrationAudit.h').read_text().replace('#pragma once','')
routes=(root/'outputs/TRAX_HTTP_Starter/CalibrationRoutes.h').read_text().replace('#pragma once','')
routes=routes.replace('String(calibrationMask)','std::to_string(calibrationMask)').replace('String(trialNeutral[i])','std::to_string(trialNeutral[i])').replace('String(trialDirection[i])','std::to_string(trialDirection[i])')
routes=routes.replace('String(pulseMs)','std::to_string(pulseMs)')
routes=routes.replace('String(WHEEL_CH[wheel])','std::to_string(WHEEL_CH[wheel])').replace('String(sentUs)','std::to_string(sentUs)')
import re
routes=re.sub(r'String\((calAudit\.(?:channel|pulseUs|expectedOffTicks|startOn|startOff|mode1|mode2|prescale|secondPulseUs|secondExpectedOff|secondReadbackOff|sweepMinReachedUs|sweepMaxReachedUs|sweepTravelMs|wrapSteps|wrapPulseUs))\)',r'std::to_string(\1)',routes)
for name in ['channel','duration','lowDeg','highDeg','sessionAge','currentOn','currentOff','liveMode1','liveMode2','CAL_PULSE_MS','carPulses.forward[i]','carPulses.backward[i]']:
    routes=routes.replace('String('+name+')','std::to_string('+name+')')
funcs='\n'.join(function(n) for n in ['responds','allOff','disarm','disarmBecause','writeLegAngle','prepareLegPose','writeCrawlPose','startCrawl','crawlTick','startCar','writeCarLiftAngle','writeCarLift','carDriveReady','keepCarPoseAlive','carHeightTick','carLaneAssist','carSteeringTick','carTick','legSweepTick','wheelWrapTick','parkOnLinkLoss','pauseForIrObstacle','safetyTick','probeBus','applyDrive','integerArg'])+routes+function('setupRoutes')
funcs=funcs.replace('String(esp_random(),HEX)','std::to_string(esp_random())')
work=root/'work'
work.mkdir(exist_ok=True)
for enabled in [False,True]:
    path=work/f'test_safety_{enabled}.cpp'
    calibration=re.sub(r'WHEELS_CALIBRATED = (true|false)',f'WHEELS_CALIBRATED = {str(enabled).lower()}',cal)
    path.write_text(prefix+calibration+wheel+crawl+audit+'\nconst char* CAL_PAGE="calibration";\n'+funcs+tests)
    exe=path.with_suffix('.exe')
    subprocess.run(['g++','-std=c++17','-Wall','-Wextra',str(path),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
