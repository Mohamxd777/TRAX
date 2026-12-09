# TRAX

ESP32-CAM firmware for the TRAX wheeled and legged robot. The web controller supports Crawl, Car, and Wheels only modes. Servo Setup provides joint tests and wheel calibration.

## Build

Copy `outputs/TRAX_HTTP_Starter/Secrets.example.h` to `Secrets.h` in the same directory and fill in your Wi-Fi and OTA settings locally. Open `outputs/TRAX_HTTP_Starter/TRAX_HTTP_Starter.ino` in Arduino IDE, select **AI Thinker ESP32-CAM** with the default partition scheme, and install **Adafruit PWM Servo Driver Library**. The firmware uses the Arduino ESP32 core 3.3.3.

On Windows, `outputs/Build.ps1` builds the sketch with an installed Arduino IDE and checks the OTA image size.

## Remote controller

The optional gateway serves the TRAX controller, camera and Car connection behind a site password. Run it on a Windows computer or Android phone that can reach TRAX over local Wi-Fi and stay online. Use the assigned HTTPS domain and an agent authtoken or access token with `tunnel:start` from your [ngrok dashboard](https://dashboard.ngrok.com/).

### Windows

Install the [ngrok agent](https://ngrok.com/download/windows) on your PATH, or place the official executable at `work/ngrok-agent/ngrok.exe`. From PowerShell 7 run `./gateway/Start.ps1 -RobotIP <TRAX-IP>`. The local prompt asks for the assigned domain, authtoken and site password on first use. Windows encrypts the token and password in the ignored `work/trax-remote-settings.json` file for the current account. Add `-Configure` to change those settings. Run the script again with TRAX’s current IP if the hotspot assigns a new address.

Keep the gateway window running while using the HTTPS site. Ctrl+C stops the tunnel. The gateway listens on loopback, checks the session on every controller and video request, and closes that session’s Car connection on sign-out. Use firmware v82 or newer, which includes the live camera and persistent Car connection.

### Android phone hotspot

On an ARM64 phone, install [Termux](https://f-droid.org/packages/com.termux/). Turn on mobile data and the hotspot, then confirm the local TRAX controller opens in the phone’s browser. Use the IPv4 address shown for the robot by the hotspot. In Termux, install the gateway from this repository and extract the official Linux ARM64 ngrok agent.

```bash
pkg install nodejs-lts git curl openssl libc++ ca-certificates
git clone --depth 1 https://github.com/Mohamxd777/TRAX.git
cd TRAX
mkdir -p work/ngrok-agent
curl -fLo work/ngrok-agent/ngrok.tgz https://bin.ngrok.com/c/bNyj1mQVY4c/ngrok-v3-stable-linux-arm64.tgz
tar -xzf work/ngrok-agent/ngrok.tgz -C work/ngrok-agent
work/ngrok-agent/ngrok version
```

Start the gateway with your assigned HTTPS domain and TRAX’s current local IPv4 address. Enter the token and site password at the hidden prompts. Enter both again whenever you restart the phone gateway.

```bash
termux-wake-lock
TRAX_NGROK_PATH="$PWD/work/ngrok-agent/ngrok" bash gateway/start-phone.sh https://your-ngrok-domain 192.168.43.123
```

Leave Termux running and the phone connected to TRAX. Test the site from a separate internet connection and check that it stays reachable with the phone’s screen locked. Ctrl+C stops the gateway. Run `termux-wake-unlock` when you finish.

## Checks

With Node.js, Python, and a C++17-capable `g++` on your path, run these commands from the repository root.

```text
node outputs/tests/test_dashboard.cjs
node outputs/tests/test_camera.cjs
node outputs/tests/test_calibration_page.cjs
node gateway/test-gateway.mjs
python outputs/tests/test_safety.py
python outputs/tests/test_network.py
```

## Crawl

Use **Switch to Crawl** or **Switch to Car** while armed and stationary. TRAX stops the wheels and lifts, turns, then lowers each leg before taking another drive command. The live transition takes about two seconds at normal height. Stop disarms the robot and cancels any transition.

Choose a gait before arming or between moves. Single and Walk use the same one-leg sequence in the [original CyberCrawler firmware](https://github.com/Teraen/CyberCrawlerMPY). Ripple travels with a different one-leg sequence and a 320 ms minimum swing. Trot lifts diagonal pairs. Ripple also uses diagonal pairs for its in-place turns. The speed slider controls gait cadence and stride. Hold a forward diagonal to crawl along an arc.

Set **Steering angle** to curve while holding Forward or Back, and tap **Center** to steer straight. Crawl uses the selected angle to adjust the left and right stride while applying your crawl trim.

For **Hold heading**, leave TRAX upright and still while disarmed until the MPU6050 shows **Ready**. Enable the checkbox, center the steering angle, and hold Forward or Back. TRAX uses the heading at the start of that move and adjusts the left and right stride. Manual steering releases heading hold. The gyro estimates relative yaw over a run, so its heading can drift over time.

## Car

Use **High**, **Normal** or **Low** while stopped to set ride height. Hold a forward diagonal for a curve, or adjust the steering slider while holding Forward or Back. Car uses the front/rear steering geometry from the upstream [vehicle mode](https://github.com/Teraen/CyberCrawlerMPY/blob/main/CyberCrawler/modes/vehicle.py) around the calibrated Car pose.

Hold **Left** or **Right** to pivot with the wheels. The leg rotators center before the wheels counter-rotate. The saved forward and reverse pulses control each wheel. With the default calibration, the right pivot leaves the rear-right wheel off because its reverse pulse is zero.

The upstream project’s [AGPL-3.0 license](LICENSES/CyberCrawlerMPY-AGPL-3.0.txt) is included for reference.

## Underside IR sensors

The controller displays front, left, and back digital IR readings. These readings leave steering and motor control manual.

1. Switch off all power. Trace each module's digital OUT wire to the controller and record which GPIO it reaches. Confirm each output is 3.3 V compatible before powering the car. This build accepts GPIO 2, 12, and 15. They affect boot, so confirm the existing wiring permits normal startup.
2. In your local `Secrets.h`, define `TRAX_IR_FRONT_PIN`, `TRAX_IR_LEFT_PIN`, and `TRAX_IR_BACK_PIN` with the verified GPIO numbers. Omit any unknown input or set it to `-1`. The default is active-low. Set `#define TRAX_IR_ACTIVE_LOW false` if the modules are active-high.
3. With power off, support the car so its wheels and legs have clearance. If the actuators have a separately switched supply, leave that supply off. Flash the firmware, power the controller, and keep it disarmed.
4. Slide a piece of matte paper under one sensor at a time at the normal floor distance. Check that only the corresponding dashboard reading changes and that it returns when you remove the paper. Repeat with light and dark surfaces to see what each sensor detects. The status API reports `irFront`, `irLeft`, and `irBack` as booleans or `null` for unconfigured inputs.

## Camera and fourth-floor landmarks

Open **Show camera** on the TRAX controller. It shows a JPEG feed next to the drive buttons, normally at 320×240. For sensors that only provide raw frames, TRAX converts them to JPEG and can fall back to 160×120. The camera uses port 81 on the same ESP32, with one outstanding frame per browser. The drive controls and OTA keep their original ports. Camera initialization failure leaves the drive controller available.

Use **Print fourth-floor markers** to print the three ArUco markers at actual size. Place **Entrance** (104), **Hallway** (147), and **Turn** (218) at the corresponding locations, flat and near camera height. A browser worker checks the video for those markers and labels the fourth-floor landmark after two detections. Once the marker leaves view, the controller displays the last sighting. Recognition uses the physical markers and runs locally with no internet download.

The browser detector is [js-aruco2 2.0.0](https://github.com/damianofalcioni/js-aruco2). Its [license and notices](LICENSES/js-aruco2-LICENSE.txt) accompany the vendored source.
