#pragma once
#include <Preferences.h>
Preferences wheelStorage;
struct WheelSettings {
  uint32_t magic;
  uint16_t neutral[4];
  int8_t direction[4];
};
struct WheelPulseSettings {
  WheelSettings base;
  uint16_t low[4],high[4];
};
constexpr uint32_t WHEEL_SETTINGS_MAGIC=0x54525831;
bool wheelsCalibrated=WHEELS_CALIBRATED;
bool useMeasuredWheelPulses=WHEELS_CALIBRATED;
uint16_t wheelNeutral[4]={};
int wheelDirection[4]={};
uint16_t wheelLow[4]={},wheelHigh[4]={},trialLow[4]={},trialHigh[4]={};
uint16_t trialNeutral[4],neutralTested[4]={},forwardTested[4]={};
int trialDirection[4],forwardDirection[4]={};
String calibrationLease;
uint8_t calibrationMask=0;
bool calibrationPulse=false,calibrationWheelHeld=false;
bool calibrationWheelWrap=false;
uint32_t wheelWrapStep=0;
uint32_t calibrationStarted=0,calibrationTouched=0,calibrationPulseAt=0,calibrationSequence=0;
constexpr uint32_t CAL_PULSE_MS=2000,CAL_SESSION_MS=180000;
constexpr uint32_t WHEEL_TEST_KEEPALIVE_MS=1500,WHEEL_DIAGNOSTIC_MS=8000;
constexpr uint32_t WHEEL_WRAP_STEP_MS=140;
constexpr int WHEEL_SIGNAL_LOW_US=544,WHEEL_SIGNAL_HIGH_US=2400,WHEEL_WRAP_STEPS=12;
CarPulseSettings carPulses=DEFAULT_CAR_PULSES;
bool validCarPulse(int us) {
  return us==0 || (us>=WHEEL_SIGNAL_LOW_US && us<=WHEEL_SIGNAL_HIGH_US);
}
int carPulseFor(const CarPulseSettings &settings,int wheel,int side) {
  if(side==0)return 0;
  return side>0?settings.forward[wheel]:settings.backward[wheel];
}
void loadCarPulses() {
  carPulses=DEFAULT_CAR_PULSES;
  CarPulseSettings saved{};
  if(wheelStorage.getBytesLength("car-pulses")!=sizeof(saved) ||
     wheelStorage.getBytes("car-pulses",&saved,sizeof(saved))!=sizeof(saved))return;
  for(int wheel=0;wheel<4;wheel++){
    if(!validCarPulse(saved.forward[wheel])||!validCarPulse(saved.backward[wheel]))return;
  }
  carPulses=saved;
}
uint8_t rawPulsesTested[4][(WHEEL_SIGNAL_HIGH_US-WHEEL_SIGNAL_LOW_US+8)/8]={};
void rememberRawPulse(int wheel,int us) {
  const int bit=us-WHEEL_SIGNAL_LOW_US;
  rawPulsesTested[wheel][bit/8]|=1<<(bit%8);
}
bool rawPulseTested(int wheel,int us) {
  const int bit=us-WHEEL_SIGNAL_LOW_US;
  return (rawPulsesTested[wheel][bit/8]&(1<<(bit%8)))!=0;
}
constexpr int wheelWrapPulseUs(uint32_t step) {
  const int point=int(step%WHEEL_WRAP_STEPS);
  return WHEEL_SIGNAL_LOW_US+(WHEEL_SIGNAL_HIGH_US-WHEEL_SIGNAL_LOW_US)*(2*point+1)/(2*WHEEL_WRAP_STEPS);
}
constexpr uint32_t LEG_JOG_STEP_MS=450;
constexpr int LEG_CENTER_US=1500,LEG_JOG_OFFSET_US=50;
// Arduino Servo.h defaults for write(0), write(90), and write(180).
constexpr uint8_t LEG_POSITION_STEPS=3;
constexpr uint32_t LEG_POSITION_STEP_MS=1000;
constexpr int LEG_SERVO_WRITE_US[LEG_POSITION_STEPS]={544,1472,2400};
// CyberCrawler's nominal command limits. Keep TRAX's horn-fitting midpoint.
constexpr int LEG_CENTER_DEG=90;
constexpr int LEG_ROTATION_MIN_DEG=20,LEG_ROTATION_MAX_DEG=160;
constexpr int LEG_LIFT_MIN_DEG=30,LEG_LIFT_MAX_DEG=150;
// Original 405-count span at 50 Hz, rounded to microseconds.
constexpr int LEG_SERVO_SPAN_US=1978;
constexpr int legAnglePulseUs(int angle) {
  return LEG_CENTER_US+(angle-LEG_CENTER_DEG)*LEG_SERVO_SPAN_US/180;
}
constexpr uint32_t LEG_SWEEP_TRAVEL_MS=2000,LEG_SWEEP_UPDATE_MS=20,LEG_SWEEP_SETTLE_MS=250;
constexpr uint32_t LEG_SWEEP_LIMIT_MS=2*LEG_SWEEP_TRAVEL_MS+3*LEG_SWEEP_SETTLE_MS+2000;
uint32_t calibrationPulseLimitMs=CAL_PULSE_MS;
bool legJogPending=false;
const int* legPositionTest=nullptr;
uint8_t legPositionStep=0;
enum class LegSweepPhase { idle, firstEnd, firstHold, secondEnd, secondHold, center, settle };
LegSweepPhase legSweepPhase=LegSweepPhase::idle;
uint32_t legSweepPhaseAt=0,legSweepStepAt=0;

void loadWheelCalibration() {
  wheelsCalibrated=useMeasuredWheelPulses=WHEELS_CALIBRATED;
  for(int i=0;i<4;i++){wheelNeutral[i]=WHEEL_NEUTRAL_US[i];wheelDirection[i]=WHEEL_DIR[i];wheelLow[i]=wheelHigh[i]=0;}
  if(!wheelStorage.begin("trax-wheel",false)) {Serial.println("Wheel calibration storage unavailable");return;}
  loadCarPulses();
  WheelPulseSettings profile{};
  const size_t length=wheelStorage.getBytesLength("settings");
  if((length!=sizeof(profile)&&length!=sizeof(profile.base)) ||
     wheelStorage.getBytes("settings",&profile,length)!=length ||
     profile.base.magic!=WHEEL_SETTINGS_MAGIC) return;
  const WheelSettings &saved=profile.base;
  for(int i=0;i<4;i++) if(saved.neutral[i]<WHEEL_NEUTRAL_MIN_US||saved.neutral[i]>WHEEL_NEUTRAL_MAX_US||
      (saved.direction[i]!=-1&&saved.direction[i]!=1)) return;
  for(int i=0;i<4;i++) {
    const int low=profile.low[i],high=profile.high[i];
    if((low||high)&&(low<WHEEL_PULSE_MIN_US||low>=saved.neutral[i]||
                    high<=saved.neutral[i]||high>WHEEL_PULSE_MAX_US)) return;
  }
  for(int i=0;i<4;i++){
    wheelNeutral[i]=saved.neutral[i];wheelDirection[i]=saved.direction[i];
    wheelLow[i]=profile.low[i];wheelHigh[i]=profile.high[i];
  }
  useMeasuredWheelPulses=false;
  wheelsCalibrated=true;Serial.println("Measured wheel calibration loaded; wheels remain DISARMED");
}
