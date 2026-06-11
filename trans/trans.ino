#include <WiFi.h>
#include <esp_now.h>
#include <DHT.h>
#include <Wire.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_ADXL345_U.h>

// === DHT11 Setup ===
#define DHTPIN 4
#define DHTTYPE DHT11
DHT dht(DHTPIN, DHTTYPE);

// === ADXL345 Setup ===
Adafruit_ADXL345_Unified accel = Adafruit_ADXL345_Unified(12345);

// === Set Cow ID ===
#define COW_ID 3  

// === Data structure ===
typedef struct struct_message {
  int cowID;
  float temperature;
  float humidity;
  float x;
  float y;
  float z;
} struct_message;

struct_message dataToSend;

// === Receiver MAC address ===
uint8_t receiverAddress[] = {0x68, 0x25, 0xDD, 0x32, 0x49, 0xF8}; 

void setup() {
  Serial.begin(115200);
  
  // Explicitly initialize hardware I2C pins for ADXL345 stability
  Wire.begin(21, 22); 

  dht.begin();

  if (!accel.begin()) {
    Serial.println("ADXL345 not detected. Check wiring.");
    while (1);
  }
  accel.setRange(ADXL345_RANGE_16_G);

  WiFi.mode(WIFI_STA);

  if (esp_now_init() != ESP_OK) {
    Serial.println("ESP-NOW init failed");
    return;
  }

  esp_now_peer_info_t peerInfo = {};
  memcpy(peerInfo.peer_addr, receiverAddress, 6);
  peerInfo.channel = 0;
  peerInfo.encrypt = false;

  if (esp_now_add_peer(&peerInfo) != ESP_OK) {
    Serial.println("Failed to add peer");
    return;
  }

  Serial.println("ESP-NOW sender with DHT11 + ADXL345 started");
}

void loop() {
  // === Read DHT11 ===
  float temp = dht.readTemperature();
  float hum = dht.readHumidity();

  if (isnan(temp) || isnan(hum)) {
    Serial.println("Failed to read from DHT11!");
    return;
  }

  // === Read ADXL345 ===
  sensors_event_t event;
  accel.getEvent(&event);

  // === Prepare data to send ===
  dataToSend.cowID = COW_ID;
  dataToSend.temperature = temp;
  dataToSend.humidity = hum;
  dataToSend.x = event.acceleration.x;
  dataToSend.y = event.acceleration.y;
  dataToSend.z = event.acceleration.z;

  // === Send via ESP-NOW ===
  esp_now_send(receiverAddress, (uint8_t *)&dataToSend, sizeof(dataToSend));

  // === Debug ===
  Serial.printf("Cow %d | Temp: %.1f°C | Humidity: %.1f%% | X: %.2f | Y: %.2f | Z: %.2f\n",
                COW_ID, temp, hum, event.acceleration.x, event.acceleration.y, event.acceleration.z);

  delay(1500); // Shortened delay for fast, real-time presentation dashboard sync
}
