// =========================================================================
// SANBOT ELF - CONTROL OMNIDIRECCIONAL POR CABLE USB (SIN WI-FI)
// =========================================================================
// Funciona en cualquier ESP32 (incluso si el Wi-Fi de la placa está dañado).
// Recibe comandos desde la interfaz gráfica del notebook por USB (115200 baud):
//   Formato: M,m1,m2,m3\n   (ej: M,120,-80,0)
//   Paro:    M,0,0,0\n
// =========================================================================

// ================= PINES DEL ESP32 PARA CADA RUEDA =================
// Rueda 1 (Moto Center - Frente 0°)
const int M1_PWM = 25; // Pin 5 invertido (PWM 10kHz)
const int M1_DIR = 26; // Pin 4 central   (Dir 3.3V)
const int M1_EN  = 27; // Pin 3 invertido (Enable 3.3V)

// Rueda 2 (Moto Left - Atrás Izq 120°)
const int M2_PWM = 14;     // Pin 5 invertido (PWM 10kHz)
const int M2_DIR = 12;     // Pin 4 central   (Dir 3.3V en P12)
const int M2_DIR_ALT = 18; // Pin alternativo P18 (recomendado usar este)
const int M2_EN  = 13;     // Pin 3 invertido (Enable 3.3V)

// Rueda 3 (Moto Right - Atrás Der 240°)
const int M3_PWM = 32; // Pin 5 invertido (PWM 10kHz)
const int M3_DIR = 33; // Pin 4 central   (Dir 3.3V)
const int M3_EN  = 23; // Pin 3 invertido (Enable 3.3V)

const int LED_AZUL = 2; // LED integrado del ESP32 (prende cuando recibe señal)

const int SANBOT_PWM_FREQ = 10000; // 10 kHz para el driver interno de Sanbot
const int SANBOT_PWM_RES  = 8;     // 8 bits (0..255)

const int CH_M1 = 0;
const int CH_M2 = 1;
const int CH_M3 = 2;

unsigned long lastCommandTime = 0;
const unsigned long WATCHDOG_TIMEOUT_MS = 700;
bool motorsActive = false;

String rxBuffer = "";

void writePwm(int ch, int pinPwm, int duty) {
#if defined(ESP_ARDUINO_VERSION) && (ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3, 0, 0))
  ledcWrite(pinPwm, duty);
#else
  ledcWrite(ch, duty);
#endif
}

void driveSanbotMotor(int ch, int pinPwm, int pinDir, int pinEn, int speed) {
  speed = constrain(speed, -255, 255);

  if (speed == 0) {
    writePwm(ch, pinPwm, 0);
    digitalWrite(pinEn, LOW);
  } else if (speed > 0) {
    digitalWrite(pinDir, HIGH);
    if (pinDir == M2_DIR) digitalWrite(M2_DIR_ALT, HIGH);
    digitalWrite(pinEn, HIGH);
    writePwm(ch, pinPwm, speed);
  } else {
    digitalWrite(pinDir, LOW);
    if (pinDir == M2_DIR) digitalWrite(M2_DIR_ALT, LOW);
    digitalWrite(pinEn, HIGH);
    writePwm(ch, pinPwm, -speed);
  }
}

void stopAllMotors() {
  driveSanbotMotor(CH_M1, M1_PWM, M1_DIR, M1_EN, 0);
  driveSanbotMotor(CH_M2, M2_PWM, M2_DIR, M2_EN, 0);
  driveSanbotMotor(CH_M3, M3_PWM, M3_DIR, M3_EN, 0);
  motorsActive = false;
  digitalWrite(LED_AZUL, LOW);
}

void processLine(String line) {
  line.trim();
  if (line.length() == 0) return;

  if (line == "PING") {
    Serial.println("SANBOT_OK");
    return;
  }

  // Formato esperado: M,m1,m2,m3
  if (line.startsWith("M,")) {
    int c1 = line.indexOf(',');
    int c2 = line.indexOf(',', c1 + 1);
    int c3 = line.indexOf(',', c2 + 1);

    if (c1 > 0 && c2 > c1 && c3 > c2) {
      int m1 = line.substring(c1 + 1, c2).toInt();
      int m2 = line.substring(c2 + 1, c3).toInt();
      int m3 = line.substring(c3 + 1).toInt();

      driveSanbotMotor(CH_M1, M1_PWM, M1_DIR, M1_EN, m1);
      driveSanbotMotor(CH_M2, M2_PWM, M2_DIR, M2_EN, m2);
      driveSanbotMotor(CH_M3, M3_PWM, M3_DIR, M3_EN, m3);

      lastCommandTime = millis();
      motorsActive = (m1 != 0 || m2 != 0 || m3 != 0);
      digitalWrite(LED_AZUL, motorsActive ? HIGH : LOW);
    }
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_AZUL, OUTPUT);

  pinMode(M1_DIR, OUTPUT); pinMode(M1_EN, OUTPUT);
  pinMode(M2_DIR, OUTPUT); pinMode(M2_DIR_ALT, OUTPUT); pinMode(M2_EN, OUTPUT);
  pinMode(M3_DIR, OUTPUT); pinMode(M3_EN, OUTPUT);

#if defined(ESP_ARDUINO_VERSION) && (ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3, 0, 0))
  ledcAttach(M1_PWM, SANBOT_PWM_FREQ, SANBOT_PWM_RES);
  ledcAttach(M2_PWM, SANBOT_PWM_FREQ, SANBOT_PWM_RES);
  ledcAttach(M3_PWM, SANBOT_PWM_FREQ, SANBOT_PWM_RES);
#else
  ledcSetup(CH_M1, SANBOT_PWM_FREQ, SANBOT_PWM_RES);
  ledcAttachPin(M1_PWM, CH_M1);
  ledcSetup(CH_M2, SANBOT_PWM_FREQ, SANBOT_PWM_RES);
  ledcAttachPin(M2_PWM, CH_M2);
  ledcSetup(CH_M3, SANBOT_PWM_FREQ, SANBOT_PWM_RES);
  ledcAttachPin(M3_PWM, CH_M3);
#endif

  stopAllMotors();

  // 2 parpadeos del LED azul para confirmar que arrancó listo por USB
  for (int i = 0; i < 2; i++) {
    digitalWrite(LED_AZUL, HIGH); delay(150);
    digitalWrite(LED_AZUL, LOW);  delay(150);
  }

  Serial.println("SANBOT_USB_LISTO");
}

void loop() {
  while (Serial.available() > 0) {
    char c = (char)Serial.read();
    if (c == '\n' || c == '\r') {
      if (rxBuffer.length() > 0) {
        processLine(rxBuffer);
        rxBuffer = "";
      }
    } else if (rxBuffer.length() < 64) {
      rxBuffer += c;
    }
  }

  // Seguridad: si se corta la señal desde el notebook por más de 700ms, frena todo
  if (motorsActive && (millis() - lastCommandTime > WATCHDOG_TIMEOUT_MS)) {
    stopAllMotors();
  }
}
