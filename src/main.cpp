#include <M5Unified.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include "credentials.h" // WiFi & Telegram secrets (git-ignored, see credentials_template.h)

// Bubble level parameters
const int BUBBLE_RADIUS = 8;
const int LEVEL_RADIUS = 50;
int centerX, centerY;

// Accelerometer data
float accX, accY, accZ;

// Smoothing parameters
const float ALPHA = 0.2; // Low-pass filter coefficient
float smoothX = 0, smoothY = 0;

// Calibration offsets
float offsetX = 0, offsetY = 0;

// Posture monitoring
const float BEND_THRESHOLD = 30.0; // degrees - adjust as needed
const unsigned long BEND_TIME_THRESHOLD = 3000; // 3 seconds
const unsigned long NOTIFICATION_INTERVAL = 300000; // 5 minutes
unsigned long bendStartTime = 0;
unsigned long lastNotificationTime = 0;
bool isBending = false;
bool wifiConnected = false;
int badPostureCount = 0; // Number of times bad posture was detected

String getSuffix(int n) {
    if (n % 100 >= 11 && n % 100 <= 13) return "th";
    switch (n % 10) {
        case 1: return "st";
        case 2: return "nd";
        case 3: return "rd";
        default: return "th";
    }
}

void sendTelegramMessage(String message) {
    if (!wifiConnected) {
        Serial.println("Cannot send - WiFi not connected");
        return;
    }
    
    HTTPClient http;
    String url = "https://api.telegram.org/bot" + String(botToken) + "/sendMessage";
    
    Serial.println("Sending to: " + url);
    
    http.begin(url);
    http.addHeader("Content-Type", "application/json");
    
    String payload = "{\"chat_id\":\"" + String(chatID) + "\",\"text\":\"" + message + "\"}";
    Serial.println("Payload: " + payload);
    
    int httpResponseCode = http.POST(payload);
    
    Serial.println("Response code: " + String(httpResponseCode));
    
    if (httpResponseCode > 0) {
        String response = http.getString();
        Serial.println("Response: " + response);
        Serial.println("Notification sent: " + message);
    } else {
        Serial.println("Error sending notification - HTTP code: " + String(httpResponseCode));
    }
    
    http.end();
}

void drawBubbleLevel(float tiltX, float tiltY, float pitchAngle, bool badPosture) {
    M5.Display.fillScreen(TFT_BLACK);
    
    // Draw outer circle (level boundary)
    M5.Display.drawCircle(centerX, centerY, LEVEL_RADIUS, TFT_WHITE);
    M5.Display.drawCircle(centerX, centerY, LEVEL_RADIUS - 1, TFT_DARKGREY);
    
    // Draw center cross
    M5.Display.drawLine(centerX - 10, centerY, centerX + 10, centerY, TFT_GREEN);
    M5.Display.drawLine(centerX, centerY - 10, centerX, centerY + 10, TFT_GREEN);
    
    // Draw center circle (target)
    M5.Display.drawCircle(centerX, centerY, 15, TFT_GREEN);
    
    // Calculate bubble position based on tilt
    int bubbleX = centerX + (int)(tiltX * LEVEL_RADIUS * 2);
    int bubbleY = centerY + (int)(tiltY * LEVEL_RADIUS * 2);
    
    // Constrain bubble within the level circle
    int dx = bubbleX - centerX;
    int dy = bubbleY - centerY;
    float distance = sqrt(dx * dx + dy * dy);
    
    if (distance > LEVEL_RADIUS - BUBBLE_RADIUS) {
        float scale = (LEVEL_RADIUS - BUBBLE_RADIUS) / distance;
        bubbleX = centerX + (int)(dx * scale);
        bubbleY = centerY + (int)(dy * scale);
    }
    
    // Draw bubble with color based on posture
    uint16_t bubbleColor = badPosture ? TFT_RED : TFT_CYAN;
    M5.Display.fillCircle(bubbleX, bubbleY, BUBBLE_RADIUS, bubbleColor);
    M5.Display.fillCircle(bubbleX - 2, bubbleY - 2, BUBBLE_RADIUS - 4, TFT_WHITE);
    
    // Display pitch angle
    M5.Display.setTextSize(1);
    char buffer[50];
    sprintf(buffer, "Pitch: %.1f°", pitchAngle);
    M5.Display.drawString(buffer, centerX, M5.Display.height() - 15);
    
    // Posture warning
    if (badPosture) {
        M5.Display.setTextColor(TFT_RED);
        M5.Display.drawString("STRAIGHTEN UP!", centerX, 15);
        M5.Display.setTextColor(TFT_WHITE);
    } else {
        M5.Display.setTextColor(TFT_GREEN);
        M5.Display.drawString("Good Posture", centerX, 15);
        M5.Display.setTextColor(TFT_WHITE);
    }
    
    // WiFi status
    if (wifiConnected) {
        M5.Display.fillCircle(5, 5, 3, TFT_GREEN);
    }
}

void setup() {
    auto cfg = M5.config();
    M5.begin(cfg);
    
    M5.Display.setRotation(1);
    M5.Display.fillScreen(TFT_BLACK);
    M5.Display.setTextColor(TFT_WHITE);
    M5.Display.setTextDatum(middle_center);
    
    centerX = M5.Display.width() / 2;
    centerY = M5.Display.height() / 2;
    
    // Initialize IMU
    M5.Imu.begin();
    
    Serial.begin(115200);
    Serial.println("Posture Monitor Started");
    
    // Connect to WiFi
    M5.Display.drawString("Connecting WiFi...", centerX, centerY);
    WiFi.begin(ssid, password);
    
    int attempts = 0;
    while (WiFi.status() != WL_CONNECTED && attempts < 20) {
        delay(500);
        Serial.print(".");
        attempts++;
    }
    
    if (WiFi.status() == WL_CONNECTED) {
        wifiConnected = true;
        Serial.println("\nWiFi Connected!");
        M5.Display.fillScreen(TFT_BLACK);
        M5.Display.drawString("WiFi Connected!", centerX, centerY);
        delay(1000);
    } else {
        Serial.println("\nWiFi Failed!");
        M5.Display.fillScreen(TFT_BLACK);
        M5.Display.drawString("WiFi Failed", centerX, centerY);
        delay(2000);
    }
}

void loop() {
    M5.update();
    
    unsigned long currentTime = millis();
    
    // Check for button press to calibrate
    if (M5.BtnA.wasPressed()) {
        offsetX = smoothX;
        offsetY = smoothY;
        Serial.println("Calibrated!");
        M5.Display.fillScreen(TFT_BLACK);
        M5.Display.drawString("Calibrated!", centerX, centerY);
        delay(500);
    }
    
    // Read accelerometer data
    M5.Imu.getAccel(&accX, &accY, &accZ);
    
    // Apply low-pass filter for smoothing
    smoothX = ALPHA * accX + (1 - ALPHA) * smoothX;
    smoothY = ALPHA * accY + (1 - ALPHA) * smoothY;
    
    // TEST MODE: Detect shake (quick movement) to send test message
    float totalAccel = sqrt(accX * accX + accY * accY + accZ * accZ);
    static unsigned long lastShakeTest = 0;
    if (totalAccel > 2.0 && currentTime - lastShakeTest > 3000) {  // Shake detected
        sendTelegramMessage("🧪 Test message - Telegram connection works!");
        lastShakeTest = currentTime;
        M5.Display.fillScreen(TFT_BLACK);
        M5.Display.drawString("Test Sent!", centerX, centerY);
        delay(1000);
        Serial.println("Shake detected - test message sent!");
    }
    
    // Apply calibration offsets
    float tiltX = smoothX - offsetX;
    float tiltY = smoothY - offsetY;
    
    // Calculate pitch angle (forward/backward tilt)
    // Assuming device is worn/placed to measure forward bending
    float pitchAngle = atan2(accY, sqrt(accX * accX + accZ * accZ)) * 180.0 / PI;
    
    // Check for bad posture (bending forward too much)
    bool badPosture = abs(pitchAngle) > BEND_THRESHOLD;
    
    if (badPosture) {
        if (!isBending) {
            // Just started bending
            bendStartTime = currentTime;
            isBending = true;
        } else if (currentTime - bendStartTime > BEND_TIME_THRESHOLD) {
            // Been bending for too long
            if (currentTime - lastNotificationTime > NOTIFICATION_INTERVAL) {
                badPostureCount++;
                sendTelegramMessage("⚠️ Bad Posture again for the " + String(badPostureCount) + getSuffix(badPostureCount) + " time! Please straighten your back.");
                lastNotificationTime = currentTime;
            }
        }
    } else {
        // Good posture
        isBending = false;
        bendStartTime = 0;
    }
    
    // Draw the bubble level
    drawBubbleLevel(tiltX, tiltY, pitchAngle, badPosture);
    
    delay(50); // Update at ~20Hz
}

