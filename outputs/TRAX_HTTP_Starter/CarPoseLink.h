#pragma once
#include <esp_http_server.h>
#include <lwip/sockets.h>

constexpr uint16_t CAR_POSE_HTTP_PORT=82;
httpd_handle_t carPoseServer=nullptr;

esp_err_t serveCarPoseLink(httpd_req_t* request) {
  if (request->method==HTTP_GET) {
    char origin[80],host[64],controller[80];
    if (httpd_req_get_hdr_value_str(request,"Origin",origin,sizeof(origin))!=ESP_OK ||
        httpd_req_get_hdr_value_str(request,"Host",host,sizeof(host))!=ESP_OK) return ESP_FAIL;
    if (char* port=strchr(host,':')) *port='\0';
    snprintf(controller,sizeof(controller),"http://%s",host);
    if (strcmp(origin,controller)!=0) return ESP_FAIL;
    const int noDelay=1;
    setsockopt(httpd_req_to_sockfd(request),IPPROTO_TCP,TCP_NODELAY,&noDelay,sizeof(noDelay));
    return ESP_OK;
  }

  httpd_ws_frame_t frame{};
  uint8_t token[17];
  if (httpd_ws_recv_frame(request,&frame,0)!=ESP_OK || frame.type!=HTTPD_WS_TYPE_TEXT ||
      !frame.final || frame.len==0 || frame.len>=sizeof(token)) return ESP_FAIL;
  frame.payload=token;
  if (httpd_ws_recv_frame(request,&frame,sizeof(token)-1)!=ESP_OK ||
      memchr(token,'\0',frame.len)) return ESP_FAIL;
  token[frame.len]='\0';
  const char* state=keepCarPoseAlive(reinterpret_cast<const char*>(token));
  if (!state) return ESP_FAIL;

  uint8_t reply[7];
  httpd_ws_frame_t response{};
  response.type=HTTPD_WS_TYPE_TEXT;
  response.final=true;
  response.payload=reply;
  response.len=strlen(state);
  memcpy(reply,state,response.len);
  return httpd_ws_send_frame(request,&response);
}

void startCarPoseLink() {
  httpd_config_t config=HTTPD_DEFAULT_CONFIG();
  config.server_port=CAR_POSE_HTTP_PORT;
  config.ctrl_port=32769;
  config.max_open_sockets=2;
  config.max_uri_handlers=1;
  config.task_priority=2;
  config.recv_wait_timeout=1;
  config.send_wait_timeout=1;
  if (httpd_start(&carPoseServer,&config)!=ESP_OK) return;
  httpd_uri_t handler{};
  handler.uri="/car-pose";
  handler.method=HTTP_GET;
  handler.handler=serveCarPoseLink;
  handler.is_websocket=true;
  if (httpd_register_uri_handler(carPoseServer,&handler)!=ESP_OK) {
    httpd_stop(carPoseServer);
    carPoseServer=nullptr;
  }
}

void stopCarPoseLink() {
  if (carPoseServer) {
    httpd_stop(carPoseServer);
    carPoseServer=nullptr;
  }
}
