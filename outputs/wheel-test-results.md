# TRAX wheel test results

Pulse widths are in microseconds. Directions are relative to the front of the robot. The Car controller's tested-pulse mode uses a subset of these observations.

| Wheel | Forward observed | Backward observed | Still pulse |
| --- | --- | --- | --- |
| Back left · CH8 | 2399, fastest forward observed | 1300, 1700 (slower) | Unmeasured |
| Front left · CH9 | 2399 | 1300, 1700 (slower) | Unmeasured |
| Front right · CH10 | 544 (confirmed Car setting), 1000, 1300, 2399 | 1700 (very slow), 1900 (faster) | Unmeasured |
| Back right · CH11 | 1300, 1700 (slightly slower). User reported forward throughout the tested range, 544–2399. | No reverse observed | Unmeasured |

The current Servo Setup firmware commits all four wheels together. It requires an observed still pulse between 1200 and 1900 and accepts saved drive endpoints between 1100 and 2000. Its pulse finder can test a wider range.
