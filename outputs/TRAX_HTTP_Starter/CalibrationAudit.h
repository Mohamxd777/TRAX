#pragma once
struct CalibrationAudit {
  int channel=-1,pulseUs=0,expectedOffTicks=0,startOn=-1,startOff=-1;
  bool allLegs=false;
  bool rawWheelPulse=false;
  bool carDriveTest=false;
  int mode1=-1,mode2=-1,prescale=-1;
  int secondPulseUs=0,secondExpectedOff=-1,secondReadbackOff=-1;
  int sweepLowUs=0,sweepHighUs=0,sweepPulseUs=0,sweepMinReachedUs=0,sweepMaxReachedUs=0;
  bool sweepComplete=false;
  uint32_t sweepTravelMs=0;
  int wrapSteps=0,wrapPulseUs=0;
  uint32_t elapsedMs=0;
  const char* endedBy="none";
} calAudit;
// Read one byte at a time so diagnosis does not assume auto-increment works.
int readPCAByte(uint8_t reg) {
  Wire.beginTransmission(0x40);Wire.write(reg);
  if(Wire.endTransmission(false)!=0)return -1;
  if(Wire.requestFrom(uint8_t(0x40),uint8_t(1))!=1)return -1;
  return Wire.read();
}
int readPCAWord(uint8_t reg) {
  int low=readPCAByte(reg),high=readPCAByte(reg+1);
  return low<0||high<0?-1:low|(high<<8);
}
void recordCalStart(int channel,int us,int ticks,bool allLegs=false) {
  calAudit.channel=channel;calAudit.pulseUs=us;calAudit.expectedOffTicks=ticks;
  calAudit.allLegs=allLegs;
  calAudit.rawWheelPulse=false;
  calAudit.carDriveTest=false;
  calAudit.secondPulseUs=0;calAudit.secondExpectedOff=-1;calAudit.secondReadbackOff=-1;
  calAudit.sweepLowUs=0;calAudit.sweepHighUs=0;calAudit.sweepPulseUs=0;
  calAudit.sweepMinReachedUs=0;calAudit.sweepMaxReachedUs=0;calAudit.sweepComplete=false;
  calAudit.sweepTravelMs=0;
  calAudit.wrapSteps=calAudit.wrapPulseUs=0;
  calAudit.elapsedMs=0;calAudit.endedBy="running";
  calAudit.mode1=readPCAByte(0);calAudit.mode2=readPCAByte(1);
  calAudit.prescale=readPCAByte(0xFE);
  calAudit.startOn=channel<0?-1:readPCAWord(0x06+4*channel);
  calAudit.startOff=channel<0?-1:readPCAWord(0x08+4*channel);
}
void recordCalEnd(const char* reason) {
  if(!calibrationPulse)return;
  calAudit.elapsedMs=uint32_t(millis()-calibrationPulseAt);calAudit.endedBy=reason;
}
