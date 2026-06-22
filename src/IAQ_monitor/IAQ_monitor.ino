#include "EspMQTTClient.h"
#include <DHT.h>
#include <MQ7.h>
#include <Wire.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_SGP30.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "DFRobot_AirQualitySensor.h"


//DHT sensor for temp and humi
#define DHTPIN 26
#define DHTTYPE DHT22
DHT dht(DHTPIN, DHTTYPE);

//MQ7 sensor for CO
#define MQ7PIN 34

//SGP30 for CO2 and TVOC
#define SGP30_SDA 21
#define SGP30_SCL 22
Adafruit_SGP30 sgp;

//OLED Display
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET     -1
#define SCREEN_ADDRESS 0x3C
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

//PM sensor
#define I2C_ADDRESS 0x19
DFRobot_AirQualitySensor particle(&Wire ,I2C_ADDRESS);

//RGB LED display
#define RED_PIN 16
#define GREEN_PIN 17
#define BLUE_PIN 5

// fan
#define Fan_PIN 32
//PWM fan
#define PWM_FREQ 1000 // PWM frequency in Hz
#define PWM_RESOLUTION 8 // 8-bit resolution (0-255)


/////////////////// MQTT Config /////////////////////////

EspMQTTClient client(
  "NETGEAR",           // Router SSID
  "netgear123",        // Router password  <-- change this before deploying!
  "169.254.66.201",    // MQTT Broker server ip address (Raspberry Pi - find with ifconfig)
  "AirQualitySensor",  // Client name that uniquely identify your device
  1883                 // MQTT port (default 1883)
);

// control mode
bool manualMode = false; //default: Auto mode
int manualfanSpeed = 0;
String manualledState = "OFF";

// ------------------------- CONTROL FUNCTIONS -------------------------

void controlFan(int speed) {
    Serial.print("Manual Mode Status: ");
    Serial.println(manualMode);
    if (manualMode) {
        manualfanSpeed = constrain(speed, 0, 255);
        ledcWrite(Fan_PIN, manualfanSpeed);  // Adjust fan speed
        Serial.print("Manual fan speed: ");
        Serial.println(manualfanSpeed);
    } else{
      Serial.println("Fan control ignored (Auto Mode ON)");
    }
}

void controlLED(String payload) {
    if (manualMode){
        if (payload == "ON") {
          digitalWrite(RED_PIN, HIGH);
          digitalWrite(GREEN_PIN, LOW);
          digitalWrite(BLUE_PIN, LOW);
          } else{
            digitalWrite(RED_PIN, LOW);
            digitalWrite(GREEN_PIN, HIGH);
            digitalWrite(BLUE_PIN, LOW);
            }
    Serial.print("Manual LED Color: ");
    Serial.println(payload);
    }
}

void setMode(const String &payload){
  Serial.print("Mode Changed: ");
  Serial.println(payload);
    if (payload == "true") {
        manualMode = true;
    } else {
        manualMode = false;
    }
}

//--------------------------------------------------------------------------------------------
//MQ7
float RS_gas = 0;
float ratio = 0;
float sensorValue = 0;
float sensor_volt = 0;
float R0 = 7500.0;

// Returns absolute humidity from temperature and relative humidity
// Used for SGP30 compensation (formula from SGP30 datasheet)
uint32_t getAbsoluteHumidity(float temperature, float humidity) {
 const float absoluteHumidity = 216.7f * ((humidity / 100.0f) * 6.112f * exp((17.62f * temperature) / (243.12f + temperature)) / (273.15f + temperature)); // [g/m^3]
 const uint32_t absoluteHumidityScaled = static_cast<uint32_t>(1000.0f * absoluteHumidity); // [mg/m^3]
 return absoluteHumidityScaled;
}

int counter = 0;

void setup() {
  Serial.begin(115200);
  while (!Serial) {
    ; // wait for serial connection
  }

  // Initialize GPIO pins as output (LED and Fan)
  pinMode(RED_PIN, OUTPUT);
  pinMode(GREEN_PIN, OUTPUT);
  pinMode(BLUE_PIN, OUTPUT);

  // PWM fan control
  ledcAttach(Fan_PIN, PWM_FREQ, PWM_RESOLUTION);
  ledcWrite(Fan_PIN, 0);

  // DHT sensor
  dht.begin();

  // MQ7 warm-up
  Serial.println("Warming up MQ7 sensor...");
  delay(20000);
  Serial.println("Warmup done!");

  // SGP30 sensor
  if (!sgp.begin()) {
    Serial.println(F("SGP30 not found! Check connections."));
    while (1);
  }
  Serial.print("Found SGP30 serial #");
  Serial.print(sgp.serialnumber[0], HEX);
  Serial.print(sgp.serialnumber[1], HEX);
  Serial.println(sgp.serialnumber[2], HEX);

  // PM sensor
  while (!particle.begin()) {
    Serial.println("PM Sensor not found!");
    delay(1000);
  }
  Serial.println("PM sensor initialized!");
  uint8_t version = particle.gainVersion();
  Serial.print("PM sensor version: ");
  Serial.println(version);
  delay(1000);

  // OLED display
  if (!display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS)) {
    Serial.println(F("SSD1306 allocation failed"));
    for (;;);
  }
  display.clearDisplay();
  display.display();
  delay(1000);
  display.clearDisplay();

  // Connect to MQTT
  client.enableDebuggingMessages();
}

void onConnectionEstablished() {
  Serial.println("Connected to MQTT!");

  client.subscribe("control/mode", [](const String &payload) { setMode(payload); });
  client.subscribe("control/fan",  [](const String &payload) { controlFan(payload.toInt()); });
  client.subscribe("control/led",  [](const String &payload) { controlLED(payload); });
}

void loop() {
  client.loop();

  // --- Read sensors ---
  float temperature = dht.readTemperature();
  float humidity    = dht.readHumidity();

  // MQ7 CO calculation
  sensorValue = analogRead(MQ7PIN);
  sensor_volt = sensorValue / 4096.0 * 3.3;
  RS_gas = (5.0 - sensor_volt) / sensor_volt;
  ratio  = RS_gas / R0;
  float x  = 1538.46 * ratio;
  float CO = pow(x, -1.709);

  // PM values
  uint16_t PM2_5 = particle.gainParticleConcentration_ugm3(PARTICLE_PM2_5_STANDARD);
  uint16_t PM1_0 = particle.gainParticleConcentration_ugm3(PARTICLE_PM1_0_STANDARD);
  uint16_t PM10  = particle.gainParticleConcentration_ugm3(PARTICLE_PM10_STANDARD);

  // SGP30 humidity compensation
  if (!(isnan(temperature) || isnan(humidity)))
    sgp.setHumidity(getAbsoluteHumidity(temperature, humidity));

  if (!sgp.IAQmeasure()) {
    Serial.println("SGP30 measurement failed");
    return;
  }
  if (!sgp.IAQmeasureRaw()) {
    Serial.println("SGP30 raw measurement failed");
    return;
  }

  // --- Serial output ---
  Serial.println("--------------------------------");
  Serial.printf("Temp:     %.2f C\n",   temperature);
  Serial.printf("Humidity: %.2f %%\n",  humidity);
  Serial.printf("CO:       %.2f ppm\n", CO);
  Serial.printf("TVOC:     %d ppb\n",   sgp.TVOC);
  Serial.printf("eCO2:     %d ppm\n",   sgp.eCO2);
  Serial.printf("PM1.0:    %d ug/m3\n", PM1_0);
  Serial.printf("PM2.5:    %d ug/m3\n", PM2_5);
  Serial.printf("PM10:     %d ug/m3\n", PM10);
  Serial.println("--------------------------------");

  // --- OLED display ---
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(WHITE);
  display.setCursor(0,  0); display.printf("Temp: %.1f C",     temperature);
  display.setCursor(0, 10); display.printf("Humidity: %.1f %%", humidity);
  display.setCursor(0, 20); display.printf("CO: %.2f ppm",      CO);
  display.setCursor(0, 30); display.printf("TVOC: %d ppb",      sgp.TVOC);
  display.setCursor(0, 40); display.printf("eCO2: %d ppm",      sgp.eCO2);
  display.setCursor(0, 50); display.printf("PM2.5: %d ug/m3",   PM2_5);
  display.display();

  // --- Auto / Manual control ---
  if (!manualMode) {
    bool poorAir = (sgp.eCO2 >= 1000 || sgp.TVOC >= 1400 || PM2_5 >= 120 || CO >= 100);
    if (poorAir) {
      Serial.println("Auto: Poor IAQ → Fan ON, LED RED");
      digitalWrite(RED_PIN,   HIGH);
      digitalWrite(GREEN_PIN, LOW);
      digitalWrite(BLUE_PIN,  LOW);
      ledcWrite(Fan_PIN, 255);
    } else {
      Serial.println("Auto: Good IAQ → Fan OFF, LED GREEN");
      digitalWrite(RED_PIN,   LOW);
      digitalWrite(GREEN_PIN, HIGH);
      digitalWrite(BLUE_PIN,  LOW);
      ledcWrite(Fan_PIN, 0);
    }
  }

  // --- SGP30 baseline (every 30 loops) ---
  counter++;
  if (counter == 30) {
    counter = 0;
    uint16_t TVOC_base, eCO2_base;
    if (!sgp.getIAQBaseline(&eCO2_base, &TVOC_base)) {
      Serial.println("Failed to get SGP30 baseline");
      return;
    }
    Serial.printf("Baseline → eCO2: 0x%X  TVOC: 0x%X\n", eCO2_base, TVOC_base);
  }

  // --- Publish to MQTT ---
  client.publish("sensor/dht22/Temperature",  String(temperature));
  client.publish("sensor/dht22/Humidity",      String(humidity));
  client.publish("sensor/MQ7/CO",             String(CO));
  client.publish("sensor/SGP30/TVOC",         String(sgp.TVOC));
  client.publish("sensor/SGP30/eCO2",         String(sgp.eCO2));
  client.publish("sensor/DFRobot/PM1",        String(PM1_0));
  client.publish("sensor/DFRobot/PM2.5",      String(PM2_5));
  client.publish("sensor/DFRobot/PM10",       String(PM10));

  delay(500);
}
