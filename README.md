# Bad Posture Detector with Telegram Alerts

A real-time posture monitoring system built on the **M5Stack AtomS3**. It uses the onboard IMU (accelerometer) to detect forward bending, displays a visual bubble level on the screen, and sends **Telegram notifications** when poor posture is sustained for too long.

## How It Works

### 1. Accelerometer Readings & Smoothing

The AtomS3's built-in IMU continuously reads 3-axis acceleration (`accX`, `accY`, `accZ`) at ~20 Hz. Raw accelerometer data is noisy, so a **first-order low-pass (exponential) filter** smooths it:

```
smoothX = α × accX + (1 − α) × smoothX
```

The constant `ALPHA = 0.2` means each new reading contributes only 20% to the filtered value, while 80% comes from the previous smoothed value. This removes jitter while still responding to real movement.

### 2. Pitch Angle Calculation

The **pitch angle** (forward/backward tilt) is computed from the raw accelerometer using:

```
pitchAngle = atan2(accY, √(accX² + accZ²)) × 180 / π
```

This gives the angle in degrees between the device's Y-axis and the horizontal plane. When you tilt forward (e.g., slouching), this angle increases.

### 3. Posture Detection (Thresholds & Timing)

The system uses a **two-stage trigger** to avoid false positives:

| Parameter               | Default   | Purpose                                                |
| ----------------------- | --------- | ------------------------------------------------------ |
| `BEND_THRESHOLD`        | 30°       | Pitch angle beyond which posture is considered "bad"   |
| `BEND_TIME_THRESHOLD`   | 3 seconds | How long bad posture must be sustained before alerting |
| `NOTIFICATION_INTERVAL` | 5 minutes | Minimum time between repeated Telegram alerts          |

The logic:

1. If `|pitchAngle| > 30°` → bad posture detected, start a timer.
2. If bad posture continues for **3 seconds** → send a Telegram alert.
3. After sending, wait at least **5 minutes** before sending another alert (to avoid spam).
4. If posture returns to good at any point, the timer resets.

### 4. Bubble Level Display

The screen shows a graphical **bubble level** — a bubble (circle) inside a ring:

- The **bubble position** maps the filtered tilt (`tiltX`, `tiltY`) into pixel coordinates, scaled by `LEVEL_RADIUS × 2`.
- The bubble is **clamped** to stay within the outer circle using vector normalization when its distance from center exceeds the boundary.
- **Color coding**: the bubble turns **cyan** for good posture and **red** when bad posture is detected.
- A **green crosshair and target circle** at the center show the "level" reference point.
- The current **pitch angle** is displayed at the bottom.
- A **green dot** in the top-left corner indicates WiFi is connected.

### 5. Calibration

Press **Button A** (the main button on the AtomS3) to **calibrate**. This stores the current smoothed tilt as the zero-reference offsets (`offsetX`, `offsetY`). This lets you set your "good posture" baseline in whatever position the device is mounted.

### 6. Telegram Notifications

When bad posture is sustained beyond the time threshold, the device sends an HTTP POST to the [Telegram Bot API](https://core.telegram.org/bots/api):

```
POST https://api.telegram.org/bot<TOKEN>/sendMessage
Body: {"chat_id": "<ID>", "text": "⚠️ Posture Alert! Please straighten your back."}
```

A **shake test** is also built in: shaking the device hard (total acceleration > 2g) sends a test message to verify the Telegram connection is working.

## Hardware

- **M5Stack AtomS3** — ESP32-S3 with built-in IMU (MPU6886), 0.85" LCD display, button, WiFi

## Setup

### 1. Get a Telegram Bot Token

1. Open Telegram and message [@BotFather](https://t.me/BotFather).
2. Send `/newbot` and follow the prompts.
3. Copy the **bot token** you receive.
4. Send a message to your new bot, then visit `https://api.telegram.org/bot<YOUR_TOKEN>/getUpdates` to find your **chat ID**.

### 2. Configure Credentials

Edit `src/main.cpp` and update these lines with your own values:

```cpp
const char* ssid     = "YOUR_WIFI_SSID";
const char* password = "YOUR_WIFI_PASSWORD";
const char* botToken = "YOUR_BOT_TOKEN";
const char* chatID   = "YOUR_CHAT_ID";
```

### 3. Build & Upload

This project uses [PlatformIO](https://platformio.org/). With the PlatformIO extension in VS Code:

1. Open the project folder.
2. Click **Upload** (or run `platformio run --target upload`).
3. Open the Serial Monitor at 115200 baud to see debug output.

## Usage

1. **Power on** — the device connects to WiFi (status shown on screen).
2. **Mount or hold** the device on your back/neck/desk in your "good posture" position.
3. **Press Button A** to calibrate — this sets the current orientation as the reference.
4. **Tilt forward** (simulating slouching) — the bubble moves, and after 3 seconds of bad posture the screen turns red and a Telegram message is sent.
5. **Shake the device** to send a test Telegram message and verify connectivity.

## Project Structure

```
├── platformio.ini      # PlatformIO config (board, libs, build flags)
├── src/
│   └── main.cpp        # All application code
└── README.md
```

## Dependencies

Defined in `platformio.ini`:

- **M5Unified** (`^0.1.16`) — unified library for M5Stack devices (display, IMU, buttons)
- **WiFi** / **HTTPClient** — ESP32 Arduino core libraries (included automatically)
