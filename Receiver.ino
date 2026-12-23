
/* =========================================================
   LiFi AUTH v5.0 - RECEIVER
   Secure Rolling Colour Authentication

   Signal inputs:
   TX D9  -> A0 (Red)
   TX D10 -> A1 (Green)
   TX D11 -> A2 (Blue)

   LCD I2C:
   SDA -> A4
   SCL -> A5

   Status RGB LED:
   Red   -> D5
   Green -> D6
   Blue  -> D3
   ========================================================= */

#include <EEPROM.h>
#include <LiquidCrystal_I2C.h>
#include <stdint.h>

// ---------------- INPUT PINS ----------------

#define SIG_R A0
#define SIG_G A1
#define SIG_B A2

#define THRESHOLD 300

// ---------------- STATUS LED ----------------

#define LED_R 5
#define LED_G 6
#define LED_B 3

// ---------------- TIMING ----------------

#define SYMBOL_MS          300
#define GAP_MS              80
#define SYMBOL_PERIOD      380

#define START_FLASHES        3
#define POST_START_MS      300

#define START_ON_MIN       100
#define START_ON_MAX       220

#define START_OFF_MIN       50
#define START_OFF_MAX      180

// ---------------- PROTOCOL ----------------

#define COLOR_COUNT         30
#define PASSWORD_LENGTH     12
#define COUNTER_LENGTH       7
#define TOTAL_SYMBOLS       19

#define EEPROM_ADDRESS      0

#define SAMPLE_COUNT        16

// Maximum ADC error allowed per channel.

#define MAX_CHANNEL_ERROR  180

// Minimum separation between closest and
// second-closest colour distance.

#define MIN_DISTANCE_MARGIN 20000L

LiquidCrystal_I2C lcd(0x27, 16, 2);

// ---------------- SHARED SECRET ----------------
// MUST MATCH THE TRANSMITTER EXACTLY.

const uint8_t SHARED_KEY[16] = {
  0x21, 0x45, 0x73, 0x19,
  0xA2, 0xB4, 0xC6, 0xD8,
  0x31, 0x52, 0x74, 0x96,
  0xE1, 0xF3, 0x05, 0x17
};

// ---------------- RGB COLOUR PALETTE ----------------

const int CR[COLOR_COUNT] = {
  255, 0, 0, 255, 0, 255, 255, 148,
  128, 128, 0, 128, 0, 0, 255, 255,
  255, 255, 255, 255, 255, 255, 75, 139,
  255, 255, 0, 255, 64, 128
};

const int CG[COLOR_COUNT] = {
  0, 255, 0, 255, 255, 0, 255, 0,
  0, 0, 128, 0, 128, 0, 165, 127,
  192, 105, 182, 218, 20, 140, 0, 0,
  20, 160, 255, 69, 224, 0
};

const int CB[COLOR_COUNT] = {
  0, 0, 255, 0, 255, 255, 255, 211,
  0, 128, 0, 128, 128, 128, 0, 212,
  203, 180, 193, 185, 147, 0, 130, 139,
  147, 122, 0, 0, 208, 128
};

const char* CNAME[COLOR_COUNT] = {
  "RED", "GREEN", "BLUE", "YELLOW",
  "CYAN", "MAGENTA", "WHITE", "VIOLET",
  "MAROON", "OLIVE", "DARK GREEN", "PURPLE",
  "TEAL", "NAVY", "ORANGE", "SPRING GREEN",
  "PINK", "INDIAN RED", "PLUM", "GOLD",
  "CRIMSON", "DARK ORANGE", "INDIGO", "SLATE BLUE",
  "DEEP PINK", "MEDIUM AQUAMARINE", "YELLOW GREEN",
  "TOMATO", "TURQUOISE", "GRAY"
};

// =====================================================
// SIPHASH-2-4 IMPLEMENTATION
// =====================================================

#define ROTL64(x,b) (((x) << (b)) | ((x) >> (64-(b))))

#define SIPROUND do { \
  v0 += v1; v1 = ROTL64(v1,13); \
  v1 ^= v0; v0 = ROTL64(v0,32); \
  v2 += v3; v3 = ROTL64(v3,16); \
  v3 ^= v2; \
  v0 += v3; v3 = ROTL64(v3,21); \
  v3 ^= v0; \
  v2 += v1; v1 = ROTL64(v1,17); \
  v1 ^= v2; v2 = ROTL64(v2,32); \
} while(0)

uint64_t siphash24(const uint8_t *data, size_t len) {

  uint64_t k0 = 0;
  uint64_t k1 = 0;

  for (int i = 0; i < 8; i++) {
    k0 |= ((uint64_t)SHARED_KEY[i]) << (8 * i);
    k1 |= ((uint64_t)SHARED_KEY[i + 8]) << (8 * i);
  }

  uint64_t v0 = 0x736f6d6570736575ULL ^ k0;
  uint64_t v1 = 0x646f72616e646f6dULL ^ k1;
  uint64_t v2 = 0x6c7967656e657261ULL ^ k0;
  uint64_t v3 = 0x7465646279746573ULL ^ k1;

  size_t originalLen = len;

  while (len >= 8) {

    uint64_t m = 0;

    for (int i = 0; i < 8; i++)
      m |= ((uint64_t)data[i]) << (8 * i);

    v3 ^= m;

    SIPROUND;
    SIPROUND;

    v0 ^= m;

    data += 8;
    len -= 8;
  }

  uint64_t b = ((uint64_t)originalLen) << 56;

  for (size_t i = 0; i < len; i++)
    b |= ((uint64_t)data[i]) << (8 * i);

  v3 ^= b;

  SIPROUND;
  SIPROUND;

  v0 ^= b;

  v2 ^= 0xff;

  SIPROUND;
  SIPROUND;
  SIPROUND;
  SIPROUND;

  return v0 ^ v1 ^ v2 ^ v3;
}

#undef SIPROUND
#undef ROTL64

// =====================================================
// GENERATE EXPECTED AUTHENTICATION SYMBOL
// =====================================================

int generateSymbol(uint32_t counter, uint8_t position) {

  uint8_t message[9];

  message[0] = 'L';
  message[1] = 'I';
  message[2] = 'F';
  message[3] = 'I';

  message[4] = (uint8_t)(counter);
  message[5] = (uint8_t)(counter >> 8);
  message[6] = (uint8_t)(counter >> 16);
  message[7] = (uint8_t)(counter >> 24);

  message[8] = position;

  uint64_t hash = siphash24(message, sizeof(message));

  return (int)(hash % COLOR_COUNT);
}

// =====================================================
// EEPROM SESSION COUNTER
// =====================================================

// This stores the minimum acceptable counter.

uint32_t loadNextCounter() {

  uint32_t counter;

  EEPROM.get(EEPROM_ADDRESS, counter);

  if (counter == 0xFFFFFFFFUL) {

    counter = 0;

    EEPROM.put(EEPROM_ADDRESS, counter);
  }

  return counter;
}

void saveNextCounter(uint32_t counter) {

  EEPROM.put(EEPROM_ADDRESS, counter);
}

// =====================================================
// STATUS LED
// =====================================================

void setLED(int r, int g, int b) {

  analogWrite(LED_R, r);
  analogWrite(LED_G, g);
  analogWrite(LED_B, b);
}

void ledOff() {

  setLED(0, 0, 0);
}

void ledIdle() {

  setLED(0, 0, 35);
}

void ledReading() {

  setLED(0, 35, 35);
}

void ledGrant() {

  setLED(0, 255, 0);
}

// =====================================================
// RGB ADC READING
// =====================================================

int readAverage(int pin) {

  unsigned long total = 0;

  // First reading is discarded.

  analogRead(pin);

  for (int i = 0; i < SAMPLE_COUNT; i++) {

    total += analogRead(pin);
  }

  return total / SAMPLE_COUNT;
}

struct RGBValue {

  int r;
  int g;
  int b;
};

RGBValue readRGB() {

  RGBValue value;

  value.r = readAverage(SIG_R);
  value.g = readAverage(SIG_G);
  value.b = readAverage(SIG_B);

  return value;
}

// =====================================================
// DETECT CYAN START / END MARKER
// =====================================================

bool isCyan() {

  RGBValue v = readRGB();

  return (
    v.r < THRESHOLD &&
    v.g > THRESHOLD &&
    v.b > THRESHOLD
  );
}

// =====================================================
// COLOUR INTENSITY DECODER
// =====================================================

int readColorIndex() {

  RGBValue received = readRGB();

  long bestDistance = 0x7FFFFFFF;
  long secondDistance = 0x7FFFFFFF;

  int bestIndex = -1;

  for (int i = 0; i < COLOR_COUNT; i++) {

    // analogWrite(0..255) approximately maps
    // to analogRead(0..1023).

    int expectedR = CR[i] * 4;
    int expectedG = CG[i] * 4;
    int expectedB = CB[i] * 4;

    long dr = received.r - expectedR;
    long dg = received.g - expectedG;
    long db = received.b - expectedB;

    long distance =
      dr * dr +
      dg * dg +
      db * db;

    if (distance < bestDistance) {

      secondDistance = bestDistance;

      bestDistance = distance;

      bestIndex = i;
    }

    else if (distance < secondDistance) {

      secondDistance = distance;
    }
  }

  // Reject invalid measurements.

  if (bestIndex < 0)
    return -1;

  // Reject measurements too far from every colour.

  if (bestDistance >
      3L * MAX_CHANNEL_ERROR * MAX_CHANNEL_ERROR) {

    return -1;
  }

  // Reject ambiguous measurements.

  if ((secondDistance - bestDistance) <
      MIN_DISTANCE_MARGIN) {

    return -1;
  }

  return bestIndex;
}

// =====================================================
// START MARKER DETECTION
// =====================================================

bool waitCyanRise(unsigned long timeout) {

  unsigned long start = millis();

  while (millis() - start < timeout) {

    if (isCyan())
      return true;

    delay(2);
  }

  return false;
}

bool waitStart() {

  Serial.println("[RX] Waiting for start marker...");

  // Detect first CYAN rising edge.

  if (!waitCyanRise(15000))
    return false;

  // Validate three flashes.

  for (int flash = 0; flash < START_FLASHES; flash++) {

    unsigned long onStart = millis();

    // Measure CYAN ON duration.

    while (isCyan() &&
           millis() - onStart < 250) {

      delay(2);
    }

    unsigned long onDuration = millis() - onStart;

    if (onDuration < START_ON_MIN ||
        onDuration > START_ON_MAX) {

      Serial.println("[RX] Invalid start ON duration.");

      return false;
    }

    // Measure OFF duration between flashes.

    if (flash < START_FLASHES - 1) {

      unsigned long offStart = millis();

      while (!isCyan() &&
             millis() - offStart < 250) {

        delay(2);
      }

      unsigned long offDuration = millis() - offStart;

      if (offDuration < START_OFF_MIN ||
          offDuration > START_OFF_MAX) {

        Serial.println("[RX] Invalid start OFF duration.");

        return false;
      }

      if (!isCyan()) {

        Serial.println("[RX] Missing start flash.");

        return false;
      }
    }
  }

  Serial.println("[RX] Start marker validated.");

  // Synchronize with first data symbol.

  delay(POST_START_MS);

  return true;
}

// =====================================================
// END MARKER VALIDATION
// =====================================================

bool verifyEnd(unsigned long frameStart) {

  // End marker starts after all 19 symbols.

  unsigned long expectedEnd =
    frameStart + (unsigned long)TOTAL_SYMBOLS * SYMBOL_PERIOD;

  while ((long)(millis() - expectedEnd) < 0) {
    // Wait using absolute timestamp.
  }

  if (!isCyan())
    return false;

  delay(100);

  return isCyan();
}

// =====================================================
// DECODE BASE-30 SESSION COUNTER
// =====================================================

bool decodeCounter(int digits[], uint32_t &counter) {

  uint64_t value = 0;

  for (int i = COUNTER_LENGTH - 1; i >= 0; i--) {

    value = value * COLOR_COUNT + digits[i];
  }

  if (value > 0xFFFFFFFEULL)
    return false;

  counter = (uint32_t)value;

  return true;
}

// =====================================================
// DISPLAY
// =====================================================

void showIdleScreen() {

  lcd.clear();

  lcd.setCursor(0, 0);
  lcd.print("LiFi Auth Ready");

  lcd.setCursor(0, 1);
  lcd.print("Waiting for TX..");

  ledIdle();
}

void showProgress(int symbol, int idx) {

  lcd.setCursor(0, 0);
  lcd.print("Reading signal..");

  String line;

  if (symbol < COUNTER_LENGTH) {

    line = "Header ";
    line += String(symbol + 1);
  }

  else {

    line = "Password ";
    line += String(symbol - COUNTER_LENGTH + 1);
  }

  line += ": ";

  if (idx >= 0)
    line += CNAME[idx];
  else
    line += "INVALID";

  while (line.length() < 16)
    line += " ";

  lcd.setCursor(0, 1);
  lcd.print(line.substring(0, 16));
}

// =====================================================
// ACCESS CONTROL
// =====================================================

void grantAccess(uint32_t counter) {

  Serial.println();
  Serial.println("[RX] ACCESS GRANTED");

  Serial.print("[RX] Accepted counter: ");
  Serial.println(counter);

  lcd.clear();

  lcd.setCursor(0, 0);
  lcd.print(" ACCESS GRANTED ");

  lcd.setCursor(0, 1);
  lcd.print(" Welcome! :)");

  ledGrant();

  delay(3000);

  ledOff();
}

void denyAccess(const char* reason) {

  Serial.println();
  Serial.println("[RX] ACCESS DENIED");

  Serial.print("[RX] Reason: ");
  Serial.println(reason);

  lcd.clear();

  lcd.setCursor(0, 0);
  lcd.print(" ACCESS DENIED ");

  lcd.setCursor(0, 1);
  lcd.print(" Invalid key!");

  for (int i = 0; i < 6; i++) {

    setLED(255, 0, 0);
    delay(170);

    ledOff();
    delay(130);
  }

  delay(1000);
}

// =====================================================
// AUTHENTICATION PROCESS
// =====================================================

void authenticate() {

  // Phase 1: Start detection.

  if (!waitStart()) {

    Serial.println("[RX] Start marker failed.");

    return;
  }

  ledReading();

  lcd.clear();

  lcd.setCursor(0, 0);
  lcd.print("Reading signal..");

  Serial.println("[RX] Receiving 19 symbols...");

  // This timestamp anchors the complete frame.

  unsigned long frameStart = millis();

  int received[TOTAL_SYMBOLS];

  // Phase 2: Read 19 colour symbols.

  for (int i = 0; i < TOTAL_SYMBOLS; i++) {

    // Absolute symbol timing prevents accumulated drift.

    unsigned long target =
      frameStart + (unsigned long)i * SYMBOL_PERIOD;

    while ((long)(millis() - target) < 0) {
      // Wait for exact symbol position.
    }

    // Sample inside the stable ON period.

    delay(70);

    received[i] = readColorIndex();

    showProgress(i, received[i]);

    Serial.print("[RX] Symbol ");
    Serial.print(i + 1);
    Serial.print(": ");

    if (received[i] >= 0) {

      Serial.println(CNAME[received[i]]);
    }

    else {

      Serial.println("INVALID");
    }
  }

  // Phase 3: Validate end marker.

  if (!verifyEnd(frameStart)) {

    denyAccess("Invalid end marker");

    return;
  }

  Serial.println("[RX] End marker validated.");

  // Phase 4: Check for invalid symbols.

  for (int i = 0; i < TOTAL_SYMBOLS; i++) {

    if (received[i] < 0) {

      denyAccess("Invalid RGB measurement");

      return;
    }
  }

  // Phase 5: Decode counter header.

  int header[COUNTER_LENGTH];

  for (int i = 0; i < COUNTER_LENGTH; i++) {

    header[i] = received[i];
  }

  uint32_t sessionCounter;

  if (!decodeCounter(header, sessionCounter)) {

    denyAccess("Invalid session counter");

    return;
  }

  Serial.println();
  Serial.print("[RX] Received counter: ");
  Serial.println(sessionCounter);

  // Phase 6: Replay protection.

  uint32_t nextCounter = loadNextCounter();

  Serial.print("[RX] Minimum acceptable counter: ");
  Serial.println(nextCounter);

  if (sessionCounter < nextCounter) {

    denyAccess("Replay detected");

    return;
  }

  // Phase 7: Generate expected password.

  int expected[PASSWORD_LENGTH];

  for (int i = 0; i < PASSWORD_LENGTH; i++) {

    expected[i] = generateSymbol(sessionCounter, i);
  }

  // Phase 8: Constant-time sequence comparison.

  uint8_t difference = 0;

  Serial.println();
  Serial.println("[RX] Comparing authentication sequence...");

  for (int i = 0; i < PASSWORD_LENGTH; i++) {

    int actual = received[COUNTER_LENGTH + i];

    Serial.print("[RX] Expected: ");
    Serial.print(CNAME[expected[i]]);

    Serial.print(" | Received: ");
    Serial.println(CNAME[actual]);

    difference |= (uint8_t)(expected[i] ^ actual);
  }

  if (difference != 0) {

    denyAccess("Authentication mismatch");

    return;
  }

  // Phase 9: Persist accepted session.

  saveNextCounter(sessionCounter + 1);

  Serial.println("[RX] Counter updated in EEPROM.");

  // Phase 10: Grant access.

  grantAccess(sessionCounter);
}

// =====================================================
// SETUP
// =====================================================

void setup() {

  pinMode(LED_R, OUTPUT);
  pinMode(LED_G, OUTPUT);
  pinMode(LED_B, OUTPUT);

  ledOff();

  Serial.begin(9600);

  lcd.init();
  lcd.backlight();

  lcd.setCursor(0, 0);
  lcd.print("LiFi Auth v5.0");

  lcd.setCursor(0, 1);
  lcd.print("Initializing...");

  delay(1500);

  uint32_t nextCounter = loadNextCounter();

  Serial.println();
  Serial.println("LiFi Auth RX v5.0");
  Serial.println("Secure Rolling Colour Authentication");

  Serial.print("[RX] Minimum counter: ");
  Serial.println(nextCounter);

  showIdleScreen();
}

// =====================================================
// MAIN LOOP
// =====================================================

void loop() {

  showIdleScreen();

  authenticate();

  delay(500);
}
