<div align="center">

# 🤖 TRAX

**ESP32-CAM Hybrid Wheeled-and-Legged Quadruped Firmware, Real-Time Web Controller, Servo Calibration Suite & Encrypted HTTPS Remote Gateway**

[![ESP32-CAM](https://img.shields.io/badge/ESP32--CAM-AI%20Thinker-E7352C?style=for-the-badge&logo=espressif&logoColor=white)](https://github.com/espressif/arduino-esp32)
[![Arduino Core](https://img.shields.io/badge/Arduino%20ESP32-3.3.3-00979D?style=for-the-badge&logo=arduino&logoColor=white)](https://docs.espressif.com/projects/arduino-esp32/)
[![C++17](https://img.shields.io/badge/C%2B%2B-17-00599C?style=for-the-badge&logo=cplusplus&logoColor=white)](https://isocpp.org/)
[![PCA9685](https://img.shields.io/badge/PCA9685-16--Ch%20PWM-2C3E50?style=for-the-badge)](https://www.adafruit.com/product/815)
[![MPU6050](https://img.shields.io/badge/MPU6050-Yaw%20Hold%20IMU-4B32C3?style=for-the-badge)](https://invensense.tdk.com/products/motion-tracking/6-axis/mpu-6050/)
[![Node.js](https://img.shields.io/badge/Gateway-Node.js%20ESM-339933?style=for-the-badge&logo=nodedotjs&logoColor=white)](https://nodejs.org/)
[![ArUco](https://img.shields.io/badge/Vision-js--aruco2%202.0.0-E34F26?style=for-the-badge)](https://github.com/damianofalcioni/js-aruco2)
[![Tests](https://img.shields.io/badge/Automated%20Checks-6%20Suites-2EA44F?style=for-the-badge)](#-automated-checks)

[Overview](#-overview) • [System Architecture](#️-system-architecture) • [Execution & Data Flows](#-execution--data-flows) • [File-by-File Deep Dive](#-file-by-file-deep-dive) • [Algorithms & Kinematics](#-core-algorithms-kinematics--mathematics) • [Operations Guide](#-operations--feature-reference) • [API Reference](#-http--websocket-api-reference) • [Build & Remote Setup](#-build-flash--remote-gateway) • [Checks](#-automated-checks)

</div>

---

## 📖 Overview

**TRAX** is a self-contained embedded robotics platform built on an **AI Thinker ESP32-CAM** driving a **PCA9685** 16-channel `50 Hz` PWM controller (`8` leg servos + `4` continuous-rotation wheels) and an optional **MPU6050** 6-axis IMU. The robot transforms live between a **4-legged walking quadruped (Crawl mode)** and a **4-wheel Ackermann-steered rover (Car mode)**, while also supporting a direct **Wheels-only mode**, a browser-based **Servo Setup & Calibration suite**, an isolated **onboard JPEG camera server**, offline **fourth-floor ArUco landmark recognition**, and an optional **password-protected HTTPS remote gateway**.

Every subsystem is engineered around deterministic fail-safe behavior:

1. **Multi-Port ESP32-CAM Firmware ([`outputs/TRAX_HTTP_Starter/`](outputs/TRAX_HTTP_Starter/))** — Separates motion control (`TCP 80`), live camera snapshots/streams (`TCP 81`), persistent Car-pose keepalive WebSockets (`TCP 82`), and `ArduinoOTA` (`UDP 3232`). A dedicated `10 ms` FreeRTOS watchdog task (`motorSafety`) enforces a `600 ms` command lease independently of HTTP stalls and forces all 16 PCA9685 outputs to hardware `FULL_OFF` on timeout, Wi-Fi loss, I²C loss, or OTA start.
2. **Zero-Build Browser UIs Embedded in `PROGMEM`** — The main controller ([`Dashboard.h`](outputs/TRAX_HTTP_Starter/Dashboard.h)), Servo Setup workbench ([`CalibrationPage.h`](outputs/TRAX_HTTP_Starter/CalibrationPage.h)), camera/ArUco client ([`CameraPage.h`](outputs/TRAX_HTTP_Starter/CameraPage.h)), and vendored `js-aruco2` 2.0.0 detector ([`FloorDetectorVendor.h`](outputs/TRAX_HTTP_Starter/FloorDetectorVendor.h)) are served directly from flash with zero external CDN dependencies.
3. **Encrypted Remote HTTPS Gateway ([`gateway/`](gateway/))** — A zero-dependency Node.js reverse proxy ([`gateway.mjs`](gateway/gateway.mjs)) with `scrypt` password verification, `__Host-trax-site` `HttpOnly; SameSite=Strict; Secure` session cookies, strict CSRF/CSP enforcement, and WebSocket session teardown, paired with Windows PowerShell ([`Start.ps1`](gateway/Start.ps1)) and Android Termux ([`start-phone.sh`](gateway/start-phone.sh)) ngrok launchers.
4. **Host-Side Verification Suite ([`outputs/tests/`](outputs/tests/))** — Six automated test suites (Node.js `vm` harnesses + `g++ -std=c++17` compiled C++ firmware extracts) that validate safety watchdogs, PCA9685 readback, network rebinding, UI state machines, ArUco SVG round-trip detection, and gateway authentication without needing physical hardware.

> [!IMPORTANT]
> Always keep Wi-Fi and OTA credentials in a local, git-ignored `Secrets.h` copied from `Secrets.example.h`. Never initialize `SD` or `SD_MMC` on TRAX: `GPIO 13` and `GPIO 14` are repurposed as the `I²C0` bus for the PCA9685 and MPU6050.

---

## Start here

TRAX runs on the robot itself. The ESP32-CAM serves the controller and Servo Setup pages, generates motor commands, and captures camera frames. Your browser sends commands over Wi-Fi and runs the landmark detector. The optional gateway lets a remote browser reach the robot through a computer or phone that can already reach it over the local network.

### Choose your starting point

| If you need to… | Start with… |
| --- | --- |
| Operate a robot that already has firmware | [Connect and verify](#connect-and-verify), then [choose a drive mode](#choose-a-drive-mode). |
| Set up a new ESP32-CAM or rebuild the firmware | [Prepare a fresh checkout](#prepare-a-fresh-checkout), then [Build, Flash & Remote Gateway](#-build-flash--remote-gateway). |
| Diagnose or calibrate a servo | [Channel map](#2-chassis-geometry-bus-pinout--pca9685-channel-map), [Servo Setup](#servo-setup-calibrate), and [Troubleshooting](#troubleshooting). |
| Change the software | [Software map](#software-map), then the [file-by-file reference](#-file-by-file-deep-dive) and [automated checks](#-automated-checks). |
| Operate remotely | Verify the local controller first, then use the [Windows](#2-remote-controller--windows) or [Android](#3-remote-controller--android-phone-hotspot-termux) gateway launcher. |

### Prepare a fresh checkout

1. Clone the repository and switch to the branch your team is working on.

   ```bash
   git clone https://github.com/Mohamxd777/TRAX.git
   cd TRAX
   ```

2. Install Arduino IDE, the ESP32 board package version `3.3.3`, and **Adafruit PWM Servo Driver Library** through Library Manager. Select **AI Thinker ESP32-CAM** and the **Default** partition scheme.
3. Copy `outputs/TRAX_HTTP_Starter/Secrets.example.h` to `outputs/TRAX_HTTP_Starter/Secrets.h`. Set the Wi-Fi network name, Wi-Fi password, and OTA password in that local copy. Confirm Git ignores it with `git check-ignore outputs/TRAX_HTTP_Starter/Secrets.h`.
4. Build the main sketch. On Windows, run `./outputs/Build.ps1` from the repository root to compile and check the actual OTA slot size. The script expects the default per-user Arduino IDE installation. If your installation differs, compile the sketch in the IDE and check the application binary against the `1,310,720`-byte slot.
5. For a fresh board, use the USB programmer or USB-to-serial adapter for your ESP32-CAM. Put the board into serial download mode as required by that adapter, select its serial port in Arduino IDE, and upload the main sketch. Return the board to normal boot mode and reset it. For later updates, use the Arduino IDE network port when it advertises `TRAX`, with the OTA password from `Secrets.h`. The first serial upload establishes the partition layout used by OTA.

### Connect and verify

1. Keep the chassis supported and clear of obstructions while bringing up the electronics. Use the [channel map](#2-chassis-geometry-bus-pinout--pca9685-channel-map) to check actuator connections and confirm that ESP32-CAM and PCA9685 share a ground. Disconnect servo power before moving connectors or fitting horns.
2. Open the serial monitor at **115200 baud**. Look for `WiFi DHCP address acquired` followed by `HTTP listening`. The second line contains the robot's IPv4 address.
3. On a device that can reach the robot over the same local network, open `http://TRAX.local/` or enter the IPv4 address from serial. The IP is useful when the network does not resolve the local hostname.
4. Open `/api/status` on that same address. Before arming, expect `httpListening: true`, `armed: false`, and `pca: true` with the PWM board connected. Check `cameraReady` for video and `headingReady` for Crawl heading hold. Keep the chassis still while the IMU calibrates.
5. Return to the dashboard and use **Show camera** to verify a live view. You can check the camera without arming the robot.

### Choose a drive mode

| Mode | What it moves | What to expect |
| --- | --- | --- |
| **Crawl** | Leg rotation and lift servos | Choose a gait, confirm leg clearance, and arm. Releasing direction lets the gait plant the feet and center its rotators. |
| **Car** | Leg servos for stance and steering, plus wheel servos for motion | Confirm clearance and arm, then wait for the Car pose to finish before driving. Adjust ride height while stationary. |
| **Wheels only** | Continuous-rotation wheel servos | Uses the wheel calibration profile or compiled defaults. Releasing direction stops and disarms this mode. |
| **Servo Setup** | Selected joint, wheel, or test group | Supports calibration and diagnostics in an exclusive session while normal driving is disarmed. Save the relevant profile to persist it on the board. |

Use **STOP** to disarm and cancel a pose change. Start with a short command at low speed in a clear area and confirm the robot responds in the expected direction. The browser renews the control lease while needed. If renewal stops, v90 parks Crawl and Car and disarms Wheels-only mode.

## Software map

Header files under `outputs/TRAX_HTTP_Starter/` are included in the main Arduino sketch. The browser code lives in those headers as embedded assets, so the firmware build also packages the controller, calibration page, and vision code. The gateway runs as a separate Node.js process and reads the dashboard and camera client from the checkout.

| Feature | Follow the code | State to inspect | Automated check |
| --- | --- | --- | --- |
| Boot and reconnection | `setup()` → `networkTick()` in `TRAX_HTTP_Starter.ino` → HTTP, OTA, camera and Car socket startup | `ip`, `httpListening`, `uptimeMs`, serial Wi-Fi messages | `test_network.py` |
| Drive and fail-safe | `Dashboard.h` → `/api/arm` and `/api/drive` → mode handlers → PCA9685. `motorSafety` calls `safetyTick()` independently of browser requests. | `armed`, `mode`, `throttle`, `steer`, `lastCarStop*` | `test_dashboard.cjs`, `test_safety.py` |
| Crawl and heading hold | `crawlTick()` → `CrawlGait.h` for joint angles and `CrawlHeading.h` for optional MPU6050 correction | `crawlGait`, `crawlSettling`, `headingReady`, `headingActive` | `test_dashboard.cjs`, `test_safety.py` |
| Car transitions and stance | Dashboard → `CarPoseLink.h` keepalive or HTTP fallback → `carTick()` → leg pose, steering, and height handlers | `poseChanging`, `carPoseStep`, `carReady`, `carPoseLink` | `test_dashboard.cjs`, `test_safety.py` |
| Servo calibration | `CalibrationPage.h` → `CalibrationRoutes.h` → PCA9685 readback in `CalibrationAudit.h` → saved settings in `WheelCalibration.h` | `/api/cal/diagnostics` and the saved wheel or Car profile | `test_calibration_page.cjs`, `test_safety.py` |
| Video and landmarks | `CameraFeed.h` → JPEG → `CameraPage.h` browser client → worker using `FloorDetectorVendor.h` → marker overlay | `cameraReady`, `cameraInitError`, `cameraServerError`, preview freshness | `test_camera.cjs` |
| Remote access | Windows or Android launcher → ngrok → `gateway.mjs` → local robot HTTP, camera, or Car socket | Gateway sign-in, robot local IP, launcher output | `test-gateway.mjs` |

The firmware keeps arming leases and active motion state in RAM. It stores saved wheel and Car calibration profiles in the ESP32's nonvolatile storage. The dashboard stores Crawl trim in the operator's browser. The gateway keeps login sessions in its own process, so restarting it requires operators to sign in again.

## Team study guide

Use this section to prepare the TRAX presentation or take over another team member’s work. The [software map](#software-map) shows how the subsystems connect. Each study path below gives an order for reading the code, the behavior to explain, and a short demonstration.

| Student | Main responsibility | Study path |
| --- | --- | --- |
| Omar Hossam | Embedded firmware and system integration | [Boot, motion control, lane assist, and deployment](#omar-hossam--embedded-firmware-and-system-integration) |
| Mohamed Ahmed Ezzat ElSayed | Browser dashboard, camera, and communications | [Dashboard events, control traffic, camera, and gateway](#mohamed-ahmed-ezzat-elsayed--dashboard-camera-and-communications) |
| Julie Emad | Hardware, wiring, calibration, and bench testing | [Channel map, electrical bring-up, calibration, and sensor tests](#julie-emad--hardware-calibration-and-bench-testing) |

### Omar Hossam — embedded firmware and system integration

**What to present.** Explain how the ESP32-CAM turns a browser command into motion, how it handles a lost control link, and how it applies lane assist while the operator drives.

1. **Start at boot.** Read `setup()`, `loop()`, `probeBus()`, and `networkTick()` in [TRAX_HTTP_Starter.ino](outputs/TRAX_HTTP_Starter/TRAX_HTTP_Starter.ino). Follow the order from initialization of serial and the motor mutex through I²C, saved calibration, the motor safety task, camera setup, Wi-Fi, and network service binding. Explain what the board does if the PCA9685 is missing or the network address changes.
2. **Trace a command from the HTTP route to the servos.** Start with `/api/arm`. The handler checks clearance for Crawl or Car, available PWM hardware, and whether a session already owns the robot. The successful response supplies a lease. Follow `/api/drive` through the lease, sequence, and recovery checks. Compare `crawlTick()` for gait updates with `carTick()`, `carSteeringTick()`, and `applyDrive()` for pose, axle angle, and wheel pulses.
3. **Explain the two types of stop.** In v90, `safetyTick()` can call `parkOnLinkLoss()` to clear drive commands after a dropped link or an expired 600 ms command lease. Recovery requires a neutral command before motion resumes. Explicit STOP invalidates the active lease and attempts to switch the PWM outputs off. OTA start disarms before the update proceeds. The safety task checks for these conditions independently of normal HTTP processing. Explain that continued communication, firmware control state, and successful hardware output are separate things to verify.
4. **Walk through the motion modules.** Read [CrawlGait.h](outputs/TRAX_HTTP_Starter/CrawlGait.h) to see how phase, stride, and lift determine joint positions. Then read [CrawlHeading.h](outputs/TRAX_HTTP_Starter/CrawlHeading.h) for stationary MPU6050 calibration and bounded yaw correction. In Car mode, explain why the firmware completes its pose change before enabling wheel drive, and why neutral steering is needed before a pivot.
5. **Show the lane-assist decision.** Read `carLaneAssist()` and `pauseForIrObstacle()`. During forward motion in a ready Car stance, Left LOW commands 8° right and Right LOW commands 8° left. A single side detection changes the axle target while the operator supplies throttle. A front detection or simultaneous side detections pause wheel motion. With the sensors clear, the firmware returns to the operator’s steering target.
6. **Explain deployment and verification.** The [build script](outputs/Build.ps1) selects the AI Thinker ESP32-CAM with the Default partition and checks the actual OTA slot size. After flashing, check `version`, `armed`, `pca`, and `carLaneAssist` in `/api/status`. Use [test_safety.py](outputs/tests/test_safety.py) for command expiry, motion behavior, obstacle handling, and calibration isolation. Use [test_network.py](outputs/tests/test_network.py) for reconnect and service binding behavior.

**Practice demo.** With the chassis supported, show that boot starts disarmed. Explain the response to ARM, show the selected mode in `/api/status`, then use STOP and point out how the state clears. Use the already captured lane-assist telemetry to explain the signed correction. The live test confirmed both requested steering directions. It did not measure physical wheel angles.

**Questions to prepare.** What stops an old browser command from moving the robot? What is the difference between parking and disarming? How do the IR rules interact with an already requested steering angle?

### Mohamed Ahmed Ezzat ElSayed — dashboard, camera, and communications

**What to present.** Explain how a dashboard action reaches TRAX, how the UI stays synchronized with the firmware, and how video and marker detection run alongside driving.

1. **Begin with the controls.** Read [Dashboard.h](outputs/TRAX_HTTP_Starter/Dashboard.h). Identify the drive mode, clearance checkbox, arm controls, direction buttons, camera toggle, connection status, and IR readout. Follow how `updateControls()` enables controls based on mode, connection, and robot status. Explain the difference between selecting Crawl and holding a direction after arming.
2. **Trace a button press into the request.** Follow the ARM handler into `request()`, and the motion loop into `/api/drive`. Identify the lease and sequence fields the browser sends, and the status fields rendered in the response. Explain how a missed reply can lead to a neutral recovery request, and how browser events such as hiding the tab or leaving the page can send a stop. Inspect the Car pose keepalive in [CarPoseLink.h](outputs/TRAX_HTTP_Starter/CarPoseLink.h) alongside the dashboard’s WebSocket and HTTP fallback.
3. **Trace the video path.** [CameraFeed.h](outputs/TRAX_HTTP_Starter/CameraFeed.h) initializes the camera and serves the JPEG endpoint. On current `main`, [CameraPage.h](outputs/TRAX_HTTP_Starter/CameraPage.h) fetches `/frame.jpg` from port 81 locally and uses a same-origin URL through the gateway. Follow the camera button, frame request, JPEG decode, canvas update, and stale-frame indicator. Explain how the local dashboard gives control traffic priority over camera requests.
4. **Explain the landmark worker.** The browser sends frames to the worker in [CameraPage.h](outputs/TRAX_HTTP_Starter/CameraPage.h). [FloorDetectorVendor.h](outputs/TRAX_HTTP_Starter/FloorDetectorVendor.h) supplies the bundled ArUco detector. Know the printed marker IDs and names: 104 Entrance, 147 Hallway, and 218 Turn. Explain which processing happens in the browser and which work the ESP32 does.
5. **Describe local and remote communications.** Direct control uses the robot’s HTTP service, with separate camera and Car pose ports. The optional [gateway](gateway/gateway.mjs) presents the controller through an authenticated HTTPS session and forwards approved requests to the robot. Review the [Windows](gateway/Start.ps1) and [Android](gateway/start-phone.sh) launchers and explain why the host must be able to reach TRAX on the local network.
6. **Prepare to distinguish failures.** If the page loads and `cameraReady` is true, check the direct JPEG endpoint before diagnosing browser preview. Review [test_dashboard.cjs](outputs/tests/test_dashboard.cjs), [test_camera.cjs](outputs/tests/test_camera.cjs), and [test-gateway.mjs](gateway/test-gateway.mjs) for the mocked browser, worker, and proxy cases.

**Practice demo.** Open the local dashboard while TRAX is disarmed, show the camera reaching **Live**, and show the IR status changing when a target is held at a single sensor. Explain how the lane-assist text follows the firmware field `carLaneAssist` and why an idle robot can show an IR detection with no active steering correction.

**Questions to prepare.** How does a camera failure differ from a dashboard connection failure? Why do the wheels need their own control watchdog even when the browser sends STOP? What changes in camera routing when the gateway is used?

### Julie Emad — hardware, calibration, and bench testing

**What to present.** Explain how the ESP32-CAM, servo driver, actuators, and sensors are wired, then show how to verify the physical robot before asking it to move.

1. **Know the full actuator map.** The PCA9685 runs 50 Hz PWM at I²C address `0x40`. It uses SDA on GPIO 13 and SCL on GPIO 14. For each corner, know its yaw, lift, and wheel channels. Back Left uses CH0/CH4/CH8, Front Left CH1/CH5/CH9, Front Right CH2/CH6/CH10, and Back Right CH3/CH7/CH11. Point to each channel in the [hardware map](#2-chassis-geometry-bus-pinout--pca9685-channel-map) and explain which movement it controls.
2. **Check electrical and mechanical bring-up.** With power off, inspect connectors, shared ground, servo power, signal wires, horn fit, and mechanical clearance. Support the chassis with the wheels clear before bench tests. Confirm that the camera uses its own bus and that the optional MPU6050 shares the motor I²C bus. When powered, check PCA and MPU status before diagnosing a missing or reversed actuator.
3. **Differentiate wheel and leg calibration.** Positional leg servos move to a requested joint angle. Continuous-rotation wheel servos use pulse width and direction. In Servo Setup, identify the channel first, then test one movement and observe its physical response. Compare the individual wheel profile with the separate Car pulse profile. Trace saved settings into [WheelCalibration.h](outputs/TRAX_HTTP_Starter/WheelCalibration.h) and the compiled fallback values into [Calibration.h](outputs/TRAX_HTTP_Starter/Calibration.h).
4. **Connect visual observation with readback.** [CalibrationRoutes.h](outputs/TRAX_HTTP_Starter/CalibrationRoutes.h) runs the session and test routes. [CalibrationAudit.h](outputs/TRAX_HTTP_Starter/CalibrationAudit.h) reads the PCA9685 registers. A matching readback verifies the requested register value. Check wheel direction, actual travel, and mechanical clearance by observing the hardware. Review [wheel-test-results.md](outputs/wheel-test-results.md) for measured pulse behavior, and [SG90_WiFi_Test.ino](outputs/SG90_WiFi_Test/SG90_WiFi_Test.ino) for the standalone wheel test.
5. **Verify the IR sensors one at a time.** With TRAX disarmed and the sensors facing open space, confirm that all three are HIGH when clear. Hold a target at one sensor with the others clear. Front is GPIO 15, Left is GPIO 3, and the replacement Right is GPIO 2. A detection is LOW. Remove the target and verify that the reading returns HIGH. If several inputs change together, repeat with each sensor isolated and report the observations before diagnosing a fault.
6. **Understand what the live test established.** The controlled run saw each installed input go LOW in 15 of 15 isolated samples. A final follow-up showed all three HIGH. During forward Car operation, live telemetry reported the expected signed correction in both directions. The rear sensor is physically absent and the dashboard omits its row. Physical axle angles were outside the measurement.

**Practice demo.** Identify one corner’s three channels on the hardware, show one supported single-channel test in Servo Setup, then test the replacement Right sensor from the dashboard while disarmed. Be ready to point out the difference between an electrical reading, a register readback, and an observed mechanical response.

**Questions to prepare.** What do you check first if a wheel moves in the wrong direction? How do you distinguish a missing PCA9685 from a bad servo? Why do you establish an all-clear IR baseline before testing an individual sensor?

### Joint walkthrough

Use one run to show how the responsibilities fit together.

1. **Julie verifies the bench setup.** Confirm wiring and servo clearance, identify the front and side sensors, and show the all-clear IR baseline.
2. **Mohamed opens the controller.** Show connection state and live video, then describe the exact command the browser sends when the operator selects and arms Car mode.
3. **Omar follows the command in firmware.** Point to the route, lease handling, pose completion, and the steering decision. Explain why a side sensor alone only steers away while the operator is commanding forward motion.
4. **Compare command and hardware evidence.** Present the captured `carLaneAssist` values of `-8` for Right and `+8` for Left, then distinguish commanded angle from observed wheel motion. Finish the demonstration with STOP and verify `armed: false`.

## Troubleshooting

| Symptom | Where to look |
| --- | --- |
| The dashboard cannot be reached | Check serial for DHCP and `HTTP listening`, then try the current IPv4 address. Check that the client can reach other devices on the local network. A reconnect or a hotspot restart can change the address. |
| Dashboard loads but arming fails | Check `pca` in `/api/status`. Verify the PCA9685 power, shared ground, SDA on GPIO 13 and SCL on GPIO 14. End any active calibration and satisfy the selected mode's arming requirements. |
| Car stops or drops out of its pose | Check `lastCarStop*`, `carPoseLink`, and Wi-Fi signal (`rssi`). Keep the controller visible while operating. A lost heartbeat, hidden tab, or network change can disarm the robot. |
| Heading hold stays unavailable | Check `mpu` and `headingReady`. Verify the optional MPU6050 connection and leave TRAX still while disarmed so it can collect stationary samples. |
| Video is unavailable but control works | Check `cameraInitError` and `cameraServerError`. On the local network, try `http://<TRAX-IP>:81/frame.jpg` to distinguish camera service availability from a dashboard preview issue. |
| A wheel reverses unexpectedly or stays off | Confirm channel and corner against the hardware map. Inspect the active wheel or Car pulse profile and use the supported-chassis Servo Setup workflow. The measured default Car profile has a rear-right reverse pulse of `0`, which turns that channel off. |
| Gateway shows sign-in but cannot reach TRAX | From the gateway host, try the robot's current local `/api/status`. Restart the launcher with the new address if the robot received a different IP. |
| Build fails on `Secrets.h` or image size | Check that the local header is beside the main sketch. For an image size failure, verify the board and Default partition selection and use the size reported by `Build.ps1`. |

---

## 🗂️ Table of Contents

- [Start here](#start-here)
- [Software map](#software-map)
- [Team study guide](#team-study-guide)
- [Troubleshooting](#troubleshooting)

1. [System Architecture](#️-system-architecture)
   - [High-Level Topology](#1-high-level-topology)
   - [Chassis Geometry, Bus Pinout & PCA9685 Channel Map](#2-chassis-geometry-bus-pinout--pca9685-channel-map)
   - [Network Ports & Services](#3-network-ports--services)
   - [Concurrency, Watchdog & Memory Model](#4-concurrency-watchdog--memory-model)
2. [Execution & Data Flows](#-execution--data-flows)
   - [Flow 1: Robot Mode & Safety State Machine](#flow-1-robot-mode--safety-state-machine)
   - [Flow 2: Lease-Authenticated Control & Watchdog Sequence](#flow-2-lease-authenticated-control--watchdog-sequence)
   - [Flow 3: Camera Feed & Fourth-Floor ArUco Detection Pipeline](#flow-3-camera-feed--fourth-floor-aruco-detection-pipeline)
   - [Flow 4: Remote HTTPS Gateway & Session Lifecycle](#flow-4-remote-https-gateway--session-lifecycle)
3. [File-by-File Deep Dive](#-file-by-file-deep-dive)
   - [Repository Map](#repository-map)
   - [Root Configuration & Workflow](#root-configuration--workflow)
   - [Main Firmware (`outputs/TRAX_HTTP_Starter/`)](#main-firmware-outputstrax_http_starter)
   - [Standalone Bench Test (`outputs/SG90_WiFi_Test/`)](#standalone-bench-test-outputssg90_wifi_test)
   - [Build Script & Empirical Notes (`outputs/`)](#build-script--empirical-notes-outputs)
   - [Remote HTTPS Gateway (`gateway/`)](#remote-https-gateway-gateway)
   - [Automated Test Suite (`outputs/tests/`)](#automated-test-suite-outputstests)
   - [Third-Party Licenses (`LICENSES/`)](#third-party-licenses-licenses)
4. [Core Algorithms, Kinematics & Mathematics](#-core-algorithms-kinematics--mathematics)
5. [Operations & Feature Reference](#-operations--feature-reference)
6. [HTTP & WebSocket API Reference](#-http--websocket-api-reference)
7. [Build, Flash & Remote Gateway](#-build-flash--remote-gateway)
8. [Automated Checks](#-automated-checks)
9. [Licenses & Attribution](#-licenses--attribution)

---

## 🏗️ System Architecture

### 1. High-Level Topology

TRAX can be operated directly over local Wi-Fi (`http://<TRAX-IP>/` or `http://TRAX.local/`) or remotely over the internet through the authenticated HTTPS gateway. On the ESP32-CAM, control, camera, and Car-pose keepalive traffic use three services. The browser prioritizes control requests over video, and the watchdog runs in a separate task.

```mermaid
flowchart TD
    subgraph Client["Operator Browser (Desktop / Mobile)"]
        UI["Dashboard UI (Dashboard.h) + Servo Setup (CalibrationPage.h)"]
        CAMJS["Camera Client (CameraPage.h) + traxCameraLink Gate"]
        WORKER["Web Worker (FLOOR_WORKER_JS) + js-aruco2 2.0.0"]
    end

    subgraph Remote["Optional Remote HTTPS Gateway"]
        NGROK["ngrok HTTPS Tunnel (TLS Edge)"]
        GW["Node.js Gateway (gateway/gateway.mjs) — 127.0.0.1:3080, scrypt Auth & Session Cookies"]
    end

    subgraph ESP32["AI Thinker ESP32-CAM (TRAX_HTTP_Starter v90)"]
        HTTP80["Port 80: TRAXWebServer — Control, Calibration & Assets"]
        HTTP81["Port 81: esp_http_server (CameraFeed.h) — /frame.jpg & /stream"]
        WS82["Port 82: esp_http_server (CarPoseLink.h) — /car-pose WebSocket"]
        OTA["UDP 3232: ArduinoOTA + mDNS (TRAX.local)"]
        WD["FreeRTOS Task: motorSafety (10 ms, Priority 3) + Recursive motorMutex"]
        NVS["ESP32 NVS Flash (Preferences: trax-wheel)"]
    end

    subgraph Hardware["Onboard Hardware Buses"]
        PCA["I2C0 (GPIO 13/14) -> PCA9685 (0x40) — 8 Leg Servos + 4 Wheel Servos"]
        MPU["I2C0 (GPIO 13/14) -> MPU6050 (0x68/0x69) — Gyro & Accel"]
        SENSOR["I2C1 / SCCB (GPIO 26/27) -> Camera Sensor (OV2640/etc.)"]
    end

    UI -- "Local HTTP / WS" --> HTTP80
    UI -- "Local WS" --> WS82
    CAMJS -- "Local HTTP" --> HTTP81
    CAMJS <--> WORKER

    UI -. "Remote HTTPS / WSS" .-> NGROK
    CAMJS -. "Remote HTTPS" .-> NGROK
    NGROK --> GW
    GW --> HTTP80
    GW --> HTTP81
    GW --> WS82

    HTTP80 <--> WD
    WS82 <--> WD
    OTA -. "Pauses Camera & Disarms" .-> WD
    WD <--> PCA
    WD <--> MPU
    HTTP80 <--> NVS
    HTTP81 <--> SENSOR
```

### 2. Chassis Geometry, Bus Pinout & PCA9685 Channel Map

```text
                        ▲  FRONT (Camera faces forward; FL/FR open 5° in Car mode)
                        │
          ┌─────────────┴─────────────┐
   CH1 (Yaw) ──┐  [ FL ]         [ FR ]  ┌── CH2 (Yaw)
   CH5 (Lift) ─┼─ CH9 (Wheel)  CH10 (Wheel) ─┼─ CH6 (Lift)
          │    │                         │    │
          │    │    AI Thinker ESP32-CAM │    │
          │    │   ┌──────────────────┐  │    │
          │    │   │ I2C0: GPIO 13/14 │  │    │
          │    │   │  • PCA9685 0x40  │  │    │
          │    │   │  • MPU6050 0x68  │  │    │
          │    │   │ SCCB: GPIO 26/27 │  │    │
          │    │   └──────────────────┘  │    │
   CH0 (Yaw) ──┘  [ BL ]         [ BR ]  └── CH3 (Yaw)
   CH4 (Lift) ─── CH8 (Wheel)  CH11 (Wheel) ─── CH7 (Lift)
          └───────────────────────────┘
                        REAR
```

#### PCA9685 16-Channel Assignment (`0x40`, `50 Hz`)

| Channel | Corner | Role | Working Range / Center | Notes |
| --- | --- | --- | --- | --- |
| `CH0` | Back Left (`BL`) | Leg rotation (yaw) | `20°`–`160°` (center `90°` / `1500 µs`) | Car base `140°`; Crawl yaw center `90°` |
| `CH1` | Front Left (`FL`) | Leg rotation (yaw) | `20°`–`160°` (center `90°` / `1500 µs`) | Car base `62°` (+5° camera clearance); Crawl yaw center `102°` (`+12°`) |
| `CH2` | Front Right (`FR`) | Leg rotation (yaw) | `20°`–`160°` (center `90°` / `1500 µs`) | Car base `130°` (+5° camera clearance); Crawl yaw center `90°` |
| `CH3` | Back Right (`BR`) | Leg rotation (yaw) | `20°`–`160°` (center `90°` / `1500 µs`) | Car base `43°`; Crawl yaw center `90°` |
| `CH4` | Back Left (`BL`) | Leg lift (hip) | `30°`–`150°` (center `90°` / `1500 µs`) | Crawl lift dir `-1`, travel `45°`; Car lift dir `+1` |
| `CH5` | Front Left (`FL`) | Leg lift (hip) | `30°`–`150°` (center `90°` / `1500 µs`) | Crawl lift dir `+1`, travel `60°`; Car lift dir `-1` |
| `CH6` | Front Right (`FR`) | Leg lift (hip) | `30°`–`150°` (center `90°` / `1500 µs`) | Crawl lift dir `-1`, travel `45°`; Car lift dir `+1` |
| `CH7` | Back Right (`BR`) | Leg lift (hip) | `30°`–`150°` (center `90°` / `1500 µs`) | Crawl lift dir `+1`, travel `60°`; Car lift dir `-1` (mirrored rear lift in sweeps) |
| `CH8` | Back Left (`BL`) | Continuous-rotation wheel | `1100–2000 µs` (or Car `544–2400 µs`) | `WHEEL_DIR = -1`, Left side; default Car: `2399 µs` fwd / `1300 µs` rev |
| `CH9` | Front Left (`FL`) | Continuous-rotation wheel | `1100–2000 µs` (or Car `544–2400 µs`) | `WHEEL_DIR = -1`, Left side; default Car: `2399 µs` fwd / `1300 µs` rev |
| `CH10` | Front Right (`FR`) | Continuous-rotation wheel | `1100–2000 µs` (or Car `544–2400 µs`) | `WHEEL_DIR = +1`, Right side; default Car: `544 µs` fwd / `1900 µs` rev |
| `CH11` | Back Right (`BR`) | Continuous-rotation wheel | `1100–2000 µs` (or Car `544–2400 µs`) | `WHEEL_DIR = +1`, Right side; default Car: `1300 µs` fwd / `0` (`FULL_OFF`) rev |

#### ESP32-CAM GPIO Allocation

| Bus / Function | GPIO Pins | Configuration |
| --- | --- | --- |
| **I²C0 (`Wire`)** | `SDA = 13`, `SCL = 14` | `100 kHz`, `10 ms` timeout; drives PCA9685 (`0x40`) and MPU6050 (`0x68`/`0x69`) |
| **Camera SCCB (I²C1)** | `SIOD = 26`, `SIOC = 27` | Assigned by Arduino ESP32 `3.3.3` to `I2C1` so it never collides with `Wire` |
| **Camera Control / Data** | `PWDN = 32`, `XCLK = 0`, `VSYNC = 25`, `HREF = 23`, `PCLK = 22`, `D0..D7 = 5, 18, 19, 21, 36, 39, 34, 35` | `20 MHz` XCLK (fallback `10 MHz`), `LEDC_TIMER_0` / `LEDC_CHANNEL_0` |
| **Flash LED** | `GPIO 4` | Deliberately left untouched |

### 3. Network Ports & Services

| Port | Protocol | Handler / File | Priority / Limits | Role |
| --- | --- | --- | --- | --- |
| `80` | HTTP | `TRAXWebServer` (`TRAX_HTTP_Starter.ino`, `CalibrationRoutes.h`) | Arduino `loop()` | Serves UIs, JS/worker assets, `/api/status`, `/api/arm`, `/api/drive`, `/api/stop`, `/api/disarm`, and `/api/cal/*` |
| `81` | HTTP | `cameraServer` (`CameraFeed.h`) | Task priority `1`, `max_open_sockets = 2`, LRU purge | Serves `/frame.jpg` (`120 ms` rate limit) and `/stream` (`500 ms` length-prefixed JPEG bursts) |
| `82` | WebSocket | `carPoseServer` (`CarPoseLink.h`) | Task priority `2`, `max_open_sockets = 2`, `TCP_NODELAY` | Serves `/car-pose` keepalive frames during Car pose transitions and idle Car stance |
| `3232` | UDP | `ArduinoOTA` (`TRAX_HTTP_Starter.ino`) | Managed in `loop()` | Authenticated OTA flashing (`TRAX.local`); pauses camera and disarms all outputs on `onStart` |
| `5353` | mDNS | `ESPmDNS` | Advertised with OTA | Exposes `http://TRAX.local/` (`_http._tcp`) and `_arduino._tcp` |

### 4. Concurrency, Watchdog & Memory Model

- **Recursive Mutex Serialization (`motorMutex` / `MotorLock`):** Every actuator write, I²C probe, state transition, and `safetyTick()` acquires a FreeRTOS recursive mutex (`xSemaphoreCreateRecursiveMutex`), preventing race conditions between `loop()` HTTP handlers, the WebSocket `/car-pose` task, and the watchdog task.
- **Independent FreeRTOS Watchdog (`motorSafety`):** Runs at priority `3` (`3072`-byte stack) with a `10 ms` delay between calls to `safetyTick()`. It checks expired leases (`600 ms`), calibration timers, and connection state independently of HTTP handling. Disarming clears firmware control state and attempts to switch all 16 PWM channels off over I²C. A failed I²C write can prevent the firmware from confirming that the physical outputs switched off.
- **Single-Transaction Hardware Kill (`allOff()`):** Writes `0x00, 0x00, 0x00, 0x10` to PCA9685 register `0xFA` (`ALL_LED_ON_L`..`ALL_LED_OFF_H`), setting the `FULL_OFF` bit on all 16 channels in a single I²C transaction.
- **Wi-Fi Power Save Disabled:** `WiFi.setSleep(false)` keeps the radio awake so `150 ms` browser heartbeats meet the `600 ms` control deadline reliably.
- **Flash & RAM Discipline:** All HTML, CSS, JS, Web Worker, and `js-aruco2` assets live in `PROGMEM`. Camera capture uses `fb_count = 1` in PSRAM (with automatic fallback to DRAM + `QQVGA` `160×120`). `outputs/Build.ps1` strictly validates the compiled binary against the real `1,310,720`-byte (`0x140000`) `default.csv` OTA partition.

---

## 🔄 Execution & Data Flows

### Flow 1: Robot Mode & Safety State Machine

TRAX always boots **Disarmed** with all 16 PCA9685 channels `FULL_OFF`. Motion modes and Servo Setup calibration are mutually exclusive.

```mermaid
stateDiagram-v2
    [*] --> Disarmed: Boot / allOff()

    Disarmed --> Disarmed: MPU6050 idle calibration (48 clean samples)
    Disarmed --> Calibrating: POST /api/cal/start (raised=yes)
    Disarmed --> CrawlArmed: POST /api/arm (mode=crawl, ready=yes)
    Disarmed --> CarPosing: POST /api/arm (mode=car, ready=yes)
    Disarmed --> WheelsArmed: POST /api/arm (mode=wheels, calibrated=true)

    state CrawlArmed {
        [*] --> CrawlIdle
        CrawlIdle --> CrawlMoving: throttle != 0 or steer != 0
        CrawlMoving --> CrawlParking: Inputs released
        CrawlParking --> CrawlIdle: Feet planted, then rotators centered
    }

    state CarPosing {
        [*] --> CenterJoints: Center CH0..CH7 (240 ms each)
        CenterJoints --> LegTransition: Lift -> Rotate -> Lower FR, BR, BL, FL (12 steps)
    }

    CarPosing --> CarReady: All 12 pose steps complete
    CarReady --> CarHeightChanging: height = -1 | 0 | 1 (stationary)
    CarHeightChanging --> CarReady: 6 deg/step + 200 ms settle

    CrawlArmed --> CarPosing: POST /api/drive (mode=car, stationary)
    CarReady --> CrawlTransition: POST /api/drive (mode=crawl, stationary)
    CrawlTransition --> CrawlArmed: Reverse leg order FL, BL, BR, FR complete

    Calibrating --> Disarmed: /api/cal/finish, /api/stop, 180s idle, or 15m max
    CrawlArmed --> CrawlLinkPaused: 600ms timeout or Wi-Fi loss
    CrawlLinkPaused --> CrawlArmed: Neutral recovery command
    CarPosing --> CarLinkPaused: 600ms timeout or Wi-Fi loss
    CarReady --> CarLinkPaused: 600ms timeout or Wi-Fi loss
    CarHeightChanging --> CarLinkPaused: 600ms timeout or Wi-Fi loss
    CarLinkPaused --> CarReady: Neutral recovery after pose is ready
    CrawlArmed --> Disarmed: STOP, PCA loss or OTA
    CarPosing --> Disarmed: STOP, PCA loss or OTA
    CarReady --> Disarmed: STOP, PCA loss or OTA
    CarHeightChanging --> Disarmed: STOP, PCA loss or OTA
    CarLinkPaused --> Disarmed: STOP, PCA loss or OTA
    CrawlLinkPaused --> Disarmed: STOP, PCA loss or OTA
    WheelsArmed --> Disarmed: Release direction (/api/stop), 600ms timeout, WiFi/PCA loss, OTA
```

### Flow 2: Lease-Authenticated Control & Watchdog Sequence

```mermaid
sequenceDiagram
    autonumber
    actor Operator as Operator (Dashboard.h)
    participant HTTP as Port 80 (TRAXWebServer)
    participant WS as Port 82 (CarPoseLink.h)
    participant Safety as motorSafety Task (10 ms)
    participant PCA as PCA9685 (I2C0 0x40)

    Operator->>HTTP: POST /api/arm (mode=car, ready=yes)
    HTTP->>PCA: prepareLegPose() -> verify prescale/MODE1 + allOff()
    HTTP-->>Operator: 200 OK { lease: "<hex token>", armed: true, poseChanging: true }

    loop Every 150 ms while posing or idle in Car mode
        Operator->>WS: WS text frame "<lease>"
        WS->>WS: keepCarPoseAlive(lease) -> refresh lastCommand
        WS-->>Operator: "posing" or "ready"
    end

    loop Every 150 ms while holding a direction
        Operator->>HTTP: POST /api/drive (lease, resumeToken, seq++, t, s, axle/crawlTrim/heading)
        HTTP->>HTTP: Validate lease, monotonic seq > sequence, refresh lastCommand
        HTTP->>PCA: applyDrive() or crawlTick() -> pwm.setPWM()
        HTTP-->>Operator: 200 OK { status JSON }
    end

    Note over Safety,PCA: Independent 10 ms FreeRTOS watchdog checks millis() - lastCommand >= 600 ms
    alt Command timeout or Wi-Fi loss in Car or Crawl
        Safety->>Safety: Park motion, issue resumeToken and require neutral recovery
    else OTA start, STOP or Wheels-only link loss
        Safety->>PCA: allOff() (0xFA -> FULL_OFF all 16 channels)
        Safety->>Safety: Clear armed, lease, sequence, throttle, steer
    end
```

### Flow 3: Camera Feed & Fourth-Floor ArUco Detection Pipeline

Local mode prioritizes drive/control traffic over video snapshots using `window.traxCameraLink` so an idle or armed controller never competes with an open camera HTTP request.

```mermaid
flowchart LR
    A["CAMERA_JS: receiveCamera()"] --> B{"traxCameraLink.start(abort)"}
    B -- "Busy / Posing (budget = 0)" --> C["Wait 300 ms & Retry"]
    B -- "Allowed (350 ms armed / 1400 ms idle)" --> D["GET :81/frame.jpg (1 in-flight max)"]
    D --> E["CameraFeed.h: Discard >250ms stale frame, convert RGB565 if needed"]
    E --> F["createImageBitmap() -> Draw to #cameraView canvas"]
    F --> G{"Worker idle AND >=250 ms since last scan?"}
    G -- "Yes" --> H["Transfer RGBA ArrayBuffer -> FLOOR_WORKER_JS"]
    H --> I["js-aruco2 AR.Detector (ARUCO_MIP_36h12, maxHamming=2)"]
    I --> J["Filter IDs: 104 Entrance, 147 Hallway, 218 Turn"]
    J --> K{"Seen in 2 consecutive scans?"}
    K -- "Yes" --> L["Draw green corners on #cameraOverlay & update #floorStatus"]
    K -- "No" --> M["Record in previous Set; wait for confirmation"]
```

### Flow 4: Remote HTTPS Gateway & Session Lifecycle

```mermaid
sequenceDiagram
    autonumber
    actor Remote as Remote Browser
    participant Tunnel as ngrok HTTPS Edge
    participant GW as gateway.mjs (127.0.0.1:3080)
    participant Robot as TRAX (LAN IP: 80 / 81 / 82)

    Remote->>Tunnel: GET / (no cookie)
    Tunnel->>GW: Forward Host & Request
    GW-->>Remote: 303 See Other -> /login

    Remote->>GW: POST /login (same-origin, password)
    GW->>GW: Rate limit (<=6/min) + scrypt + timingSafeEqual
    GW-->>Remote: 303 -> / + Set-Cookie: __Host-trax-site=<32B>; HttpOnly; SameSite=Strict; Secure

    Remote->>GW: GET / + GET /camera.js (with cookie)
    GW-->>Remote: Dashboard.h (injects data-trax-gateway + Sign out button) & CAMERA_JS

    Remote->>GW: POST /api/drive (same-origin + cookie)
    GW->>Robot: Proxy to :80/api/drive (rewrites Origin, strips session cookie)
    Robot-->>GW: 200 OK JSON
    GW-->>Remote: 200 OK JSON (no-store + strict CSP)

    Remote->>GW: WSS Upgrade /car-pose (same-origin + cookie)
    GW->>Robot: WS Upgrade :82/car-pose (tracks socket in session.connections)
    Robot-->>Remote: Bidirectional WebSocket pipe

    Remote->>GW: POST /logout (same-origin + cookie)
    GW->>GW: expire(session) -> destroy all active WS sockets & clear cookie
    GW-->>Remote: 303 -> /login
```

---

## 📂 File-by-File Deep Dive

### Repository Map

```text
TRAX/
├── .gitignore                                       # ( 15 lines) Excludes /work, binaries, Secrets.h, .env, non-tracked outputs
├── AGENTS.md                                        # (  3 lines) Repo workflow rules (commit/push after checks, keep Secrets.h local)
├── README.md                                        #             This comprehensive architecture & file reference
├── LICENSES/
│   ├── CyberCrawlerMPY-AGPL-3.0.txt                 # (544 lines) Upstream AGPL-3.0 license (gait & vehicle steering reference)
│   └── js-aruco2-LICENSE.txt                        # (112 lines) Vendored js-aruco2 2.0.0 license & third-party notices
├── gateway/
│   ├── gateway.mjs                                  # (213 lines) Node.js HTTPS-ready auth proxy for HTTP :80, Camera :81 & WS :82
│   ├── Start.ps1                                    # (121 lines) Windows PowerShell 7 launcher with DPAPI credential storage + ngrok
│   ├── start-phone.sh                               # ( 86 lines) Android Termux / Linux bash launcher for ARM64 ngrok + gateway
│   └── test-gateway.mjs                             # (111 lines) Automated end-to-end security, proxy & WebSocket teardown test
└── outputs/
    ├── Build.ps1                                    # ( 12 lines) Windows Arduino CLI build script + 1,310,720-byte OTA slot check
    ├── wheel-test-results.md                        # (  9 lines) Empirical bench pulse measurements for wheels CH8..CH11
    ├── SG90_WiFi_Test/
    │   ├── .gitignore                               # (  1 line ) Ignores /Secrets.h
    │   ├── Secrets.example.h                        # (  4 lines) Wi-Fi & OTA credential template for bench sketch
    │   └── SG90_WiFi_Test.ino                       # (285 lines) Standalone GPIO 13 ESP32Servo bench tester with 8s watchdog
    ├── TRAX_HTTP_Starter/
    │   ├── .gitignore                               # (  1 line ) Ignores Secrets.h
    │   ├── Secrets.example.h                        # (  4 lines) Wi-Fi & OTA credential template for main firmware
    │   ├── TRAX_HTTP_Starter.ino                    # (724 lines) Main ESP32-CAM firmware (v90): watchdog, modes, HTTP, OTA, bus
    │   ├── Dashboard.h                              # (386 lines) Embedded main web controller UI & client state machine (/)
    │   ├── CrawlGait.h                              # (106 lines) Quadruped crawl gait generator (Single, Walk, Ripple, Trot)
    │   ├── CrawlHeading.h                           # (107 lines) MPU6050 I2C driver, static calibrator & yaw-hold PID controller
    │   ├── CarPoseLink.h                            # ( 62 lines) Port 82 WebSocket server (/car-pose) for Car pose/idle keepalive
    │   ├── Calibration.h                            # ( 30 lines) Compile-time wheel constants, Car default pulses & static_asserts
    │   ├── WheelCalibration.h                       # (110 lines) NVS Preferences persistence, calibration state & pulse math
    │   ├── CalibrationAudit.h                       # ( 46 lines) PCA9685 register readback helpers & CalibrationAudit struct
    │   ├── CalibrationRoutes.h                      # (397 lines) All /api/cal/* & /calibrate HTTP handlers and stop-reason mapping
    │   ├── CalibrationPage.h                        # (388 lines) Embedded Servo Setup workbench UI (/calibrate)
    │   ├── CameraFeed.h                             # (194 lines) Port 81 camera init, vflip/hmirror, /frame.jpg & /stream server
    │   ├── CameraPage.h                             # (206 lines) Embedded /camera.js, /floor-markers*, and /floor-worker.js
    │   └── FloorDetectorVendor.h                    # (962 lines) Vendored js-aruco2 2.0.0 (cv.js + aruco.js) in PROGMEM
    └── tests/
        ├── test_dashboard.cjs                       # (244 lines) Node vm test for Dashboard.h controller & WebSocket logic
        ├── test_camera.cjs                          # (158 lines) Node vm test for SVG ArUco round-trip + CAMERA_JS pipeline
        ├── test_calibration_page.cjs                # (140 lines) Node vm test for CalibrationPage.h setup & safety gates
        ├── test_safety.py                           # (814 lines) C++17 compiled firmware test: watchdogs, gaits, Car, calibration
        └── test_network.py                          # ( 60 lines) C++17 compiled firmware test: networkTick() recovery & rebind
```

---

### Root Configuration & Workflow

#### 1. [`.gitignore`](.gitignore)
**Lines:** `15` | **Role:** Keeps secrets, build intermediates, and local scratch files out of Git.
- Ignores `/work/` (local build caches, `ngrok-agent`, encrypted `trax-remote-settings.json`, compiled C++ test executables), `**/Secrets.h`, `.env`, `.env.*`, `**/__pycache__/`, and binary artifacts (`*.bin`, `*.elf`, `*.exe`, `*.map`).
- Ignores `/outputs/*` by default while explicitly allow-listing `Build.ps1`, `SG90_WiFi_Test/`, `TRAX_HTTP_Starter/`, `tests/`, and `wheel-test-results.md`.

#### 2. [`AGENTS.md`](AGENTS.md)
**Lines:** `3` | **Role:** Repository workflow conventions.
- Requires committing and pushing completed updates after running the relevant checks, and keeping Wi-Fi/OTA credentials exclusively in local ignored `Secrets.h` files.

---

### Main Firmware (`outputs/TRAX_HTTP_Starter/`)

#### 3. [`outputs/TRAX_HTTP_Starter/TRAX_HTTP_Starter.ino`](outputs/TRAX_HTTP_Starter/TRAX_HTTP_Starter.ino)
**Lines:** `724` | **Role:** Entry point and core runtime for TRAX firmware **v90**.
- **Hardware & Bus Initialization (`setup()`, `probeBus()`):** Starts `Wire.begin(13, 14, 100000)` with a `10 ms` I²C timeout. Probes PCA9685 (`0x40`) every `3 s` — if lost, disarms (`pca_lost`); if newly found, sends `allOff()`, initializes `Adafruit_PWMServoDriver` at `50 Hz`, and confirms `allOff()`. Probes MPU6050 at `0x68` or `0x69` and initializes `crawlHeading` when disarmed.
- **Safety & Watchdog (`safetyTick()`, `disarm()`, `disarmBecause()`):** Runs every `10 ms` inside the `motorSafety` FreeRTOS task (priority `3`) and also inside `loop()` and HTTP handlers. Enforces:
  - `COMMAND_TIMEOUT_MS = 600` for armed motion.
  - `CAL_SESSION_MS = 180000` idle timeout and `900000 ms` (`15 min`) max lifetime for calibration sessions.
  - Calibration pulse timers (`CAL_PULSE_MS = 2000`, `WHEEL_TEST_KEEPALIVE_MS = 1500`, `WHEEL_DIAGNOSTIC_MS = 8000`, `LEG_SWEEP_LIMIT_MS`), leg jog step (`450 ms`), leg position tests (`1000 ms/step`), and `wheelWrapTick()`.
  - Immediate disarm on `WiFi.status() != WL_CONNECTED`, `updating == true` (OTA), or PCA write/readback failures.
- **Mode State Machines:**
  - **Crawl (`startCrawl()`, `crawlTick()`, `writeCrawlPose()`):** Updates `crawlGait` every `30 ms` (`CRAWL_UPDATE_MS`), switches Ripple to Trot for in-place pivots, and parks smoothly (`crawlParking`) by planting lifted feet before centering rotators in `9°` steps (`CRAWL_SETTLE_STEP_DEG`).
  - **Car (`startCar()`, `carTick()`, `carHeightTick()`, `carSteeringTick()`, `keepCarPoseAlive()`):** Centers `CH0`–`CH7` (`240 ms` each), then executes the 12-step lift → rotate → lower sequence (`POSE_STEP_MS = {180, 150, 180}` ms) across `FR, BR, BL, FL` (reversed when exiting Car). Handles ride-height stepping (`CAR_HEIGHT_STEP_DEG = 6`, `50 ms` interval, `200 ms` settle) and incremental Ackermann steering (`CAR_STEERING_STEP_MS = 25`, `±15°`).
  - **Wheel Drive (`applyDrive()`):** Maps `(throttle, steer)` into left/right wheel PWM pulses using tested Car pulses, NVS-calibrated low/neutral/high ranges, or the default measured profile, with straight-line trim reduction/boost and automatic rotator-centering wait before Car pivots.
- **HTTP Routes & Network Lifecycle (`setupRoutes()`, `networkTick()`, `reply()`):** Serves all static assets and `/api/status`, `/api/arm`, `/api/drive`, `/api/stop`, `/api/disarm`. `networkTick()` binds HTTP + mDNS + OTA + camera + Car WebSocket once DHCP succeeds, retries bind failures every `2 s`, retries Wi-Fi reconnect every `15 s`, and tears down + disarms cleanly if the IP changes or connection drops.

#### 4. [`outputs/TRAX_HTTP_Starter/Dashboard.h`](outputs/TRAX_HTTP_Starter/Dashboard.h)
**Lines:** `386` | **Role:** Embedded main web controller UI (`PAGE` in `PROGMEM`, served at `/`).
- **UI Controls:** Responsive dark theme expanding from `600 px` to `960 px` when the camera panel opens. Includes Drive Mode (`Crawl`, `Car`, `Wheels only`), Crawl Gait (`Single`, `Walk`, `Ripple`, `Trot`), leg clearance checkbox, `ARM` / `DISARM`, live `Switch to Car` / `Switch to Crawl`, Car ride height (`High`, `Normal`, `Low`), `-15°..+15°` steering slider + `Center`, MPU6050 `Hold heading` toggle, 6-direction pointer-captured drive pad + `STOP`, speed slider (`5..40`), collapsible Crawl trim sliders (persisted in `localStorage`), and collapsible hardware diagnostics (`IP`, `PCA9685`, `MPU6050`, `Camera`).
- **Client Runtime:**
  - `150 ms` `motion()` loop and `800 ms` idle `poll()` loop with `AbortController` timeouts (`450 ms` drive, `180 ms` HTTP fallback during Car pose, `2000 ms` idle status).
  - Manages persistent WebSocket `/car-pose` on port `82` (or same-origin WSS when `data-trax-gateway` is present) during Car posing and idle stance. The dashboard can send neutral HTTP heartbeats if the socket closes. If an open socket goes 450 ms without an acknowledgement, the dashboard pauses control and requests a stop.
  - Exposes `window.traxCameraLink` so local camera snapshots yield to control traffic (`350 ms` budget when armed, `1400 ms` when idle) and abort immediately on `STOP` or `ARM`.
  - Automatically sends `/api/stop` on window `blur`, `visibilitychange` (hidden), `pagehide` (`navigator.sendBeacon`), or `onlostpointercapture`.

#### 5. [`outputs/TRAX_HTTP_Starter/CrawlGait.h`](outputs/TRAX_HTTP_Starter/CrawlGait.h)
**Lines:** `106` | **Role:** Quadruped gait generator (`CrawlPattern`, `CrawlGait`, `crawlStanceAngle()`).
- Defines `CRAWL_PATTERNS[]` (`single`, `walk`, `ripple`, `trot`), `CRAWL_YAW_CENTER[4]` (`{90, 102, 90, 90}`), `CRAWL_LIFT_DIRECTION[4]` (`{-1, 1, -1, 1}`), lift base `75°`, normal lift travel `45°` (BL/FR) and raised lift travel `60°` (FL/BR), plus `static_assert` proving raised lift stays within `LEG_LIFT_MAX_DEG` (`150°`).
- Implements `CrawlGait::pose()` with deadzone normalization, slew-limited forward/turn velocity, cadence scaling, phase-continuous swing-order reversal, straight-line trim shortening, heading-hold stride assist, cosine swing lift, and square-root stance sweep.

#### 6. [`outputs/TRAX_HTTP_Starter/CrawlHeading.h`](outputs/TRAX_HTTP_Starter/CrawlHeading.h)
**Lines:** `107` | **Role:** MPU6050 IMU driver and Crawl yaw-hold controller (`CrawlHeading`).
- `begin(address)`: Verifies `WHO_AM_I` (`0x75`) == `0x68`, wakes on PLL clock (`0x6B = 0x01`), sets DLPF `0x03`, gyro `±250 °/s`, accel `±2 g`.
- `calibrate(now)`: Collects `48` samples at `25 ms` intervals while disarmed; rejects any sample with `|g| ∉ [0.9, 1.1]`, `|gyro| > 24 °/s`, or delta accel/gyro spikes, then normalizes the vertical unit vector `up[3]` and stores `bias[3]`.
- `correction(now)`: Integrates yaw rate projected onto `up[3]` (`heading` clamped `±30°`, `integral` clamped `±0.15`) and returns a bounded steering correction in `[-0.38, +0.38]`. Resets cleanly on I²C failure or timing gaps `> 100 ms`.

#### 7. [`outputs/TRAX_HTTP_Starter/CarPoseLink.h`](outputs/TRAX_HTTP_Starter/CarPoseLink.h)
**Lines:** `62` | **Role:** Dedicated WebSocket server on port `82` (`CAR_POSE_HTTP_PORT`) at `/car-pose`.
- Validates `Origin == "http://" + Host` (stripping port) on HTTP upgrade and sets `TCP_NODELAY`.
- Receives up to 16-byte text frames containing the active arming `lease`, calls `keepCarPoseAlive()`, and replies `"posing"` or `"ready"`. Started/stopped in sync with `networkTick()`.

#### 8. [`outputs/TRAX_HTTP_Starter/Calibration.h`](outputs/TRAX_HTTP_Starter/Calibration.h)
**Lines:** `30` | **Role:** Compile-time wheel calibration defaults and safety bounds.
- Sets `WHEELS_CALIBRATED = true`, measured opposing-spin bounds `1500` / `1518 µs` (midpoint `1509 µs`), `WHEEL_DIR = {-1, -1, 1, 1}`, `WHEEL_CH = {8, 9, 10, 11}`, `WHEEL_ON_LEFT = {true, true, false, false}`, and `DEFAULT_CAR_PULSES = {{2399, 2399, 544, 1300}, {1300, 1300, 1900, 0}}`.
- Enforces `WHEEL_NEUTRAL_MIN_US..MAX_US` (`1200..1900 µs`), `WHEEL_PULSE_MIN_US..MAX_US` (`1100..2000 µs`), and `WHEEL_DIR ∈ {-1, +1}` at compile time via `static_assert`.

#### 9. [`outputs/TRAX_HTTP_Starter/WheelCalibration.h`](outputs/TRAX_HTTP_Starter/WheelCalibration.h)
**Lines:** `110` | **Role:** NVS storage (`Preferences` namespace `"trax-wheel"`), calibration session state, and servo pulse conversion.
- Persists `WheelPulseSettings` (`magic = 0x54525831`, neutral, direction, low/high endpoints) under `"settings"` and `CarPulseSettings` under `"car-pulses"`, validating every loaded field before accepting it.
- Tracks tested raw pulses per wheel in a compact bitmap (`rawPulsesTested[4][233]`), computes 12-step continuous-rotation wrap pulses (`wheelWrapPulseUs()`), and defines leg geometry constants (`LEG_CENTER_US = 1500`, `LEG_SERVO_SPAN_US = 1978`, `LEG_ROTATION_MIN/MAX_DEG = 20/160`, `LEG_LIFT_MIN/MAX_DEG = 30/150`, `legAnglePulseUs()`).

#### 10. [`outputs/TRAX_HTTP_Starter/CalibrationAudit.h`](outputs/TRAX_HTTP_Starter/CalibrationAudit.h)
**Lines:** `46` | **Role:** Hardware register readback and calibration audit telemetry.
- `readPCAByte()` and `readPCAWord()` read PCA9685 registers one byte at a time over I²C (never assuming auto-increment is enabled).
- `CalibrationAudit calAudit` records `channel`, `pulseUs`, `expectedOffTicks`, `startOn`/`startOff`, `mode1`/`mode2`/`prescale`, jog second-step readback, leg sweep bounds/completion/duration, wrap step count, elapsed time, and `endedBy` reason.

#### 11. [`outputs/TRAX_HTTP_Starter/CalibrationRoutes.h`](outputs/TRAX_HTTP_Starter/CalibrationRoutes.h)
**Lines:** `397` | **Role:** HTTP endpoints for Servo Setup and client stop-reason decoding.
- `requestStopReason()` maps client `source` strings (`calibration-cancel`, `controller-blur`, `controller-hidden`, `controller-pagehide`, etc.) to structured audit reasons.
- Registers `/calibrate`, `/api/cal/diagnostics`, `/api/cal/start`, `/api/cal/car-drive`, `/api/cal/leg`, `/api/cal/test`, `/api/cal/hold`, `/api/cal/save`, and `/api/cal/finish`.
- Enforces exclusive session leases, monotonic sequence numbers, `allOff()` before energizing any single test channel, I²C register readback verification, and NVS commits (returning `507` on flash write failure).

#### 12. [`outputs/TRAX_HTTP_Starter/CalibrationPage.h`](outputs/TRAX_HTTP_Starter/CalibrationPage.h)
**Lines:** `388` | **Role:** Embedded **Servo Setup** web workbench (`CAL_PAGE` in `PROGMEM`, served at `/calibrate`).
- **Session Bar:** Requires chassis-raised confirmation to start; sticky top bar displays live status messages and a red **Stop calibration** button.
- **Car Drive Calibration:** Editable 4×2 pulse table (`f0..f3`, `b0..b3`) with 2-second Forward/Back/Left/Right preview buttons (verified via `/api/cal/diagnostics`) and **Save Car pulses**.
- **Individual Wheel Setup:** 3-second raw pulse finder (`544–2400 µs` with `1300`/`1500`/`1700 µs` presets and step buttons), held stop-pulse and forward tests (`150 ms` keepalive), 8-second `2400 µs` and continuous-rotation wrap diagnostics, per-wheel progress checklist (`✓`/`○`), and **Save all four wheels**.
- **Leg Setup & Tests (`CH0`–`CH7`):** Single-joint jog/center/range sweep, CH5/CH7 crawl-lift check (`75° → 135° → 75°`), all-8-joints center/sequential sweep (~40 s), rear-lifter pair sweep (`CH4` + `CH7`), and detached-horn CH7 Arduino `544/1472/2400 µs` test.

#### 13. [`outputs/TRAX_HTTP_Starter/CameraFeed.h`](outputs/TRAX_HTTP_Starter/CameraFeed.h)
**Lines:** `194` | **Role:** Onboard ESP32-CAM sensor initialization and port `81` HTTP server.
- `initCamera()`: Configures AI Thinker pinout at `FRAMESIZE_QVGA` (`320×240`) `PIXFORMAT_JPEG` (`jpeg_quality = 14`, `fb_count = 1`, PSRAM if present). Automatically falls back to `10 MHz` XCLK, `PIXFORMAT_RGB565` + software `frame2jpg()` (`quality = 75`), and `FRAMESIZE_QQVGA` (`160×120`) in DRAM if needed. Toggles hardware `set_vflip` and `set_hmirror` so preview and ArUco detector share the same upright orientation.
- `serveCamera()`: Enforces same-origin CORS (`Origin == http://<host>`), returns `503` when paused (e.g., during OTA), discards single-buffer frames older than `250 ms`, enforces a `120 ms` rate limit (`429`) on `/frame.jpg`, and streams `500 ms` bursts of 4-byte big-endian length-prefixed JPEGs at `90 ms` intervals on `/stream`.

#### 14. [`outputs/TRAX_HTTP_Starter/CameraPage.h`](outputs/TRAX_HTTP_Starter/CameraPage.h)
**Lines:** `206` | **Role:** Embedded browser assets for camera preview, printable markers, and ArUco Web Worker.
- `FLOOR_MARKERS_JS` (`/floor-markers.js`): Defines `ARUCO_MIP_36h12` and `{104: 'Entrance', 147: 'Hallway', 218: 'Turn'}` and generates print-ready SVGs.
- `FLOOR_MARKERS_PAGE` (`/floor-markers`): Clean black-and-white print sheet (`145 mm` SVG width, `@media print` page breaks).
- `FLOOR_WORKER_JS` (`/floor-worker.js`): Off-main-thread Web Worker instantiating `AR.Detector({ dictionaryName: 'ARUCO_MIP_36h12', maxHammingDistance: 2 })`.
- `CAMERA_JS` (`/camera.js`): Manages the Show/Hide camera toggle, detects gateway mode (`data-trax-gateway`) vs direct port `81`, respects `window.traxCameraLink`, decodes JPEGs with `createImageBitmap()` (closing bitmaps immediately), tracks freshness (`Live` → `Video delayed` → `Video unavailable`), requires **2 consecutive worker detections** before drawing `#65ffc6` corner boxes and announcing a landmark, and tears down cleanly on `visibilitychange` / `pagehide`.

#### 15. [`outputs/TRAX_HTTP_Starter/FloorDetectorVendor.h`](outputs/TRAX_HTTP_Starter/FloorDetectorVendor.h)
**Lines:** `962` | **Role:** Vendored `js-aruco2 2.0.0` (`cv.js` + `aruco.js`) stored verbatim in `PROGMEM` and served at `/aruco.js` for 100% offline marker generation and detection.

#### 16. [`outputs/TRAX_HTTP_Starter/Secrets.example.h`](outputs/TRAX_HTTP_Starter/Secrets.example.h) & [`.gitignore`](outputs/TRAX_HTTP_Starter/.gitignore)
**Lines:** `4` & `1` | **Role:** Template defining `WIFI_SSID`, `WIFI_PASS`, and `OTA_PASS`, paired with a local `.gitignore` blocking `Secrets.h`.

---

### Standalone Bench Test (`outputs/SG90_WiFi_Test/`)

#### 17. [`outputs/SG90_WiFi_Test/SG90_WiFi_Test.ino`](outputs/SG90_WiFi_Test/SG90_WiFi_Test.ino)
**Lines:** `285` | **Role:** Standalone single-wheel bench tester using `ESP32Servo` directly on `GPIO 13` (no PCA9685 needed).
- Advertises `http://sg90-test.local/` with a minimal web UI requiring a raised-wheel checkbox and `X-Servo-Bench: 1` header.
- Provides three 8-second `50 Hz` test buttons (`1300 µs`, `1700 µs`, `2400 µs` / `Servo.write(180)`), immediate `STOP` (detaches servo and drives `GPIO 13` `LOW`), `stopRevision` race-condition protection, a `10 ms` FreeRTOS `servoWatchdog` task, `pagehide` beacon stop, and `ArduinoOTA`.

#### 18. [`outputs/SG90_WiFi_Test/Secrets.example.h`](outputs/SG90_WiFi_Test/Secrets.example.h) & [`.gitignore`](outputs/SG90_WiFi_Test/.gitignore)
**Lines:** `4` & `1` | **Role:** Local credential template and ignore rule for the bench test sketch.

---

### Build Script & Empirical Notes (`outputs/`)

#### 19. [`outputs/Build.ps1`](outputs/Build.ps1)
**Lines:** `12` | **Role:** Windows build & OTA-slot verification script.
- Invokes Arduino IDE's bundled `arduino-cli.exe` with `--fqbn 'esp32:esp32:esp32cam:PartitionScheme=default'`, outputs firmware into `outputs/firmware/`, and asserts `TRAX_HTTP_Starter.ino.bin <= 0x140000` (`1,310,720` bytes) because the ESP32-CAM board definition leaves `upload.maximum_size` at 3 MB even for the `default` partition table.

#### 20. [`outputs/wheel-test-results.md`](outputs/wheel-test-results.md)
**Lines:** `9` | **Role:** Bench measurement log for TRAX's four continuous-rotation wheel servos (`CH8`–`CH11`).
- Documents observed forward/backward pulse widths across `544–2399 µs` and explains why `CH11` (Back right) has `0` (`FULL_OFF`) for reverse in `DEFAULT_CAR_PULSES`.

---

### Remote HTTPS Gateway (`gateway/`)

#### 21. [`gateway/gateway.mjs`](gateway/gateway.mjs)
**Lines:** `213` | **Role:** Zero-dependency Node.js authentication & reverse-proxy server (`createGateway()`).
- **Security Hardening:** Requires an HTTPS `TRAX_SITE_ORIGIN` (or `http://127.0.0.1` for local tests), a private IPv4 `TRAX_ROBOT_IP`, and a password `≥14` chars hashed with `scryptSync` + `timingSafeEqual`. Rate-limits `/login` to `6` attempts/minute, caps concurrent sessions at `16` (`8`-hour lifetime), enforces `Host` and same-origin `Origin` checks on all `POST` and WebSocket upgrades, sets `Cache-Control: no-store`, `X-Content-Type-Options: nosniff`, `Referrer-Policy: same-origin`, and a strict Content Security Policy.
- **Asset & Route Proxying:** Extracts `PAGE` from `Dashboard.h` (injecting `data-trax-gateway` and a **Sign out** form) and `CAMERA_JS` from `CameraPage.h`. Strictly allow-lists TRAX GET/POST endpoints to port `80`, proxies `/frame.jpg` and `/stream` to port `81`, and pipes authenticated `/car-pose` WebSockets to port `82` (tracking sockets per session so `/logout` or expiry immediately destroys them).

#### 22. [`gateway/Start.ps1`](gateway/Start.ps1)
**Lines:** `121` | **Role:** PowerShell 7 Windows launcher for `gateway.mjs` + `ngrok.exe`.
- Supports `-RobotIP`, `-Configure`, and `-SetupOnly`. Saves the ngrok authtoken and TRAX site password encrypted for the current Windows account via DPAPI (`ConvertFrom-SecureString`) in `work/trax-remote-settings.json`.
- Probes `http://<RobotIP>/api/status` to verify firmware `v82+` with `carPoseLink`, generates a minimal `work/trax-ngrok.yml` (`web_addr: false`), starts `node` and `ngrok` with `--inspect=false`, verifies both local (`127.0.0.1:3080`) and public HTTPS endpoints return `401` without a session, and kills both child processes in `finally` on `Ctrl+C`.

#### 23. [`gateway/start-phone.sh`](gateway/start-phone.sh)
**Lines:** `86` | **Role:** Bash launcher for Android Termux (ARM64) or Linux.
- Validates the ngrok HTTPS origin and private IPv4 address via Node, checks firmware `v82+`, prompts silently for the ngrok token and site password (never persisted to disk), configures Termux TLS certs (`SSL_CERT_FILE`), launches `gateway.mjs` and `ngrok`, verifies local and public `401` login protection, and cleans up processes and temp config via `trap cleanup EXIT`.

#### 24. [`gateway/test-gateway.mjs`](gateway/test-gateway.mjs)
**Lines:** `111` | **Role:** Automated end-to-end test suite for `gateway.mjs`.
- Spins up a mock robot HTTP/WebSocket server and verifies unauthenticated `303`/`401` blocking, cross-origin `403` CSRF protection, `__Host-trax-site` secure cookie attributes, `data-trax-gateway` injection, cookie stripping on upstream requests, `/frame.jpg` & `/stream` binary forwarding, `404` on non-allow-listed routes, `/car-pose` WebSocket frame delivery, and immediate WebSocket termination on `/logout`.

---

### Automated Test Suite (`outputs/tests/`)

#### 25. [`outputs/tests/test_dashboard.cjs`](outputs/tests/test_dashboard.cjs)
**Lines:** `244` | **Role:** Node.js `vm` behavioral test for `Dashboard.h`.
- Exercises polling, hardware error formatting (`Camera sensor error 105`), `traxCameraLink` priority & abort on `STOP`, Crawl arming/steering/trim/heading-hold/gait-switch payloads, Crawl ↔ Car transitions, Car ride height, WebSocket `/car-pose` keepalives + HTTP retry fallback, and auto-stop on blur/hide/network failure.

#### 26. [`outputs/tests/test_camera.cjs`](outputs/tests/test_camera.cjs)
**Lines:** `158` | **Role:** Node.js `vm` test for `CameraPage.h` + `FloorDetectorVendor.h`.
- Rasterizes the exact printable SVGs produced by `AR.Dictionary('ARUCO_MIP_36h12')` into `320×240` RGBA buffers and confirms `FLOOR_WORKER_JS` detects IDs `104`, `147`, `218` while ignoring ID `0`.
- Simulates `CAMERA_JS` camera toggling, `traxCameraLink` waiting, single-in-flight request enforcement, 2-frame detection confirmation, `429` rate-limit retention without blanking the canvas, delayed/expired frame transitions, and session teardown.

#### 27. [`outputs/tests/test_calibration_page.cjs`](outputs/tests/test_calibration_page.cjs)
**Lines:** `140` | **Role:** Node.js `vm` test for `CalibrationPage.h`.
- Verifies chassis-raised and joint-clearance safety gates, Car pulse bounds validation (`0` or `544–2400 µs`) + preview/save, leg jog/center/range/rear-sweep/crawl-lift/CH7 detached-horn tests, 8-second wheel diagnostic and wrap tests, held stop/forward calibration, and 4-wheel completion gates.

#### 28. [`outputs/tests/test_safety.py`](outputs/tests/test_safety.py)
**Lines:** `814` | **Role:** C++17 host-compiled firmware safety & kinematics verification.
- Extracts real functions from `TRAX_HTTP_Starter.ino` and headers, compiles them with `g++ -std=c++17 -Wall -Wextra` for both `WHEELS_CALIBRATED = false` and `WHEELS_CALIBRATED = true` against hardware mocks, and asserts: `600 ms` command timeout, `uint32_t` `millis()` wraparound, Wi-Fi recovery behavior and OTA/PCA failure disarms, monotonic sequence rejection, Crawl gait & MPU6050 heading hold, Car pose/steering/pivot/ride-height sequences, calibration isolation/expiry/readback, and NVS persistence.

#### 29. [`outputs/tests/test_network.py`](outputs/tests/test_network.py)
**Lines:** `60` | **Role:** C++17 host-compiled test for `networkTick()`.
- Verifies `15 s` Wi-Fi reconnect pacing, `2 s` HTTP bind-failure retry, listener drop recovery + disarming, IP-change service rebinding, and clean shutdown of HTTP, OTA, camera, and Car WebSocket on disconnect.

---

### Third-Party Licenses (`LICENSES/`)

- **[`LICENSES/CyberCrawlerMPY-AGPL-3.0.txt`](LICENSES/CyberCrawlerMPY-AGPL-3.0.txt)** (`544` lines) — GNU AGPL-3.0 license accompanying the upstream CyberCrawlerMPY gait and vehicle steering references.
- **[`LICENSES/js-aruco2-LICENSE.txt`](LICENSES/js-aruco2-LICENSE.txt)** (`112` lines) — MIT/BSD license and notices for vendored `js-aruco2 2.0.0`.

---

## 🧮 Core Algorithms, Kinematics & Mathematics

### 1. Crawl Gait Kinematics (`CrawlGait.h`)

| Gait | Upstream Phase Offsets (`FR, BR, BL, FL`) | Swing Fraction | Min Swing Time | Behavior |
| --- | --- | --- | --- | --- |
| **Single** | `{0.00, 0.25, 0.50, 0.75}` | `0.25` | `0.40 s` | Classic one-leg-at-a-time static stability |
| **Walk** | `{0.00, 0.25, 0.50, 0.75}` | `0.25` | `0.40 s` | Same phase table as Single (matches CyberCrawlerMPY) |
| **Ripple** | `{0.00, 0.75, 0.50, 0.25}` | `0.25` | `0.32 s` | Faster alternate wave; auto-switches to **Trot** for in-place turns |
| **Trot** | `{0.00, 0.50, 0.00, 0.50}` | `0.50` | `0.40 s` | Simultaneous diagonal pairs (`FR+BL`, `BR+FL`) |

- **Input Conditioning:** Deadzone `d = 150 / 2048` on normalized `[-1, 1]` axes; slew-limited at `±3.0 / s` (forward) and `±4.0 / s` (turn).
- **Cadence Progression:** `cadence = min(1.25, swing / minimumSwingSeconds) * sqrt(min(1, hypot(forward, turn)))`.
- **Swing Phase (`legPhase >= 1 - swing`):**
  - Lift profile: `liftOffset = liftTravel[leg] * 0.5 * (1 - cos(π * min(step, 1 - step) / 0.32))` (`45°` for BL/FR, `60°` for FL/BR).
  - Yaw return: `yaw = -cos(π * clamp((step - 0.18) / 0.64, 0, 1))`.
- **Stance Phase (`legPhase < 1 - swing`):**
  - Ground push: `yaw = cos(π * sqrt(step))`, producing constant-speed foot retraction at mid-stance.
- **Differential Stride, Trim & Heading Assist:** `stride = clamp(forward + (left ? -strideTurn : +strideTurn), -1, 1)` where `strideTurn = turn + clamp(headingTurn, -0.75 * |forward|, +0.75 * |forward|)`. When moving straight with non-zero `straightTrim`, the faster side's stride is scaled by `1 - |straightTrim| / 100`.

### 2. MPU6050 Yaw Heading Hold (`CrawlHeading.h`)

- **Calibration (while disarmed):** Averages `48` stationary readings (`25 ms` apart) where `|a| ∈ [0.9, 1.1] g` and `|ω| <= 24 °/s`, yielding unit vertical vector `u = ā / ||ā||` and gyro zero-rate bias `b = ω̄`.
- **Yaw Integration & Control Law:**
  - Vertical yaw rate: `rate = u · (ω - b)` (`°/s`).
  - Relative heading: `heading = clamp(heading + rate * dt, -30°, +30°)`.
  - Integral term: `integral = clamp(integral + 0.003 * heading * dt, -0.15, +0.15)`.
  - Steering output: `command = clamp(-0.022 * heading - 0.004 * rate - integral, -0.38, +0.38)`.

### 3. Car Steering Geometry & PCA9685 PWM Conversion

- **Ackermann Counter-Steering:** `carYaw[leg] = CAR_YAW_BASE[leg] + steeringDirection[leg] * carSteeringOffset`, where `CAR_YAW_BASE = {140, 62, 130, 43}`, `steeringDirection = {+1, -1, -1, +1}`, and `carSteeringOffset ∈ [-15°, +15°]`.
- **Leg Angle → Microseconds:** `us = 1500 + (angle - 90) * 1978 / 180`.
- **Microseconds → PCA9685 12-Bit Ticks:** `ticks = (us * 25 + (prescale + 1) / 2) / (prescale + 1)` (derived from the PCA9685 internal `25 MHz` clock, where `1 tick = (prescale + 1) / 25 µs`).
- **Stop Output:** Always sets `ticks = 4096` (PCA9685 `FULL_OFF` bit `0x1000`) rather than a `1500 µs` hold pulse, eliminating continuous-rotation servo creep.

---

## 🎛️ Operations & Feature Reference

### Crawl Mode
- Use **Switch to Crawl** or **Switch to Car** while armed and stationary (~2 s leg-by-leg transition at normal height). **STOP** disarms and cancels any transition immediately.
- Choose **Single**, **Walk**, **Ripple**, or **Trot** before arming or between moves.
- Use **Steering angle** (`-15°..+15°`) + **Center** to curve while holding Forward/Back, or hold **Forward left / Forward right** for an arc.
- Open **Crawl trim** to fine-tune straight-line tracking (saved in `localStorage`).
- Enable **Hold heading** once MPU6050 reports **Ready** (keep TRAX still while disarmed); center steering and hold Forward/Back to lock heading.

### Car Mode
- Use **High**, **Normal**, or **Low** while stopped to adjust ride height.
- Hold a forward diagonal or adjust the steering slider while driving Forward/Back for front/rear counter-steering.
- Hold **Left** or **Right** to pivot in place (rotators center to `CAR_YAW_BASE` first, then wheels counter-rotate). With `DEFAULT_CAR_PULSES`, right pivot leaves `CH11` (rear-right) off because its reverse pulse is `0`.

### Servo Setup (`/calibrate`)
- Support the chassis with all four wheels clear of the ground, check the confirmation box, and click **Begin calibration**.
- Use **Car drive calibration** to tune and preview `f0..f3` / `b0..b3` in 2-second bursts before saving to NVS.
- Use **Individual wheel setup** to find exact stop/forward/reverse pulses, run 8-second diagnostics, or commit a full 4-wheel NVS profile.
- Use **Leg setup and tests** to jog, center for horn fitting (switch off servo power before attaching horns), run `20°–160°` / `30°–150°` range sweeps, verify CH5/CH7 crawl lift, or run the detached-horn CH7 Arduino test.

### Camera & Fourth-Floor Landmarks
- Click **Show camera** on the dashboard for the live `320×240` JPEG feed on port `81` (auto-falls back to `160×120` on raw-only sensors or DRAM-only boards).
- Open **Print fourth-floor markers** (`/floor-markers`) and print **Entrance (104)**, **Hallway (147)**, and **Turn (218)** at actual size with their white borders intact. Place them flat near camera height; the browser worker highlights and labels each landmark after two consecutive detections and retains the last sighting once out of view.

---

## 🔌 HTTP & WebSocket API Reference

### Port 80 — Controller & Calibration

| Method | Endpoint | Parameters / Behavior |
| --- | --- | --- |
| `GET` | `/` | Main TRAX controller dashboard (`Dashboard.h`) |
| `GET` | `/calibrate` | Servo Setup workbench (`CalibrationPage.h`) |
| `GET` | `/camera.js`, `/floor-markers`, `/floor-markers.js`, `/floor-worker.js`, `/aruco.js` | Camera client, printable marker sheets, Web Worker, and vendored `js-aruco2` |
| `GET` | `/api/status` | Full JSON telemetry (`version`, `wifiSleep`, `httpListening`, `uptimeMs`, `rssi`, `resetReason`, `brownoutReset`, `armed`, `mode`, `crawlGait`, `crawlSettling`, `poseChanging`, `carReady`, `carTestedPulses`, `carCenteredJoints`, `carPoseStep`, `carPoseLink`, `lastCarStop*`, `calibrated`, `pca`, `mpu`, `cameraReady`, `camera*FlipApplied`, `cameraInitError`, `cameraServerError`, `headingReady`, `headingActive`, `ip`, `lease`, `throttle`, `steer`) |
| `POST` | `/api/arm` | `mode=crawl\|car\|wheels`, `ready=yes` (required for `crawl`/`car`), optional `gait`, `testPulses=no` → returns `lease` (`409` if busy, `423` if wheels uncalibrated, `503` if PCA/Wi-Fi/OTA blocked) |
| `POST` | `/api/drive` | `lease`, monotonic `seq` (`1..9999999`), `t` (`-40..40`), `s` (`-40..40`), optional `trim`, `crawlTrim`, `heading=yes`, `axle` (`-15..15`), or stationary pose args `height` (`-1..1`), `mode` (`crawl\|car`), `gait` |
| `POST` | `/api/stop`, `/api/disarm` | Immediate `allOff()` disarm and lease invalidation; optional `source` audit tag |
| `GET` | `/api/cal/diagnostics` | Live PCA9685 register readbacks (`mode1`, `mode2`, `prescale`, `currentOn`, `currentOff`) and `calAudit` fields |
| `POST` | `/api/cal/start` | `raised=yes` → starts exclusive calibration lease (`180 s` idle / `15 min` max) |
| `POST` | `/api/cal/car-drive` | `session`, `seq`, `command=forward\|backward\|left\|right\|save`, `f0..f3`, `b0..b3` (`0` or `544..2400`) |
| `POST` | `/api/cal/leg` | `session`, `seq`, `clear=yes`, `mode=jog\|center\|center-all\|range\|crawl-lift\|servo-write`, `channel` (`0..7`), `hornDetached=yes` (for `servo-write` on `CH7`) |
| `POST` | `/api/cal/test` | `session`, `seq`, `wheel` (`0..3`), `mode=neutral\|forward\|pulse\|wrap`, `neutral`/`dir`/`strength`/`pulse`/`hold=yes`/`diagnostic=yes` |
| `POST` | `/api/cal/hold` | `session`, `seq`, `action=keep\|release` for held wheel tests |
| `POST` | `/api/cal/save` | `session`, `wheel`, `neutral`, `dir`, `stopped=yes`, `forward=yes`, optional `forwardPulse`/`reversePulse` |
| `POST` | `/api/cal/finish` | `session` → commits all 4 confirmed wheels (`mask == 15`) to NVS and disarms |

### Port 81 — Camera & Port 82 — Car Pose Keepalive

| Port | Protocol & Path | Behavior |
| --- | --- | --- |
| `81` | `GET /frame.jpg` | Single JPEG snapshot (`120 ms` rate limit → `429`; paused → `503`; same-origin CORS) |
| `81` | `GET /stream` | `500 ms` burst of 4-byte big-endian length-prefixed JPEGs at `90 ms` intervals |
| `82` | `WS /car-pose` | Same-origin WebSocket; send `<lease>` text frame → replies `"posing"` or `"ready"` and refreshes watchdog |

---

## 🚀 Build, Flash & Remote Gateway

### 1. Build & Flash Firmware

1. Copy [`outputs/TRAX_HTTP_Starter/Secrets.example.h`](outputs/TRAX_HTTP_Starter/Secrets.example.h) to `outputs/TRAX_HTTP_Starter/Secrets.h` and set your local `WIFI_SSID`, `WIFI_PASS`, and `OTA_PASS`.
2. Open [`outputs/TRAX_HTTP_Starter/TRAX_HTTP_Starter.ino`](outputs/TRAX_HTTP_Starter/TRAX_HTTP_Starter.ino) in Arduino IDE:
   - **Board:** `AI Thinker ESP32-CAM` (Arduino ESP32 core `3.3.3`)
   - **Partition Scheme:** `Default`
   - **Library:** `Adafruit PWM Servo Driver Library`
3. On Windows, compile and verify the OTA binary fits inside the `1,310,720`-byte (`0x140000`) OTA slot:

```powershell
./outputs/Build.ps1
```

*(For the standalone [`SG90_WiFi_Test.ino`](outputs/SG90_WiFi_Test/SG90_WiFi_Test.ino) bench sketch, copy its `Secrets.example.h` to `Secrets.h` and install `ESP32Servo`.)*

### 2. Remote Controller — Windows

Install the [ngrok agent](https://ngrok.com/download/windows) on your `PATH`, or place `ngrok.exe` at `work/ngrok-agent/ngrok.exe`. From **PowerShell 7**:

```powershell
./gateway/Start.ps1 -RobotIP <TRAX-IP>
```

- On first run (or with `-Configure`), prompts for your assigned ngrok HTTPS domain, authtoken (with `tunnel:start`), and a TRAX site password (`≥14` chars), encrypting the token and password with Windows DPAPI in `work/trax-remote-settings.json`.
- Use `-SetupOnly` to save credentials without starting. Re-run with the new `-RobotIP` if your hotspot reassigns TRAX's IP.
- Keep the terminal open while driving remotely; `Ctrl+C` cleanly stops both `gateway.mjs` and `ngrok`. Requires firmware **v82+**.

### 3. Remote Controller — Android Phone Hotspot (Termux)

Install [Termux](https://f-droid.org/packages/com.termux/) on an ARM64 Android phone, enable mobile data + hotspot, confirm TRAX opens locally in the phone browser, and install the gateway + ARM64 ngrok agent:

```bash
pkg install nodejs-lts git curl openssl libc++ ca-certificates
git clone --depth 1 https://github.com/Mohamxd777/TRAX.git
cd TRAX
mkdir -p work/ngrok-agent
curl -fLo work/ngrok-agent/ngrok.tgz https://bin.ngrok.com/c/bNyj1mQVY4c/ngrok-v3-stable-linux-arm64.tgz
tar -xzf work/ngrok-agent/ngrok.tgz -C work/ngrok-agent
work/ngrok-agent/ngrok version
```

Start the gateway with wake-lock enabled (enter ngrok token and site password at the hidden prompts):

```bash
termux-wake-lock
TRAX_NGROK_PATH="$PWD/work/ngrok-agent/ngrok" bash gateway/start-phone.sh https://your-ngrok-domain 192.168.43.123
```

Verify access from a separate internet connection with the phone screen locked. Press `Ctrl+C` to stop and run `termux-wake-unlock` when finished.

---

## ✅ Automated Checks

With **Node.js**, **Python**, and a C++17-capable **`g++`** on your `PATH`, run all six verification suites from the repository root:

```bash
node outputs/tests/test_dashboard.cjs
node outputs/tests/test_camera.cjs
node outputs/tests/test_calibration_page.cjs
node gateway/test-gateway.mjs
python outputs/tests/test_safety.py
python outputs/tests/test_network.py
```

---

## 📜 Licenses & Attribution

- **Quadruped Gait & Vehicle Steering Geometry:** Adapted from [CyberCrawlerMPY](https://github.com/Teraen/CyberCrawlerMPY) ([`LICENSES/CyberCrawlerMPY-AGPL-3.0.txt`](LICENSES/CyberCrawlerMPY-AGPL-3.0.txt)).
- **Browser ArUco Marker Generation & Detection:** Vendored [js-aruco2 2.0.0](https://github.com/damianofalcioni/js-aruco2) ([`LICENSES/js-aruco2-LICENSE.txt`](LICENSES/js-aruco2-LICENSE.txt)).
