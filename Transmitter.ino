
/* =========================================================
   LiFi AUTH v5.0 - TRANSMITTER
   Secure Rolling Colour Authentication

   RGB LED:
   Red   -> D9
   Green -> D10
   Blue  -> D11

   Button -> D2

   Receiver:
   D9  -> A0
   D10 -> A1
   D11 -> A2
   GND -> GND
   ========================================================= */

#include <EEPROM.h>
#include <stdint.h>

// ---------------- PIN CONFIGURATION ----------------

#define PIN_R       9
#define PIN_G      10
#define PIN_B      11
#define BTN_PIN     2

// ---------------- TIMING ----------------

#define SYMBOL_MS          300
#define GAP_MS              80
#define SYMBOL_PERIOD      380

#define START_FLASH_ON     150
#define START_FLASH_OFF    100
#define START_FLASHES        3

#define POST_START_MS      300
#define END_ON             600

// ---------------- PROTOCOL ----------------

#define COLOR_COUNT         30
#define PASSWORD_LENGTH     12
#define COUNTER_LENGTH       7
#define TOTAL_SYMBOLS       19

#define EEPROM_ADDRESS      0

// ---------------- SHARED SECRET ----------------
// MUST BE IDENTICAL ON BOTH ARDUINOS.
// Replace this example key with your own random key.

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
// GENERATE ONE KEYED COLOUR SYMBOL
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
// EEPROM COUNTER
// =====================================================

uint32_t loadCounter() {

  uint32_t counter;

  EEPROM.get(EEPROM_ADDRESS, counter);

  // Initialize erased EEPROM.

  if (counter == 0xFFFFFFFFUL) {

    counter = 0;

    EEPROM.put(EEPROM_ADDRESS, counter);
  }

  return counter;
}

void saveCounter(uint32_t counter) {

  EEPROM.put(EEPROM_ADDRESS, counter);
}

// =====================================================
// RGB LED CONTROL
// =====================================================

void setRGB(int r, int g, int b) {

  analogWrite(PIN_R, r);
  analogWrite(PIN_G, g);
  analogWrite(PIN_B, b);
}

void allOff() {

  setRGB(0, 0, 0);
}

void transmitSymbol(int idx) {

  setRGB(CR[idx], CG[idx], CB[idx]);

  delay(SYMBOL_MS);

  allOff();

  delay(GAP_MS);
}

// =====================================================
// START AND END MARKERS
// =====================================================

void sendStart() {

  for (int i = 0; i < START_FLASHES; i++) {

    setRGB(0, 255, 255);

    delay(START_FLASH_ON);

    allOff();

    delay(START_FLASH_OFF);
  }

  delay(POST_START_MS);
}

void sendEnd() {

  setRGB(0, 255, 255);

  delay(END_ON);

  allOff();
}

// =====================================================
// COUNTER ENCODING - BASE 30
// =====================================================

void encodeCounter(uint32_t counter, int output[]) {

  uint32_t value = counter;

  for (int i = 0; i < COUNTER_LENGTH; i++) {

    output[i] = value % COLOR_COUNT;

    value /= COLOR_COUNT;
  }
}

// =====================================================
// MAIN TRANSMISSION
// =====================================================

void transmit() {

  uint32_t counter = loadCounter();

  // Reserve the counter BEFORE transmission.
  // This prevents reuse after a transmitter restart.

  if (counter >= 0xFFFFFFFEUL) {

    Serial.println("[TX] Counter exhausted.");
    return;
  }

  saveCounter(counter + 1);

  int header[COUNTER_LENGTH];

  int password[PASSWORD_LENGTH];

  encodeCounter(counter, header);

  Serial.println();
  Serial.println("================================");
  Serial.println("[TX] NEW AUTHENTICATION SESSION");
  Serial.print("[TX] Session counter: ");
  Serial.println(counter);
  Serial.println("================================");

  // Generate 12 keyed symbols.

  for (int i = 0; i < PASSWORD_LENGTH; i++) {

    password[i] = generateSymbol(counter, i);
  }

  // Print generated password.

  Serial.println("[TX] Authentication password:");

  for (int i = 0; i < PASSWORD_LENGTH; i++) {

    Serial.print(CNAME[password[i]]);
    Serial.print(" ");
  }

  Serial.println();

  // START marker.

  sendStart();

  Serial.println("[TX] Sending counter header...");

  // Transmit 7 counter symbols.

  for (int i = 0; i < COUNTER_LENGTH; i++) {

    Serial.print("[TX] Header ");
    Serial.print(i + 1);
    Serial.print(": ");
    Serial.println(CNAME[header[i]]);

    transmitSymbol(header[i]);
  }

  Serial.println("[TX] Sending authentication sequence...");

  // Transmit 12 authentication symbols.

  for (int i = 0; i < PASSWORD_LENGTH; i++) {

    Serial.print("[TX] Password ");
    Serial.print(i + 1);
    Serial.print(": ");
    Serial.println(CNAME[password[i]]);

    transmitSymbol(password[i]);
  }

  // END marker.

  sendEnd();

  Serial.println("[TX] Transmission complete.");
  Serial.println("[TX] Waiting for next button press.");
}

// =====================================================
// BUTTON HANDLING
// =====================================================

bool lastBtn = HIGH;

void setup() {

  pinMode(PIN_R, OUTPUT);
  pinMode(PIN_G, OUTPUT);
  pinMode(PIN_B, OUTPUT);

  pinMode(BTN_PIN, INPUT_PULLUP);

  allOff();

  Serial.begin(9600);

  uint32_t counter = loadCounter();

  Serial.println();
  Serial.println("LiFi Auth TX v5.0");
  Serial.println("Secure Rolling Colour Authentication");

  Serial.print("[TX] Next session: ");
  Serial.println(counter);

  Serial.println("[TX] Ready. Press button.");
}

void loop() {

  bool btn = digitalRead(BTN_PIN);

  if (lastBtn == HIGH && btn == LOW) {

    delay(30);

    if (digitalRead(BTN_PIN) == LOW) {

      transmit();

      // Wait for button release.

      while (digitalRead(BTN_PIN) == LOW) {
        delay(10);
      }
    }
  }

  lastBtn = digitalRead(BTN_PIN);
}
