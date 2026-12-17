#include <Arduino.h>
#include <Wire.h>

// ===================== PIN DEFINITIONS (Rev 9 PCB) =====================
constexpr int PIN_LED_USER   = 2;   // LED4 via R25 (330R), active HIGH

// Shared I2C Bus (4.7k pull-ups R6/R7)
constexpr int PIN_I2C_SDA    = 21;
constexpr int PIN_I2C_SCL    = 22;
constexpr int PIN_IMU_INT1   = 25;  // U2 LSM6DS3TR-C INT1
constexpr int PIN_IMU_INT2   = 33;  // U2 LSM6DS3TR-C INT2
constexpr int PIN_BARO_INT   = 13;  // U5 BMP580 INT

// GNSS / GPS (U6 ATGM336H-5N31)
constexpr int PIN_GPS_RX     = 35;  // Input-only <- U6 TXD
constexpr int PIN_GPS_TX     = 26;  // -> U6 RXD
constexpr int PIN_GPS_ONOFF  = 32;  // Active-low shutoff: HIGH = ON
constexpr int PIN_GPS_1PPS   = 27;  // <- U6 1PPS (also drives LED5)

// 4G LTE Modem (U3 A7670E-FASE)
constexpr int PIN_LTE_PWRKEY = 4;   // Drives Q2 Gate: HIGH pulls PWRKEY to GND
constexpr int PIN_LTE_RX     = 16;  // UART2 RX <- Q3 level shifter <- U3 TXD
constexpr int PIN_LTE_TX     = 17;  // UART2 TX -> R17/R15 divider -> U3 RXD
constexpr int PIN_LTE_STATUS = 34;  // Input-only <- Q6 Drain: LOW = ON, HIGH = OFF

// ===================== I2C ADDRESSES & REGISTERS =====================
constexpr uint8_t IMU_ADDR        = 0x6A;  // LSM6DS3TR-C (SDO/SA0 = GND)
constexpr uint8_t IMU_REG_WHOAMI  = 0x0F;  // Expect 0x6A
constexpr uint8_t IMU_REG_CTRL1XL = 0x10;
constexpr uint8_t IMU_REG_CTRL2G  = 0x11;
constexpr uint8_t IMU_REG_CTRL3C  = 0x12;
constexpr uint8_t IMU_REG_OUTXLG  = 0x22;  // 12 bytes: Gyro XYZ then Accel XYZ

constexpr uint8_t BARO_ADDR       = 0x46;  // BMP580 (SDO = GND)
constexpr uint8_t BARO_REG_CHIPID = 0x01;  // Expect 0x50
constexpr uint8_t BARO_REG_DATA   = 0x1D;  // 6 bytes: Temp(3) + Press(3)
constexpr uint8_t BARO_REG_OSR    = 0x36;
constexpr uint8_t BARO_REG_ODR    = 0x37;

HardwareSerial GPS_Serial(1);
HardwareSerial LTE_Serial(2);

volatile uint32_t g_ppsCount = 0;
bool g_imuOk = false;
bool g_baroOk = false;
bool g_lteUartActive = false;
bool g_atPassthrough = false;

void IRAM_ATTR onPpsRise() {
  g_ppsCount++;
}

// ===================== LOW-LEVEL I2C HELPERS =====================
bool i2cWriteReg(uint8_t addr, uint8_t reg, uint8_t val) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  Wire.write(val);
  return Wire.endTransmission() == 0;
}

bool i2cReadBytes(uint8_t addr, uint8_t reg, uint8_t* buf, size_t len) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(addr, (uint8_t)len) != len) return false;
  for (size_t i = 0; i < len; i++) {
    buf[i] = Wire.read();
  }
  return true;
}

// ===================== SUBSYSTEM TESTS =====================
void runI2cScan() {
  Serial.println("\n[I2C] Scanning GPIO 21 (SDA) / GPIO 22 (SCL)...");
  int found = 0;
  for (uint8_t addr = 1; addr < 127; addr++) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) {
      Serial.printf("  -> Found device at 0x%02X", addr);
      if (addr == 0x6A || addr == 0x6B) Serial.print("  (LSM6DS3TR-C IMU)");
      if (addr == 0x46 || addr == 0x47) Serial.print("  (BMP580 Barometer)");
      Serial.println();
      found++;
    }
  }
  if (found == 0) {
    Serial.println("  [FAIL] No I2C devices found! Check +3.3V, R6/R7 pull-ups, and U2/U5 solder joints.");
  } else {
    Serial.printf("  [OK] Total I2C devices found: %d\n", found);
  }
}

bool initImu() {
  uint8_t whoami = 0;
  if (!i2cReadBytes(IMU_ADDR, IMU_REG_WHOAMI, &whoami, 1)) {
    Serial.println("[IMU]  FAIL: No response at 0x6A");
    return false;
  }
  Serial.printf("[IMU]  WHO_AM_I = 0x%02X (expected 0x6A) -> %s\n",
                whoami, (whoami == 0x6A) ? "PASS" : "MISMATCH");
  if (whoami != 0x6A) return false;

  i2cWriteReg(IMU_ADDR, IMU_REG_CTRL3C,  0x44);  // BDU=1, IF_INC=1
  i2cWriteReg(IMU_ADDR, IMU_REG_CTRL1XL, 0x40);  // 104 Hz, +/-2g
  i2cWriteReg(IMU_ADDR, IMU_REG_CTRL2G,  0x40);  // 104 Hz, +/-250 dps
  delay(20);
  return true;
}

bool initBaro() {
  uint8_t chipId = 0;
  if (!i2cReadBytes(BARO_ADDR, BARO_REG_CHIPID, &chipId, 1)) {
    Serial.println("[BARO] FAIL: No response at 0x46");
    return false;
  }
  Serial.printf("[BARO] CHIP_ID  = 0x%02X (expected 0x50) -> %s\n",
                chipId, (chipId == 0x50) ? "PASS" : "MISMATCH");
  if (chipId != 0x50) return false;

  i2cWriteReg(BARO_ADDR, BARO_REG_OSR, 0x40);    // Enable pressure (bit 6), 1x OSR
  i2cWriteReg(BARO_ADDR, BARO_REG_ODR, 0x81);    // deep_dis=1, Normal mode
  delay(25);
  return true;
}

void readSensorsOnce() {
  Serial.println("\n--- Live Sensor Snapshot ---");

  if (g_imuOk) {
    uint8_t raw[12];
    if (i2cReadBytes(IMU_ADDR, IMU_REG_OUTXLG, raw, 12)) {
      int16_t gx = (int16_t)((raw[1]  << 8) | raw[0]);
      int16_t gy = (int16_t)((raw[3]  << 8) | raw[2]);
      int16_t gz = (int16_t)((raw[5]  << 8) | raw[4]);
      int16_t ax = (int16_t)((raw[7]  << 8) | raw[6]);
      int16_t ay = (int16_t)((raw[9]  << 8) | raw[8]);
      int16_t az = (int16_t)((raw[11] << 8) | raw[10]);

      Serial.printf("[IMU]  Accel (g):   X=%+.3f  Y=%+.3f  Z=%+.3f\n",
                    ax * 0.000061f, ay * 0.000061f, az * 0.000061f);
      Serial.printf("[IMU]  Gyro  (dps): X=%+.2f  Y=%+.2f  Z=%+.2f\n",
                    gx * 0.00875f, gy * 0.00875f, gz * 0.00875f);
    } else {
      Serial.println("[IMU]  Read error");
    }
  } else {
    Serial.println("[IMU]  Not initialized");
  }

  if (g_baroOk) {
    uint8_t raw[6];
    if (i2cReadBytes(BARO_ADDR, BARO_REG_DATA, raw, 6)) {
      int32_t  rawT = ((int32_t)(int8_t)raw[2] << 16) | ((uint32_t)raw[1] << 8) | raw[0];
      uint32_t rawP = ((uint32_t)raw[5] << 16)        | ((uint32_t)raw[4] << 8) | raw[3];
      float tempC   = rawT / 65536.0f;
      float pressHpa = (rawP / 64.0f) / 100.0f;
      Serial.printf("[BARO] Temp = %.2f C | Pressure = %.2f hPa\n", tempC, pressHpa);
    } else {
      Serial.println("[BARO] Read error");
    }
  } else {
    Serial.println("[BARO] Not initialized");
  }

  Serial.printf("[PINS] IMU_INT1=%d | IMU_INT2=%d | BARO_INT=%d | GPS_1PPS_count=%lu | LTE_STATUS=%s\n",
                digitalRead(PIN_IMU_INT1),
                digitalRead(PIN_IMU_INT2),
                digitalRead(PIN_BARO_INT),
                (unsigned long)g_ppsCount,
                (digitalRead(PIN_LTE_STATUS) == LOW) ? "ON (LOW)" : "OFF (HIGH)");
}

void testGpsStream(uint32_t durationMs) {
  Serial.printf("\n[GPS]  Listening on UART1 (9600 baud, RX=35, TX=26) for %lu ms...\n",
                (unsigned long)durationMs);
  while (GPS_Serial.available()) GPS_Serial.read();

  uint32_t start = millis();
  size_t bytesRx = 0;
  bool sawNmea = false;

  while (millis() - start < durationMs) {
    while (GPS_Serial.available()) {
      char c = (char)GPS_Serial.read();
      Serial.write(c);
      if (c == '$') sawNmea = true;
      bytesRx++;
    }
  }
  Serial.println();
  if (bytesRx == 0) {
    Serial.println("[GPS]  FAIL: 0 bytes received. Check U6 VCC, GPIO32 (ON/OFF), and TXD->IO35.");
  } else if (sawNmea) {
    Serial.printf("[GPS]  PASS: Received %u bytes with valid NMEA ('$') frames. 1PPS pulses: %lu\n",
                  (unsigned)bytesRx, (unsigned long)g_ppsCount);
  } else {
    Serial.printf("[GPS]  WARN: Received %u bytes, but no '$' NMEA header (check baud rate).\n",
                  (unsigned)bytesRx);
  }
}

// ===================== 4G LTE MODEM HELPERS =====================
bool isModemOn() {
  // Q6 inverts U3 Pin 66 (STATUS): LOW on IO34 means modem is ON
  return digitalRead(PIN_LTE_STATUS) == LOW;
}

void setLteUartIdleLow() {
  if (g_lteUartActive) {
    LTE_Serial.end();
    g_lteUartActive = false;
  }
  // Prevent UART2 TX (3.3V idle) from back-feeding U3 RXD when modem is off
  pinMode(PIN_LTE_TX, OUTPUT);
  digitalWrite(PIN_LTE_TX, LOW);
}

String sendAtCmd(const char* cmd, uint32_t timeoutMs = 1500) {
  while (LTE_Serial.available()) LTE_Serial.read();
  Serial.printf("  >> %s\n", cmd);
  LTE_Serial.println(cmd);

  String resp;
  uint32_t start = millis();
  while (millis() - start < timeoutMs) {
    while (LTE_Serial.available()) {
      resp += (char)LTE_Serial.read();
    }
    if (resp.indexOf("\nOK") >= 0 || resp.indexOf("\nERROR") >= 0) break;
    delay(10);
  }
  resp.trim();
  if (resp.length() == 0) {
    Serial.println("  << (no response)");
  } else {
    Serial.print("  << ");
    resp.replace("\r\n", "\n     ");
    Serial.println(resp);
  }
  return resp;
}

void bootAndTestModem() {
  Serial.println("\n[LTE]  === 4G MODEM BRING-UP ===");
  Serial.println("[LTE]  REMINDER: Ensure 4G antenna is attached to RF2 and supply is >= 2A (or 2S LiPo).");

  if (!isModemOn()) {
    Serial.println("[LTE]  Modem is OFF. Pulsing GPIO 4 (PWRKEY via Q2) HIGH for 1500 ms...");
    digitalWrite(PIN_LTE_PWRKEY, HIGH);
    delay(1500);
    digitalWrite(PIN_LTE_PWRKEY, LOW);

    Serial.print("[LTE]  Waiting for STATUS (GPIO 34) to go LOW (LED6 ON)");
    uint32_t start = millis();
    while (!isModemOn() && (millis() - start < 10000)) {
      Serial.print(".");
      delay(250);
    }
    Serial.println();

    if (!isModemOn()) {
      Serial.println("[LTE]  FAIL: STATUS stayed HIGH after 10 s. Check +4.0V rail, Q2, and Q6.");
      return;
    }
    Serial.println("[LTE]  PASS: STATUS pin went LOW (Modem powered up!). Waiting 3 s for UART...");
    delay(3000);
  } else {
    Serial.println("[LTE]  Modem is already ON (GPIO 34 = LOW).");
  }

  if (!g_lteUartActive) {
    LTE_Serial.begin(115200, SERIAL_8N1, PIN_LTE_RX, PIN_LTE_TX);
    g_lteUartActive = true;
    delay(200);
  }

  // Sync AT interface (up to 6 tries)
  bool atOk = false;
  for (int i = 0; i < 6; i++) {
    if (sendAtCmd("AT", 1000).indexOf("OK") >= 0) {
      atOk = true;
      break;
    }
    delay(500);
  }

  if (!atOk) {
    Serial.println("[LTE]  FAIL: Modem powered ON, but no AT reply on UART2.");
    Serial.println("       Check Q3/R35/R16 (TXD->IO16) and R17/R15 (IO17->RXD).");
    return;
  }

  Serial.println("[LTE]  PASS: UART2 AT communication working!");
  sendAtCmd("ATE0", 1000);         // Disable command echo
  sendAtCmd("ATI", 1000);          // Module model & firmware version
  sendAtCmd("AT+CPIN?", 1500);     // SIM card status (READY?)
  sendAtCmd("AT+CSQ", 1000);       // Signal quality (0-31, 99=none)
  sendAtCmd("AT+CREG?", 1000);     // Network registration
  sendAtCmd("AT+CPSI?", 1500);     // Serving LTE cell info
}

void powerOffModem() {
  Serial.println("\n[LTE]  Shutting down A7670E...");
  if (g_lteUartActive && isModemOn()) {
    sendAtCmd("AT+CPOF", 2000);
  } else if (isModemOn()) {
    digitalWrite(PIN_LTE_PWRKEY, HIGH);
    delay(2600);
    digitalWrite(PIN_LTE_PWRKEY, LOW);
  }
  uint32_t start = millis();
  while (isModemOn() && (millis() - start < 8000)) {
    delay(250);
  }
  setLteUartIdleLow();
  Serial.printf("[LTE]  STATUS is now: %s\n", isModemOn() ? "STILL ON" : "OFF (safe)");
}

void printMenu() {
  Serial.println("\n================ BRING-UP MENU ================");
  Serial.println("  s : Re-scan I2C bus & check IMU/Baro chip IDs");
  Serial.println("  r : Read live IMU, Barometer & GPIO states");
  Serial.println("  g : Stream raw GPS NMEA for 5 seconds");
  Serial.println("  m : Boot 4G Modem (U3) & run AT + SIM test");
  Serial.println("  a : Interactive AT passthrough (type EXIT to quit)");
  Serial.println("  p : Power OFF 4G Modem cleanly");
  Serial.println("  l : Toggle User LED4 (GPIO 2)");
  Serial.println("  h : Print this menu");
  Serial.println("===============================================");
}

// ===================== SETUP & LOOP =====================
void setup() {
  // 1. Safe defaults FIRST (before UARTs or peripherals start)
  pinMode(PIN_LED_USER, OUTPUT);
  digitalWrite(PIN_LED_USER, LOW);

  pinMode(PIN_LTE_PWRKEY, OUTPUT);
  digitalWrite(PIN_LTE_PWRKEY, LOW);
  pinMode(PIN_LTE_STATUS, INPUT);
  setLteUartIdleLow();  // Keep GPIO 17 LOW while A7670E is OFF

  pinMode(PIN_IMU_INT1, INPUT);
  pinMode(PIN_IMU_INT2, INPUT);
  pinMode(PIN_BARO_INT, INPUT);

  pinMode(PIN_GPS_ONOFF, OUTPUT);
  digitalWrite(PIN_GPS_ONOFF, HIGH);  // Enable ATGM336H
  pinMode(PIN_GPS_1PPS, INPUT);
  attachInterrupt(digitalPinToInterrupt(PIN_GPS_1PPS), onPpsRise, RISING);

  // 2. Blink LED4 3x to prove ESP32 booted
  for (int i = 0; i < 3; i++) {
    digitalWrite(PIN_LED_USER, HIGH);
    delay(120);
    digitalWrite(PIN_LED_USER, LOW);
    delay(120);
  }

  Serial.begin(115200);
  delay(800);  // Give CH340E / Serial Monitor a moment to attach
  Serial.println("\n===============================================");
  Serial.println(" Custom Tracker Rev 9 — Hardware Bring-Up Test");
  Serial.println("===============================================");

  // 3. Init I2C & Sensors
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  Wire.setClock(100000);  // Conservative 100 kHz for first bring-up
  runI2cScan();
  g_imuOk  = initImu();
  g_baroOk = initBaro();
  readSensorsOnce();

  // 4. Init GPS UART1 & quick 2-second check
  GPS_Serial.begin(9600, SERIAL_8N1, PIN_GPS_RX, PIN_GPS_TX);
  testGpsStream(2000);

  // 5. Confirm 4G modem is safely OFF until user presses 'm'
  Serial.printf("\n[LTE]  Initial STATUS (GPIO 34): %s (press 'm' when ready to boot 4G)\n",
                isModemOn() ? "ON (LOW)" : "OFF (HIGH)");

  printMenu();
}

void loop() {
  // Interactive AT Passthrough mode
  if (g_atPassthrough) {
    while (LTE_Serial.available()) {
      Serial.write(LTE_Serial.read());
    }
    if (Serial.available()) {
      String line = Serial.readStringUntil('\n');
      line.trim();
      if (line.equalsIgnoreCase("EXIT")) {
        g_atPassthrough = false;
        Serial.println("\n[LTE]  Exited AT passthrough.");
        printMenu();
      } else if (line.length() > 0) {
        LTE_Serial.println(line);
      }
    }
    return;
  }

  // Normal Menu Command Handler
  if (Serial.available()) {
    char cmd = (char)Serial.read();
    if (cmd == '\r' || cmd == '\n') return;

    switch (cmd) {
      case 's':
      case 'S':
        runI2cScan();
        g_imuOk  = initImu();
        g_baroOk = initBaro();
        break;
      case 'r':
      case 'R':
        readSensorsOnce();
        break;
      case 'g':
      case 'G':
        testGpsStream(5000);
        break;
      case 'm':
      case 'M':
        bootAndTestModem();
        break;
      case 'a':
      case 'A':
        if (!g_lteUartActive) {
          Serial.println("[LTE]  Press 'm' to boot the modem first.");
        } else {
          g_atPassthrough = true;
          Serial.println("\n[LTE]  AT Passthrough active (set Serial Monitor to Newline). Type EXIT to return.");
        }
        break;
      case 'p':
      case 'P':
        powerOffModem();
        break;
      case 'l':
      case 'L':
        digitalWrite(PIN_LED_USER, !digitalRead(PIN_LED_USER));
        Serial.printf("[LED]  LED4 (GPIO 2) is now %s\n", digitalRead(PIN_LED_USER) ? "ON" : "OFF");
        break;
      case 'h':
      case 'H':
        printMenu();
        break;
      default:
        break;
    }
  }
}
