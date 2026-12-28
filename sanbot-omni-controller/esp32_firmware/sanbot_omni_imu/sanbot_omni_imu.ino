/*
  Robot 3 omniwheels (motores Sanbot Elf) + IMU GY-521 (MPU-6050) - ESP32 DevKit V1

  Motores (Pines de dirección actualizados a D25, D14, RX2/16):
    M0 (Center): PWM D32  DIR D25       EN D33
    M1 (Left):   PWM D26  DIR D14       EN D27
    M2 (Right):  PWM D13  DIR RX2 (16)  EN D4
    Hilo 6 = GND, hilo 7 = 12 V (NUNCA al ESP32)

  IMU GY-521 (MPU-6050) - I2C:
    VCC (Rojo)     -> 3V3 del ESP32
    GND (Negro)    -> GND del ESP32
    SCL (Naranja)  -> D22 del ESP32
    SDA (Amarillo) -> D21 del ESP32
*/

#include <WiFi.h>
#include <WebServer.h>
#include <Wire.h>
#include <math.h>
#include "soc/rtc_cntl_reg.h"

// ---------- Configuración Wi-Fi ----------
const char* SSID = "RobotESP32";
const char* PASS = "12345678";

const char* CASA_SSID = "";
const char* CASA_PASS = "";

// ---------- Configuración Motores ----------
const int N = 3;
//                  M0    M1    M2
const int PWM[N] = { 32,   26,   13 };
const int DIR[N] = { 25,   14,   16 };  // Pines de DIRECCIÓN confirmados: D25, D14, RX2(16)
const int EN[N]  = { 33,   27,    4 };  // Hilo 4 restante

bool INVERTIR[N] = { false, true, false }; // M1 invertido para que las 2 de adelante vayan opuestas
int  idxAtras = 0;                         // M0 (D32/D25) = rueda de ATRÁS (apagada al avanzar ▲)
bool dirOpenDrain = false;                 // false = HIGH (3.3V) / LOW (GND) | true = Desconectado (INPUT) / GND

const bool PWM_INVERTIDO = true;        // motores Sanbot: 100% = parado
const int  PWM_FREQ = 10000;            // 10 kHz
const int  MIN_PWM = 40;
const unsigned long TIMEOUT = 500;

// ---------- Configuración IMU GY-521 (MPU-6050) ----------
const int I2C_SDA = 21;                 // Pin D21 -> cable amarillo (SDA)
const int I2C_SCL = 22;                 // Pin D22 -> cable naranja  (SCL)
const uint8_t MPU_ADDR = 0x68;
bool invertirYaw = false;

// ---------- Variables ----------
WebServer server(80);
int velMax = 200;
unsigned long ultimoCmd = 0;
bool enMovimiento = false;
int velActual[N] = { 0, 0, 0 };

bool imuOk = false;
bool modoBrujula = false;
float gyroZBias = 0.0f;
float yawDeg = 0.0f;
unsigned long lastImuUs = 0;

// ---------- IMU MPU-6050 ----------
bool mpuWriteReg(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(reg);
  Wire.write(val);
  return Wire.endTransmission() == 0;
}

bool leerGyroZRaw(int16_t &gz) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x47);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((int)MPU_ADDR, 2) != 2) return false;
  gz = (int16_t)((Wire.read() << 8) | Wire.read());
  return true;
}

void calibrarIMU() {
  if (!imuOk) return;
  long suma = 0;
  int validas = 0;
  for (int i = 0; i < 300; i++) {
    int16_t gz = 0;
    if (leerGyroZRaw(gz)) {
      suma += gz;
      validas++;
    }
    delay(2);
  }
  if (validas > 0) gyroZBias = (float)suma / (float)validas;
  yawDeg = 0.0f;
  lastImuUs = micros();
}

void iniciarIMU() {
  Wire.begin(I2C_SDA, I2C_SCL);
  Wire.setClock(400000);
  delay(50);

  if (!mpuWriteReg(0x6B, 0x00)) {
    imuOk = false;
    return;
  }
  delay(50);
  mpuWriteReg(0x1A, 0x03);
  mpuWriteReg(0x1B, 0x08);
  imuOk = true;
  calibrarIMU();
}

void actualizarIMU() {
  if (!imuOk) return;
  unsigned long nowUs = micros();
  float dt = (nowUs - lastImuUs) * 1e-6f;
  if (dt < 0.004f) return;
  lastImuUs = nowUs;
  if (dt > 0.2f) return;

  int16_t gzRaw = 0;
  if (!leerGyroZRaw(gzRaw)) return;

  float gzDegPerSec = (gzRaw - gyroZBias) / 65.5f;
  if (invertirYaw) gzDegPerSec = -gzDegPerSec;
  if (fabsf(gzDegPerSec) < 0.35f) gzDegPerSec = 0.0f;

  yawDeg += gzDegPerSec * dt;
  if (yawDeg > 180.0f)  yawDeg -= 360.0f;
  if (yawDeg < -180.0f) yawDeg += 360.0f;
}

// ---------- Página web ----------
const char PAGINA[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="es"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,user-scalable=no">
<title>Robot ESP32 + Brújula</title>
<style>
body{margin:0;font-family:system-ui,sans-serif;background:#1b1d22;color:#f2f2f7;text-align:center;
     touch-action:none;user-select:none;-webkit-user-select:none;padding:12px}
.box{background:#262a33;border-radius:14px;padding:10px 12px;max-width:340px;margin:8px auto}
.row{display:flex;flex-wrap:wrap;justify-content:center;align-items:center;gap:8px;margin:6px 0}
.flecha{display:inline-block;font-size:22px;transition:transform .08s linear}
.btn-sm{height:auto;font-size:13px;padding:7px 10px;border-radius:9px;border:0;color:#fff;background:#3a3f4b;cursor:pointer}
.btn-on{background:#30d158;color:#000;font-weight:700}
.btn-warn{background:#ff9f0a;color:#000;font-weight:700}
.pad{display:grid;grid-template-columns:repeat(3,86px);gap:10px;justify-content:center;margin:14px 0}
.pad button{height:86px;font-size:30px;border:0;border-radius:18px;background:#0a84ff;color:#fff}
.pad button.activo{background:#30d158} .pad button[data-d="S"]{background:#ff453a}
input[type=range]{width:260px}
.sub{font-size:12px;color:#98989d;margin-bottom:4px}
</style></head><body>
<h3 style="margin:4px 0">🤖 Robot ESP32 Omni</h3>

<div class="box">
  <div class="row">
    <span class="flecha" id="fl">⬆</span>
    <b id="ang">IMU: ...</b>
    <button class="btn-sm" id="bModo">Brújula: OFF</button>
    <button class="btn-sm" id="bZero">Fijar 0°</button>
  </div>
</div>

<div class="pad">
 <button data-d="Q">⟲</button><button data-d="F">▲</button><button data-d="E">⟳</button>
 <button data-d="L">◀</button><button data-d="S">■</button><button data-d="R">▶</button>
 <span></span><button data-d="B">▼</button><span></span>
</div>

<p style="margin:8px 0">Velocidad: <b id="t">200</b><br><input type="range" min="60" max="255" value="200" id="v"></p>

<div class="box">
  <div class="sub"><b>Cambio de Dirección (Pines 25, 14, 16):</b></div>
  <div class="row">
    <button class="btn-sm" id="iv0" onclick="setCfg('inv0',1)">⇄ Dir M0 (P25)</button>
    <button class="btn-sm" id="iv1" onclick="setCfg('inv1',1)">⇄ Dir M1 (P14)</button>
    <button class="btn-sm" id="iv2" onclick="setCfg('inv2',1)">⇄ Dir M2 (P16)</button>
  </div>
  <div class="row">
    <button class="btn-sm" id="bOd" onclick="setCfg('od',1)">Modo Pin: HIGH / LOW</button>
  </div>
  <div class="sub" style="margin-top:8px">Probar motores / Elegir cuál es la rueda de ATRÁS:</div>
  <div class="row">
    <button class="btn-sm" onclick="fetch('/test?m=0')">Test M0</button>
    <button class="btn-sm" onclick="fetch('/test?m=1')">Test M1</button>
    <button class="btn-sm" onclick="fetch('/test?m=2')">Test M2</button>
  </div>
  <div class="row">
    <button class="btn-sm" id="at0" onclick="setCfg('atras',0)">Atrás = M0</button>
    <button class="btn-sm" id="at1" onclick="setCfg('atras',1)">Atrás = M1</button>
    <button class="btn-sm" id="at2" onclick="setCfg('atras',2)">Atrás = M2</button>
  </div>
</div>

<script>
const v=document.getElementById('v'),t=document.getElementById('t');
const ang=document.getElementById('ang'),fl=document.getElementById('fl');
const bModo=document.getElementById('bModo'),bZero=document.getElementById('bZero'),bOd=document.getElementById('bOd');
v.oninput=()=>t.textContent=v.value;
let timer=null,campo=false;
const send=d=>fetch('/cmd?d='+d+'&v='+v.value).catch(()=>{});
function stop(){clearInterval(timer);document.querySelectorAll('.activo').forEach(b=>b.classList.remove('activo'));send('S');}
document.querySelectorAll('.pad button').forEach(b=>{
 b.onpointerdown=e=>{e.preventDefault();clearInterval(timer);b.classList.add('activo');send(b.dataset.d);
                     timer=setInterval(()=>send(b.dataset.d),200);};
 b.onpointerup=b.onpointerleave=b.onpointercancel=stop;
});
bModo.onclick=()=>{
 campo=!campo;
 fetch('/modo?campo='+(campo?1:0)).catch(()=>{});
};
bZero.onclick=()=>fetch('/zero').catch(()=>{});
function setCfg(k,val){
 fetch('/cfg?'+k+'='+val).then(r=>r.json()).then(syncUI).catch(()=>{});
}
function syncUI(d){
 campo=d.campo;
 bModo.textContent='Brújula: '+(campo?'ON':'OFF');
 bModo.className='btn-sm'+(campo?' btn-on':'');
 bOd.textContent='Modo Pin: '+(d.od?'Desconectado / GND':'HIGH / LOW');
 bOd.className='btn-sm'+(d.od?' btn-on':'');
 for(let i=0;i<3;i++){
  document.getElementById('at'+i).className='btn-sm'+(d.atras===i?' btn-on':'');
  document.getElementById('iv'+i).className='btn-sm'+(d.inv[i]?' btn-warn':'');
 }
 if(!d.ok){ang.textContent='IMU: No conectado';return;}
 ang.textContent='Frente: '+Math.round(d.yaw)+'°';
 fl.style.transform='rotate('+(-d.yaw)+'deg)';
}
setInterval(()=>{
 fetch('/imu').then(r=>r.json()).then(syncUI).catch(()=>{});
},300);
</script></body></html>
)rawliteral";

// ---------- Motores ----------
void setDirPin(int pin, bool nivelAlto) {
  if (dirOpenDrain) {
    if (nivelAlto) {
      pinMode(pin, INPUT);              // Simula desconectar el pin (al aire)
    } else {
      pinMode(pin, OUTPUT);
      digitalWrite(pin, LOW);           // Pone el pin a GND
    }
  } else {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, nivelAlto ? HIGH : LOW);
  }
}

void motor(int i, int vel) {            // vel: -255 a 255
  bool arrancando = (velActual[i] == 0 && vel != 0);
  velActual[i] = vel;

  if (INVERTIR[i]) vel = -vel;
  int duty = abs(vel);
  if (PWM_INVERTIDO) duty = 255 - duty;

  setDirPin(DIR[i], vel >= 0);

#if defined(ESP_ARDUINO_VERSION) && (ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3, 0, 0))
  ledcWrite(PWM[i], duty);
#else
  ledcWrite(i, duty);
#endif
  digitalWrite(EN[i], vel != 0 ? HIGH : LOW);

  if (arrancando) delay(35);
}

void parar() {
  for (int i = 0; i < N; i++) motor(i, 0);
  enMovimiento = false;
}

void mover(int x, int y, int r) {
  float fx = (float)x;
  float fy = (float)y;

  if (modoBrujula && imuOk && (x != 0 || y != 0) && fabsf(yawDeg) > 4.0f) {
    float rad = yawDeg * (PI / 180.0f);
    float c = cosf(rad);
    float s = sinf(rad);
    float rx =  fx * c + fy * s;
    float ry = -fx * s + fy * c;
    fx = rx;
    fy = ry;
  }

  int idxIzq = (idxAtras + 1) % 3;
  int idxDer = (idxAtras + 2) % 3;

  float w[N] = { 0, 0, 0 };
  w[idxAtras] =  1.0f * fx                + r;
  w[idxIzq]   = -0.5f * fx + 0.866f * fy  + r;
  w[idxDer]   = -0.5f * fx - 0.866f * fy  + r;

  float m = 100.0f;
  for (int i = 0; i < N; i++) m = max(m, fabsf(w[i]));

  bool alguna = false;
  for (int i = 0; i < N; i++) {
    int p = 0;
    if (fabsf(w[i]) >= 1.0f) {
      p = MIN_PWM + (int)(fabsf(w[i]) * (velMax - MIN_PWM) / m);
      if (w[i] < 0) p = -p;
      alguna = true;
    }
    motor(i, p);
  }
  enMovimiento = alguna;
}

// ---------- Servidor ----------
void responder() {
  ultimoCmd = millis();
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.send(200, "text/plain", "ok");
}

void leerVelocidad() {
  if (server.hasArg("v")) velMax = constrain(server.arg("v").toInt(), MIN_PWM, 255);
}

void handleRoot() {
  server.send_P(200, "text/html", PAGINA);
}

void handleMv() {
  leerVelocidad();
  int x = constrain(server.arg("x").toInt(), -100, 100);
  int y = constrain(server.arg("y").toInt(), -100, 100);
  int r = constrain(server.arg("r").toInt(), -100, 100);
  mover(x, y, r);
  responder();
}

void handleCmd() {
  leerVelocidad();
  String d = server.arg("d");
  if      (d == "F") mover(   0,  100,    0);
  else if (d == "B") mover(   0, -100,    0);
  else if (d == "L") mover(-100,    0,    0);
  else if (d == "R") mover( 100,    0,    0);
  else if (d == "Q") mover(   0,    0,  -70);
  else if (d == "E") mover(   0,    0,   70);
  else               parar();
  responder();
}

void handleZero() {
  yawDeg = 0.0f;
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.send(200, "text/plain", "ok");
}

void handleModo() {
  if (server.hasArg("campo")) {
    modoBrujula = (server.arg("campo").toInt() != 0);
    if (modoBrujula) yawDeg = 0.0f;
  }
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.send(200, "text/plain", "ok");
}

void handleImu() {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  String json = String("{\"ok\":") + (imuOk ? "true" : "false") +
                ",\"yaw\":" + String(yawDeg, 1) +
                ",\"campo\":" + (modoBrujula ? "true" : "false") +
                ",\"atras\":" + String(idxAtras) +
                ",\"od\":" + (dirOpenDrain ? "true" : "false") +
                ",\"inv\":[" + (INVERTIR[0] ? "true" : "false") + "," +
                               (INVERTIR[1] ? "true" : "false") + "," +
                               (INVERTIR[2] ? "true" : "false") + "]}";
  server.send(200, "application/json", json);
}

void handleCfg() {
  if (server.hasArg("atras")) idxAtras = constrain(server.arg("atras").toInt(), 0, 2);
  if (server.hasArg("inv0"))  INVERTIR[0] = !INVERTIR[0];
  if (server.hasArg("inv1"))  INVERTIR[1] = !INVERTIR[1];
  if (server.hasArg("inv2"))  INVERTIR[2] = !INVERTIR[2];
  if (server.hasArg("od"))    dirOpenDrain = !dirOpenDrain;
  handleImu();
}

void handleTest() {
  int m = constrain(server.arg("m").toInt(), 0, 3);
  if (m == 3) {
    for (int i = 0; i < N; i++) motor(i, 150);
    delay(1500);
  } else {
    motor(m, 150);
    delay(600);
  }
  parar();
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.send(200, "text/plain", "ok");
}

void setup() {
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0);

  for (int i = 0; i < N; i++) {
    pinMode(EN[i], OUTPUT);
    digitalWrite(EN[i], LOW);
    pinMode(DIR[i], OUTPUT);
#if defined(ESP_ARDUINO_VERSION) && (ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3, 0, 0))
    ledcAttach(PWM[i], PWM_FREQ, 8);
#else
    ledcSetup(i, PWM_FREQ, 8);
    ledcAttachPin(PWM[i], i);
#endif
  }
  parar();

  Serial.begin(115200);
  iniciarIMU();

  bool conectado = false;
  if (strlen(CASA_SSID) > 0) {
    WiFi.mode(WIFI_STA);
    WiFi.begin(CASA_SSID, CASA_PASS);
    for (int i = 0; i < 20 && WiFi.status() != WL_CONNECTED; i++) { delay(500); Serial.print("."); }
    conectado = (WiFi.status() == WL_CONNECTED);
  }
  if (conectado) {
    Serial.print("\nIP del robot: "); Serial.println(WiFi.localIP());
  } else {
    WiFi.mode(WIFI_AP);
    WiFi.softAP(SSID, PASS);
    Serial.print("\nRed propia: "); Serial.println(SSID);
    Serial.print("IP del robot: "); Serial.println(WiFi.softAPIP());
  }
  WiFi.setTxPower(WIFI_POWER_11dBm);
  WiFi.setSleep(false);

  server.on("/", handleRoot);
  server.on("/mv", handleMv);
  server.on("/cmd", handleCmd);
  server.on("/test", handleTest);
  server.on("/zero", handleZero);
  server.on("/modo", handleModo);
  server.on("/imu", handleImu);
  server.on("/cfg", handleCfg);
  server.onNotFound(handleRoot);
  server.begin();
}

void loop() {
  actualizarIMU();
  server.handleClient();
  if (enMovimiento && millis() - ultimoCmd > TIMEOUT) parar();
}
