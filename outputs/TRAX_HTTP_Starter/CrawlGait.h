#pragma once
#include <math.h>
#include <string.h>

constexpr int CRAWL_FORWARD_TRIM=45;
constexpr int CRAWL_BACKWARD_TRIM=6;
constexpr int CRAWL_MAX_FORWARD_TRIM=50;
constexpr int CRAWL_MAX_BACKWARD_TRIM=30;
constexpr int CRAWL_LIFT_BASE_DEG=75;
constexpr int CRAWL_LIFT_TRAVEL_DEG=45;
constexpr int CRAWL_HIGH_LIFT_TRAVEL_DEG=60;
static_assert(CRAWL_LIFT_BASE_DEG+CRAWL_HIGH_LIFT_TRAVEL_DEG<=LEG_LIFT_MAX_DEG,
              "Raised crawl lift must stay within the lift range");

struct CrawlPattern {
  const char* name;
  float offsets[4];
  float swing;
};

// CyberCrawlerMPY phase table in its original FR, BR, BL, FL order.
constexpr CrawlPattern CRAWL_PATTERNS[]={
  {"single",{0.0f,0.25f,0.5f,0.75f},0.25f},
  {"walk",  {0.0f,0.25f,0.5f,0.75f},0.25f},
  {"ripple",{0.0f,0.75f,0.5f,0.25f},0.25f},
  {"trot",  {0.0f,0.5f, 0.0f,0.5f },0.50f},
};
inline const CrawlPattern* findCrawlPattern(const char* name) {
  for (const auto& pattern:CRAWL_PATTERNS) if(strcmp(name,pattern.name)==0)return &pattern;
  return nullptr;
}

constexpr int CRAWL_YAW_CENTER[4]={LEG_CENTER_DEG,LEG_CENTER_DEG+12,LEG_CENTER_DEG,LEG_CENTER_DEG};
constexpr int CRAWL_LIFT_DIRECTION[4]={-1,1,-1,1};
constexpr int crawlStanceAngle(int channel) {
  return channel<4?CRAWL_YAW_CENTER[channel]:
    LEG_CENTER_DEG+(CRAWL_LIFT_BASE_DEG-LEG_CENTER_DEG)*CRAWL_LIFT_DIRECTION[channel-4];
}

struct CrawlGait {
  explicit CrawlGait(const CrawlPattern& selected=CRAWL_PATTERNS[0]) : pattern(&selected) {}

  const CrawlPattern* pattern;
  float phase=0.0f;
  float forward=0.0f,turn=0.0f;
  bool reverseSwing=false;

  static float normalizedInput(int command) {
    constexpr float deadzone=150.0f/2048.0f;
    const float axis=float(command)/40.0f;
    const float magnitude=constrain((fabsf(axis)-deadzone)/(1.0f-deadzone),0.0f,1.0f);
    return copysignf(magnitude,axis);
  }

  // CyberCrawlerMPY's stance and swing trajectories, with TRAX joint trims.
  // https://github.com/Teraen/CyberCrawlerMPY/tree/main/CyberCrawler
  void pose(uint32_t elapsedMs,int throttle,int steer,int (&angles)[8],int straightTrim=0) {
    constexpr float cycleSeconds=0.8f;
    const float stanceFraction=1.0f-pattern->swing;
    constexpr float yawHalfTravel=50.0f;
    constexpr float pi=3.14159265f;
    const float dt=float(elapsedMs)/1000.0f;
    forward+=constrain(normalizedInput(throttle)-forward,-3.0f*dt,3.0f*dt);
    turn+=constrain(-normalizedInput(steer)-turn,-4.0f*dt,4.0f*dt);
    phase+=(dt/cycleSeconds)*sqrtf(forward*forward+turn*turn);
    const bool reversingSwing=turn<-0.01f;
    // Keep the front-right leg's phase continuous when its offset changes.
    if (reversingSwing!=reverseSwing) {
      const float shift=pattern->offsets[0]-pattern->offsets[3];
      phase+=reversingSwing?shift:-shift;
    }
    reverseSwing=reversingSwing;
    phase-=floorf(phase);

    // TRAX channels: BL, FL, FR, BR. The upstream gait orders them FR, BR, BL, FL.
    constexpr int liftTravel[4]={CRAWL_LIFT_TRAVEL_DEG,CRAWL_HIGH_LIFT_TRAVEL_DEG,
                                 CRAWL_LIFT_TRAVEL_DEG,CRAWL_HIGH_LIFT_TRAVEL_DEG};
    for (int leg=0;leg<4;leg++) {
      const int upstreamIndex=(leg+2)%4;
      float legPhase=phase+pattern->offsets[reverseSwing?3-upstreamIndex:upstreamIndex];
      if (legPhase>=1.0f) legPhase-=1.0f;
      const bool swinging=legPhase>=stanceFraction;
      const float step=swinging?(legPhase-stanceFraction)/pattern->swing:
                                legPhase/stanceFraction;
      const bool left=leg<2;
      float stride=constrain(forward+(left?-turn:turn),-1.0f,1.0f);
      if(throttle!=0&&steer==0&&straightTrim!=0&&left==(straightTrim>0)){
        stride*=1.0f-fabsf(float(straightTrim))/100.0f;
      }
      const float trajectory=yawHalfTravel*cosf(pi*sqrtf(step))*(swinging?-1.0f:1.0f);
      const float liftOffset=swinging?liftTravel[leg]*sinf(pi*step):0.0f;
      const int yaw=CRAWL_YAW_CENTER[leg]+int(roundf(trajectory*stride*(left?-1.0f:1.0f)));
      const int lift=LEG_CENTER_DEG+int(roundf((CRAWL_LIFT_BASE_DEG+liftOffset-LEG_CENTER_DEG)*CRAWL_LIFT_DIRECTION[leg]));
      angles[leg]=constrain(yaw,LEG_ROTATION_MIN_DEG,LEG_ROTATION_MAX_DEG);
      angles[leg+4]=constrain(lift,LEG_LIFT_MIN_DEG,LEG_LIFT_MAX_DEG);
    }
  }
};
