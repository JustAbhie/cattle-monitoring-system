#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <WiFiClient.h>
#include <Arduino_MQTT_Client.h> // Required for modern ThingsBoard library versions
#include <ThingsBoard.h>
#include <cmath>

// === Network & ThingsBoard Settings ===
#define WIFI_SSID       "THE KING IN THE NORTH 👑"        
#define WIFI_PASS       "7652038554"
#define TOKEN           "pj1qyuiyjv7yibque2sn"  // Your updated Access Token
#define THINGSBOARD_SERVER "thingsboard.cloud"

// === OLED Setup ===
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// === Data Structure ===
typedef struct struct_message {
  int cowID;
  float temperature;
  float humidity;
  float x;
  float y;
  float z;
} struct_message;

struct_message incomingData;

// Initialize Network and MQTT Client Wrapper
WiFiClient wifiClient;
Arduino_MQTT_Client mqttClient(wifiClient);
ThingsBoard tb(mqttClient);

unsigned long lastCloudUpdateTime = 0;
const unsigned long cloudInterval = 3000; // Push payload every 3 seconds
bool dataPendingUpload = false;
String globalActivity = "Resting";
String globalHealth = "STABLE";

// === ESP-NOW Data Received Callback ===
void OnDataRecv(const uint8_t *mac, const uint8_t *incomingDataBytes, int len) {
  memcpy(&incomingData, incomingDataBytes, sizeof(incomingData));

  // 1. Behavior Analysis Vector Calculation
  float mag = sqrt(pow(incomingData.x, 2) + pow(incomingData.y, 2) + pow(incomingData.z, 2));
  
  if (mag > 15.0) {
    globalActivity = "Running/Panic";
  } else if (mag > 10.5 || mag < 8.5) {
    globalActivity = "Grazing";
  } else {
    globalActivity = "Ruminating";
  }

  // 2. Health Engine Assessment
  if (incomingData.temperature > 39.5) { 
    globalHealth = "HEAT STRESS";
  } else if (incomingData.temperature < 32.0) {
    globalHealth = "CRITICAL LOW";
  } else {
    globalHealth = "STABLE";
  }

  // 3. Render Premium OLED Display Layout
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  
  display.setCursor(0, 0);
  display.printf("CATTLE NODE: #%d", incomingData.cowID);
  display.drawFastHLine(0, 10, 128, SSD1306_WHITE); 

  display.setCursor(0, 15);
  display.printf("Temp: %.1f C", incomingData.temperature);
  
  display.setCursor(0, 26);
  display.printf("Hum : %.1f %%", incomingData.humidity);

  display.setCursor(0, 39);
  display.print("Act : "); display.print(globalActivity);

  display.drawFastHLine(0, 52, 128, SSD1306_WHITE);
  display.setCursor(0, 55);
  display.printf("HEALTH: %s", globalHealth.c_str());

  display.display();

  dataPendingUpload = true;
}

void setup() {
  Serial.begin(115200);

  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("OLED Allocation Failed");
    while (true);
  }

  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(5, 20);
  display.println("THINGSBOARD CONNECT");
  display.display();

  // Initialize Network Connection
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWi-Fi Connected!");

  // Keep ESP-NOW from dropping packets due to Channel mismatch
  uint8_t primaryChan;
  wifi_second_chan_t secondChan;
  esp_wifi_get_channel(&primaryChan, &secondChan);

  if (esp_now_init() != ESP_OK) {
    Serial.println("ESP-NOW Link Fail");
    return;
  }

  esp_now_register_recv_cb(esp_now_recv_cb_t(OnDataRecv));

  display.clearDisplay();
  display.setCursor(0, 25);
  display.println("ThingsBoard Mode Node");
  display.setCursor(0, 40);
  display.println("Awaiting Telemetry...");
  display.display();
  delay(1500);
}

void loop() {
  // Re-establish connection to ThingsBoard server loop safely if broken
  if (!tb.connected()) {
    Serial.print("Connecting to ThingsBoard Node...");
    if (!tb.connect(THINGSBOARD_SERVER, TOKEN)) {
      Serial.println(" Connection Refused.");
      return;
    }
    Serial.println(" Connected Successfully!");
  }

  // Safely offload cached data blocks to ThingsBoard platform
  if (dataPendingUpload && (millis() - lastCloudUpdateTime > cloudInterval)) {
    Serial.println("Forwarding payload to ThingsBoard Central Node...");
    
    // Updated data transmission format using standard sendTelemetryData
    tb.sendTelemetryData("temperature", incomingData.temperature);
    tb.sendTelemetryData("humidity", incomingData.humidity);
    tb.sendTelemetryData("activity", globalActivity.c_str());
    tb.sendTelemetryData("healthStatus", globalHealth.c_str());

    lastCloudUpdateTime = millis();
    dataPendingUpload = false;
  }

  tb.loop();
}
