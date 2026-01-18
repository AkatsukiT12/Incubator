/*
 * Infant Incubator Monitoring System
 * - DHT11 temperature/humidity
 * - Heart-rate handling
 * - Color sensor jaundice check (TCS3200 logic taken from Amira)
 * - Fan control: turns ON when temp exceeds DESIRED_TEMP
 * - All measured data displayed on the I2C LCD (rotating pages)
 * - Alarm displayed on I2C (and Serial) if temperature is LESS THAN DESIRED_TEMP
 *
 * Libraries required:
 * - LiquidCrystal_I2C
 * - DHT sensor library (Adafruit or equivalent)
 */

#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <DHT.h>

// ---------------------- Pin Definitions -----------------------
#define DHT_PIN       2     // DHT11 data pin
#define HR_SENSOR_PIN A0    // Heart rate sensor (analog)
#define FAN_PIN       3     // Fan relay control pin (NEW)
#define S0            5     // Color sensor pins 
#define S1            6
#define S2            7
#define S3            8
#define COLOR_OUT     4

// ---------------------- DHT Setup -----------------------------
#define DHT_TYPE DHT11
DHT dht(DHT_PIN, DHT_TYPE);

// ---------------------- LCD Setup -----------------------------
LiquidCrystal_I2C lcd(0x27, 16, 2);

// ---------------------- System Parameters ---------------------
// Temperature control
float DESIRED_TEMP = 36.5f;         // Desired temperature in Celsius (change as needed)
const float TEMP_THRESHOLD = 0.5f;  // Hysteresis for heater/fan control
const float FAN_THRESHOLD = 0.3f;   // Fan activates at DESIRED_TEMP + FAN_THRESHOLD

// Jaundice threshold (raw / mapped detection is based on Amira logic)
int JAUNDICE_YELLOW_THRESHOLD = 60; // kept for backward compatibility (unused by Amira logic)

// Sanity bounds (reasonable ranges)
const float MIN_VALID_TEMP = 10.0f;   // degrees C
const float MAX_VALID_TEMP = 45.0f;   // degrees C
const float MIN_VALID_HUM  = 0.0f;
const float MAX_VALID_HUM  = 100.0f;

// ---------------------- Timing -------------------------------
unsigned long lastSensorRead = 0;
unsigned long lastDisplayUpdate = 0;
unsigned long lastHRRead = 0;
unsigned long lastJaundiceCheck = 0;

const unsigned long SENSOR_INTERVAL = 2000UL;
const unsigned long DISPLAY_INTERVAL = 1500UL; // page rotate every 1.5s
const unsigned long HR_INTERVAL = 1000UL;
const unsigned long JAUNDICE_INTERVAL = 5000UL;
const unsigned long ALARM_DISPLAY_TIME = 5000UL; // how long to keep jaundice message visible

// ---------------------- State -------------------------------
float currentTemp = NAN;
float currentHumidity = NAN;
int heartRate = 0;
bool heaterOn = false;        // internal flag only (no relay)
bool fanOn = false;           // fan relay control flag (NEW)
bool alarmActive = false;     // temperature alarm (displayed)
int displayMode = 0; // 0: Temp/Humidity, 1: Heart Rate/Status, 2: Color values

// jaundice alert
unsigned long jaundiceAlertStart = 0;
bool jaundiceAlertActive = false;

// heart-rate smoothing
float hrFiltered = 0.0f;
const float HR_ALPHA = 0.25f; // smoothing factor

// latest color readings for display
int latestR = -1, latestG = -1, latestB = -1;
int latestY = 0; // raw yellowness (R+G)/2 - B

// ---------------------- Color sensor mapping constants ------
const unsigned long COLOR_TIMEOUT_US = 200000UL; // 200 ms pulseIn timeout
const unsigned long MIN_DUR_US = 100UL;          // shortest expected pulse duration (us)
const unsigned long MAX_DUR_US = 30000UL;        // longest expected pulse duration (us)

// ---------------------- Forward Declarations -----------------
void readTempHumidityFromDHT11();
void controlTemperature();
int readColorComponentMappedFromDur(unsigned long dur);
bool readColorAmira(unsigned long &redFreq, unsigned long &greenFreq, unsigned long &yellowFreq, int &outR, int &outG, int &outB);
void updateDisplay();
void serialCalibrateColorSensor(int samplesPerCase = 30);

// ---------------------- Setup --------------------------------
void setup() {
  Serial.begin(9600);
  delay(50);

  // LCD init
  lcd.init();
  lcd.backlight();
  lcd.clear();
  lcd.setCursor(0,0);
  lcd.print("Infant Incubator");
  lcd.setCursor(0,1);
  lcd.print("Initializing...");
  delay(800);
  lcd.clear();

  // DHT11 init
  dht.begin();

  // pins
  pinMode(HR_SENSOR_PIN, INPUT);
  pinMode(FAN_PIN, OUTPUT);        // Fan control pin (NEW)
  digitalWrite(FAN_PIN, LOW);      // Start with fan OFF

  pinMode(S0, OUTPUT);
  pinMode(S1, OUTPUT);
  pinMode(S2, OUTPUT);
  pinMode(S3, OUTPUT);
  pinMode(COLOR_OUT, INPUT);

  // Set color sensor frequency scaling to 20% (S0=HIGH, S1=LOW).
  digitalWrite(S0, HIGH);
  digitalWrite(S1, LOW);

  // Initialize state
  heaterOn = false;
  fanOn = false;
  alarmActive = false;
  jaundiceAlertActive = false;

  Serial.println("System initialized with fan control");
  
}

// ---------------------- Main Loop ----------------------------
void loop() {
  unsigned long now = millis();

  // 1) DHT11 read (periodic)
  if (now - lastSensorRead >= SENSOR_INTERVAL) {
    lastSensorRead = now;
    readTempHumidityFromDHT11();
    controlTemperature(); // updates heaterOn, fanOn & alarmActive
  }

  // 2) Heart-rate (robust median + smoothing)
  if (now - lastHRRead >= HR_INTERVAL) {
    lastHRRead = now;
    const int SAMPLES = 7;
    int samples[SAMPLES];
    for (int i = 0; i < SAMPLES; ++i) {
      samples[i] = analogRead(HR_SENSOR_PIN);
      delay(5);
    }
    // simple sort -> median
    for (int i = 0; i < SAMPLES - 1; ++i) {
      for (int j = i + 1; j < SAMPLES; ++j) {
        if (samples[j] < samples[i]) {
          int tmp = samples[i];
          samples[i] = samples[j];
          samples[j] = tmp;
        }
      }
    }
    int medianRaw = samples[SAMPLES / 2];

    if (medianRaw == 0 || medianRaw == 1023) {
      Serial.print("HR raw stuck/disconnected: ");
      Serial.println(medianRaw);
      // leave heartRate unchanged
    } else {
      int mapped = map(medianRaw, 0, 1023, 60, 180); // calibrate to your sensor
      if (hrFiltered <= 0.1f) hrFiltered = mapped;
      hrFiltered = HR_ALPHA * mapped + (1.0f - HR_ALPHA) * hrFiltered;
      heartRate = (int)(hrFiltered + 0.5f);

      Serial.print("HR medianRaw: ");
      Serial.print(medianRaw);
      Serial.print(" mapped: ");
      Serial.print(mapped);
      Serial.print(" filtered BPM: ");
      Serial.println(heartRate);
    }
  }

  // 3) Jaundice check (color sensor) - using Amira's TCS3200 logic
  if (now - lastJaundiceCheck >= JAUNDICE_INTERVAL) {
    lastJaundiceCheck = now;
    unsigned long redFreq = 0, greenFreq = 0, yellowFreq = 0;
    int r = -1, g = -1, b = -1;

    if (!readColorAmira(redFreq, greenFreq, yellowFreq, r, g, b)) {
      Serial.println("Color read timeout - skipping jaundice check");
    } else {
      // store for display
      latestR = r;
      latestG = g;
      latestB = b;
      latestY = (latestR + latestG) / 2 - latestB;

      // Log raw durations and mapped intensities
      Serial.print("Raw durations (us): R=");
      Serial.print(redFreq);
      Serial.print(" G=");
      Serial.print(greenFreq);
      Serial.print(" Y=");
      Serial.println(yellowFreq);

      Serial.print("Mapped intensities (0..255): R=");
      Serial.print(latestR);
      Serial.print(" G=");
      Serial.print(latestG);
      Serial.print(" B=");
      Serial.print(latestB);
      Serial.print(" | Y_raw=");
      Serial.println(latestY);

      // Amira detection rule: the lowest pulse duration indicates the strongest color
      // (since frequency up -> pulse duration down). If yellowDuration is smallest => yellow detected.
      if ( (yellowFreq > 0) && (redFreq > 0) && (greenFreq > 0) ) {
        if (yellowFreq < redFreq && yellowFreq < greenFreq) {
          Serial.println("Detected: YELLOW (possible jaundice) - Amira logic");
          jaundiceAlertActive = true;
          jaundiceAlertStart = now;
        } else {
          // no yellow detected
          // keep jaundiceAlertActive unchanged here; alert clearing is handled by timer
          Serial.println("No dominant yellow detected (Amira logic)");
        }
      }
    }
  }

  // 4) Display update
  if (now - lastDisplayUpdate >= DISPLAY_INTERVAL) {
    lastDisplayUpdate = now;
    updateDisplay();
    // rotate pages only when not showing jaundice alert or temp alarm
    if (!jaundiceAlertActive && !alarmActive) {
      displayMode = (displayMode + 1) % 3; // three pages
    }
  }

  // 5) Manage jaundice alert display timeout
  if (jaundiceAlertActive && (now - jaundiceAlertStart >= ALARM_DISPLAY_TIME)) {
    jaundiceAlertActive = false;
  }

  // Note: No buzzer. All warnings go to LCD & Serial.
}

// ---------------------- DHT11 Read (imported behavior) -------
void readTempHumidityFromDHT11() {
  float temperature = dht.readTemperature(); // DHT11 read
  float humidity = dht.readHumidity();

  if (!isnan(temperature) && !isnan(humidity)) {
    // enforce sanity bounds: if values outside plausible ranges, ignore
    if (temperature < MIN_VALID_TEMP || temperature > MAX_VALID_TEMP ||
        humidity < MIN_VALID_HUM || humidity > MAX_VALID_HUM) {
      Serial.print("DHT11 read out of bounds -> T:");
      Serial.print(temperature, 2);
      Serial.print(" H:");
      Serial.println(humidity, 2);
      // keep previous good readings
      return;
    }

    currentTemp = temperature;
    currentHumidity = humidity;

    Serial.print("DHT11 -> T: ");
    Serial.print(currentTemp);
    Serial.print(" C  H: ");
    Serial.println(currentHumidity);
  } else {
    Serial.println("Failed to read from DHT11 sensor!");
  }
}

// ---------------------- Temperature Control ------------------
// Heater internal flag uses hysteresis to prevent chattering.
// Fan control: turns ON when temp exceeds DESIRED_TEMP + FAN_THRESHOLD
// alarmActive is set TRUE whenever currentTemp < DESIRED_TEMP (strict alarm per request).
void controlTemperature() {
  if (isnan(currentTemp)) return; // no data to act on

  // Heater internal flag with hysteresis (for potential future use)
  if (currentTemp < (DESIRED_TEMP - TEMP_THRESHOLD)) {
    if (!heaterOn) {
      heaterOn = true;
      Serial.println("Heater (logic): ON");
    }
  } else if (currentTemp >= DESIRED_TEMP) {
    if (heaterOn) {
      heaterOn = false;
      Serial.println("Heater (logic): OFF");
    }
  }

  // Fan control with hysteresis (NEW FUNCTIONALITY)
  // Turn fan ON when temperature exceeds DESIRED_TEMP + FAN_THRESHOLD
  // Turn fan OFF when temperature drops below DESIRED_TEMP
  if (currentTemp > (DESIRED_TEMP + FAN_THRESHOLD)) {
    if (!fanOn) {
      fanOn = true;
      digitalWrite(FAN_PIN, HIGH);  // Turn fan relay ON
      Serial.println("FAN: ON - Cooling (temp exceeds limit)");
    }
  } else if (currentTemp <= DESIRED_TEMP) {
    if (fanOn) {
      fanOn = false;
      digitalWrite(FAN_PIN, LOW);   // Turn fan relay OFF
      Serial.println("FAN: OFF - Temp normalized");
    }
  }

  // Strict alarm: temp less than desired threshold (no hysteresis)
  if (currentTemp < DESIRED_TEMP) {
    if (!alarmActive) {
      alarmActive = true;
      Serial.println("ALARM (logic): Temperature below setpoint!");
    }
  } else {
    if (alarmActive) {
      alarmActive = false;
      Serial.println("Alarm cleared (logic)");
    }
  }
}

// ---------------------- Color Sensor (Amira TCS3200 logic) ------------------
// Map a single pulse duration (us) to 0..255 intensity (shorter dur => higher intensity)
int readColorComponentMappedFromDur(unsigned long dur) {
  if (dur == 0) return -1;
  if (dur < MIN_DUR_US) dur = MIN_DUR_US;
  if (dur > MAX_DUR_US) dur = MAX_DUR_US;
  long mapped = map((long)dur, (long)MIN_DUR_US, (long)MAX_DUR_US, 255, 0);
  mapped = constrain(mapped, 0, 255);
  return (int)mapped;
}

// Read red, green and "yellow" (Amira uses blue filter reading as yellow approximation)
// Returns true if at least one valid reading obtained
bool readColorAmira(unsigned long &redFreq, unsigned long &greenFreq, unsigned long &yellowFreq, int &outR, int &outG, int &outB) {
  // --- Merged logic from user's TCS3200 snippet (keeps Amira mapping conventions) ---

  // RED  (S2=LOW, S3=LOW)
  digitalWrite(S2, LOW);
  digitalWrite(S3, LOW);
  redFreq = pulseIn(COLOR_OUT, LOW, COLOR_TIMEOUT_US);

  // GREEN (S2=HIGH, S3=HIGH)
  digitalWrite(S2, HIGH);
  digitalWrite(S3, HIGH);
  greenFreq = pulseIn(COLOR_OUT, LOW, COLOR_TIMEOUT_US);

  // BLUE (used as yellow approximation in Amira's system) (S2=LOW, S3=HIGH)
  digitalWrite(S2, LOW);
  digitalWrite(S3, HIGH);
  unsigned long blueFreq = pulseIn(COLOR_OUT, LOW, COLOR_TIMEOUT_US);

  // For compatibility with existing code, set yellowFreq to be the blue-filter duration
  yellowFreq = blueFreq;

  // Map durations to intensities for display (R/G/B)
  outR = readColorComponentMappedFromDur(redFreq);
  outG = readColorComponentMappedFromDur(greenFreq);
  outB = readColorComponentMappedFromDur(blueFreq); // treated as "B" intensity for display

  // Serial logging similar to original snippet
  Serial.print("R = "); Serial.print(redFreq);
  Serial.print("  G = "); Serial.print(greenFreq);
  Serial.print("  B = "); Serial.println(blueFreq);

  // --- Detect color (simple rule from snippet) ---
  if (redFreq > 0 && greenFreq > 0 && blueFreq > 0) {
    if (redFreq < greenFreq && redFreq < blueFreq) {
      Serial.println("Color: Yellow");
    } 
    else if (blueFreq < redFreq && blueFreq < greenFreq) {
      Serial.println("Color: Reddish");
    }
    else {
      Serial.println("Color: Unknown/Other");
    }
  }

  // at least one valid
  if (redFreq == 0 && greenFreq == 0 && blueFreq == 0) return false;
  return true;
}

// ---------------------- Display ------------------------------
void updateDisplay() {
  lcd.clear();

  // Highest priority: jaundice alert
  if (jaundiceAlertActive) {
    lcd.setCursor(0, 0);
    lcd.print("JAUNDICE ALERT!");
    lcd.setCursor(0, 1);
    lcd.print("CHECK INFANT   ");
    return;
  }

  // Second priority: temperature alarm
  if (alarmActive) {
    lcd.setCursor(0, 0);
    lcd.print("TEMP ALARM!!!  ");
    lcd.setCursor(0, 1);
    lcd.print("T:");
    if (!isnan(currentTemp)) {
      lcd.print(currentTemp, 1);
      lcd.print("C ");
    } else {
      lcd.print("--.-C ");
    }
    lcd.print("Set:");
    lcd.print(DESIRED_TEMP, 1);
    return;
  }

  // Rotating normal pages (0..2)
  if (displayMode == 0) {
    // Page 0: Temp / Hum + heater/fan flags
    lcd.setCursor(0, 0);
    if (!isnan(currentTemp)) {
      lcd.print("Temp:");
      lcd.print(currentTemp, 1);
      lcd.print("C ");
    } else {
      lcd.print("Temp: --.-C   ");
    }
    lcd.setCursor(0, 1);
    if (!isnan(currentHumidity)) {
      lcd.print("Hum:");
      lcd.print(currentHumidity, 0);
      lcd.print("% ");
    } else {
      lcd.print("Hum: --%      ");
    }
    // Display fan status instead of heater (or show both if space permits)
    lcd.setCursor(12, 0);
    lcd.print(fanOn ? "F" : " ");  // F = Fan ON
    lcd.setCursor(14, 0);
    lcd.print(heaterOn ? "H" : " "); // H = Heater flag (logic only)
  } else if (displayMode == 1) {
    // Page 1: Heart rate / status
    lcd.setCursor(0, 0);
    if (heartRate > 0) {
      lcd.print("HR:");
      lcd.print(heartRate);
      lcd.print(" BPM       ");
    } else {
      lcd.print("HR: -- BPM   ");
    }
    lcd.setCursor(0, 1);
    lcd.print("Status:");
    lcd.print(alarmActive ? "ALARM" : "OK   ");
  } else {
    // Page 2: Color readings
    lcd.setCursor(0, 0);
    if (latestR >= 0) {
      lcd.print("R:");
      lcd.print(latestR);
      lcd.print(" G:");
      lcd.print(latestG);
    } else {
      lcd.print("R:-- G:--     ");
    }
    lcd.setCursor(0, 1);
    if (latestB >= 0) {
      lcd.print("B:");
      lcd.print(latestB);
      lcd.print(" Y:");
      lcd.print(latestY);
    } else {
      lcd.print("B:-- Y:--     ");
    }
  }

  // Also print a compact summary on Serial for logging
  Serial.print("LCD PAGE ");
  Serial.print(displayMode);
  Serial.print(" | T:");
  Serial.print(isnan(currentTemp) ? -999.0f : currentTemp);
  Serial.print(" H:");
  Serial.print(isnan(currentHumidity) ? -999.0f : currentHumidity);
  Serial.print(" HR:");
  Serial.print(heartRate);
  Serial.print(" FAN:");
  Serial.print(fanOn ? "ON" : "OFF");
  Serial.print(" R:");
  Serial.print(latestR);
  Serial.print(" G:");
  Serial.print(latestG);
  Serial.print(" B:");
  Serial.print(latestB);
  Serial.print(" Y:");
  Serial.println(latestY);
}

// ---------------------- Calibration Helper -------------------
// Call this only during calibration (not during normal operation).
// Example: serialCalibrateColorSensor(30);
void serialCalibrateColorSensor(int samplesPerCase) {
  Serial.println(F("=== Color sensor calibration helper (Amira-style) ==="));
  delay(500);

  auto sampleSet = [&](const char* label) -> float {
    long sumR = 0, sumG = 0, sumB = 0;
    int valid = 0;
    Serial.print(F("Place: ")); Serial.println(label);
    Serial.println(F("Starting in 3s..."));
    delay(3000);
    for (int i = 0; i < samplesPerCase; ++i) {
      unsigned long rf=0, gf=0, yf=0;
      int r,g,b;
      if (readColorAmira(rf, gf, yf, r, g, b)) {
        sumR += r; sumG += g; sumB += b; valid++;
        Serial.print("S"); Serial.print(i);
        Serial.print(": dur R="); Serial.print(rf);
        Serial.print(" G="); Serial.print(gf);
        Serial.print(" Y="); Serial.print(yf);
        Serial.print(" -> mapped R="); Serial.print(r);
        Serial.print(" G="); Serial.print(g);
        Serial.print(" B="); Serial.println(b);
      } else {
        Serial.print("S"); Serial.print(i); Serial.println(": TIMEOUT");
      }
      delay(200);
    }
    if (valid == 0) {
      Serial.println(F("No valid samples collected!"));
      return -9999.0f;
    }
    float avgR = (float)sumR / valid;
    float avgG = (float)sumG / valid;
    float avgB = (float)sumB / valid;
    float avgYraw = (avgR + avgG) / 2.0f - avgB;
    Serial.print(F("Avg mapped R: ")); Serial.println(avgR);
    Serial.print(F("Avg mapped G: ")); Serial.println(avgG);
    Serial.print(F("Avg mapped B: ")); Serial.println(avgB);
    Serial.print(F("Avg Y_raw (R+G)/2 - B: ")); Serial.println(avgYraw);
    return avgYraw;
  };

  Serial.println(F("CALIBRATION - Normal reference:"));
  float normalY = sampleSet("NORMAL");
  delay(2000);
  Serial.println(F("CALIBRATION - Jaundiced reference:"));
  float jaundicedY = sampleSet("JAUNDICE");
  if (normalY > -9000 && jaundicedY > -9000) {
    float suggested = (normalY + jaundicedY) / 2.0f;
    Serial.print(F("Suggested JAUNDICE_YELLOW_THRESHOLD (raw mapped units) = "));
    Serial.println((int)suggested);
    Serial.println(F("Use a slightly smaller value for more sensitivity, or larger for fewer false positives."));
  } else {
    Serial.println(F("Calibration failed to produce sensible averages."));
  }
}