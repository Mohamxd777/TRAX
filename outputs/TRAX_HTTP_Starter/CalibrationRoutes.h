#pragma once
const char* requestStopReason() {
  String source=server.arg("source");
  if(source=="calibration-cancel")return "calibration_cancel";
  if(source=="calibration-hidden")return "calibration_page_hidden";
  if(source=="calibration-pagehide")return "calibration_page_unloaded";
  if(source=="calibration-request-error")return "calibration_request_error";
  if(source=="controller-stop")return "controller_stop";
  if(source=="controller-blur")return "controller_blur";
  if(source=="controller-hidden")return "controller_page_hidden";
  if(source=="controller-pagehide")return "controller_page_unloaded";
  return "http_stop";
}
// All state and PCA transactions are serialized with the motor safety task.
String calibrationJSON() {
  String json="{\"session\":\""+calibrationLease+"\",\"mask\":"+String(calibrationMask)+",\"neutral\":[";
  for(int i=0;i<4;i++){if(i)json+=",";json+=String(trialNeutral[i]);}
  json+="],\"direction\":[";
  for(int i=0;i<4;i++){if(i)json+=",";json+=String(trialDirection[i]);}
  json+="],\"carForward\":[";
  for(int i=0;i<4;i++){if(i)json+=",";json+=String(carPulses.forward[i]);}
  json+="],\"carBackward\":[";
  for(int i=0;i<4;i++){if(i)json+=",";json+=String(carPulses.backward[i]);}
  return json+"]}";
}
bool calibrationAuthorized() {
  safetyTick();
  return calibrationLease.length() && server.arg("session")==calibrationLease &&
    !armed && pcaReady && !updating && WiFi.status()==WL_CONNECTED;
}
constexpr int CRAWL_LIFT_CHECK_US[LEG_POSITION_STEPS]={
  legAnglePulseUs(CRAWL_LIFT_BASE_DEG),
  legAnglePulseUs(CRAWL_LIFT_BASE_DEG+CRAWL_HIGH_LIFT_TRAVEL_DEG),
  legAnglePulseUs(CRAWL_LIFT_BASE_DEG)
};
void setupCalibrationRoutes() {
  server.on("/api/cal/diagnostics",HTTP_GET,[]{
    String json;
    {MotorLock lock;
      safetyTick();
      int currentOn=-1,currentOff=-1;
      int liveMode1=pcaReady?readPCAByte(0):-1,liveMode2=pcaReady?readPCAByte(1):-1;
      if(pcaReady&&calAudit.channel>=0){currentOn=readPCAWord(0x06+4*calAudit.channel);currentOff=readPCAWord(0x08+4*calAudit.channel);}
      bool allLegsOff=calAudit.allLegs && !calibrationPulse && currentOff==4096;
      for(int channel=1;allLegsOff && channel<8;channel++) {
        allLegsOff=readPCAWord(0x08+4*channel)==4096;
      }
      bool carWheelsOff=calAudit.carDriveTest&&!calibrationPulse&&pcaReady;
      for(int wheel=0;carWheelsOff&&wheel<4;wheel++) {
        carWheelsOff=readPCAWord(0x08+4*WHEEL_CH[wheel])==4096;
      }
      uint32_t duration=calibrationPulse?uint32_t(millis()-calibrationPulseAt):calAudit.elapsedMs;
      uint32_t sessionAge=uint32_t(millis()-calibrationStarted);
      json=String("{\"sessionActive\":")+String(calibrationLease.length()?"true":"false")+
        ",\"sessionAgeMs\":"+String(sessionAge)+",\"channel\":"+String(calAudit.channel)+",\"pulseUs\":"+String(calAudit.pulseUs)+
        ",\"allLegs\":"+String(calAudit.allLegs?"true":"false")+",\"allLegsOff\":"+String(allLegsOff?"true":"false")+
        ",\"carWheelsOff\":"+String(carWheelsOff?"true":"false")+
        ",\"expectedOffTicks\":"+String(calAudit.expectedOffTicks)+",\"startOn\":"+String(calAudit.startOn)+
        ",\"startOff\":"+String(calAudit.startOff)+",\"mode1\":"+String(calAudit.mode1)+
        ",\"secondPulseUs\":"+String(calAudit.secondPulseUs)+",\"secondExpectedOff\":"+String(calAudit.secondExpectedOff)+
        ",\"secondReadbackOff\":"+String(calAudit.secondReadbackOff)+
        ",\"sweepMinReachedUs\":"+String(calAudit.sweepMinReachedUs)+",\"sweepMaxReachedUs\":"+String(calAudit.sweepMaxReachedUs)+
        ",\"sweepComplete\":"+String(calAudit.sweepComplete?"true":"false")+
        ",\"sweepTravelMs\":"+String(calAudit.sweepTravelMs)+
        ",\"wrapSteps\":"+String(calAudit.wrapSteps)+",\"wrapPulseUs\":"+String(calAudit.wrapPulseUs)+
        ",\"mode2\":"+String(calAudit.mode2)+",\"prescale\":"+String(calAudit.prescale)+
        ",\"active\":"+String(calibrationPulse?"true":"false")+",\"elapsedMs\":"+String(duration)+
        ",\"endedBy\":\""+String(calAudit.endedBy)+"\",\"currentOn\":"+String(currentOn)+
        ",\"currentOff\":"+String(currentOff)+",\"liveMode1\":"+String(liveMode1)+",\"liveMode2\":"+String(liveMode2)+"}";
    }
    server.sendHeader("Cache-Control","no-store");server.send(200,"application/json",json);
  });
  server.on("/calibrate",HTTP_GET,[]{server.sendHeader("Cache-Control","no-store");server.send_P(200,"text/html; charset=utf-8",CAL_PAGE);});
  server.on("/api/cal/start",HTTP_POST,[]{
    if(server.arg("raised")!="yes"){error(400,"Support chassis with all wheels clear first");return;}
    int code=0;String json;
    {MotorLock lock;
      if(armed || calibrationLease.length())code=409;
      else if(!pcaReady||updating||WiFi.status()!=WL_CONNECTED)code=503;
      else {
        disarm();
        if(!pcaReady)code=503;
        else {
          calibrationLease=String(esp_random(),HEX)+String(esp_random(),HEX);
          calibrationStarted=calibrationTouched=millis();calibrationSequence=0;calibrationMask=0;
          for(int i=0;i<4;i++){
            trialNeutral[i]=wheelNeutral[i];trialDirection[i]=wheelDirection[i];neutralTested[i]=forwardTested[i]=0;
            trialLow[i]=trialHigh[i]=0;
            for(auto &bits:rawPulsesTested[i])bits=0;
          }
          json=calibrationJSON();
        }
      }
    }
    if(code){error(code,"Disarm first, close other calibration sessions, or check PCA");return;}
    server.send(200,"application/json",json);
  });
  server.on("/api/cal/car-drive",HTTP_POST,[]{
    CarPulseSettings candidate{};
    int seq;
    const String command=server.arg("command");
    const bool save=command=="save";
    if(!integerArg("seq",seq,1,9999999)||
       (!save&&command!="forward"&&command!="backward"&&command!="left"&&command!="right")){
      error(400,"Invalid Car calibration command");return;
    }
    for(int wheel=0;wheel<4;wheel++){
      char forwardKey[]={'f',char('0'+wheel),0};
      char backwardKey[]={'b',char('0'+wheel),0};
      int forward,backward;
      if(!integerArg(forwardKey,forward,0,WHEEL_SIGNAL_HIGH_US)||!validCarPulse(forward)||
         !integerArg(backwardKey,backward,0,WHEEL_SIGNAL_HIGH_US)||!validCarPulse(backward)){
        error(400,"Use 0 for off or enter a pulse from 544 to 2400 us");return;
      }
      candidate.forward[wheel]=forward;
      candidate.backward[wheel]=backward;
    }
    int code=0;
    {
      MotorLock lock;
      if(!calibrationAuthorized())code=403;
      else if(calibrationPulse||uint32_t(seq)<=calibrationSequence)code=409;
      else {
        calibrationSequence=seq;
        calibrationTouched=millis();
        if(save){
          if(wheelStorage.putBytes("car-pulses",&candidate,sizeof(candidate))!=sizeof(candidate))code=507;
          else carPulses=candidate;
        } else {
          const int prescale=readPCAByte(0xFE);
          if(prescale<110||prescale>135||!allOff())code=503;
          const int left=(command=="forward"||command=="right")?1:-1;
          const int right=(command=="forward"||command=="left")?1:-1;
          for(int wheel=0;code==0&&wheel<4;wheel++){
            const int us=carPulseFor(candidate,wheel,WHEEL_ON_LEFT[wheel]?left:right);
            if(us==0)continue;
            const int ticks=(us*25+(prescale+1)/2)/(prescale+1);
            const int channel=WHEEL_CH[wheel];
            if(pwm.setPWM(channel,0,ticks)!=0||readPCAWord(0x08+4*channel)!=ticks)code=503;
          }
          if(code){
            disarmBecause("cal_car_output_failed");pcaReady=false;
          } else {
            recordCalStart(-1,0,0);
            calAudit.carDriveTest=true;
            calibrationPulseAt=millis();
            calibrationPulseLimitMs=CAL_PULSE_MS;
            calibrationPulse=true;
          }
        }
      }
    }
    if(code){error(code,code==507?"Car pulse storage failed":"Car calibration expired, test running or PCA unavailable");return;}
    if(save)server.send(200,"application/json","{\"saved\":true}");
    else server.send(200,"application/json",String("{\"pulseMs\":")+String(CAL_PULSE_MS)+"}");
  });
  server.on("/api/cal/leg",HTTP_POST,[]{
    int channel=0,sequence;
    const String mode=server.arg("mode");
    const bool jog=mode=="jog";
    const bool rangeTest=mode=="range";
    const bool allLegs=mode=="center-all";
    const bool servoWriteTest=mode=="servo-write";
    const bool crawlLiftTest=mode=="crawl-lift";
    const int* positionTest=servoWriteTest?LEG_SERVO_WRITE_US:crawlLiftTest?CRAWL_LIFT_CHECK_US:nullptr;
    if((!jog&&!rangeTest&&!allLegs&&!positionTest&&mode!="center") || server.arg("clear")!="yes" ||
       (!allLegs && !integerArg("channel",channel,0,7)) || !integerArg("seq",sequence,1,9999999)) {
      error(400,"Confirm the selected joints can move freely");
      return;
    }
    if(servoWriteTest && (channel!=7 || server.arg("hornDetached")!="yes")) {
      error(400,"Remove the CH7 horn and confirm the shaft can turn freely");
      return;
    }
    if(crawlLiftTest&&channel!=5&&channel!=7){error(400,"Select CH5 or CH7 for the crawl lift check");return;}
    const int lastChannel=allLegs?7:channel;
    const int lowDeg=crawlLiftTest?CRAWL_LIFT_BASE_DEG:channel<4?LEG_ROTATION_MIN_DEG:LEG_LIFT_MIN_DEG;
    const int highDeg=crawlLiftTest?CRAWL_LIFT_BASE_DEG+CRAWL_HIGH_LIFT_TRAVEL_DEG:
      channel<4?LEG_ROTATION_MAX_DEG:LEG_LIFT_MAX_DEG;
    const uint32_t duration=positionTest?LEG_POSITION_STEPS*LEG_POSITION_STEP_MS:
      rangeTest?LEG_SWEEP_LIMIT_MS:(jog?2*LEG_JOG_STEP_MS:CAL_PULSE_MS);
    int result=200;
    const char* message="";
    {
      MotorLock lock;
      if(!calibrationAuthorized() || uint32_t(millis()-calibrationStarted)>=900000-duration-100) {
        result=403;
        message="Start a new calibration session";
      } else if(calibrationPulse || uint32_t(sequence)<=calibrationSequence) {
        result=409;
        message="Wait for the current test to finish";
      } else {
        calibrationSequence=sequence;
        calibrationTouched=millis();
        const int prescale=readPCAByte(0xFE);
        const int pulseUs=positionTest?positionTest[0]:jog?LEG_CENTER_US-LEG_JOG_OFFSET_US:LEG_CENTER_US;
        if(prescale<110 || prescale>135 || !allOff()) {
          disarmBecause("cal_pca_setup_failed");
          result=503;
          message="Could not verify PCA9685 setup";
        } else {
          const int ticks=(pulseUs*25+(prescale+1)/2)/(prescale+1);
          bool written=true;
          for(int ch=channel;ch<=lastChannel;ch++) {
            if(pwm.setPWM(ch,0,ticks)!=0){written=false;break;}
          }
          if(!written) {
            disarmBecause("cal_pca_write_failed");
            result=503;
            message="Could not write the leg servo output";
          } else {
            calibrationPulseAt=millis();
            calibrationPulseLimitMs=duration;
            calibrationPulse=true;
            legJogPending=jog;
            legPositionTest=positionTest;
            legPositionStep=positionTest?1:0;
            recordCalStart(channel,pulseUs,ticks,allLegs);
            bool verified=calAudit.startOn==0 && calAudit.startOff==ticks && calAudit.prescale==prescale &&
                          calAudit.mode1>=0 && !(calAudit.mode1&0x10);
            for(int ch=channel+1;verified && ch<=lastChannel;ch++) {
              verified=readPCAWord(0x06+4*ch)==0 && readPCAWord(0x08+4*ch)==ticks;
            }
            if(!verified) {
              disarmBecause("cal_pca_readback_failed");
              result=503;
              message="Leg pulse readback failed";
            } else if(rangeTest) {
              calAudit.sweepLowUs=legAnglePulseUs(lowDeg);
              calAudit.sweepHighUs=legAnglePulseUs(highDeg);
              calAudit.sweepPulseUs=pulseUs;
              calAudit.sweepMinReachedUs=pulseUs;
              calAudit.sweepMaxReachedUs=pulseUs;
              legSweepPhaseAt=legSweepStepAt=millis();
              legSweepPhase=LegSweepPhase::firstEnd;
            }
          }
        }
      }
    }
    if(result!=200) {error(result,message);return;}
    server.send(200,"application/json",String("{\"channel\":")+String(channel)+
      ",\"pulseMs\":"+String(duration)+",\"lowDeg\":"+String(lowDeg)+",\"highDeg\":"+String(highDeg)+"}");
  });
  server.on("/api/cal/test",HTTP_POST,[]{
    int wheel,neutral=0,direction=0,seq,strength=40,rawPulse=0;
    String mode=server.arg("mode");
    const bool raw=mode=="pulse";
    const bool held=server.arg("hold")=="yes";
    const bool fullSignal=server.hasArg("strength")&&server.arg("strength")=="full";
    const bool diagnostic=server.arg("diagnostic")=="yes";
    const bool wrap=mode=="wrap";
    if(!integerArg("wheel",wheel,0,3)||!integerArg("seq",seq,1,9999999)){
      error(400,"Invalid calibration test");return;
    }
    if(raw){
      if(held || diagnostic || !integerArg("pulse",rawPulse,WHEEL_SIGNAL_LOW_US,WHEEL_SIGNAL_HIGH_US)){
        error(400,"Choose a pulse from 544 to 2400 us");return;
      }
    }else if(!integerArg("neutral",neutral,WHEEL_NEUTRAL_MIN_US,WHEEL_NEUTRAL_MAX_US)||
       !integerArg("dir",direction,-1,1)||direction==0||
       (mode!="forward"&&mode!="neutral"&&!wrap) || (wrap&&held)){error(400,"Invalid calibration test");return;}
    if(server.hasArg("strength") && !fullSignal && (!integerArg("strength",strength,40,100)||
       (strength!=40&&strength!=100))){error(400,"Choose 40 us, 100 us, or full signal");return;}
    if(diagnostic && (held || mode!="forward" || !fullSignal || direction!=1)){
      error(400,"The 8-second check uses the higher full signal");return;
    }
    const uint32_t pulseMs=raw?3000:diagnostic||wrap?WHEEL_DIAGNOSTIC_MS:held?WHEEL_TEST_KEEPALIVE_MS:CAL_PULSE_MS;
    int code=0,sentUs=0;
    {MotorLock lock;
      if(!calibrationAuthorized())code=403;
      else if(uint32_t(millis()-calibrationStarted)>=900000-pulseMs-100){disarmBecause("session_max_timeout");code=403;}
      else if(calibrationPulse && (raw || calAudit.rawWheelPulse || calAudit.channel<8 || calibrationWheelHeld || calibrationWheelWrap))code=409;
      else if(uint32_t(seq)<=calibrationSequence)code=409;
      else {
        calibrationSequence=seq;calibrationTouched=millis();
        // Never energize another channel alongside the selected wheel.
        if(!allOff()){pcaReady=false;disarmBecause("cal_pca_off_failed");code=503;}
        else {
          // The full-signal endpoints reproduce Arduino Servo.write(0) and write(180).
          const int endpointUs=direction>0?WHEEL_SIGNAL_HIGH_US:WHEEL_SIGNAL_LOW_US;
          const int forwardUs=fullSignal?endpointUs:neutral+direction*strength;
          const int us=raw?rawPulse:wrap?wheelWrapPulseUs(0):mode=="forward"?forwardUs:neutral;
          float hz=25000000.0f/(4096.0f*(pwm.readPrescale()+1));
          uint16_t ticks=uint16_t(us*hz*4096.0f/1000000.0f+0.5f);
          if(pwm.setPWM(WHEEL_CH[wheel],0,ticks)!=0){disarmBecause("cal_pca_write_failed");pcaReady=false;code=503;}
          else {
            sentUs=us;
            calibrationPulse=true;calibrationWheelHeld=held;
            calibrationWheelWrap=wrap;wheelWrapStep=0;
            calibrationPulseAt=calibrationTouched=millis();
            calibrationPulseLimitMs=pulseMs;
            recordCalStart(WHEEL_CH[wheel],us,ticks);
            calAudit.rawWheelPulse=raw;
            if(raw||wrap){
              if(calAudit.startOn!=0||calAudit.startOff!=ticks||calAudit.prescale<110||calAudit.prescale>135){
                disarmBecause("cal_pca_readback_failed");code=503;
              } else if(wrap) {
                calAudit.wrapSteps=1;calAudit.wrapPulseUs=us;
              }
            } else {
              calibrationMask&=~(1<<wheel);
              if(mode=="neutral")neutralTested[wheel]=neutral;
              else {forwardTested[wheel]=neutral;forwardDirection[wheel]=direction;}
            }
          }
        }
      }
    }
    if(code){error(code,"Calibration expired, stale test or PCA write failed");return;}
    server.send(200,"application/json",String("{\"ok\":true,\"pulseMs\":")+String(pulseMs)+
      ",\"channel\":"+String(WHEEL_CH[wheel])+",\"pulseUs\":"+String(sentUs)+"}");
  });
  server.on("/api/cal/hold",HTTP_POST,[]{
    int seq;
    const String action=server.arg("action");
    const bool keep=action=="keep";
    if((!keep && action!="release") || !integerArg("seq",seq,1,9999999)){
      error(400,"Invalid held-test command");return;
    }
    int code=0;
    {MotorLock lock;
      if(!calibrationAuthorized())code=403;
      else if(uint32_t(seq)<=calibrationSequence || (keep && !calibrationWheelHeld))code=409;
      else {
        calibrationSequence=seq;
        calibrationTouched=millis();
        if(!keep && calibrationWheelHeld){
          if(allOff()){
            recordCalEnd("hold_released");
            calibrationPulse=calibrationWheelHeld=false;
          } else {
            disarmBecause("cal_pca_off_failed");
            pcaReady=false;code=503;
          }
        }
      }
    }
    if(code){error(code,"Held test ended or calibration is unavailable");return;}
    server.send(200,"application/json","{\"ok\":true}");
  });
  server.on("/api/cal/save",HTTP_POST,[]{
    int wheel,neutral,direction,forwardPulse=0,reversePulse=0;int code=0;String json;
    const bool raw=server.hasArg("forwardPulse")||server.hasArg("reversePulse");
    if(!integerArg("wheel",wheel,0,3)||!integerArg("neutral",neutral,WHEEL_NEUTRAL_MIN_US,WHEEL_NEUTRAL_MAX_US)||
       !integerArg("dir",direction,-1,1)||direction==0||server.arg("stopped")!="yes"||
       server.arg("forward")!="yes"){error(400,"Confirm measured stop and forward direction");return;}
    if(raw&&(!integerArg("forwardPulse",forwardPulse,WHEEL_PULSE_MIN_US,WHEEL_PULSE_MAX_US)||
             !integerArg("reversePulse",reversePulse,WHEEL_PULSE_MIN_US,WHEEL_PULSE_MAX_US)||
             direction*(forwardPulse-neutral)<=0||direction*(reversePulse-neutral)>=0)){
      error(400,"Forward and backward pulses must be on opposite sides of the still pulse");return;
    }
    {MotorLock lock;
      if(!calibrationAuthorized())code=403;
      else if(calibrationPulse && (raw || calAudit.rawWheelPulse || calAudit.channel<8 || calibrationWheelHeld || calibrationWheelWrap))code=409;
      else if(raw?(!rawPulseTested(wheel,neutral)||!rawPulseTested(wheel,forwardPulse)||!rawPulseTested(wheel,reversePulse)):
                   (neutralTested[wheel]!=neutral||forwardTested[wheel]!=neutral||forwardDirection[wheel]!=direction))code=409;
      else if(!allOff()){pcaReady=false;disarm();code=503;}
      else {
        recordCalEnd("confirmed");calibrationPulse=false;trialNeutral[wheel]=neutral;trialDirection[wheel]=direction;
        trialLow[wheel]=direction>0?reversePulse:forwardPulse;
        trialHigh[wheel]=direction>0?forwardPulse:reversePulse;
        calibrationMask|=1<<wheel;calibrationTouched=millis();json=calibrationJSON();
      }
    }
    if(code){error(code,raw?"Finish all three pulse tests in this session first":"Test both stop and forward at these exact settings first");return;}
    server.send(200,"application/json",json);
  });
  server.on("/api/cal/finish",HTTP_POST,[]{
    int code=0;
    {MotorLock lock;
      if(!calibrationAuthorized())code=403;
      else if(calibrationPulse && (calAudit.rawWheelPulse || calAudit.channel<8 || calibrationWheelHeld || calibrationWheelWrap))code=409;
      else if(calibrationMask!=15)code=409;
      else {
        WheelPulseSettings saved{};saved.base.magic=WHEEL_SETTINGS_MAGIC;
        for(int i=0;i<4;i++){
          saved.base.neutral[i]=trialNeutral[i];saved.base.direction[i]=trialDirection[i];
          saved.low[i]=trialLow[i];saved.high[i]=trialHigh[i];
        }
        disarm();
        if(!pcaReady)code=503;
        else if(wheelStorage.putBytes("settings",&saved,sizeof(saved))!=sizeof(saved))code=507;
        else {
          for(int i=0;i<4;i++){
            wheelNeutral[i]=saved.base.neutral[i];wheelDirection[i]=saved.base.direction[i];
            wheelLow[i]=saved.low[i];wheelHigh[i]=saved.high[i];
          }
          useMeasuredWheelPulses=false;
          wheelsCalibrated=true;
        }
      }
    }
    if(code){error(code,"Save all four wheels first, or calibration storage failed");return;}
    reply();
  });
}
