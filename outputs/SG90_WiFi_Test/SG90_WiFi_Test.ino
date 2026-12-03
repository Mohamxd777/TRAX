#include <Arduino.h>
#include <ArduinoOTA.h>
#include <ESPmDNS.h>
#include <ESP32Servo.h>
#include <WebServer.h>
#include <WiFi.h>
#include "Secrets.h"

// AI Thinker ESP32-CAM with the SD interface unused.
constexpr uint8_t SERVO_PIN = 13;
constexpr uint16_t SERVO_MIN_US = 544;
constexpr uint16_t SERVO_MAX_US = 2400;
constexpr uint32_t TEST_MS = 8000;
constexpr char HOSTNAME[] = "sg90-test";

WebServer server(80);
Servo servo;
SemaphoreHandle_t signalMutex;
bool pwmReady = false;
bool updating = false;
bool servicesRunning = false;
IPAddress serviceIP;
uint16_t activePulseUs = 0;
uint32_t startedAt = 0;
uint32_t stopRevision = 0;

struct SignalLock {
  SignalLock() { xSemaphoreTake(signalMutex, portMAX_DELAY); }
  ~SignalLock() { xSemaphoreGive(signalMutex); }
};

void stopSignal() {
  // Call with signalMutex held.
  activePulseUs = 0;
  ++stopRevision;
  if (servo.attached()) servo.detach();
  pinMode(SERVO_PIN, OUTPUT);
  digitalWrite(SERVO_PIN, LOW);
}

void watchdog(void*) {
  for (;;) {
    {
      SignalLock lock;
      if (activePulseUs &&
          (uint32_t(millis() - startedAt) >= TEST_MS || WiFi.status() != WL_CONNECTED)) {
        stopSignal();
      }
    }
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

const char PAGE[] PROGMEM = R"HTML(
<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>SG90 Wheel Bench Test</title>
  <style>
    * { box-sizing: border-box; }
    body { margin: 0; background: #eef2f5; color: #18262f; font: 17px system-ui, sans-serif; }
    main { max-width: 560px; margin: 8vh auto; padding: 24px; background: white; border-radius: 16px; }
    h1 { margin-top: 0; }
    p { line-height: 1.5; }
    label { display: block; padding: 12px 0; }
    .buttons { display: grid; gap: 10px; }
    button { padding: 12px; border: 0; border-radius: 8px; background: #1b5964; color: white; font: inherit; }
    button:disabled { opacity: .45; }
    #stop { background: #a32e2a; }
    #status { font-variant-numeric: tabular-nums; }
    @media (max-width: 610px) { main { margin: 16px; } }
  </style>
</head>
<body>
  <main>
    <h1>SG90 Wheel Bench Test</h1>
    <p>ESP32Servo on GPIO 13. Each button sends a steady 50 Hz signal for eight seconds.</p>
    <label><input type="checkbox" id="raised"> The wheel is clear of the ground.</label>
    <div class="buttons">
      <button data-pulse="1300" disabled>1300 µs</button>
      <button data-pulse="1700" disabled>1700 µs</button>
      <button data-pulse="2400" disabled>2400 µs · Servo.write(180)</button>
      <button id="stop">STOP</button>
    </div>
    <p id="status" role="status">Connecting…</p>
    <p id="error" role="alert"></p>
  </main>
  <script>
    const raised = document.querySelector('#raised');
    const statusLine = document.querySelector('#status');
    const errorLine = document.querySelector('#error');
    const testButtons = [...document.querySelectorAll('[data-pulse]')];
    let state = null, busy = false, polling = false, revision = 0;

    function render() {
      for (const button of testButtons) {
        button.disabled = busy || !raised.checked || !state?.ready || !!state?.pulseUs;
      }
      statusLine.textContent = !state ? 'Connection unavailable' :
        state.pulseUs ? state.pulseUs + ' µs · ' + (state.remainingMs / 1000).toFixed(1) + ' s left' :
        state.ready ? 'Signal off' : 'PWM unavailable';
    }

    async function request(path, fields) {
      const abort = new AbortController();
      const timer = setTimeout(() => abort.abort(), 2000);
      try {
        const response = await fetch(path, {
          method: fields ? 'POST' : 'GET',
          headers: fields ? {'X-Servo-Bench': '1'} : {},
          body: fields ? new URLSearchParams(fields) : undefined,
          cache: 'no-store',
          signal: abort.signal
        });
        const result = await response.json();
        if (!response.ok) throw Error(result.error || 'Request failed');
        return result;
      } finally {
        clearTimeout(timer);
      }
    }

    async function refresh() {
      if (polling || busy || document.hidden) return;
      polling = true;
      const current = revision;
      try {
        const result = await request('/api/status');
        if (current === revision) state = result;
      } catch {
        if (current === revision) state = null;
      } finally {
        polling = false;
        render();
      }
    }

    async function command(path, fields) {
      const current = ++revision;
      busy = true;
      errorLine.textContent = '';
      render();
      try {
        const result = await request(path, fields);
        if (current === revision) state = result;
      } catch (error) {
        if (current === revision) {
          errorLine.textContent = error.name === 'AbortError' ? 'Response timed out.' : error.message;
          state = null;
        }
      } finally {
        if (current === revision) {
          busy = false;
          render();
        }
      }
    }

    raised.onchange = render;
    for (const button of testButtons) {
      button.onclick = () => command('/api/test', {
        pulseUs: button.dataset.pulse, raised: 'yes', stopRevision: state.stopRevision
      });
    }
    document.querySelector('#stop').onclick = () => command('/api/stop', {});
    window.addEventListener('pagehide', () => {
      if (busy || state?.pulseUs) navigator.sendBeacon('/api/stop');
    });
    setInterval(refresh, 400);
    refresh();
  </script>
</body>
</html>
)HTML";

void sendStatus() {
  uint16_t pulseUs;
  uint32_t remainingMs = 0;
  uint32_t revision;
  bool ready;
  {
    SignalLock lock;
    pulseUs = activePulseUs;
    revision = stopRevision;
    ready = pwmReady && !updating;
    if (pulseUs) {
      const uint32_t elapsed = millis() - startedAt;
      if (elapsed < TEST_MS) remainingMs = TEST_MS - elapsed;
    }
  }
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", String("{\"driver\":\"ESP32Servo\",\"ready\":") + (ready ? "true" : "false") +
    ",\"pulseUs\":" + pulseUs + ",\"remainingMs\":" + remainingMs +
    ",\"stopRevision\":" + revision + "}");
}

void startTest() {
  if (server.header("X-Servo-Bench") != "1" || server.arg("raised") != "yes") {
    server.send(400, "application/json", "{\"error\":\"Confirm the wheel is clear first.\"}");
    return;
  }
  const String requested = server.arg("pulseUs");
  const String expectedRevision = server.arg("stopRevision");
  if (requested != "1300" && requested != "1700" && requested != "2400") {
    server.send(400, "application/json", "{\"error\":\"Select one of the three test pulses.\"}");
    return;
  }

  bool started = false;
  {
    SignalLock lock;
    if (expectedRevision == String(stopRevision) && pwmReady && !updating &&
        WiFi.status() == WL_CONNECTED && !activePulseUs) {
      const uint16_t pulseUs = requested.toInt();
      servo.attach(SERVO_PIN, SERVO_MIN_US, SERVO_MAX_US);
      started = servo.attached();
      if (started) {
        if (pulseUs == SERVO_MAX_US) servo.write(180);
        else servo.writeMicroseconds(pulseUs);
        activePulseUs = pulseUs;
        startedAt = millis();
      } else {
        stopSignal();
      }
    }
  }
  if (started) sendStatus();
  else server.send(409, "application/json", "{\"error\":\"Test unavailable. Check status and try again.\"}");
}

void setup() {
  Serial.begin(115200);
  pinMode(SERVO_PIN, OUTPUT);
  digitalWrite(SERVO_PIN, LOW);
  signalMutex = xSemaphoreCreateMutex();
  if (signalMutex) {
    SignalLock lock;
    servo.setPeriodHertz(50);
    pwmReady = true;
    stopSignal();
  }
  if (!signalMutex || !pwmReady ||
      xTaskCreate(watchdog, "servoWatchdog", 2048, nullptr, 3, nullptr) != pdPASS) {
    Serial.println("Could not initialize PWM and its watchdog");
    while (true) delay(1000);
  }

  const char* headers[] = {"X-Servo-Bench"};
  server.collectHeaders(headers, 1);
  server.on("/", HTTP_GET, [] { server.send_P(200, "text/html; charset=utf-8", PAGE); });
  server.on("/api/status", HTTP_GET, sendStatus);
  server.on("/api/test", HTTP_POST, startTest);
  server.on("/api/stop", HTTP_POST, [] {
    { SignalLock lock; stopSignal(); }
    sendStatus();
  });

  ArduinoOTA.setHostname(HOSTNAME);
  ArduinoOTA.setPassword(OTA_PASS);
  ArduinoOTA.onStart([] {
    SignalLock lock;
    updating = true;
    stopSignal();
  });
  ArduinoOTA.onError([](ota_error_t) {
    SignalLock lock;
    stopSignal();
    updating = false;
  });

  WiFi.persistent(false);
  WiFi.setHostname(HOSTNAME);
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.println("Connecting to Wi-Fi. Servo signal is off.");
}

void loop() {
  const IPAddress ip = WiFi.localIP();
  const bool connected = WiFi.status() == WL_CONNECTED && uint32_t(ip) != 0;
  if (servicesRunning && (!connected || ip != serviceIP)) {
    { SignalLock lock; stopSignal(); }
    server.stop();
    ArduinoOTA.end();
    servicesRunning = false;
  }
  if (connected && !servicesRunning) {
    ArduinoOTA.begin();
    MDNS.addService("http", "tcp", 80);
    server.begin();
    serviceIP = ip;
    servicesRunning = true;
    Serial.printf("Tester: http://%s/ or http://%s.local/\n", ip.toString().c_str(), HOSTNAME);
  }
  if (servicesRunning) {
    ArduinoOTA.handle();
    server.handleClient();
  }
  delay(1);
}
