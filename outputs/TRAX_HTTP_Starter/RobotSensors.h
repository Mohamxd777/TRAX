#pragma once
#include <Preferences.h>
#include <driver/gpio.h>

class RobotSensors {
public:
  static constexpr uint8_t pins[3]={2,15,3};
  bool raw[3]={},detected[3]={},irReady=false,guard=false,imuReady=false,oriented=false,leveling=false;
  float pitch=0,roll=0;
  int trim[4]={};
  int stage=0;
  void begin(){
    for(auto pin:pins){gpio_reset_pin(gpio_num_t(pin));pinMode(pin,INPUT);}
    Preferences p;
    if(p.begin("trax-sensors",true)){
      if(p.getBytesLength("basis")==sizeof(basis)){p.getBytes("basis",basis,sizeof(basis));oriented=true;stage=3;}
      if(p.getBytesLength("clear")==sizeof(clear)){p.getBytes("clear",clear,sizeof(clear));irReady=true;}
      p.end();
    }
  }
  void tick(uint32_t now,uint8_t address,bool stationary){
    if(uint32_t(now-lastSample)<50)return;
    lastSample=now;
    for(int i=0;i<3;i++){
      bool value=digitalRead(pins[i]);
      if(value==raw[i])counts[i]=std::min(3,int(counts[i])+1);
      else {raw[i]=value;counts[i]=0;}
      if(counts[i]>=3)detected[i]=irReady&&value!=clear[i];
    }
    imuReady=false;
    if(address){
      uint8_t bytes[6];
      Wire.beginTransmission(address);Wire.write(0x3B);
      if(Wire.endTransmission(false)==0&&Wire.requestFrom(address,uint8_t(6))==6){
        float norm=0;
        for(int i=0;i<6;i++)bytes[i]=Wire.read();
        for(int i=0;i<3;i++){gravity[i]=int16_t((uint16_t(bytes[2*i])<<8)|bytes[2*i+1])/16384.f;norm+=gravity[i]*gravity[i];}
        norm=sqrtf(norm);
        if(norm>.85f&&norm<1.15f){
          for(float& v:gravity)v/=norm;
          imuReady=true;
          if(oriented){
            pitch=asinf(constrain(dot(gravity,basis[1]),-1.f,1.f))*57.29578f;
            roll=asinf(constrain(dot(gravity,basis[2]),-1.f,1.f))*57.29578f;
          }
        }
      }
    }
    if(!stationary || !leveling || !imuReady || !oriented || fabsf(pitch)>20 || fabsf(roll)>20)return;
    if(uint32_t(now-lastAdjust)<200)return;
    lastAdjust=now;
    // Positive pitch means nose raised. Positive roll means right side raised.
    const float error[4]={pitch-roll,-pitch-roll,-pitch+roll,pitch+roll};
    for(int leg=0;leg<4;leg++){
      if(fabsf(error[leg])>2)trim[leg]=constrain(trim[leg]+(error[leg]>0?1:-1),-8,8);
    }
  }
  bool teach(int step){
    if(!imuReady)return false;
    if(step==0){memcpy(basis[0],gravity,sizeof(gravity));stage=1;oriented=false;leveling=false;for(int& v:trim)v=0;return true;}
    if(stage!=step)return false;
    float projection=dot(gravity,basis[0]),norm=0;
    for(int i=0;i<3;i++){basis[step][i]=gravity[i]-projection*basis[0][i];norm+=basis[step][i]*basis[step][i];}
    if(norm<.03f || norm>.5f)return false;
    norm=sqrtf(norm);
    for(float& v:basis[step])v/=norm;
    if(step==2&&fabsf(dot(basis[1],basis[2]))>.25f)return false;
    stage++;
    if(stage==3){
      Preferences p;
      if(!p.begin("trax-sensors",false)){stage=2;return false;}
      bool ok=p.putBytes("basis",basis,sizeof(basis))==sizeof(basis);p.end();
      oriented=ok;if(!ok)stage=2;return ok;
    }
    return true;
  }
  bool saveClear(){
    for(int i=0;i<3;i++)if(counts[i]<3)return false;
    Preferences p;
    if(!p.begin("trax-sensors",false))return false;
    bool ok=p.putBytes("clear",raw,sizeof(raw))==sizeof(raw);p.end();
    if(ok){memcpy(clear,raw,sizeof(raw));irReady=true;guard=false;}
    return ok;
  }
  bool blocks(int throttle,int steer) const {
    return guard&&irReady&&((throttle>0&&(detected[0]||detected[1]||detected[2]))||
      (steer<0&&detected[0])||(steer>0&&detected[2]));
  }
private:
  bool clear[3]={};
  uint8_t counts[3]={};
  float gravity[3]={},basis[3][3]={};
  uint32_t lastSample=0,lastAdjust=0;
  static float dot(const float* a,const float* b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
};
RobotSensors sensors;
