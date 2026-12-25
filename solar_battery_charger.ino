#include <Arduino.h>
#include <Wire.h>

// ---------- Pins (match the Rev B schematic) ----------
constexpr int PIN_VSENSE = 4;
constexpr int PIN_ISENSE = 5;
constexpr int PIN_PERMIT = 6;    // LOW = switch closed
constexpr int PIN_SDA    = 8;
constexpr int PIN_SCL    = 9;
constexpr int PIN_RELAY  = 21;   // HIGH = relay closed

// ---------- Scaling ----------
constexpr float V_RATIO    = (51.0f + 10.0f) / 10.0f;  // R1, R2
constexpr float V_CAL      = 1.000f;   // multimeter reading / displayed reading
constexpr float I_DIVIDER  = 2.0f;     // R3, R4
constexpr float ACS_MV_A   = 185.0f;   // ACS712-05B sensitivity
constexpr int   ZERO_MIN_MV = 1100;    // accepted zero-current level at GPIO5
constexpr int   ZERO_MAX_MV = 1400;

// ---------- Limits ----------
constexpr float OVER_VOLT     = 15.5f;  // V
constexpr float OVER_CURR     = 1.10f;  // A
constexpr float REVERSE_CURR  = -0.20f; // A
constexpr float COMPLETE_CURR = 0.10f;  // A, demo "charge complete" level
constexpr uint32_t COMPLETE_MS = 10000; // current must stay low this long
constexpr uint32_t SETTLE_MS   = 500;   // ignore low current after closing
constexpr uint32_t DEBOUNCE_MS = 50;

enum State { WAIT_OPEN, READY, RUNNING, COMPLETE, F_OVERVOLT, F_OVERCURR, F_REVERSE, F_SENSOR };
const char* const STATE_NAME[] = {
  "OPEN P4", "READY", "RUNNING", "COMPLETE", "OVER VOLT", "OVER CURR", "REVERSE I", "SENSOR ERR"
};

State state = WAIT_OPEN;
float volts = 0, amps = 0;
float zeroMv = 1250;
uint32_t runStart = 0, lowSince = 0;

// ---------- Minimal driver: 16x2 LCD with PCF8574 I2C backpack ----------
uint8_t lcdAddr = 0;

void lcdBus(uint8_t value) {
  Wire.beginTransmission(lcdAddr);
  Wire.write(value | 0x08);            // backlight on
  Wire.endTransmission();
}
void lcdNibble(uint8_t nibble, uint8_t rs) {
  uint8_t v = (nibble & 0xF0) | rs;
  lcdBus(v | 0x04);                    // E high
  delayMicroseconds(1);
  lcdBus(v);                           // E low
  delayMicroseconds(50);
}
void lcdByte(uint8_t value, uint8_t rs) {
  lcdNibble(value & 0xF0, rs);
  lcdNibble(value << 4, rs);
}
void lcdInit() {
  const uint8_t candidates[] = {0x27, 0x3F};
  for (uint8_t a : candidates) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) { lcdAddr = a; break; }
  }
  if (!lcdAddr) return;                // LCD is optional
  delay(50);
  lcdNibble(0x30, 0); delay(5);
  lcdNibble(0x30, 0); delay(1);
  lcdNibble(0x30, 0); delay(1);
  lcdNibble(0x20, 0);                  // 4-bit mode
  lcdByte(0x28, 0);                    // 2 lines
  lcdByte(0x0C, 0);                    // display on
  lcdByte(0x06, 0);                    // cursor moves right
  lcdByte(0x01, 0); delay(2);          // clear
}
void lcdLine(uint8_t row, const char* text) {
  if (!lcdAddr) return;
  lcdByte(row ? 0xC0 : 0x80, 0);
  char padded[17];
  snprintf(padded, sizeof(padded), "%-16s", text);
  for (int i = 0; i < 16; i++) lcdByte(padded[i], 1);
}

// ---------- Measurement ----------
float readMilliVolts(int pin, int samples) {
  uint32_t sum = 0;
  for (int i = 0; i < samples; i++) {
    sum += analogReadMilliVolts(pin);
    delayMicroseconds(200);
  }
  return (float)sum / samples;
}

void measure() {
  volts = readMilliVolts(PIN_VSENSE, 32) / 1000.0f * V_RATIO * V_CAL;
  float mv = readMilliVolts(PIN_ISENSE, 64);
  amps = (mv - zeroMv) * I_DIVIDER / ACS_MV_A;
}

// ---------- Control ----------
void setState(State next) {
  state = next;
  digitalWrite(PIN_RELAY, next == RUNNING ? HIGH : LOW);
  if (next == RUNNING) { runStart = millis(); lowSince = 0; }
  Serial.printf("State: %s\n", STATE_NAME[next]);
}

bool permitClosed() {                  // debounced
  static bool stable = false, last = false;
  static uint32_t changed = 0;
  bool raw = digitalRead(PIN_PERMIT) == LOW;
  if (raw != last) { last = raw; changed = millis(); }
  if (millis() - changed >= DEBOUNCE_MS) stable = raw;
  return stable;
}

void control() {
  static uint8_t overCount = 0;
  bool permit = permitClosed();
  uint32_t now = millis();

  if (state == F_SENSOR) return;       // needs a reset

  if (!permit) {
    if (state != READY && digitalRead(PIN_PERMIT) == HIGH) setState(READY);
    return;
  }

  if (state == READY) { overCount = 0; setState(RUNNING); return; }
  if (state != RUNNING) return;        // latched until P4 opens

  if (volts > OVER_VOLT)   { setState(F_OVERVOLT); return; }
  if (amps < REVERSE_CURR) { setState(F_REVERSE);  return; }

  overCount = (amps > OVER_CURR) ? overCount + 1 : 0;
  if (overCount >= 2)      { setState(F_OVERCURR); return; }

  if (now - runStart < SETTLE_MS) return;
  if (amps < COMPLETE_CURR) {
    if (lowSince == 0) lowSince = now;
    else if (now - lowSince >= COMPLETE_MS) setState(COMPLETE);
  } else {
    lowSince = 0;
  }
}

void report() {
  static uint32_t last = 0;
  if (millis() - last < 500) return;
  last = millis();

  char line[24];
  snprintf(line, sizeof(line), "%5.2fV %5.2fA", volts, amps);
  lcdLine(0, line);
  lcdLine(1, STATE_NAME[state]);
  Serial.printf("V=%.2f  I=%.3f  relay=%d  %s\n",
                volts, amps, digitalRead(PIN_RELAY), STATE_NAME[state]);
}

void setup() {
  digitalWrite(PIN_RELAY, LOW);
  pinMode(PIN_RELAY, OUTPUT);
  pinMode(PIN_PERMIT, INPUT);          // R7 is the external pull-up
  Serial.begin(115200);
  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);

  Wire.begin(PIN_SDA, PIN_SCL, 100000);
  Wire.setTimeOut(20);
  lcdInit();
  lcdLine(0, "Solar S3 bench");
  lcdLine(1, "Zeroing...");

  delay(1000);                         // relay open, so current is zero
  zeroMv = readMilliVolts(PIN_ISENSE, 500);
  Serial.printf("Current zero: %.0f mV\n", zeroMv);
  if (zeroMv < ZERO_MIN_MV || zeroMv > ZERO_MAX_MV) setState(F_SENSOR);
  else setState(WAIT_OPEN);
}

void loop() {
  measure();
  control();
  report();
  delay(10);
}