#pragma once
// On this robot all four wheels were observed turning in opposite directions
// at these two pulses. Their midpoint is a reference for drive speed.
// The controller turns wheel PWM off to stop. Saved calibration overrides this profile.
constexpr bool WHEELS_CALIBRATED = true;
constexpr int WHEEL_MEASURED_LOW_US = 1500, WHEEL_MEASURED_HIGH_US = 1518;
constexpr uint16_t WHEEL_DRIVE_REFERENCE_US = (WHEEL_MEASURED_LOW_US+WHEEL_MEASURED_HIGH_US)/2;
constexpr uint16_t WHEEL_NEUTRAL_US[4] = {WHEEL_DRIVE_REFERENCE_US,WHEEL_DRIVE_REFERENCE_US,
                                          WHEEL_DRIVE_REFERENCE_US,WHEEL_DRIVE_REFERENCE_US};
constexpr int WHEEL_DIR[4] = {-1,-1,1,1}; // BL FL FR BR
constexpr uint8_t WHEEL_CH[4] = {8,9,10,11};
constexpr bool WHEEL_ON_LEFT[4] = {true,true,false,false};
// Observed direction pulses for the raised-wheel Car test. Zero means output off.
struct CarPulseSettings {
  uint16_t forward[4];
  uint16_t backward[4];
};
constexpr CarPulseSettings DEFAULT_CAR_PULSES={{2399,2399,544,1300},{1300,1300,1900,0}};
constexpr int WHEEL_MAX_OFFSET_US = 100;
constexpr int WHEEL_NEUTRAL_MIN_US = 1200, WHEEL_NEUTRAL_MAX_US = 1900;
constexpr int WHEEL_PULSE_MIN_US = 1100, WHEEL_PULSE_MAX_US = 2000;
static_assert(WHEEL_NEUTRAL_US[0]>=WHEEL_NEUTRAL_MIN_US && WHEEL_NEUTRAL_US[0]<=WHEEL_NEUTRAL_MAX_US &&
              WHEEL_NEUTRAL_US[1]>=WHEEL_NEUTRAL_MIN_US && WHEEL_NEUTRAL_US[1]<=WHEEL_NEUTRAL_MAX_US &&
              WHEEL_NEUTRAL_US[2]>=WHEEL_NEUTRAL_MIN_US && WHEEL_NEUTRAL_US[2]<=WHEEL_NEUTRAL_MAX_US &&
              WHEEL_NEUTRAL_US[3]>=WHEEL_NEUTRAL_MIN_US && WHEEL_NEUTRAL_US[3]<=WHEEL_NEUTRAL_MAX_US,
              "Review wheel neutral calibration: expected 1200..1900 us");
static_assert((WHEEL_DIR[0]==1 || WHEEL_DIR[0]==-1) &&
              (WHEEL_DIR[1]==1 || WHEEL_DIR[1]==-1) &&
              (WHEEL_DIR[2]==1 || WHEEL_DIR[2]==-1) &&
              (WHEEL_DIR[3]==1 || WHEEL_DIR[3]==-1), "Wheel direction must be +/-1");
