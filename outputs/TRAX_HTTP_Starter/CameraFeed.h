#pragma once
#include <atomic>
#include <esp_camera.h>
#include <esp_http_server.h>
#include <esp_timer.h>
#include <img_converters.h>

// Arduino ESP32 3.3.3 assigns camera SCCB to I2C1. Wire uses I2C0 on GPIO 13/14.
constexpr uint16_t CAMERA_HTTP_PORT=81;
constexpr uint32_t CAMERA_STREAM_PERIOD_MS=90;
constexpr uint32_t CAMERA_STREAM_BURST_MS=500;
constexpr size_t CAMERA_STREAM_MAX_JPEG=128*1024;
httpd_handle_t cameraServer=nullptr;
std::atomic<bool> cameraAccepting{false};
esp_err_t cameraInitResult=ESP_ERR_INVALID_STATE;
esp_err_t cameraServerResult=ESP_ERR_INVALID_STATE;
bool cameraVerticalFlipApplied=false;
bool cameraHorizontalFlipApplied=false;

void initCamera() {
  camera_config_t config{};
  // AI Thinker ESP32-CAM, with GPIO4 left untouched for the flash LED.
  config.pin_pwdn=32;
  config.pin_reset=-1;
  config.pin_xclk=0;
  config.pin_sccb_sda=26;
  config.pin_sccb_scl=27;
  config.pin_d7=35;
  config.pin_d6=34;
  config.pin_d5=39;
  config.pin_d4=36;
  config.pin_d3=21;
  config.pin_d2=19;
  config.pin_d1=18;
  config.pin_d0=5;
  config.pin_vsync=25;
  config.pin_href=23;
  config.pin_pclk=22;
  config.xclk_freq_hz=20000000;
  config.ledc_timer=LEDC_TIMER_0;
  config.ledc_channel=LEDC_CHANNEL_0;
  config.pixel_format=PIXFORMAT_JPEG;
  config.frame_size=FRAMESIZE_QVGA;
  config.jpeg_quality=14;
  config.fb_count=1;
  config.fb_location=psramFound()?CAMERA_FB_IN_PSRAM:CAMERA_FB_IN_DRAM;
  config.grab_mode=CAMERA_GRAB_WHEN_EMPTY;
  cameraInitResult=esp_camera_init(&config);
  if (cameraInitResult==ESP_ERR_NOT_FOUND || cameraInitResult==ESP_ERR_NOT_SUPPORTED) {
    config.xclk_freq_hz=10000000;
    cameraInitResult=esp_camera_init(&config);
  }
  if (cameraInitResult==ESP_ERR_NOT_SUPPORTED) {
    // Some supported sensors can capture RGB565 but have no native JPEG mode.
    config.pixel_format=PIXFORMAT_RGB565;
    if (config.fb_location==CAMERA_FB_IN_DRAM) config.frame_size=FRAMESIZE_QQVGA;
    cameraInitResult=esp_camera_init(&config);
  }
  if (cameraInitResult==ESP_ERR_NO_MEM && config.fb_location==CAMERA_FB_IN_PSRAM) {
    config.fb_location=CAMERA_FB_IN_DRAM;
    if (config.pixel_format!=PIXFORMAT_JPEG) config.frame_size=FRAMESIZE_QQVGA;
    cameraInitResult=esp_camera_init(&config);
  }
  if (cameraInitResult!=ESP_OK) {
    Serial.printf("Camera init failed: 0x%x\n",unsigned(cameraInitResult));
    return;
  }
  // Correct the orientation at capture so the preview and marker detector agree.
  sensor_t* sensor=esp_camera_sensor_get();
  cameraVerticalFlipApplied=sensor&&sensor->set_vflip&&sensor->set_vflip(sensor,!sensor->status.vflip)==0;
  if (!cameraVerticalFlipApplied) Serial.println("Camera vertical flip failed");
  cameraHorizontalFlipApplied=sensor&&sensor->set_hmirror&&sensor->set_hmirror(sensor,!sensor->status.hmirror)==0;
  if (!cameraHorizontalFlipApplied) Serial.println("Camera horizontal flip failed");
}

esp_err_t sendCameraJpeg(httpd_req_t* request,bool stream,uint32_t& lastFrameAt) {
  lastFrameAt=millis();
  camera_fb_t* frame=esp_camera_fb_get();
  if (frame) {
    // A single-buffer camera can have one old frame waiting after the preview was idle.
    const int64_t captured=int64_t(frame->timestamp.tv_sec)*1000000+frame->timestamp.tv_usec;
    if (captured>0 && esp_timer_get_time()-captured>250000) {
      esp_camera_fb_return(frame);
      frame=esp_camera_fb_get();
    }
  }
  if (!frame) {
    if (stream) return ESP_FAIL;
    httpd_resp_set_status(request,"503 Service Unavailable");
    return httpd_resp_sendstr(request,"Camera frame unavailable");
  }
  uint8_t* converted=nullptr;
  const uint8_t* jpeg=frame->buf;
  size_t length=frame->len;
  if (frame->format!=PIXFORMAT_JPEG) {
    const bool ok=frame2jpg(frame,75,&converted,&length);
    esp_camera_fb_return(frame);
    frame=nullptr;
    jpeg=ok?converted:nullptr;
  }
  esp_err_t result=ESP_FAIL;
  if (jpeg && length>=4 && length<=CAMERA_STREAM_MAX_JPEG) {
    const char* bytes=reinterpret_cast<const char*>(jpeg);
    if (stream) {
      // Each JPEG is prefixed with its four-byte, big-endian byte length.
      const uint8_t lengthBytes[]={0,uint8_t(length>>16),uint8_t(length>>8),uint8_t(length)};
      result=httpd_resp_send_chunk(request,reinterpret_cast<const char*>(lengthBytes),sizeof(lengthBytes));
      if (result==ESP_OK) result=httpd_resp_send_chunk(request,bytes,length);
    } else {
      result=httpd_resp_send(request,bytes,length);
    }
  } else if (!stream) {
    result=httpd_resp_send_err(request,HTTPD_500_INTERNAL_SERVER_ERROR,"JPEG frame invalid");
  }
  if (frame) esp_camera_fb_return(frame);
  free(converted);
  return result;
}

esp_err_t serveCamera(httpd_req_t* request) {
  char controller[80];
  if (httpd_req_get_hdr_value_len(request,"Origin")) {
    char origin[80],host[64];
    if (httpd_req_get_hdr_value_str(request,"Origin",origin,sizeof(origin))!=ESP_OK ||
        httpd_req_get_hdr_value_str(request,"Host",host,sizeof(host))!=ESP_OK) {
      return httpd_resp_send_err(request,HTTPD_400_BAD_REQUEST,"Invalid camera origin");
    }
    char* port=strrchr(host,':');
    if (port) *port='\0';
    snprintf(controller,sizeof(controller),"http://%s",host);
    if (strcmp(controller,origin)!=0) {
      return httpd_resp_send_err(request,HTTPD_403_FORBIDDEN,"Open the camera from the TRAX controller");
    }
    httpd_resp_set_hdr(request,"Access-Control-Allow-Origin",controller);
    httpd_resp_set_hdr(request,"Vary","Origin");
  }
  httpd_resp_set_hdr(request,"Cache-Control","no-store");
  if (!cameraAccepting.load()) {
    httpd_resp_set_status(request,"503 Service Unavailable");
    return httpd_resp_sendstr(request,"Camera paused");
  }
  static uint32_t lastFrameAt=0;
  const bool stream=strcmp(request->uri,"/stream")==0;
  if (stream) {
    httpd_resp_set_type(request,"application/octet-stream");
    const uint32_t started=millis();
    // Let another viewer or snapshot request run between bursts on the camera server.
    do {
      const uint32_t elapsed=millis()-lastFrameAt;
      if (elapsed<CAMERA_STREAM_PERIOD_MS) vTaskDelay(pdMS_TO_TICKS(CAMERA_STREAM_PERIOD_MS-elapsed));
      if (!cameraAccepting.load()) break;
      if (sendCameraJpeg(request,true,lastFrameAt)!=ESP_OK) return ESP_FAIL;
    } while (millis()-started<CAMERA_STREAM_BURST_MS);
    return httpd_resp_send_chunk(request,nullptr,0);
  }
  const uint32_t now=millis();
  if (uint32_t(now-lastFrameAt)<120) {
    httpd_resp_set_status(request,"429 Too Many Requests");
    return httpd_resp_sendstr(request,"Camera rate limit");
  }
  httpd_resp_set_type(request,"image/jpeg");
  return sendCameraJpeg(request,false,lastFrameAt);
}

void resumeCameraFeed() {
  if (cameraInitResult!=ESP_OK) return;
  if (!cameraServer) {
    httpd_config_t config=HTTPD_DEFAULT_CONFIG();
    config.server_port=CAMERA_HTTP_PORT;
    config.max_open_sockets=2;
    config.max_uri_handlers=2;
    config.task_priority=1;
    config.lru_purge_enable=true;
    config.recv_wait_timeout=1;
    config.send_wait_timeout=1;
    cameraServerResult=httpd_start(&cameraServer,&config);
    if (cameraServerResult!=ESP_OK) {
      Serial.printf("Camera server start failed: 0x%x\n",unsigned(cameraServerResult));
      return;
    }
    httpd_uri_t frame{};
    frame.uri="/frame.jpg";
    frame.method=HTTP_GET;
    frame.handler=serveCamera;
    cameraServerResult=httpd_register_uri_handler(cameraServer,&frame);
    if (cameraServerResult==ESP_OK) {
      frame.uri="/stream";
      cameraServerResult=httpd_register_uri_handler(cameraServer,&frame);
    }
    if (cameraServerResult!=ESP_OK) {
      httpd_stop(cameraServer);
      cameraServer=nullptr;
      return;
    }
  }
  cameraAccepting.store(true);
}

void pauseCameraFeed() { cameraAccepting.store(false); }
bool cameraFeedReady() { return cameraAccepting.load(); }
