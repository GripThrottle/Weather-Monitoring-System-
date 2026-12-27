/*Download all the libraries like DHT sensor library (by Adafruit),LiquidCrystal I2C (typically Frank de Brabander's version),ThingSpeak (by MathWorks),Also need to download 
bridge so that esp32 can connect to the arduino ide and it can transfer the code to the code.*/
#include "DHT.h"
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <WiFi.h>
#include "ThingSpeak.h"

// ================= Wi-Fi & ThingSpeak Settings =================
const char* WIFI_SSID         = "TestESP";        // Must be 2.4 GHz Wi-Fi/Wi-Fi_SSID -> Name of the Wi-Fi
const char* WIFI_PASSWORD     = "12345678";
unsigned long CHANNEL_ID      = ;                 // Your ThingSpeak Channel ID (no quotes)
const char* WRITE_API_KEY     = "";    // Your 16-character Write API Key
// ===============================================================


WiFiClient client;

// ThingSpeak timer (free tier requires at least 15 seconds between updates)
unsigned long lastThingSpeakTime = 0;
const unsigned long THINGSPEAK_INTERVAL = 20000; // 20 seconds

// LCD
LiquidCrystal_I2C lcd(0x27, 16, 2);

// DHT22
#define DHTPIN   4
#define DHTTYPE  DHT22
#define RAIN_PIN 34

DHT dht(DHTPIN, DHTTYPE);

// Rain sensor calibration
const int DRY_VALUE      = 3600;
const int WET_VALUE      = 1000;
const int RAIN_THRESHOLD = 2800;
const int DRY_THRESHOLD  = 3300;
const int CONFIRM_COUNT  = 3;

int wetStreak = 0;
bool isRaining = false;

// DHT timer
unsigned long lastDhtTime = 0;
const unsigned long DHT_INTERVAL = 2500;

// MQ-135
const int mqPin = 35;
const int alertLedPin = 2;
const int AQI_THRESHOLD = 150;

// Sensor values for LCD & ThingSpeak
float temperature = 0;
float humidity = 0;

int rainValue = 0;
int rainPercent = 0;

int rawValue = 0;
int aqi = 0;

String status = "Starting";
bool dhtWorking = false;

// LCD page timer
unsigned long lastLcdTime = 0;
const unsigned long LCD_INTERVAL = 3000;
int lcdPage = 0;

int getStableRainValue() {
  long sum = 0;
  for (int i = 0; i < 20; i++) {
    sum += analogRead(RAIN_PIN);
    delay(10);
  }
  return sum / 20;
}

int getStableMQValue() {
  long sum = 0;
  for (int i = 0; i < 10; i++) {
    sum += analogRead(mqPin);
    delay(10);
  }
  return sum / 10;
}

void connectWiFi() {
  if (WiFi.status() == WL_CONNECTED) return;

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Connecting WiFi");
  Serial.print("Connecting to WiFi");

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 30) { // 15-second timeout
    delay(500);
    Serial.print(".");
    attempts++;
  }

  lcd.setCursor(0, 1);
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWiFi Connected! IP: " + WiFi.localIP().toString());
    lcd.print("WiFi Connected!");
  } else {
    Serial.println("\nWiFi Failed - running offline");
    lcd.print("WiFi Failed");
  }
  delay(1500);
}

void setup() {
  Serial.begin(115200);

  dht.begin();

  // LCD initialization
  Wire.begin(21, 22);
  lcd.init();
  lcd.backlight();

  lcd.setCursor(0, 0);
  lcd.print("Weather Monitor");
  lcd.setCursor(0, 1);
  lcd.print("Starting...");
  delay(2000);

  pinMode(RAIN_PIN, INPUT);
  pinMode(mqPin, INPUT);
  pinMode(alertLedPin, OUTPUT);

  digitalWrite(alertLedPin, LOW);

  analogReadResolution(12);
  analogSetPinAttenuation(RAIN_PIN, ADC_11db);
  analogSetPinAttenuation(mqPin, ADC_11db);

  // Connect to Wi-Fi and start ThingSpeak
  connectWiFi();
  ThingSpeak.begin(client);

  Serial.println("DHT22 + Rain Sensor + MQ-135 + ThingSpeak Started");
  Serial.println("MQ-135 warming up...");
  delay(2000);
}

void loop() {

  // 1. Read Rain Sensor
  rainValue = getStableRainValue();

  rainPercent = constrain(
    map(rainValue, DRY_VALUE, WET_VALUE, 0, 100),
    0, 100
  );

  if (rainValue < RAIN_THRESHOLD) {
    wetStreak++;
    if (wetStreak >= CONFIRM_COUNT) {
      isRaining = true;
    }
  } else if (rainValue > DRY_THRESHOLD) {
    wetStreak = 0;
    isRaining = false;
  }

  Serial.print("Rain Raw: ");
  Serial.print(rainValue);
  Serial.print(" | Rain: ");
  Serial.print(rainPercent);
  Serial.print("% | Status: ");
  Serial.println(isRaining ? "RAIN DETECTED" : "No Rain (Dry)");

  // 2. Read MQ-135
  rawValue = getStableMQValue();

  aqi = constrain(
    map(rawValue, 0, 4095, 0, 500),
    0, 500
  );

  if (aqi <= 50) {
    status = "Good";
  } else if (aqi <= 100) {
    status = "Moderate";
  } else if (aqi <= 150) {
    status = "Sensitive Groups";
  } else if (aqi <= 200) {
    status = "Unhealthy";
  } else if (aqi <= 300) {
    status = "Very Unhealthy";
  } else {
    status = "Hazardous";
  }

  digitalWrite(
    alertLedPin,
    (aqi >= AQI_THRESHOLD) ? HIGH : LOW
  );

  Serial.print("MQ Raw: ");
  Serial.print(rawValue);
  Serial.print(" | AQI: ");
  Serial.print(aqi);
  Serial.print(" | Status: ");
  Serial.println(status);

  // 3. Read DHT22
  if (millis() - lastDhtTime >= DHT_INTERVAL) {
    lastDhtTime = millis();

    float h = dht.readHumidity();
    float t = dht.readTemperature();

    if (isnan(h) || isnan(t)) {
      dhtWorking = false;
      Serial.println("ERROR: DHT22 NOT RESPONDING");
    } else {
      humidity = h;
      temperature = t;
      dhtWorking = true;

      Serial.print("Humidity: ");
      Serial.print(humidity);
      Serial.print("% | Temperature: ");
      Serial.print(temperature);
      Serial.println(" C | SUCCESS: DHT22 WORKING");
    }
  }

  // 4. LCD Display
  if (millis() - lastLcdTime >= LCD_INTERVAL) {
    lastLcdTime = millis();
    lcd.clear();

    if (lcdPage == 0) {
      lcd.setCursor(0, 0);
      lcd.print("Temp: ");
      if (dhtWorking) {
        lcd.print(temperature, 1);
        lcd.print((char)223);
        lcd.print("C");
      } else {
        lcd.print("Sensor Error");
      }

      lcd.setCursor(0, 1);
      lcd.print("Humidity: ");
      if (dhtWorking) {
        lcd.print(humidity, 0);
        lcd.print("%");
      } else {
        lcd.print("--");
      }

    } else if (lcdPage == 1) {
      lcd.setCursor(0, 0);
      lcd.print("Rain: ");
      lcd.print(rainPercent);
      lcd.print("%");

      lcd.setCursor(0, 1);
      if (isRaining) {
        lcd.print("RAIN DETECTED");
      } else {
        lcd.print("Weather: Dry");
      }

    } else if (lcdPage == 2) {
      lcd.setCursor(0, 0);
      lcd.print("AQI: ");
      lcd.print(aqi);

      lcd.setCursor(0, 1);
      lcd.print(status);
    }

    lcdPage++;
    if (lcdPage > 2) {
      lcdPage = 0;
    }
  }

  // 5. Upload to ThingSpeak every 20 seconds
  if (millis() - lastThingSpeakTime >= THINGSPEAK_INTERVAL) {
    lastThingSpeakTime = millis();

    if (WiFi.status() == WL_CONNECTED) {
      if (dhtWorking) {
        ThingSpeak.setField(1, temperature);
        ThingSpeak.setField(2, humidity);
      }
      ThingSpeak.setField(3, aqi);
      ThingSpeak.setField(4, rainPercent);

      int httpCode = ThingSpeak.writeFields(CHANNEL_ID, WRITE_API_KEY);
      if (httpCode == 200) {
        Serial.println("ThingSpeak: Upload successful!");
      } else {
        Serial.println("ThingSpeak Error! HTTP code: " + String(httpCode));
      }
    } else {
      Serial.println("WiFi disconnected. Reconnecting...");
      WiFi.reconnect();
    }
  }

  Serial.println("----------------------------------------");
  delay(1000);
}
