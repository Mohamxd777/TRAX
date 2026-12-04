# TRAX

ESP32-CAM firmware for the TRAX wheeled and legged robot. The web controller supports Crawl, Car, and Wheels only modes. Servo Setup provides joint tests and wheel calibration.

## Build

Copy `outputs/TRAX_HTTP_Starter/Secrets.example.h` to `Secrets.h` in the same directory and fill in your Wi-Fi and OTA settings locally. Open `outputs/TRAX_HTTP_Starter/TRAX_HTTP_Starter.ino` in Arduino IDE, select **AI Thinker ESP32-CAM** with the default partition scheme, and install **Adafruit PWM Servo Driver Library**. The firmware uses the Arduino ESP32 core 3.3.3.

On Windows, `outputs/Build.ps1` builds the sketch with an installed Arduino IDE and checks the OTA image size.

## Checks

With Node.js, Python, and a C++17-capable `g++` on your path, run these commands from the repository root.

```text
node outputs/tests/test_dashboard.cjs
node outputs/tests/test_calibration_page.cjs
python outputs/tests/test_safety.py
python outputs/tests/test_network.py
```

## Crawl

Use **Switch to Crawl** or **Switch to Car** while armed and stationary. TRAX stops the wheels and lifts, turns, then lowers each leg before taking another drive command. The live transition takes about two seconds at normal height. Stop disarms the robot and cancels any transition.

Choose a gait before arming or between moves. Single and Walk use the same one-leg sequence in the [original CyberCrawler firmware](https://github.com/Teraen/CyberCrawlerMPY). Ripple uses a different one-leg sequence and Trot lifts diagonal pairs. The speed slider controls gait cadence and stride. Hold Left or Right to turn in place with the selected gait, or hold a forward diagonal to crawl along an arc. TRAX keeps the original footfall order and stance curve, with a minimum 400 ms swing window for lifting, returning, and planting each foot. The gait calculation runs without IMU leveling.

Set **Steering angle** to curve while holding Forward or Back, and tap **Center** to steer straight. Crawl uses the selected angle to adjust the left and right stride while applying your crawl trim.

## Car

Use **High**, **Normal** or **Low** while stopped to set ride height. Hold a forward diagonal for a curve, or adjust the steering slider while holding Forward or Back. Car uses the front/rear steering geometry from the upstream [vehicle mode](https://github.com/Teraen/CyberCrawlerMPY/blob/main/CyberCrawler/modes/vehicle.py) around the calibrated Car pose.

Hold **Left** or **Right** to pivot with the wheels. The leg rotators center before the wheels counter-rotate. The saved forward and reverse pulses control each wheel. With the default calibration, the right pivot leaves the rear-right wheel off because its reverse pulse is zero.

The upstream project’s [AGPL-3.0 license](LICENSES/CyberCrawlerMPY-AGPL-3.0.txt) is included for reference.
