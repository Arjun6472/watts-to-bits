/*
 * Smart 18650 Battery State-of-Health (SOH) Edge Monitor (ESP32 + INA219)
 * Uses Ridge regression weights (w_v, w_c, w_t, b) from the 18650 dataset notebook
 * with a safe default temperature fallback if no physical thermal probe is wired.
 */

#include <Wire.h>
#include <Adafruit_INA219.h>

// Default I2C pins on ESP32-WROOM-32 (SDA = GPIO 21, SCL = GPIO 22)
#define I2C_SDA_PIN 21
#define I2C_SCL_PIN 22

// Fallback ambient/cell temperature (deg C) when no physical temp sensor is connected
static const float DEFAULT_TEMP_C = 32.0f;

// Ridge regression coefficients trained on custom_18650_dataset.csv
static const float W_V = 12.119866085393713f;
static const float W_C = 0.33894375902568463f;
static const float W_T = -2.2512522102915837f;
static const float BIAS_B = 120.49719210017504f;

// Sampling interval in milliseconds
static const unsigned long SAMPLE_INTERVAL_MS = 2000UL;

Adafruit_INA219 ina219;
unsigned long lastSampleTime = 0;

float clampFloat(float val, float minVal, float maxVal) {
  if (val < minVal) return minVal;
  if (val > maxVal) return maxVal;
  return val;
}

float predictHealthScore(float voltageV, float currentA, float tempC) {
  float rawScore = (W_V * voltageV) + (W_C * currentA) + (W_T * tempC) + BIAS_B;
  return clampFloat(rawScore, 0.0f, 100.0f);
}

void setup() {
  Serial.begin(115200);
  delay(500);

  Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);

  if (!ina219.begin()) {
    Serial.println("ERROR: INA219 not detected. Check SDA/SCL/VCC/GND wiring.");
    while (true) {
      delay(1000);
    }
  }

  // Optional: configure for higher resolution on ~3.0V - 4.2V 18650 cells
  ina219.setCalibration_32V_2A();

  Serial.println("ESP32 18650 Battery SOH Monitor initialized.");
  Serial.println("Columns: voltage_v,current_a,temp_c,health_score");
}

void loop() {
  unsigned long now = millis();
  if (now - lastSampleTime < SAMPLE_INTERVAL_MS) {
    return;
  }
  lastSampleTime = now;

  float shuntVoltageMv = ina219.getShuntVoltage_mV();
  float busVoltageV = ina219.getBusVoltage_V();
  float currentMa = ina219.getCurrent_mA();

  // Terminal voltage in Volts and current in Amperes
  float voltageV = busVoltageV + (shuntVoltageMv / 1000.0f);
  float currentA = currentMa / 1000.0f;
  float tempC = DEFAULT_TEMP_C;

  float healthScore = predictHealthScore(voltageV, currentA, tempC);

  Serial.print("V: ");
  Serial.print(voltageV, 3);
  Serial.print(" V | I: ");
  Serial.print(currentA, 3);
  Serial.print(" A | T: ");
  Serial.print(tempC, 1);
  Serial.print(" C | Predicted SOH: ");
  Serial.print(healthScore, 1);
  Serial.println(" %");
}
