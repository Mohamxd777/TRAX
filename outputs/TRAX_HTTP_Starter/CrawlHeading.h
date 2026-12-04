#pragma once
#include <math.h>

class CrawlHeading {
public:
  uint8_t address() const { return device; }
  bool ready() const { return samples==CALIBRATION_SAMPLES; }
  bool active() const { return holding; }

  void begin(uint8_t address) {
    *this=CrawlHeading{};
    uint8_t identity;
    if (!read(address,0x75,&identity,1) || identity!=0x68) return;
    Wire.beginTransmission(address);
    Wire.write(0x6B); // Wake and select the PLL clock.
    Wire.write(0x01);
    if (Wire.endTransmission()!=0) return;
    Wire.beginTransmission(address);
    Wire.write(0x1A); // DLPF, gyro ±250 °/s, accelerometer ±2 g.
    Wire.write(0x03);
    Wire.write(0x00);
    Wire.write(0x00);
    if (Wire.endTransmission()!=0) return;
    device=address;
    sampledAt=millis();
  }

  void calibrate(uint32_t now) {
    const uint32_t elapsed=now-sampledAt;
    if (!device || ready() || elapsed<SAMPLE_MS) return;
    if (elapsed>100) clearSamples();
    sampledAt=now;
    float accel[3],gyro[3];
    if (!sample(accel,gyro)) return;
    const float gravity=norm(accel);
    if (gravity<0.9f || gravity>1.1f || norm(gyro)>24.0f) {
      clearSamples();
      return;
    }
    // Reject motion while learning the vertical axis and zero-rate gyro offsets.
    if (samples) {
      float deltaAccel[3],deltaGyro[3];
      for (int i=0;i<3;i++) {
        deltaAccel[i]=accel[i]-up[i]/samples;
        deltaGyro[i]=gyro[i]-bias[i]/samples;
      }
      if (norm(deltaAccel)>0.07f || norm(deltaGyro)>2.0f) clearSamples();
    }
    for (int i=0;i<3;i++) {up[i]+=accel[i];bias[i]+=gyro[i];}
    if (++samples==CALIBRATION_SAMPLES) {
      const float length=norm(up);
      for (int i=0;i<3;i++) {up[i]/=length;bias[i]/=samples;}
    }
  }

  void release() { holding=false;heading=integral=command=0.0f; }

  float correction(uint32_t now) {
    if (!ready()) return 0.0f;
    if (!holding) {
      holding=true;
      sampledAt=now;
      return 0.0f;
    }
    const uint32_t elapsed=now-sampledAt;
    if (elapsed<SAMPLE_MS) return command;
    sampledAt=now;
    if (elapsed>100) {release();return 0.0f;}
    float accel[3],gyro[3];
    if (!sample(accel,gyro)) return 0.0f;
    float rate=0.0f;
    for (int i=0;i<3;i++) rate+=up[i]*(gyro[i]-bias[i]);
    const float dt=float(elapsed)*0.001f;
    heading=constrain(heading+rate*dt,-30.0f,30.0f);
    integral=constrain(integral+0.003f*heading*dt,-0.15f,0.15f);
    // Positive yaw is a leftward heading error. Command a rightward correction.
    command=constrain(-0.022f*heading-0.004f*rate-integral,-0.38f,0.38f);
    return command;
  }

private:
  static constexpr uint32_t SAMPLE_MS=25;
  static constexpr uint8_t CALIBRATION_SAMPLES=48;
  uint8_t device=0,samples=0;
  uint32_t sampledAt=0;
  bool holding=false;
  float up[3]={},bias[3]={};
  float heading=0.0f,integral=0.0f,command=0.0f;

  static float norm(const float (&v)[3]) {
    return sqrtf(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]);
  }
  void clearSamples() {
    samples=0;
    for (int i=0;i<3;i++) up[i]=bias[i]=0.0f;
  }
  static bool read(uint8_t address,uint8_t reg,uint8_t* data,uint8_t count) {
    Wire.beginTransmission(address);
    Wire.write(reg);
    if (Wire.endTransmission(false)!=0 || Wire.requestFrom(address,count)!=count) return false;
    for (uint8_t i=0;i<count;i++) data[i]=uint8_t(Wire.read());
    return true;
  }
  bool sample(float (&accel)[3],float (&gyro)[3]) {
    uint8_t data[14];
    if (!read(device,0x3B,data,sizeof(data))) {*this=CrawlHeading{};return false;}
    for (int i=0;i<3;i++) {
      accel[i]=int16_t((uint16_t(data[2*i])<<8)|data[2*i+1])/16384.0f;
      gyro[i]=int16_t((uint16_t(data[8+2*i])<<8)|data[9+2*i])/131.0f;
    }
    if (norm(accel)<0.1f) {*this=CrawlHeading{};return false;}
    return true;
  }
};
