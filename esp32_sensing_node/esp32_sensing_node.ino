/*
  Ward Water Supply - Sensing Node (Wokwi simulation, ESP32)
  ------------------------------------------------------------
  Task 4 requirements this sketch satisfies:
   1. Reads flow on a FIXED SCHEDULE using millis() -- no delay(), so nothing
      else on the chip (network, other sensors) ever freezes.
   2. Plausibility check -- rejects a reading that is physically impossible
      for this pipe (negative, or above the max realistic flow).
   3. Smoothing -- a moving average across the last few samples, so one
      random spike (a "flatline"/glitch) is not reported as a real change.

  WOKWI WIRING (simulation only):
   - A potentiometer's wiper -> ESP32 GPIO34 (an ADC-capable pin).
     Turning the potentiometer knob simulates the flow sensor's pulse
     rate changing. This stands in for a real YF-S201 flow sensor,
     which you would instead wire to an interrupt pin and count pulses.
   - Valve state is simulated with a push-button on GPIO25 (pressed = OPEN).

  Serial Monitor output is one JSON object per reading, using the SAME
  field names as data/ward_readings.json, so the simulator and the
  dashboard "fit together" as required by the brief.
*/

const int FLOW_PIN   = 34;   // potentiometer wiper (simulated analog flow signal)
const int VALVE_PIN  = 25;   // push button (simulated valve sensor)

const unsigned long SAMPLE_INTERVAL_MS = 3000;   // fixed schedule: sample every 3s
unsigned long lastSampleTime = 0;

const int SMOOTH_WINDOW = 5;
float smoothBuffer[SMOOTH_WINDOW];
int smoothIndex = 0;
int samplesTaken = 0;

const float MIN_PLAUSIBLE_LPM = 0.0;     // a pipe cannot deliver negative flow
const float MAX_PLAUSIBLE_LPM = 200.0;   // this ward's line physically cannot exceed this

const char* WARD_ID   = "Ward-4";
const char* DEVICE_ID = "ESP32-W4-01";
int readingCounter = 1;

// ---- LEVEL 2 - CHANGE 2: sustained-alarm state ----
// A single odd reading must NOT trigger the alarm. The condition
// (flow below threshold) must hold for several readings IN A ROW
// before we report an alarm.
const float LOW_FLOW_THRESHOLD_LPM = 5.0;   // below this = ward is basically not receiving water
const int   ALARM_CONFIRM_COUNT    = 3;     // must see this many consecutive low readings
int lowFlowStreak = 0;                      // how many consecutive readings have been low

void setup() {
  Serial.begin(115200);
  pinMode(VALVE_PIN, INPUT_PULLUP);
  for(int i=0;i<SMOOTH_WINDOW;i++) smoothBuffer[i] = 0;
  Serial.println("Sensing node online. Sampling every 3s (non-blocking).");
}

float readRawFlowLitresPerMin() {
  int raw = analogRead(FLOW_PIN);           // 0-4095 on ESP32
  float lpm = (raw / 4095.0) * 60.0;        // map to a plausible 0-60 L/min range
  // Occasionally inject an out-of-range spike so you can SEE the plausibility
  // check working in the Serial Monitor during your demo (remove for real use):
  if (random(0, 40) == 0) lpm = 999.0;
  return lpm;
}

bool isPlausible(float value) {
  return value >= MIN_PLAUSIBLE_LPM && value <= MAX_PLAUSIBLE_LPM;
}

float smoothedAverage() {
  float sum = 0;
  int count = min(samplesTaken, SMOOTH_WINDOW);
  for (int i = 0; i < count; i++) sum += smoothBuffer[i];
  return count > 0 ? sum / count : 0;
}

void loop() {
  unsigned long now = millis();

  // Non-blocking schedule: check the clock, never block with delay()
  if (now - lastSampleTime >= SAMPLE_INTERVAL_MS) {
    lastSampleTime = now;

    float raw = readRawFlowLitresPerMin();
    bool valveOpen = (digitalRead(VALVE_PIN) == LOW); // pressed = OPEN

    if (!isPlausible(raw)) {
      // Reject the impossible reading rather than trusting it or crashing
      Serial.print("{\"warning\":\"rejected implausible reading\",\"raw_value\":");
      Serial.print(raw);
      Serial.println("}");
      return; // do not push a bad value into the smoothing buffer
    }

    // Feed the plausible value into the moving-average smoother
    smoothBuffer[smoothIndex] = raw;
    smoothIndex = (smoothIndex + 1) % SMOOTH_WINDOW;
    samplesTaken++;

    // ---- LEVEL 2 - CHANGE 1 ----
    // smoothedAverage() was ALREADY being calculated before, but it was only
    // ever used internally to build flowLitresPerReading -- it was never
    // printed on its own. Now we print it directly, in L/min, so you can
    // watch this exact internal number follow the potentiometer live.
    float smoothedFlowLpm = round(smoothedAverage() * 10.0) / 10.0;

    float flowLitresPerReading = smoothedFlowLpm;
    // Convert L/min reading to litres delivered in this 3s interval,
    // scaled up to look like the ~5.5hr interval in the sample dataset,
    // purely so the numbers are comparable to ward_readings.json:
    float scaledLitres = round((flowLitresPerReading * 5.5) * 10.0) / 10.0;

    // ---- LEVEL 2 - CHANGE 2 ----
    // Count consecutive low-flow readings instead of alarming on just one.
    if (smoothedFlowLpm < LOW_FLOW_THRESHOLD_LPM) {
      lowFlowStreak++;
    } else {
      lowFlowStreak = 0;   // any normal reading resets the streak immediately
    }
    bool alarmActive = (lowFlowStreak >= ALARM_CONFIRM_COUNT);

    char idBuf[8];
    sprintf(idBuf, "SIM%03d", readingCounter++);

    // Print as JSON matching the dataset schema, plus the two new fields
    Serial.print("{");
    Serial.print("\"reading_id\":\""); Serial.print(idBuf); Serial.print("\",");
    Serial.print("\"ward\":\""); Serial.print(WARD_ID); Serial.print("\",");
    Serial.print("\"flow_litres\":"); Serial.print(scaledLitres); Serial.print(",");
    Serial.print("\"smoothed_flow_lpm\":"); Serial.print(smoothedFlowLpm); Serial.print(","); // CHANGE 1
    Serial.print("\"valve_state\":\""); Serial.print(valveOpen ? "OPEN" : "CLOSED"); Serial.print("\",");
    Serial.print("\"low_flow_streak\":"); Serial.print(lowFlowStreak); Serial.print(","); // CHANGE 2
    Serial.print("\"alarm\":"); Serial.print(alarmActive ? "true" : "false"); Serial.print(","); // CHANGE 2
    Serial.print("\"recorded_at_ms\":"); Serial.print(now); Serial.print(",");
    Serial.print("\"device_id\":\""); Serial.print(DEVICE_ID); Serial.print("\"");
    Serial.println("}");

    if (alarmActive) {
      Serial.println(">>> ALARM: low flow has been sustained for 3+ readings in a row! <<<");
    }
  }

  // Because we never call delay(), you could add more non-blocking tasks
  // here (e.g. Wi-Fi reconnect, LED heartbeat) and they would keep running.
}