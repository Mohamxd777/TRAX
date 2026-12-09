// TRAX: AI Thinker ESP32-CAM, Arduino ESP32 3.3.3.
// GPIO13/14 belong to the SD interface: do not initialize SD/SD_MMC.
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoOTA.h>
#include <ESPmDNS.h>
#include <Wire.h>
#include <Adafruit_PWMServoDriver.h>
#include <esp_ota_ops.h>
#include <esp_system.h>
#include <esp_wifi.h>
#include <driver/gpio.h>
#include "Secrets.h"
#include "Calibration.h"
#include "Dashboard.h"
#include "WheelCalibration.h"
#include "CrawlGait.h"
#include "CrawlHeading.h"
#include "CameraFeed.h"
#include "CameraPage.h"
#include "FloorDetectorVendor.h"
#include "CalibrationPage.h"

constexpr uint32_t COMMAND_TIMEOUT_MS = 600;
constexpr uint32_t CRAWL_UPDATE_MS=30;
constexpr int CRAWL_SETTLE_STEP_DEG=9;
constexpr uint32_t CAR_CENTER_STEP_MS=240;
constexpr uint32_t POSE_STEP_MS[3]={180,150,180};
constexpr uint8_t CAR_POSE_STEPS=12;
constexpr uint32_t CAR_STEERING_STEP_MS=25;
constexpr int CAR_STEERING_MAX_DEG=15;
constexpr int CAR_YAW_BASE[4]={140,62,130,43}; // BL, FL, FR, BR. Front legs open 5° for the camera.
constexpr int CAR_LOW_HEIGHT_OFFSET_DEG=-24;
constexpr int CAR_HIGH_HEIGHT_OFFSET_DEG=LEG_LIFT_MAX_DEG-LEG_CENTER_DEG;
static_assert(LEG_CENTER_DEG-CAR_HIGH_HEIGHT_OFFSET_DEG>=LEG_LIFT_MIN_DEG,
              "Mirrored high ride height must stay within the lift range");
constexpr uint32_t CAR_HEIGHT_STEP_MS=50,CAR_HEIGHT_SETTLE_MS=200;
constexpr int CAR_HEIGHT_STEP_DEG=6,POSE_LIFT_OFFSET_DEG=-45;
class TRAXWebServer : public WebServer {
public:
  TRAXWebServer():WebServer(80){}
  bool listening(){return bool(_server);}
};
TRAXWebServer server;
Adafruit_PWMServoDriver pwm(0x40, Wire);
bool pcaReady=false, mpuPresent=false, armed=false, services=false, updating=false;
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
CrawlGait crawlGait;
CrawlHeading crawlHeading;
int crawlAngles[8]={};
uint32_t crawlPoseAt=0;
int legPrescale=0;
int throttle=0, steer=0;
uint32_t lastCommand=0,lastProbe=0,lastWiFiTry=0,lastLog=0,sequence=0;
uint32_t lastServiceTry=0;
String lease,resumeToken;
bool linkPaused=false;
IPAddress serviceIP;
SemaphoreHandle_t motorMutex;
struct MotorLock {
  MotorLock(){xSemaphoreTakeRecursive(motorMutex,portMAX_DELAY);}
  ~MotorLock(){xSemaphoreGiveRecursive(motorMutex);}
};

bool responds(uint8_t addr) {
  Wire.beginTransmission(addr); return Wire.endTransmission()==0;
}
bool allOff() {
  // Explicit PCA9685 FULL_OFF; one transaction disables all sixteen channels.
  Wire.beginTransmission(0x40); Wire.write(0xFA);
  Wire.write(0); Wire.write(0); Wire.write(0); Wire.write(0x10);
  return Wire.endTransmission()==0;
}
#include "CalibrationAudit.h"
void disarm() {
  MotorLock lock;
  linkPaused=false;resumeToken="";
  irPaused=false;
  armed=crawlArmed=crawlMoving=crawlParking=false; throttle=steer=0; lease=""; sequence=0;
  crawlStraightTrim=0;
  crawlHoldHeading=false;
  crawlHeading.release();
  carArmed=carReady=false;
  poseChanging=carHeightChanging=false;
  carTestedPulses=false;
  recordCalEnd("disarmed");calibrationLease="";calibrationPulse=calibrationWheelHeld=calibrationWheelWrap=false;
  legJogPending=false;
  legPositionTest=nullptr;legPositionStep=0;
  legSweepPhase=LegSweepPhase::idle;
  if (pcaReady && !allOff()) pcaReady=false;
}
void disarmBecause(const char* reason) {
  MotorLock lock;
  bool wasActive=calibrationPulse;
  if (armed&&carArmed) {
    lastCarStop=reason;
    lastCarStoppedJoint=carCenterChannel;
    lastCarStoppedStep=carPoseStep;
  }
  disarm();
  if(wasActive)calAudit.endedBy=reason;
}
bool writeLegAngle(int channel,int angle) {
  const int us=legAnglePulseUs(angle);
  const int ticks=(us*25+(legPrescale+1)/2)/(legPrescale+1);
  if (pwm.setPWM(channel,0,ticks)!=0) {
    disarmBecause("leg_pwm_failed");
    pcaReady=false;
    return false;
  }
  return true;
}
bool prepareLegPose() {
  legPrescale=readPCAByte(0xFE);
  const int mode=readPCAByte(0);
  if (legPrescale<110 || legPrescale>135 || mode<0 || (mode&0x30)!=0x20 || !allOff()) {
    disarm();
    pcaReady=false;
    return false;
  }
  return true;
}
bool writeCrawlPose(uint32_t elapsed) {
  int angles[8];
  const float correction=crawlHoldHeading&&throttle!=0&&steer==0?crawlHeading.correction(millis()):0.0f;
  crawlGait.pose(elapsed,throttle,steer,angles,crawlStraightTrim,correction);
  for (int channel=0;channel<8;channel++) {
    if (elapsed && angles[channel]==crawlAngles[channel]) continue;
    if (!writeLegAngle(channel,angles[channel])) return false;
    crawlAngles[channel]=angles[channel];
  }
  return true;
}
bool startCrawl(const CrawlPattern& pattern) {
  if (!prepareLegPose()) return false;
  crawlGait=CrawlGait{pattern};
  crawlPoseAt=millis();
  return writeCrawlPose(0);
}
bool crawlTick(uint32_t now) {
  if (poseChanging) return true;
  if (!crawlHoldHeading || !throttle || steer) crawlHeading.release();
  const bool moving=throttle!=0 || steer!=0;
  const uint32_t elapsed=now-crawlPoseAt;
  if (!moving && !crawlMoving) return true;
  if (!moving) crawlParking=true;
  if (crawlMoving && elapsed<CRAWL_UPDATE_MS) return true;
  crawlPoseAt=now;
  if (!crawlParking) {
    if (!crawlMoving && throttle==0 && steer!=0 && crawlGait.pattern==findCrawlPattern("ripple")) {
      crawlGait.pivotPattern=findCrawlPattern("trot");
    }
    if (!writeCrawlPose(crawlMoving?constrain(elapsed,uint32_t(0),2*CRAWL_UPDATE_MS):0))return false;
    crawlMoving=true;
    return true;
  }
  crawlMoving=false;
  // Plant lifted feet before returning the rotators to the centered stance.
  bool feetPlanted=true;
  for (int ch=4;ch<8;ch++) feetPlanted&=crawlAngles[ch]==crawlStanceAngle(ch);
  const int first=feetPlanted?0:4;
  for (int channel=first;channel<first+4;channel++) {
    const int target=crawlStanceAngle(channel);
    if (crawlAngles[channel]==target) continue;
    crawlAngles[channel]+=constrain(target-crawlAngles[channel],-CRAWL_SETTLE_STEP_DEG,CRAWL_SETTLE_STEP_DEG);
    if (!writeLegAngle(channel,crawlAngles[channel])) return false;
    crawlMoving|=crawlAngles[channel]!=target;
  }
  if (!feetPlanted) {crawlMoving=true;return true;}
  if (!crawlMoving) {crawlGait=CrawlGait{*crawlGait.pattern};crawlParking=false;}
  return true;
}
bool startCar() {
  if (!prepareLegPose()) return false;
  lastCarStop="none";
  lastCarStoppedJoint=lastCarStoppedStep=0;
  poseChanging=true;
  carCenterChannel=0;
  carPoseStep=0;
  carPoseAt=millis();
  carHeightLevel=0;
  carLiftOffset=0;
  carSteeringOffset=0;
  carNextSteerLeg=0;
  return true;
}
bool writeCarLiftAngle(int leg,int offset) {
  // Lift horn directions alternate by corner. A positive offset lowers the wheels.
  constexpr int direction[4]={1,-1,1,-1};
  return writeLegAngle(leg+4,LEG_CENTER_DEG+direction[leg]*offset);
}
bool writeCarLift(int offset) {
  for (int leg=0;leg<4;leg++) {
    if (!writeCarLiftAngle(leg,offset)) return false;
  }
  return true;
}
bool carDriveReady() {
  return carReady && !carHeightChanging && !poseChanging;
}
const char* keepCarPoseAlive(const char* token) {
  MotorLock lock;
  const uint32_t now=millis();
  if (!armed || !carArmed || !pcaReady || updating || WiFi.status()!=WL_CONNECTED ||
      linkPaused || throttle || steer || uint32_t(now-lastCommand)>=COMMAND_TIMEOUT_MS || lease!=token) return nullptr;
  if (!poseChanging && !carDriveReady()) return nullptr;
  lastCommand=now;
  return poseChanging?"posing":"ready";
}
#include "CarPoseLink.h"
bool carHeightTick(uint32_t now) {
  if (!carHeightChanging) return false;
  const int target=carHeightLevel>0?CAR_HIGH_HEIGHT_OFFSET_DEG:carHeightLevel<0?CAR_LOW_HEIGHT_OFFSET_DEG:0;
  const uint32_t elapsed=now-carHeightAt;
  if (carLiftOffset==target) {
    if (elapsed>=CAR_HEIGHT_SETTLE_MS)carHeightChanging=false;
  } else if (elapsed>=CAR_HEIGHT_STEP_MS) {
    const int step=constrain(target-carLiftOffset,-CAR_HEIGHT_STEP_DEG,CAR_HEIGHT_STEP_DEG);
    if (writeCarLift(carLiftOffset+step))carLiftOffset+=step;
    carHeightAt=now;
  }
  return true;
}
int carLaneAssist() {
  if (!armed || !carArmed || !carDriveReady() || throttle<=0 || digitalRead(15)==LOW) return 0;
  const bool leftDetected=digitalRead(3)==LOW;
  const bool rightDetected=digitalRead(2)==LOW;
  constexpr int correctionDegrees=8;
  return leftDetected==rightDetected?0:leftDetected?correctionDegrees:-correctionDegrees;
}
void carSteeringTick(uint32_t now) {
  if(!carDriveReady()||uint32_t(now-carPoseAt)<CAR_STEERING_STEP_MS)return;
  // CyberCrawler vehicle mode offsets the front and rear yaw servos in opposite directions.
  constexpr int steeringDirection[4]={1,-1,-1,1};
  const int assist=carLaneAssist();
  const int steeringOffset=assist?assist:carSteeringOffset;
  for(int i=0;i<4;i++){
    const int leg=(carNextSteerLeg+i)%4;
    const int angle=CAR_YAW_BASE[leg]+steeringDirection[leg]*steeringOffset;
    if(carYaw[leg]==angle)continue;
    if(writeLegAngle(leg,angle))carYaw[leg]=angle;
    carNextSteerLeg=(leg+1)%4;
    carPoseAt=now;
    return;
  }
}
void carTick(uint32_t now) {
  if(carHeightTick(now))return;
  if(!poseChanging){carSteeringTick(now);return;}
  if (carCenterChannel<8) {
    if (uint32_t(now-carPoseAt)<CAR_CENTER_STEP_MS) return;
    if (!writeLegAngle(carCenterChannel,LEG_CENTER_DEG))return;
    carCenterChannel++;
    carPoseAt=now;
    return;
  }
  const uint32_t wait=carPoseStep==0?POSE_STEP_MS[2]:POSE_STEP_MS[(carPoseStep-1)%3];
  if (uint32_t(now-carPoseAt)<wait) return;
  if (carPoseStep==CAR_POSE_STEPS) {
    poseChanging=false;
    carReady=carArmed;
    crawlPoseAt=now;
    for(int ch=0;ch<8;ch++)crawlAngles[ch]=crawlStanceAngle(ch);
    return;
  }
  // The CyberCrawler transitions FR, BR, BL, FL into Car and reverses the order out of Car.
  constexpr uint8_t order[4]={2,3,0,1};
  const int index=carPoseStep/3;
  const int leg=order[carArmed?index:3-index];
  const int step=carPoseStep%3;
  if (step==0) {
    if (!writeCarLiftAngle(leg,POSE_LIFT_OFFSET_DEG))return;
  } else if (step==1) {
    const int angle=carArmed?CAR_YAW_BASE[leg]:crawlStanceAngle(leg);
    if (!writeLegAngle(leg,angle))return;
    carYaw[leg]=angle;
  } else if (!writeLegAngle(leg+4,carArmed?LEG_CENTER_DEG:crawlStanceAngle(leg+4)))return;
  carPoseStep++;
  carPoseAt=now;
}
void legSweepTick(uint32_t now) {
  if(legSweepPhase==LegSweepPhase::idle)return;
  const uint32_t elapsed=now-legSweepPhaseAt;
  if(legSweepPhase==LegSweepPhase::settle) {
    if(elapsed<LEG_SWEEP_SETTLE_MS)return;
    if(!allOff()){disarmBecause("cal_pca_off_failed");return;}
    recordCalEnd("timer");
    calibrationPulse=false;
    legSweepPhase=LegSweepPhase::idle;
    calAudit.sweepComplete=true;
    return;
  }
  if(legSweepPhase==LegSweepPhase::firstHold || legSweepPhase==LegSweepPhase::secondHold) {
    if(elapsed<LEG_SWEEP_SETTLE_MS)return;
    legSweepPhase=legSweepPhase==LegSweepPhase::firstHold?LegSweepPhase::secondEnd:LegSweepPhase::center;
    legSweepPhaseAt=now;
    return;
  }
  if(uint32_t(now-legSweepStepAt)<LEG_SWEEP_UPDATE_MS)return;
  const int low=calAudit.sweepLowUs,high=calAudit.sweepHighUs;
  // CH7 has the opposite horn direction to CH4. Start both rear lifts in the same physical direction.
  const bool mirroredRearLift=calAudit.channel==7;
  const int first=mirroredRearLift?high:low;
  const int second=mirroredRearLift?low:high;
  int from=LEG_CENTER_US,to=first;
  if(legSweepPhase==LegSweepPhase::secondEnd){from=first;to=second;}
  else if(legSweepPhase==LegSweepPhase::center){from=second;to=LEG_CENTER_US;}
  const int delta=to-from;
  const uint32_t travelMs=LEG_SWEEP_TRAVEL_MS*uint32_t(abs(delta))/uint32_t(high-low);
  const bool reached=elapsed>=travelMs;
  const int pulseUs=reached?to:from+delta*int(elapsed)/int(travelMs);
  const int ticks=(pulseUs*25+(calAudit.prescale+1)/2)/(calAudit.prescale+1);
  if(pwm.setPWM(calAudit.channel,0,ticks)!=0){disarmBecause("cal_pca_write_failed");return;}
  if(readPCAWord(0x08+4*calAudit.channel)!=ticks){disarmBecause("cal_pca_readback_failed");return;}
  calAudit.sweepPulseUs=pulseUs;
  if(pulseUs<calAudit.sweepMinReachedUs)calAudit.sweepMinReachedUs=pulseUs;
  if(pulseUs>calAudit.sweepMaxReachedUs)calAudit.sweepMaxReachedUs=pulseUs;
  legSweepStepAt=now;
  if(reached) {
    if(legSweepPhase==LegSweepPhase::firstEnd)legSweepPhase=LegSweepPhase::firstHold;
    else if(legSweepPhase==LegSweepPhase::secondEnd){calAudit.sweepTravelMs=elapsed;legSweepPhase=LegSweepPhase::secondHold;}
    else legSweepPhase=LegSweepPhase::settle;
    legSweepPhaseAt=now;
  }
}
void wheelWrapTick(uint32_t elapsed) {
  const uint32_t step=elapsed/WHEEL_WRAP_STEP_MS;
  if(step==wheelWrapStep)return;
  const int pulse=wheelWrapPulseUs(step);
  const int divisor=calAudit.prescale+1;
  const int ticks=(pulse*25+divisor/2)/divisor;
  if(pwm.setPWM(calAudit.channel,0,ticks)!=0){
    disarmBecause("cal_pca_write_failed");
    return;
  }
  if(readPCAWord(0x08+4*calAudit.channel)!=ticks){
    disarmBecause("cal_pca_readback_failed");
    return;
  }
  wheelWrapStep=step;
  calAudit.wrapSteps++;
  calAudit.wrapPulseUs=pulse;
}
void parkOnLinkLoss() {
  MotorLock lock;
  if (!armed || !(carArmed || crawlArmed)) { disarmBecause("link_lost");return; }
  if (linkPaused) return;
  linkPaused=true;
  resumeToken=String(esp_random(),HEX)+String(esp_random(),HEX);
  throttle=steer=0;
  crawlHoldHeading=false;
  crawlHeading.release();
  carSteeringOffset=0;
  if (carArmed && !poseChanging) applyDrive(0);
}
bool pauseForIrObstacle() {
  if (!armed || !carArmed || (throttle==0 && steer==0)) return false;
  const char* reason=nullptr;
  if (throttle>0) {
    if (digitalRead(15)==LOW) reason="ir_front";
    else if (digitalRead(3)==LOW && digitalRead(2)==LOW) reason="ir_both_sides";
  }
  else if ((steer<0 || carSteeringOffset<0) && digitalRead(3)==LOW) reason="ir_left";
  else if ((steer>0 || carSteeringOffset>0) && digitalRead(2)==LOW) reason="ir_right";
  if (!reason) return false;
  irPaused=true;
  lastCarStop=reason;
  throttle=steer=0;
  carSteeringOffset=0;
  applyDrive(0);
  return true;
}
void safetyTick() {
  MotorLock lock;
  if(calibrationLease.length()) {
    if(WiFi.status()!=WL_CONNECTED)disarmBecause("wifi_lost");
    else if(updating)disarmBecause("ota_active");
    else if(uint32_t(millis()-calibrationTouched)>=CAL_SESSION_MS)disarmBecause("session_idle_timeout");
    else if(uint32_t(millis()-calibrationStarted)>=900000)disarmBecause("session_max_timeout");
  }
  if(calibrationPulse) {
    const uint32_t elapsed=millis()-calibrationPulseAt;
    const bool expired=calibrationWheelHeld?uint32_t(millis()-calibrationTouched)>=WHEEL_TEST_KEEPALIVE_MS:
                                           elapsed>=calibrationPulseLimitMs;
    if(expired) {
      if(legSweepPhase!=LegSweepPhase::idle){disarmBecause("leg_sweep_timeout");return;}
      if(legPositionTest&&legPositionStep!=LEG_POSITION_STEPS){
        disarmBecause("leg_position_test_timeout");
        return;
      }
      if(allOff()) {
        recordCalEnd(calibrationWheelHeld?"hold_timeout":"timer");
        if(calAudit.rawWheelPulse){
          for(int i=0;i<4;i++)if(WHEEL_CH[i]==calAudit.channel)rememberRawPulse(i,calAudit.pulseUs);
        }
        calibrationPulse=calibrationWheelHeld=calibrationWheelWrap=false;
        legJogPending=false;
        legPositionTest=nullptr;legPositionStep=0;
      } else {
        disarmBecause("cal_pca_off_failed");
        pcaReady=false;
      }
    } else if(calibrationWheelWrap) {
      wheelWrapTick(elapsed);
    } else if(legSweepPhase!=LegSweepPhase::idle) {
      legSweepTick(millis());
    } else if(legPositionTest&&legPositionStep<LEG_POSITION_STEPS&&
              elapsed>=legPositionStep*LEG_POSITION_STEP_MS) {
      const int pulseUs=legPositionTest[legPositionStep];
      const int ticks=(pulseUs*25+(calAudit.prescale+1)/2)/(calAudit.prescale+1);
      if(pwm.setPWM(calAudit.channel,0,ticks)!=0) disarmBecause("cal_pca_write_failed");
      else if(readPCAWord(0x08+4*calAudit.channel)!=ticks) disarmBecause("cal_pca_readback_failed");
      else legPositionStep++;
    } else if(legJogPending && elapsed>=LEG_JOG_STEP_MS) {
      legJogPending=false;
      const int pulseUs=LEG_CENTER_US+LEG_JOG_OFFSET_US;
      const int ticks=(pulseUs*25+(calAudit.prescale+1)/2)/(calAudit.prescale+1);
      calAudit.secondPulseUs=pulseUs;
      calAudit.secondExpectedOff=ticks;
      if(pwm.setPWM(calAudit.channel,0,ticks)!=0) {
        disarmBecause("cal_pca_write_failed");
      } else {
        calAudit.secondReadbackOff=readPCAWord(0x08+4*calAudit.channel);
        if(calAudit.secondReadbackOff!=ticks)disarmBecause("cal_pca_readback_failed");
      }
    }
  }
  if (armed && updating) disarmBecause("ota_active");
  else if (armed && (WiFi.status()!=WL_CONNECTED || uint32_t(millis()-lastCommand)>=COMMAND_TIMEOUT_MS))
    parkOnLinkLoss();
  if (pauseForIrObstacle()) return;
  if (armed && poseChanging) {
    carTick(millis());
  } else if (armed && crawlArmed) {
    crawlTick(millis());
  } else if (armed && carArmed) {
    carTick(millis());
  } else if (!armed && !updating && !calibrationLease.length()) {
    crawlHeading.calibrate(millis());
  }
}
void probeBus() {
  MotorLock lock;
  bool found=responds(0x40);
  if (!found) { disarmBecause("pca_lost"); pcaReady=false; }
  else if (!pcaReady) {
    // Disable retained output registers before configuring oscillator/frequency.
    bool safe=allOff();
    if (safe && pwm.begin()) {
      pwm.setPWMFreq(50);
      pcaReady=allOff();
    }
    Serial.printf("PCA9685 initialized: %s\n",pcaReady?"yes (outputs OFF)":"no");
  }
  const uint8_t mpuAddress=responds(0x68)?0x68:responds(0x69)?0x69:0;
  mpuPresent=mpuAddress!=0;
  if (!mpuPresent) crawlHeading=CrawlHeading{};
  else if (!armed && !calibrationLease.length() && crawlHeading.address()!=mpuAddress) {
    crawlHeading.begin(mpuAddress);
  }
}
bool applyDrive(int straightTrim) {
  MotorLock lock;
  const bool tested=carArmed&&carTestedPulses;
  if (!armed || !pcaReady || (!wheelsCalibrated&&!tested)) return false;
  int left=constrain(throttle+steer,-40,40);
  int right=constrain(throttle-steer,-40,40);
  if (carArmed && throttle==0 && steer!=0) {
    // Wait for counter-steering to come back to center before a wheel-driven pivot.
    for (int leg=0;leg<4;leg++) if (carYaw[leg]!=CAR_YAW_BASE[leg]) {left=right=0;break;}
  }
  if (carArmed && !tested && steer==0 && throttle!=0 && straightTrim!=0) {
    int &faster=straightTrim>0?left:right;
    int &slower=straightTrim>0?right:left;
    const int floor=useMeasuredWheelPulses?
      std::max(WHEEL_DRIVE_REFERENCE_US-WHEEL_MEASURED_LOW_US,WHEEL_MEASURED_HIGH_US-WHEEL_DRIVE_REFERENCE_US):1;
    const int base=std::max(abs(left),floor);
    const int reduction=(base*abs(straightTrim)+50)/100;
    const int reduced=std::max(floor,base-reduction);
    const int sign=throttle>0?1:-1;
    faster=sign*reduced;
    // Once the faster side reaches its tested pulse, boost the other side.
    const int remaining=reduction-(base-reduced);
    slower=sign*std::min(40,base+remaining);
  }
  for (int i=0;i<4;i++) {
    const int side=WHEEL_ON_LEFT[i]?left:right;
    const int command=wheelDirection[i]*side;
    int us=0;
    if (tested) {
      us=carPulseFor(carPulses,i,side);
    } else if (command!=0) {
      us=wheelNeutral[i]+command*WHEEL_MAX_OFFSET_US/100;
      if (wheelLow[i]) {
        const int span=command<0?wheelNeutral[i]-wheelLow[i]:wheelHigh[i]-wheelNeutral[i];
        us=wheelNeutral[i]+(command*span)/40;
      } else if (useMeasuredWheelPulses) {
        us=command<0 ? constrain(us,WHEEL_PULSE_MIN_US,WHEEL_MEASURED_LOW_US)
                     : constrain(us,WHEEL_MEASURED_HIGH_US,WHEEL_PULSE_MAX_US);
      }
      us=constrain(us,WHEEL_PULSE_MIN_US,WHEEL_PULSE_MAX_US);
    }
    uint16_t ticks=4096; // PCA9685 FULL_OFF for stop or an unverified direction.
    if (us!=0) {
      const int divisor=pwm.readPrescale()+1;
      ticks=(us*25+divisor/2)/divisor;
    }
    if (pwm.setPWM(WHEEL_CH[i],0,ticks)!=0) { disarm();pcaReady=false;return false; }
  }
  return true;
}
void error(int code,const char* message) {
  server.send(code,"application/json",String("{\"error\":\"")+message+"\"}");
}
void reply() {
  safetyTick();
  server.client().setNoDelay(true);
  String json;
  { MotorLock lock;
  wifi_ps_type_t ps=WIFI_PS_NONE;
  bool psKnown=esp_wifi_get_ps(&ps)==ESP_OK;
  const esp_reset_reason_t resetReason=esp_reset_reason();
  json="{\"version\":90,\"wifiSleep\":"+String(psKnown?(ps==WIFI_PS_NONE?"false":"true"):"null")+
    ",\"httpListening\":"+String(server.listening()?"true":"false")+
    ",\"uptimeMs\":"+String(millis())+",\"rssi\":"+String(WiFi.RSSI())+
    ",\"resetReason\":"+String(int(resetReason))+
    ",\"brownoutReset\":"+String(resetReason==ESP_RST_BROWNOUT?"true":"false")+
    ",\"armed\":"+String(armed?"true":"false")+
    ",\"mode\":\""+String(armed?(crawlArmed?"crawl":carArmed?"car":"wheels"):"none")+"\""+
    ",\"crawlGait\":\""+String(crawlArmed?crawlGait.pattern->name:"")+"\""+
    ",\"crawlSettling\":"+String(crawlArmed&&crawlParking?"true":"false")+
    ",\"poseChanging\":"+String(poseChanging?"true":"false")+
    ",\"carReady\":"+String(carDriveReady()?"true":"false")+
    ",\"carTestedPulses\":"+String(carTestedPulses?"true":"false")+
    ",\"carCenteredJoints\":"+String(carArmed?carCenterChannel:0)+
    ",\"carPoseStep\":"+String(carArmed?carPoseStep:0)+
    ",\"carPoseLink\":"+String(carPoseServer?"true":"false")+
    ",\"lastCarStop\":\""+lastCarStop+"\",\"lastCarStoppedJoint\":"+String(lastCarStoppedJoint)+
    ",\"lastCarStoppedStep\":"+String(lastCarStoppedStep)+
    ",\"calibrated\":"+String(wheelsCalibrated?"true":"false")+
    ",\"pca\":"+String(pcaReady?"true":"false")+
    ",\"mpu\":"+String(mpuPresent?"true":"false")+
    ",\"irPaused\":"+String(irPaused?"true":"false")+
    ",\"carLaneAssist\":"+String(carLaneAssist())+
    ",\"irGpio2\":"+String(digitalRead(2))+
    ",\"irGpio15\":"+String(digitalRead(15))+
    ",\"irGpio3\":"+String(digitalRead(3))+
    ",\"cameraReady\":"+String(cameraFeedReady()?"true":"false")+
    ",\"cameraVerticalFlipApplied\":"+String(cameraVerticalFlipApplied?"true":"false")+
    ",\"cameraHorizontalFlipApplied\":"+String(cameraHorizontalFlipApplied?"true":"false")+
    ",\"cameraInitError\":"+String(int(cameraInitResult))+
    ",\"cameraServerError\":"+String(int(cameraServerResult))+
    ",\"headingReady\":"+String(crawlHeading.ready()?"true":"false")+
    ",\"headingActive\":"+String(crawlHeading.active()?"true":"false")+
    ",\"ip\":\""+WiFi.localIP().toString()+"\",\"lease\":\""+lease+"\""+
    ",\"linkPaused\":"+String(linkPaused?"true":"false")+",\"sequence\":"+String(sequence)+
    ",\"resumeToken\":\""+resumeToken+"\""+
    ",\"throttle\":"+String(throttle)+",\"steer\":"+String(steer)+"}"; }
  server.sendHeader("Cache-Control","no-store"); server.send(200,"application/json",json);
}
bool integerArg(const char* key,int &out,int low,int high) {
  if (!server.hasArg(key)) return false;
  String s=server.arg(key); if (!s.length() || s.length()>8) return false;
  char* end=nullptr; long v=strtol(s.c_str(),&end,10);
  if (*end || v<low || v>high) return false;
  out=int(v); return true;
}
#include "CalibrationRoutes.h"
void setupRoutes() {
  setupCalibrationRoutes();
  server.on("/",HTTP_GET,[]{server.sendHeader("Cache-Control","no-store");server.send_P(200,"text/html; charset=utf-8",PAGE);});
  server.on("/camera.js",HTTP_GET,[]{server.sendHeader("Cache-Control","no-cache");server.send_P(200,"text/javascript; charset=utf-8",CAMERA_JS);});
  server.on("/floor-markers",HTTP_GET,[]{server.sendHeader("Cache-Control","no-cache");server.send_P(200,"text/html; charset=utf-8",FLOOR_MARKERS_PAGE);});
  server.on("/floor-markers.js",HTTP_GET,[]{server.sendHeader("Cache-Control","no-cache");server.send_P(200,"text/javascript; charset=utf-8",FLOOR_MARKERS_JS);});
  server.on("/floor-worker.js",HTTP_GET,[]{server.sendHeader("Cache-Control","no-cache");server.send_P(200,"text/javascript; charset=utf-8",FLOOR_WORKER_JS);});
  server.on("/aruco.js",HTTP_GET,[]{server.sendHeader("Cache-Control","no-cache");server.send_P(200,"text/javascript; charset=utf-8",FLOOR_DETECTOR_VENDOR);});
  server.on("/api/status",HTTP_GET,reply);
  server.on("/api/arm",HTTP_POST,[]{
    safetyTick();
    const String mode=server.arg("mode");
    const bool crawl=mode=="crawl",car=mode=="car";
    if (mode.length() && !crawl && !car && mode!="wheels") {error(400,"Invalid control mode");return;}
    if ((crawl || car) && server.arg("ready")!="yes") {error(400,"Secure the horns and clear space before arming the legs");return;}
    const CrawlPattern* pattern=&CRAWL_PATTERNS[0];
    if (crawl && server.hasArg("gait")) {
      pattern=findCrawlPattern(server.arg("gait").c_str());
      if (!pattern) {error(400,"Invalid crawl gait");return;}
    }
    int result=0;
    { MotorLock lock;
    if (!crawl && !car && !wheelsCalibrated) result=423;
    else if (armed || calibrationLease.length()) result=409;
    else if (!pcaReady || updating || WiFi.status()!=WL_CONNECTED) result=503;
    else {
    const String owner=server.arg("owner");
    lease=owner.length()==32 && strspn(owner.c_str(),"0123456789abcdef")==32 ? owner : String(esp_random(),HEX)+String(esp_random(),HEX);
    throttle=steer=0; sequence=0;lastCommand=millis();armed=true;
    crawlArmed=crawl;
    carArmed=car;
    carTestedPulses=car&&server.arg("testPulses")!="no";
    if (!(crawl?startCrawl(*pattern):car?startCar():applyDrive(0))) result=503;
    } }
    if (result==423) {error(result,"Wheel calibration required");return;}
    if (result) {error(result,"Already armed or PCA unavailable");return;} reply();
  });
  server.on("/api/disarm",HTTP_POST,[]{disarmBecause("http_disarm");reply();});
  // STOP invalidates the lease, so queued commands cannot restart motion.
  server.on("/api/stop",HTTP_POST,[]{disarmBecause(requestStopReason());reply();});
  server.on("/api/drive",HTTP_POST,[]{
    safetyTick(); int t,s,n,trim=15,height=0,crawlTrim=0,axle=0;
    const bool hasCrawlTrim=server.hasArg("crawlTrim");
    const bool heightCommand=server.hasArg("height"),switchMode=server.hasArg("mode"),changeGait=server.hasArg("gait");
    const String targetMode=switchMode?server.arg("mode"):"";
    const CrawlPattern* pattern=changeGait?findCrawlPattern(server.arg("gait").c_str()):nullptr;
    if (!integerArg("t",t,-40,40)||!integerArg("s",s,-40,40)||
        (server.hasArg("trim")&&!integerArg("trim",trim,-50,50))||
        (server.hasArg("axle")&&!integerArg("axle",axle,-CAR_STEERING_MAX_DEG,CAR_STEERING_MAX_DEG))||
        (heightCommand&&!integerArg("height",height,-1,1))||
        !integerArg("seq",n,1,9999999)) {disarm();error(400,"Invalid command");return;}
    if (((heightCommand||switchMode||changeGait)&&(t!=0||s!=0))||
        (heightCommand&&(switchMode||changeGait))||
        (switchMode&&targetMode!="crawl"&&targetMode!="car")||
        (changeGait&&(!pattern||targetMode=="car"))) {error(400,"Invalid pose or gait command");return;}
    const int crawlTrimLimit=t<0?CRAWL_MAX_BACKWARD_TRIM:CRAWL_MAX_FORWARD_TRIM;
    if(hasCrawlTrim&&!integerArg("crawlTrim",crawlTrim,-crawlTrimLimit,crawlTrimLimit)){
      disarm();error(400,"Invalid crawl trim");return;
    }
    int result=0;
    { MotorLock lock;
    safetyTick();
    if (!armed || server.arg("lease")!=lease) result=403;
    else if (server.arg("resumeToken")!=resumeToken ||
             (linkPaused && (t || s || heightCommand || switchMode || changeGait))) result=409;
    else if (uint32_t(n)<=sequence) result=409;
    else if ((heightCommand||switchMode||changeGait)&&
             (poseChanging||carHeightChanging||throttle!=0||steer!=0||crawlMoving)) result=409;
    else if ((heightCommand&&!carArmed)||(switchMode&&!(crawlArmed||carArmed))||
             (switchMode&&(carArmed==(targetMode=="car")))||
             (changeGait&&!switchMode&&!crawlArmed)) result=409;
    else if (irPaused && (t || s || heightCommand || switchMode || changeGait)) {
      // A neutral command must arrive before accepting motion again.
      sequence=n;lastCommand=millis();
    } else {
    linkPaused=false;sequence=n;lastCommand=millis();
    irPaused=false;
    if (switchMode) {
      if (carArmed && !applyDrive(0)) result=503;
      else {
        const bool enteringCar=targetMode=="car";
        carHeightChanging=carArmed&&carLiftOffset!=0;
        if (enteringCar) carLiftOffset=0;
        carHeightLevel=0;
        carHeightAt=lastCommand;
        carArmed=enteringCar;
        crawlArmed=!enteringCar;
        carReady=false;
        carTestedPulses=enteringCar;
        carSteeringOffset=0;
        carNextSteerLeg=0;
        poseChanging=true;
        carCenterChannel=8;
        carPoseStep=0;
        carPoseAt=lastCommand;
        crawlGait=CrawlGait{pattern?*pattern:*crawlGait.pattern};
        crawlHoldHeading=false;
        crawlHeading.release();
      }
    } else if (changeGait) {
      crawlGait=CrawlGait{*pattern};
    } else if (heightCommand) {
      if (height!=carHeightLevel) {
        carHeightLevel=height;
        carHeightAt=lastCommand;
        carHeightChanging=true;
      }
    } else if (poseChanging || (carArmed && (!carDriveReady() || (!wheelsCalibrated&&!carTestedPulses)))) {
      throttle=steer=0;
    } else {
      throttle=t;steer=s;
      if(carArmed)carSteeringOffset=!t&&s?0:axle;
      if(crawlArmed) {
        crawlStraightTrim=hasCrawlTrim?crawlTrim:s==0?(t<0?CRAWL_BACKWARD_TRIM:CRAWL_FORWARD_TRIM):0;
        crawlHoldHeading=t!=0&&s==0&&server.arg("heading")=="yes";
      }
      if (!pauseForIrObstacle()) {
        if (carArmed && (t || s) && strncmp(lastCarStop,"ir_",3)==0) lastCarStop="none";
        if (!(crawlArmed?crawlTick(lastCommand):applyDrive(trim))) result=503;
      }
    }
    } }
    if (result) {error(result,"Disarmed, stale command or PCA unavailable");return;} reply();
  });
  server.onNotFound([]{error(404,"Not found or wrong HTTP method");});
}
void networkTick() {
  bool connected=WiFi.status()==WL_CONNECTED && uint32_t(WiFi.localIP())!=0;
  // Give automatic reconnection and DHCP a full retry interval after a drop.
  if (connected) lastWiFiTry=millis();
  if (services && (!connected || WiFi.localIP()!=serviceIP || !server.listening())) {
    pauseCameraFeed();
    parkOnLinkLoss();server.stop();ArduinoOTA.end();services=false;
    stopCarPoseLink();
    Serial.println("Network changed; HTTP/OTA stopped and drive paused");
  }
  if (connected && !services && (!lastServiceTry || uint32_t(millis()-lastServiceTry)>=2000)) {
    lastServiceTry=millis();
    serviceIP=WiFi.localIP();
    ArduinoOTA.begin(); // owns MDNS.begin + _arduino._tcp advertisement
    MDNS.addService("http","tcp",80);
    server.begin();services=server.listening();
    if(!services){ArduinoOTA.end();Serial.println("HTTP bind failed; retrying services in 2 seconds");return;}
    resumeCameraFeed();
    startCarPoseLink();
    Serial.printf("IP %s | gateway %s | RSSI %d dBm\n",serviceIP.toString().c_str(),
      WiFi.gatewayIP().toString().c_str(),WiFi.RSSI());
    Serial.printf("HTTP listening: http://%s/ | http://TRAX.local/\n",serviceIP.toString().c_str());
    Serial.println("OTA initialization requested: TRAX, UDP 3232. Client reachability not yet verified.");
    const esp_partition_t* next=esp_ota_get_next_update_partition(nullptr);
    Serial.printf("OTA next slot: %s, %u bytes\n",next?next->label:"NONE",next?unsigned(next->size):0);
  }
  if (!connected && uint32_t(millis()-lastWiFiTry)>=15000) {
    lastWiFiTry=millis(); WiFi.reconnect();
    Serial.printf("WiFi retry, status=%d\n",int(WiFi.status()));
  }
  if (uint32_t(millis()-lastLog)>=10000) {
    MotorLock lock;
    lastLog=millis(); Serial.printf("WiFi=%d IP=%s PCA=%s MPU ACK=%s armed=%d calibrated=%d\n",
      int(WiFi.status()),WiFi.localIP().toString().c_str(),pcaReady?"ready":"missing",
      mpuPresent?"yes":"no",armed,wheelsCalibrated);
  }
}
void setup() {
  Serial.begin(115200);Serial.println("\nTRAX HTTP STARTER v90");
  // Release UART0 RX before using GPIO3 as a sensor input.
  gpio_reset_pin(GPIO_NUM_3);
  pinMode(3, INPUT);
  pinMode(2, INPUT);
  pinMode(15, INPUT);
  motorMutex=xSemaphoreCreateRecursiveMutex();
  if (!motorMutex) {Serial.println("Fatal: safety mutex allocation failed");while(true)delay(1000);}
  Wire.begin(13,14,100000);Wire.setTimeOut(10);probeBus();
  loadWheelCalibration();
  // Separate watchdog task: slow HTTP clients must not delay a motor stop.
  if (xTaskCreate([](void*){for(;;){safetyTick();vTaskDelay(pdMS_TO_TICKS(10));}},
      "motorSafety",3072,nullptr,3,nullptr)!=pdPASS) {
    Serial.println("Fatal: safety task allocation failed");while(true)delay(1000);
  }
  setupRoutes();
  ArduinoOTA.setHostname("TRAX");ArduinoOTA.setPort(3232);
  ArduinoOTA.setPassword(OTA_PASS);ArduinoOTA.setMdnsEnabled(true);
  ArduinoOTA.onStart([]{pauseCameraFeed();{MotorLock lock;updating=true;disarmBecause("ota_start");}Serial.println("OTA starting, outputs OFF");});
  ArduinoOTA.onEnd([]{Serial.println("OTA complete");});
  ArduinoOTA.onError([](ota_error_t e){{MotorLock lock;updating=false;disarm();}if(services)resumeCameraFeed();Serial.printf("OTA error %u\n",e);});
  WiFi.onEvent([](arduino_event_id_t event,arduino_event_info_t info){
    if(event==ARDUINO_EVENT_WIFI_STA_DISCONNECTED)
      Serial.printf("WiFi disconnected: reason=%u; reconnect enabled\n",info.wifi_sta_disconnected.reason);
    if(event==ARDUINO_EVENT_WIFI_STA_GOT_IP)Serial.println("WiFi DHCP address acquired");
  });
  initCamera();
  WiFi.persistent(false);WiFi.setHostname("TRAX");WiFi.mode(WIFI_STA);
  // Keep the station on one 20 MHz channel on the 2.4 GHz hotspot.
  esp_wifi_set_bandwidth(WIFI_IF_STA,WIFI_BW_HT20);
  WiFi.setSleep(false); // Keep packet reception awake for short control deadlines.
  WiFi.setAutoReconnect(true);WiFi.begin(WIFI_SSID,WIFI_PASS);
  lastWiFiTry=millis(); Serial.println("WiFi connecting asynchronously; all outputs OFF");
}
void loop() {
  safetyTick();networkTick();
  if (services) {ArduinoOTA.handle();safetyTick();server.handleClient();}
  safetyTick();
  if (uint32_t(millis()-lastProbe)>=3000) {
    MotorLock lock;
    lastProbe=millis();if (!updating) probeBus();
  }
  delay(1);
}
