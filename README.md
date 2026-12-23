# LiFi-Based Password Authentication System
### Secure Rolling Colour Authentication — Arduino Direct-Wire Implementation

![Arduino](https://img.shields.io/badge/Platform-Arduino_Nano_(ATmega328P)-00979D?logo=arduino)
![Version](https://img.shields.io/badge/Version-v5.0-blue)
![Protocol](https://img.shields.io/badge/Protocol-SipHash--2--4-purple)
![Authentication](https://img.shields.io/badge/Authentication-Rolling_Password-green)
![Authors](https://img.shields.io/badge/Authors-Pratyush_Verma-orange)

---

## 📋 Table of Contents

- [Overview](#-overview)
- [What's New in v5.0](#-whats-new-in-v50)
- [System Architecture](#-system-architecture)
- [How It Works](#-how-it-works)
- [Secure Rolling Password Generation](#-secure-rolling-password-generation)
- [30-Colour RGB Palette](#-30-colour-rgb-palette)
- [Transmission Protocol](#-transmission-protocol)
- [Session Counter and Replay Protection](#-session-counter-and-replay-protection)
- [Repository Structure](#-repository-structure)
- [Hardware Required](#-hardware-required)
- [Wiring Guide](#-wiring-guide)
- [Software Requirements](#-software-requirements)
- [Security Configuration](#-security-configuration)
- [Installation and Upload](#-installation-and-upload)
- [Serial Monitor Output](#-serial-monitor-output)
- [Testing and Validation](#-testing-and-validation)
- [Troubleshooting](#-troubleshooting)
- [Security Analysis and Limitations](#-security-analysis-and-limitations)
- [Version History](#-version-history)
- [Authors](#-authors)

---

## 🔍 Overview

LiFi-Based Password Authentication System is an Arduino-based authentication prototype that uses RGB colour sequences to implement a light-based, rolling-password authentication mechanism.

The system consists of two Arduino Nano (ATmega328P) microcontrollers:

1. **Transmitter (TX):** Generates a session-specific authentication sequence using a shared secret key and a persistent session counter. It transmits the sequence through an RGB LED using PWM signals.
2. **Receiver (RX):** Measures the incoming RGB signal through analog inputs, reconstructs the session counter, independently generates the expected authentication sequence, and grants or denies access.

Unlike the previous fixed-password implementation, v5.0 generates a different 12-symbol authentication sequence for every session.

### Core Features

| Feature | Implementation |
|---|---|
| Microcontrollers | 2 × Arduino Nano |
| Communication | Direct-wire RGB PWM |
| Colour palette | 30 RGB colours |
| Authentication length | 12 colour symbols |
| Session identifier | 32-bit counter |
| Counter encoding | Base-30, 7 symbols |
| Keyed generation | SipHash-2-4 |
| Shared secret | 128-bit key |
| Counter storage | EEPROM |
| Replay protection | Persistent counter validation |
| Synchronization | Three CYAN start flashes |
| Receiver feedback | 16×2 I2C LCD |
| Status indication | RGB LED |

### Direct-Wire Architecture

The optical LED-to-photodetector channel is replaced by a direct electrical connection for hardware reliability and easier signal measurement.

The RGB LED still visually displays the transmitted colours, while the receiver reads the three PWM channels through its analog inputs.

```text
          TRANSMITTER
       Arduino Nano TX

       D9  ────────────────► A0 (RX Red)
       D10 ────────────────► A1 (RX Green)
       D11 ────────────────► A2 (RX Blue)
       GND ────────────────► GND

          RECEIVER
       Arduino Nano RX
```

**Note:** This is a LiFi-inspired direct-wire implementation, not a fully optical LiFi communication channel. An actual optical implementation requires photodetectors and suitable signal-conditioning circuitry.

---

## 🆕 What's New in v5.0

Version 5.0 introduces a complete change to the authentication mechanism.

| Component | Previous v4.5 | New v5.0 |
|---|---|---|
| Password | Fixed 8-character password | Rolling 12-colour password |
| Colour encoding | ASCII mod 8 | Keyed generation mod 30 |
| Available colours | 8 | 30 |
| Password generation | Static | Session-dependent |
| Cryptographic algorithm | None | SipHash-2-4 |
| Shared secret | Not required | 128-bit key |
| Session counter | Not available | 32-bit counter |
| Counter storage | Not available | EEPROM |
| Replay protection | Basic timing-based approach | Persistent counter validation |
| Colour decoding | 8-state binary lookup | 30-colour RGB intensity matching |
| Synchronization | Fixed timing | Start-marker-based synchronization |

### Major Improvements

**1. Dynamic Password Generation**

Each authentication attempt uses a new colour sequence.

**2. Larger Colour Space**

The system supports 30 predefined RGB colours rather than only eight binary RGB combinations.

**3. Cryptographic Sequence Generation**

SipHash-2-4 generates session-specific pseudorandom symbols using the shared secret.

**4. Persistent Session Management**

EEPROM maintains the session counter even after an Arduino restart.

**5. Replay Protection**

Previously accepted session counters are rejected.

**6. Missed-Session Recovery**

The receiver can accept a valid future session, allowing synchronization to recover when an earlier transmission is missed.

---

## ⚙️ System Architecture

### Overall Architecture

```text
                 TRANSMITTER
              Arduino Nano (TX)
                       |
                [Button Press]
                       |
               [Read EEPROM]
                       |
              [Session Counter]
                       |
             [Shared Secret Key]
                       |
                [SipHash-2-4]
                       |
             [Generate 12 Symbols]
                       |
               [Encode Counter]
                 Base-30
                       |
                [Build Packet]
                       |
               [RGB PWM Output]
                       |
              D9 / D10 / D11
                       |
                       ▼
              DIRECT-WIRE CHANNEL
                       |
                       ▼
                  RECEIVER
              Arduino Nano (RX)
                       |
              [Detect CYAN Start]
                       |
              [Synchronize Timing]
                       |
              [Read RGB Intensities]
                       |
             [Decode 19 Symbols]
                       |
               [Decode Counter]
                       |
              [Check EEPROM State]
                       |
               [Replay Validation]
                       |
             [Generate Expected Key]
                       |
                [SipHash-2-4]
                       |
               [Compare 12 Symbols]
                       |
                 [Decision]
                       |
               ┌───────┴───────┐
               ▼               ▼
          ACCESS GRANTED  ACCESS DENIED
               |               |
           Green LED       Red LED
           LCD Message     LCD Message
```

### Main Modules

| Module | Responsibility |
|---|---|
| Shared Key Management | Stores the common cryptographic key |
| SipHash Module | Generates keyed pseudorandom output |
| Colour Generator | Maps generated values to 30 RGB colours |
| Counter Encoder | Converts the session counter into base-30 symbols |
| PWM Transmitter | Sends the RGB sequence |
| RGB Decoder | Identifies incoming colours through intensity measurements |
| Synchronization Module | Detects the start marker and aligns symbol timing |
| Replay Protection | Rejects previously accepted sessions |
| EEPROM Manager | Maintains persistent session state |
| Authentication Module | Compares received and expected sequences |
| LCD Controller | Displays authentication results |

---

## 🔐 How It Works

The authentication process consists of ten stages.

### Stage 1: Button Activation

The transmitter waits for a push-button event on D2.

When pressed, it starts a new authentication session.

### Stage 2: Session Counter Retrieval

The transmitter reads its persistent counter from EEPROM.

Example:

```text
Current session counter: 5
Next session counter: 6
```

The transmitter reserves the next counter before transmission.

### Stage 3: Password Generation

The transmitter uses SipHash-2-4 with the shared key and session counter to generate 12 colour indices.

Each generated index is between 0 and 29.

### Stage 4: Counter Encoding

The session counter is encoded into seven base-30 colour symbols.

### Stage 5: Start Marker

The transmitter sends three CYAN flashes.

The receiver detects the marker and synchronizes with the transmission.

### Stage 6: Header Transmission

Seven RGB symbols communicate the session counter.

### Stage 7: Password Transmission

Twelve RGB symbols communicate the rolling authentication sequence.

### Stage 8: Receiver Decoding

The receiver measures the incoming RGB intensities and identifies the closest matching colour from its 30-colour palette.

### Stage 9: Authentication

The receiver independently generates the expected sequence using the same shared secret and session counter.

It compares the twelve received symbols against the expected sequence.

### Stage 10: Access Decision

If all symbols match and the counter is valid:

- The receiver updates its EEPROM.
- The LCD displays ACCESS GRANTED.
- The status LED turns green.

Otherwise:

- Access is denied.
- The LCD displays ACCESS DENIED.
- The status LED flashes red.

---

## 🔑 Secure Rolling Password Generation

Version 5.0 uses SipHash-2-4 as its keyed pseudorandom generation function.

### Shared Secret Key

Both Arduinos contain an identical 128-bit key.

Example configuration:

```cpp
const uint8_t SHARED_KEY[16] = {
  0x21, 0x45, 0x73, 0x19,
  0xA2, 0xB4, 0xC6, 0xD8,
  0x31, 0x52, 0x74, 0x96,
  0xE1, 0xF3, 0x05, 0x17
};
```

This is a demonstration key. It must be replaced with a securely generated key before deployment.

### Password Generation Formula

For each position in the password:

\[
P_i = \operatorname{SipHash}_{K}(M_i) \bmod 30
\]

Where:

- \(K\): Shared 128-bit secret.
- \(M_i\): Message containing the protocol identifier, session counter and symbol position.
- \(P_i\): Generated colour index.
- \(i\): Symbol position from 0 to 11.

The message is structured as:

```text
Byte 0-3: "LIFI"
Byte 4-7: Session counter
Byte 8:   Symbol position
```

### Why Use SipHash-2-4?

SipHash is a keyed hash function designed to produce pseudorandom-looking outputs from a secret key.

Its advantages for this implementation include:

- Small implementation footprint.
- No external cryptographic library required.
- Fast execution on resource-constrained microcontrollers.
- Keyed output generation.
- Deterministic output for both devices when the key and input match.

### Password Length and Entropy

The system uses 12 symbols selected from 30 possible colours.

The theoretical sequence space is:

\[
N = 30^{12}
\]

The corresponding maximum sequence-space entropy is:

\[
H = 12\log_2(30)
\]

\[
\boxed{H \approx 58.87\text{ bits}}
\]

This describes the colour-sequence space, not a 128-bit authentication tag.

---

## 🎨 30-Colour RGB Palette

The system supports 30 predefined RGB colours.

Each colour is represented by three PWM intensity values between 0 and 255.

| Index | Colour | R | G | B |
|---:|---|---:|---:|---:|
| 0 | RED | 255 | 0 | 0 |
| 1 | GREEN | 0 | 255 | 0 |
| 2 | BLUE | 0 | 0 | 255 |
| 3 | YELLOW | 255 | 255 | 0 |
| 4 | CYAN | 0 | 255 | 255 |
| 5 | MAGENTA | 255 | 0 | 255 |
| 6 | WHITE | 255 | 255 | 255 |
| 7 | VIOLET | 148 | 0 | 211 |
| 8 | MAROON | 128 | 0 | 0 |
| 9 | OLIVE | 128 | 128 | 0 |
| 10 | DARK GREEN | 0 | 128 | 0 |
| 11 | PURPLE | 128 | 0 | 128 |
| 12 | TEAL | 0 | 128 | 128 |
| 13 | NAVY | 0 | 0 | 128 |
| 14 | ORANGE | 255 | 165 | 0 |
| 15 | SPRING GREEN | 255 | 127 | 212 |
| 16 | PINK | 255 | 192 | 203 |
| 17 | INDIAN RED | 255 | 105 | 180 |
| 18 | PLUM | 255 | 182 | 193 |
| 19 | GOLD | 255 | 218 | 185 |
| 20 | CRIMSON | 255 | 20 | 147 |
| 21 | DARK ORANGE | 255 | 140 | 0 |
| 22 | INDIGO | 75 | 0 | 130 |
| 23 | SLATE BLUE | 139 | 0 | 139 |
| 24 | DEEP PINK | 255 | 20 | 147 |
| 25 | MEDIUM AQUAMARINE | 255 | 160 | 122 |
| 26 | YELLOW GREEN | 0 | 255 | 0 |
| 27 | TOMATO | 255 | 69 | 0 |
| 28 | TURQUOISE | 64 | 224 | 208 |
| 29 | GRAY | 128 | 0 | 128 |

**Important:** The RGB arrays are the source of truth for the implementation. Some colour names in the original palette are approximate or duplicated in RGB space. In particular, the current palette contains duplicate RGB values, so all 30 indices cannot be uniquely distinguished by RGB intensity alone. This must be corrected before claiming reliable 30-colour decoding. The receiver's nearest-colour decoder cannot distinguish identical RGB entries.

---

## 📡 Transmission Protocol

Every authentication attempt follows the same frame structure.

### Packet Structure

```text
┌─────────────────────────────────────────────┐
│              LiFi AUTH FRAME                │
├─────────────────────────────────────────────┤
│ START MARKER                                │
│ 3 × CYAN flashes                            │
│ 150ms ON / 100ms OFF                        │
├─────────────────────────────────────────────┤
│ SYNCHRONIZATION GAP                         │
│ 300ms                                       │
├─────────────────────────────────────────────┤
│ SESSION COUNTER HEADER                      │
│ 7 colour symbols                            │
│ Base-30 encoded                             │
├─────────────────────────────────────────────┤
│ AUTHENTICATION PASSWORD                     │
│ 12 colour symbols                           │
│ SipHash-derived                             │
├─────────────────────────────────────────────┤
│ END MARKER                                  │
│ CYAN ON for 600ms                           │
└─────────────────────────────────────────────┘
```

### Symbol Timing

| Parameter | Duration |
|---|---:|
| Symbol ON time | 300 ms |
| Symbol OFF time | 80 ms |
| Symbol period | 380 ms |
| Start flash ON | 150 ms |
| Start flash OFF | 100 ms |
| Number of start flashes | 3 |
| Post-start delay | 300 ms |
| End marker | 600 ms |

Total data symbols:

\[
7+12=19
\]

Total data transmission duration:

\[
19\times380=7220\text{ ms}
\]

The receiver uses absolute timestamps to maintain the symbol timing grid and prevent accumulated timing drift.

---

## 🔢 Session Counter and Replay Protection

Both Arduinos maintain separate session counters in EEPROM.

### Transmitter Counter

The transmitter:

1. Reads the current counter.
2. Reserves the counter by incrementing EEPROM.
3. Generates the authentication sequence.
4. Sends the session counter and password.

The counter is reserved before transmission to avoid reusing a session following an interrupted transmission.

### Base-30 Encoding

The counter is represented using seven base-30 digits.

\[
C=d_0+30d_1+30^2d_2+\cdots+30^6d_6
\]

Each digit is represented by one colour index.

### Receiver Counter

The receiver stores the minimum acceptable session counter.

It accepts a session only when:

- The received header is valid.
- The session counter is not older than the stored counter.
- All twelve authentication symbols match.

After successful authentication:

\[
C_{\text{RX,next}}=C_{\text{received}}+1
\]

### Example

| Session | TX Counter | RX Minimum | Result |
|---|---:|---:|---|
| 1 | 0 | 0 | Accepted |
| 2 | 1 | 1 | Accepted |
| 3 | 2 | 2 | Accepted |
| 4 | 3 | 3 | Accepted |

If session 2 is missed, the receiver can still accept session 3 because the received counter is greater than its minimum acceptable counter.

This provides missed-session recovery without accepting previously authenticated sessions.

**Important:** The counter provides basic replay protection. It does not prevent real-time relay attacks, and an attacker can still cause denial of service by interfering with transmissions.

---

## 📁 Repository Structure

```text
LiFi-Auth/
│
├── tx/
│   └── LiFi_TX_v5.ino
│
├── rx/
│   └── LiFi_RX_v5.ino
│
├── README.md
│
└── LICENSE
```

---

## 🔧 Hardware Required

### Transmitter

| Component | Quantity | Purpose |
|---|---:|---|
| Arduino Nano ATmega328P | 1 | Main controller |
| RGB LED – Common Cathode | 1 | Colour transmission |
| 220 Ω resistors | 3 | LED current limiting |
| Push button | 1 | Authentication trigger |
| Breadboard | 1 | Circuit assembly |
| USB cable | 1 | Programming and power |
| Jumper wires | As required | Connections |

### Receiver

| Component | Quantity | Purpose |
|---|---:|---|
| Arduino Nano ATmega328P | 1 | Main controller |
| 16×2 LCD with I2C backpack | 1 | Authentication output |
| RGB LED – Common Cathode | 1 | Status indication |
| 220 Ω resistors | 3 | LED current limiting |
| Breadboard | 1 | Circuit assembly |
| USB cable | 1 | Programming and power |
| Jumper wires | As required | Connections |

---

## 🔌 Wiring Guide

### Transmitter Wiring

| Component | Arduino Pin |
|---|---|
| RGB LED Red | D9 through 220 Ω |
| RGB LED Green | D10 through 220 Ω |
| RGB LED Blue | D11 through 220 Ω |
| RGB LED Common Cathode | GND |
| Push Button | D2 |
| Push Button Other Terminal | GND |

### Inter-Arduino Connections

| Transmitter | Receiver | Signal |
|---|---|---|
| D9 | A0 | Red |
| D10 | A1 | Green |
| D11 | A2 | Blue |
| GND | GND | Common Ground |

### Receiver Wiring

| Component | Arduino Pin |
|---|---|
| LCD SDA | A4 |
| LCD SCL | A5 |
| LCD VCC | 5V |
| LCD GND | GND |
| Status LED Red | D5 through 220 Ω |
| Status LED Green | D6 through 220 Ω |
| Status LED Blue | D3 through 220 Ω |
| Status LED Common Cathode | GND |

**Hardware notes:**

- Both Arduinos must share a common ground.
- Use common-cathode LEDs with the provided PWM logic.
- Verify that the signal input voltages never exceed the receiver's permitted analog input voltage.
- The receiver must use a common reference voltage with the transmitter.
- RGB intensity measurements require calibration for the actual electrical connection.

---

## 💻 Software Requirements

### Development Environment

- Arduino IDE 2.x
- Arduino Nano / ATmega328P board support
- LiquidCrystal_I2C library

### Required Library

Install:

`LiquidCrystal_I2C` by Frank de Brabander.

The SipHash-2-4 implementation is included directly in both sketches.

No additional cryptographic library is required.

### LCD I2C Address

The receiver uses:

```cpp
LiquidCrystal_I2C lcd(0x27, 16, 2);
```

If your LCD uses address `0x3F`, update the address accordingly.

---

## 🔑 Security Configuration

Both Arduino programs must use the same shared secret.

### Step 1: Generate a Random Key

Generate a cryptographically random 16-byte value.

### Step 2: Update Both Programs

Replace the `SHARED_KEY` array in the transmitter and receiver.

### Step 3: Keep the Key Identical

The key must match exactly on both boards.

### Step 4: Protect the Key

Do not publish the real key in a public GitHub repository.

The example key included in the source code is for testing only.

### Step 5: Initialize Session Counters

For a fresh installation, both EEPROM counters should be initialized to zero.

Do not erase only one device's EEPROM during normal operation. Counter recovery and re-provisioning should be performed together.

---

## 📤 Installation and Upload

### Upload Transmitter Firmware

1. Connect the transmitter Arduino Nano to the computer.
2. Open Arduino IDE.
3. Select Tools → Board → Arduino Nano.
4. Select Tools → Processor → ATmega328P.
5. Select the transmitter COM port.
6. Open `tx/LiFi_TX_v5.ino`.
7. Verify the shared secret.
8. Compile and upload.
9. Open Serial Monitor at 9600 baud.

Expected startup:

```text
LiFi Auth TX v5.0
Secure Rolling Colour Authentication
[TX] Next session: 0
[TX] Ready. Press button.
```

### Upload Receiver Firmware

1. Connect the receiver Arduino Nano.
2. Select its COM port.
3. Open `rx/LiFi_RX_v5.ino`.
4. Verify the shared secret matches the transmitter.
5. Confirm the LCD address.
6. Compile and upload.
7. Open Serial Monitor at 9600 baud.

Expected startup:

```text
LiFi Auth RX v5.0
Secure Rolling Colour Authentication
[RX] Minimum counter: 0
```

The LCD should display:

```text
LiFi Auth Ready
Waiting for TX..
```

---

## 📊 Serial Monitor Output

### Transmitter Output

Example:

```text
LiFi Auth TX v5.0
Secure Rolling Colour Authentication

[TX] NEW AUTHENTICATION SESSION
[TX] Session counter: 0

[TX] Authentication password:
VIOLET GOLD CYAN INDIGO ...

[TX] Sending counter header...
[TX] Header 1: RED
[TX] Header 2: GREEN

[TX] Sending authentication sequence...
[TX] Password 1: VIOLET
[TX] Password 2: GOLD

[TX] Transmission complete.
```

The actual sequence depends on the configured shared key and session counter.

### Receiver Output – Successful Authentication

```text
[RX] Start marker validated.
[RX] Receiving 19 symbols...

[RX] Received counter: 0
[RX] Minimum acceptable counter: 0

[RX] Comparing authentication sequence...

[RX] Counter updated in EEPROM.
[RX] ACCESS GRANTED
[RX] Accepted counter: 0
```

### Receiver Output – Failed Authentication

```text
[RX] ACCESS DENIED
[RX] Reason: Authentication mismatch
```

### Receiver Output – Replay Attempt

```text
[RX] Received counter: 0
[RX] Minimum acceptable counter: 1

[RX] ACCESS DENIED
[RX] Reason: Replay detected
```

---

## 🧪 Testing and Validation

The following tests should be performed before considering the implementation complete.

| Test | Expected Result |
|---|---|
| Initial EEPROM setup | Both counters initialize to zero |
| First transmission | Authentication succeeds |
| Second transmission | New sequence generated |
| Wrong shared secret | Authentication fails |
| Modified password symbol | Access denied |
| Replayed previous packet | Access denied |
| Missed transmission | Future valid session accepted |
| Transmitter restart | Counter persists |
| Receiver restart | Accepted counter persists |
| Invalid RGB signal | Symbol rejected |
| Invalid start marker | Transmission rejected |
| Invalid end marker | Transmission rejected |

### RGB Calibration Test

Because the receiver decodes 30 colours using analog intensity measurements, calibration is essential.

Test all palette entries individually.

Record:

- Expected PWM values.
- Measured A0 value.
- Measured A1 value.
- Measured A2 value.
- Decoded colour index.

The receiver must distinguish all intended colours reliably before full authentication testing.

**Important implementation limitation:** The current receiver uses averaged ADC measurements and a nominal 4× PWM-to-ADC conversion. Real measurements may differ because of PWM frequency, sampling phase, wiring, and board characteristics. A low-pass filter and measured per-channel calibration may be necessary.

Also, the provided palette contains duplicate RGB triplets. These must be changed to unique RGB values if all 30 indices are to be decoded independently.

---

## 🔧 Troubleshooting

| Problem | Possible Cause | Suggested Fix |
|---|---|---|
| LCD blank | Incorrect I2C address | Run I2C scanner |
| Receiver does not detect start | Incorrect wiring | Check D10→A1 and D11→A2 |
| Always ACCESS DENIED | Shared secret mismatch | Verify both keys |
| Counter mismatch | EEPROM state differs | Reinitialize both devices together |
| Replay rejection | Previously accepted counter | Use a fresh session |
| Invalid RGB measurement | ADC calibration issue | Measure raw channel values |
| Wrong colour decoded | PWM sampling or palette overlap | Calibrate RGB readings |
| Missing symbols | Timing or signal issue | Check absolute timing and signal stability |
| Upload failure | Bootloader mismatch | Try ATmega328P Old Bootloader |
| LCD flickering | Power instability | Check supply and ground |

### ADC Diagnostic

Upload this sketch to the receiver:

```cpp
void setup() {
  Serial.begin(9600);
}

void loop() {
  Serial.print(analogRead(A0));
  Serial.print("\t");

  Serial.print(analogRead(A1));
  Serial.print("\t");

  Serial.println(analogRead(A2));

  delay(100);
}
```

Use this to inspect the three incoming channels while the transmitter sends individual colours.

---

## 🔒 Security Analysis and Limitations

### Implemented Security Features

| Security Feature | Description |
|---|---|
| Keyed sequence generation | SipHash-2-4 |
| Rolling authentication | New sequence for each counter |
| Shared secret | 128-bit key |
| Session identification | 32-bit counter |
| Replay rejection | Persistent receiver counter |
| Missed-session recovery | Future counter acceptance |
| Sequence comparison | XOR-based comparison |

### Remaining Limitations

The current implementation is a prototype and should not be considered a production-grade authentication system.

1. **Physical key extraction:** The shared key is stored in microcontroller firmware and can potentially be extracted.
2. **Relay attacks:** A valid transmission can potentially be relayed in real time.
3. **Signal interception:** Direct-wire communication can be monitored through physical access to the signal wires.
4. **Limited sequence space:** The 12-symbol password provides approximately 58.87 bits of theoretical sequence space.
5. **Optical channel:** The current architecture uses electrical connections rather than a genuine optical communication channel.
6. **EEPROM reliability:** Counter persistence needs protection against corruption and interrupted writes.
7. **Colour decoding:** Duplicate palette values and analog measurement variation must be addressed.

### Future Enhancements

- Optical communication using photodiodes.
- Secure element for cryptographic key storage.
- Challenge-response authentication.
- Stronger authenticated protocol with explicit message authentication tags.
- EEPROM wear management and redundant counter storage.
- RGB calibration and adaptive decoding.
- Signal noise filtering.
- Detection of suspicious transmission timing.
- Improved physical tamper protection.

---

## 📚 Version History

| Version | Key Change | Improvement |
|---|---|---|
| v1.0 | GY-33 I2C + TCS34725 | Initial optical prototype |
| v2.0 | GY-33 UART SoftwareSerial | Changed sensor communication |
| v3.0 | Single RGB status LED | Simplified output |
| v4.0 | Direct-wire PWM architecture | Improved hardware reliability |
| v4.1 | Mid-symbol sampling and CYAN marker | Improved detection |
| v4.2 | ADC threshold and settling adjustments | Reduced false readings |
| v4.3 | Deterministic timing anchor | Reduced timing drift |
| v4.4 | Updated pin mapping and windowed reads | Improved signal decoding |
| v4.5 | Absolute timestamp synchronization | Improved symbol timing |
| **v5.0** | **SipHash-based rolling colour authentication** | **Dynamic passwords, 30-colour palette, EEPROM counters and replay rejection** |

---

## 👥 Authors

**Pratyush Verma**
