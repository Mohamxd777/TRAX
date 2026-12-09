from pathlib import Path
import subprocess
root=Path(__file__).resolve().parents[2]
sensor=(root/'outputs/TRAX_HTTP_Starter/RobotSensors.h').read_text()
sensor=chr(10).join(line for line in sensor.splitlines() if not line.startswith('#'))
stub=r"""
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cassert>
#include <iostream>
template<class T>T constrain(T v,T lo,T hi){return std::min(hi,std::max(lo,v));}
bool inputs[40]={};
using gpio_num_t=int;
constexpr int INPUT=0;
void gpio_reset_pin(int){}
void pinMode(int,int){}
int digitalRead(int n){return inputs[n];}
struct Preferences{
 bool begin(const char*,bool){return true;}
 size_t getBytesLength(const char*){return 0;}
 void getBytes(const char*,void*,size_t){}
 size_t putBytes(const char*,const void*,size_t n){return n;}
 void end(){}
};
struct {
 int axis=0,byte=0;bool failed=false;
 int16_t accel[3]={0,0,16384};
 void beginTransmission(int){}
 void write(int){}
 int endTransmission(bool=true){return failed?1:0;}
 int requestFrom(uint8_t,uint8_t){axis=byte=0;return 6;}
 int read(){uint16_t v=accel[axis];if(byte++%2==0)return v>>8;axis++;return v&255;}
} Wire;
"""
tests=r"""
int main(){
 sensors.begin();
 for(int n=1;n<6;n++)sensors.tick(n*50,0x68,false);
 assert(sensors.imuReady&&sensors.saveClear());
 sensors.guard=true;
 assert(!sensors.blocks(20,0));
 inputs[2]=true;
 for(int n=6;n<11;n++)sensors.tick(n*50,0x68,false);
 assert(sensors.blocks(20,0)&&sensors.blocks(0,-20)&&!sensors.blocks(-20,0));
 assert(!sensors.teach(2));assert(sensors.teach(0));
 assert(!sensors.teach(1));
 Wire.accel[0]=5600;Wire.accel[2]=15400;sensors.tick(600,0x68,false);
 assert(sensors.teach(1));
 assert(!sensors.teach(2)); // reject a repeated tilt axis
 Wire.accel[0]=0;Wire.accel[1]=5600;sensors.tick(650,0x68,false);
 assert(sensors.teach(2)&&sensors.oriented);
 sensors.leveling=true;
 for(int n=14;n<150;n++)sensors.tick(n*50,0x68,true);
 assert(sensors.trim[0]==-8&&sensors.trim[1]==-8&&sensors.trim[2]==8&&sensors.trim[3]==8);
 int held=sensors.trim[0];Wire.failed=true;
 sensors.tick(8000,0x68,true);assert(!sensors.imuReady&&sensors.trim[0]==held);
 Wire.failed=false;Wire.accel[1]=-5600;
 sensors.tick(8300,0x68,false);assert(sensors.trim[0]==held);
 std::cout<<"PASS: IR debounce and obstruction direction, mounting calibration, bounded stationary correction and IMU failure hold"<<std::endl;
}
"""
work=root/'work';work.mkdir(exist_ok=True)
p=work/'sensor_test.cpp';p.write_text(stub+sensor+tests)
exe=p.with_suffix('.exe')
subprocess.run(['g++','-std=c++17',str(p),'-o',str(exe)],check=True)
subprocess.run([str(exe)],check=True)


