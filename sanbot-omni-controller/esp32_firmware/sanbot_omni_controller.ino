#include <WiFi.h>
#include <WebServer.h>
#include "soc/soc.h"
#include "soc/rtc_cntl_reg.h"

// ================= RED WI-FI CREADA POR EL ESP32 =================
const char* AP_SSID = "Sanbot-Omni-RC";
const char* AP_PASS = "12345678"; // Mínimo 8 caracteres

// ================= PINES DEL ESP32 PARA CADA RUEDA =================
// Rueda 1 (Moto Center - Frente 0°)
const int M1_PWM = 25; // Pin 5 invertido (PWM 10kHz)
const int M1_DIR = 26; // Pin 4 central   (Dir 3.3V)
const int M1_EN  = 27; // Pin 3 invertido (Enable 3.3V)

// Rueda 2 (Moto Left - Atrás Izq 120°)
const int M2_PWM = 14;     // Pin 5 invertido (PWM 10kHz)
const int M2_DIR = 12;     // Pin 4 central   (Dir 3.3V en P12)
const int M2_DIR_ALT = 18; // Pin alternativo P18
const int M2_EN  = 13;     // Pin 3 invertido (Enable 3.3V)

// Rueda 3 (Moto Right - Atrás Der 240°)
const int M3_PWM = 32; // Pin 5 invertido (PWM 10kHz)
const int M3_DIR = 33; // Pin 4 central   (Dir 3.3V)
const int M3_EN  = 23; // Pin 3 invertido (Enable 3.3V)

const int LED_AZUL = 2; // LED integrado del ESP32

const int SANBOT_PWM_FREQ = 10000;
const int SANBOT_PWM_RES  = 8; // 8 bits (0..255)

// Canales PWM para ESP32 v2.0.17
const int CH_M1 = 0;
const int CH_M2 = 1;
const int CH_M3 = 2;

WebServer server(80);

unsigned long lastCommandTime = 0;
unsigned long lastHeartbeat = 0;
const unsigned long WATCHDOG_TIMEOUT_MS = 700;
bool motorsActive = false;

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

const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="es">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no">
<title>Sanbot Omni-RC</title>
<style>
  *{box-sizing:border-box;user-select:none;-webkit-user-select:none;margin:0;padding:0}
  body{background:#0b0f19;color:#f1f5f9;font-family:system-ui,sans-serif;text-align:center;padding:12px}
  h2{color:#00e5ff;margin-bottom:4px;font-size:1.2rem}
  .sub{color:#94a3b8;font-size:0.8rem;margin-bottom:12px}
  .grid{display:flex;flex-wrap:wrap;justify-content:center;gap:16px;align-items:center;max-width:900px;margin:0 auto}
  .card{background:#131b2e;border:1px solid #263554;border-radius:16px;padding:16px;width:300px}
  #joy{width:220px;height:220px;border-radius:50%;background:radial-gradient(#1c2947,#0e1526);border:2px solid #263554;margin:10px auto;position:relative;touch-action:none}
  #stick{width:70px;height:70px;border-radius:50%;background:radial-gradient(circle at 30% 30%,#40efff,#0088cc);border:3px solid #fff;position:absolute;top:50%;left:50%;transform:translate(-50%,-50%)}
  .btns{display:flex;gap:10px;margin-top:10px}
  button{flex:1;padding:16px 8px;border-radius:10px;border:1px solid #263554;background:#1a2540;color:#fff;font-weight:700;font-size:0.95rem;cursor:pointer;touch-action:none}
  button:active{background:#00e5ff;color:#000}
  .stop{background:#ff1744;border-color:#ff1744;margin-top:10px;width:100%}
  .info{font-family:monospace;font-size:0.85rem;color:#00e5ff;margin-top:8px}
  input[type=range]{width:100%;margin-top:6px;accent-color:#00e5ff}
</style>
</head>
<body>
  <h2>Sanbot Omni-Base 360°</h2>
  <div class="sub">Driver Integrado 10kHz | Conectado al ESP32 (192.168.4.1)</div>
  <div class="grid">
    <div class="card">
      <div><strong>Traslación 360° (X, Y)</strong></div>
      <div id="joy"><div id="stick"></div></div>
      <div class="info" id="out">M1: 0 | M2: 0 | M3: 0</div>
    </div>
    <div class="card">
      <div><strong>Giro sobre su eje (ω)</strong></div>
      <div class="btns">
        <button id="rotL">↺ GIRO IZQ (Q)</button>
        <button id="rotR">↻ GIRO DER (E)</button>
      </div>
      <div style="margin-top:14px;font-size:0.85rem">Potencia Máxima: <span id="pVal">70%</span></div>
      <input type="range" id="pwr" min="20" max="100" value="70">
      <button class="stop" id="stopBtn">⏹ PARO DE EMERGENCIA (ESPACIO)</button>
    </div>
  </div>
<script>
  let vx=0,vy=0,om=0,maxP=0.7,drag=false;
  const joy=document.getElementById('joy'),stick=document.getElementById('stick'),out=document.getElementById('out');
  const maxR=75;
  function updJoy(cx,cy){
    const r=joy.getBoundingClientRect();
    let dx=cx-(r.left+r.width/2), dy=cy-(r.top+r.height/2);
    const d=Math.hypot(dx,dy);
    if(d>maxR){dx=dx/d*maxR;dy=dy/d*maxR;}
    stick.style.transform=`translate(calc(-50% + ${dx}px),calc(-50% + ${dy}px))`;
    vx=dx/maxR; vy=-dy/maxR;
  }
  function rstJoy(){drag=false;stick.style.transform='translate(-50%,-50%)';vx=0;vy=0;}
  joy.onpointerdown=e=>{drag=true;joy.setPointerCapture(e.pointerId);updJoy(e.clientX,e.clientY);};
  joy.onpointermove=e=>{if(drag)updJoy(e.clientX,e.clientY);};
  joy.onpointerup=rstJoy; joy.onpointercancel=rstJoy;

  const rL=document.getElementById('rotL'),rR=document.getElementById('rotR');
  rL.onpointerdown=()=>om=-0.8; rL.onpointerup=()=>om=0; rL.onpointerleave=()=>om=0;
  rR.onpointerdown=()=>om=0.8;  rR.onpointerup=()=>om=0; rR.onpointerleave=()=>om=0;

  document.getElementById('pwr').oninput=e=>{maxP=e.target.value/100;document.getElementById('pVal').textContent=e.target.value+'%';};
  document.getElementById('stopBtn').onclick=()=>{rstJoy();om=0;fetch('/cmd?m1=0&m2=0&m3=0');};

  const keys=new Set();
  window.onkeydown=e=>{keys.add(e.key.toLowerCase());if(e.key===' ')fetch('/cmd?m1=0&m2=0&m3=0');updKeys();};
  window.onkeyup=e=>{keys.delete(e.key.toLowerCase());updKeys();};
  function updKeys(){
    if(drag)return;
    vx=(keys.has('d')?1:0)-(keys.has('a')?1:0);
    vy=(keys.has('w')?1:0)-(keys.has('s')?1:0);
    om=(keys.has('e')?0.8:0)-(keys.has('q')?0.8:0);
  }

  setInterval(()=>{
    let v1=vx+om, v2=-0.5*vx-0.866*vy+om, v3=-0.5*vx+0.866*vy+om;
    const m=Math.max(Math.abs(v1),Math.abs(v2),Math.abs(v3),1);
    const m1=Math.round(v1/m*maxP*255), m2=Math.round(v2/m*maxP*255), m3=Math.round(v3/m*maxP*255);
    out.textContent=`M1: ${m1} | M2: ${m2} | M3: ${m3}`;
    fetch(`/cmd?m1=${m1}&m2=${m2}&m3=${m3}`).catch(()=>{});
  }, 60);
</script>
</body>
</html>
)rawliteral";

void addCorsHeaders() {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
  server.sendHeader("Access-Control-Allow-Headers", "*");
}

void handleRoot() {
  addCorsHeaders();
  server.send_P(200, "text/html", INDEX_HTML);
}

void handleCommand() {
  addCorsHeaders();
  if (server.hasArg("m1") && server.hasArg("m2") && server.hasArg("m3")) {
    int m1 = server.arg("m1").toInt();
    int m2 = server.arg("m2").toInt();
    int m3 = server.arg("m3").toInt();

    driveSanbotMotor(CH_M1, M1_PWM, M1_DIR, M1_EN, m1);
    driveSanbotMotor(CH_M2, M2_PWM, M2_DIR, M2_EN, m2);
    driveSanbotMotor(CH_M3, M3_PWM, M3_DIR, M3_EN, m3);

    lastCommandTime = millis();
    motorsActive = (m1 != 0 || m2 != 0 || m3 != 0);
    digitalWrite(LED_AZUL, motorsActive ? HIGH : LOW);
  }
  server.send(200, "application/json", "{\"ok\":true}");
}

void setup() {
  // Desactiva el detector de Brownout para que el pico de consumo al encender el Wi-Fi no reinicie la placa
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0);
  pinMode(LED_AZUL, OUTPUT);

  Serial.begin(115200);
  delay(500);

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

  WiFi.mode(WIFI_AP);
  WiFi.setTxPower(WIFI_POWER_8_5dBm); // Clave para que encienda el Wi-Fi sin caída de voltaje
  WiFi.softAP(AP_SSID, AP_PASS);

  // 3 parpadeos rápidos = Wi-Fi Sanbot-Omni-RC listo
  for (int i = 0; i < 3; i++) {
    digitalWrite(LED_AZUL, HIGH); delay(150);
    digitalWrite(LED_AZUL, LOW);  delay(150);
  }

  Serial.println("\n=========================================");
  Serial.println("  SANBOT OMNI-BASE ESP32 LISTA (10 kHz)");
  Serial.printf("  Wi-Fi SSID: %s\n", AP_SSID);
  Serial.printf("  Password:   %s\n", AP_PASS);
  Serial.print("  Link:       http://");
  Serial.println(WiFi.softAPIP());
  Serial.println("=========================================");

  server.on("/", HTTP_GET, handleRoot);
  server.on("/cmd", HTTP_GET, handleCommand);
  server.on("/cmd", HTTP_OPTIONS, []() { addCorsHeaders(); server.send(204); });
  server.begin();
}

void loop() {
  server.handleClient();

  if (motorsActive && (millis() - lastCommandTime > WATCHDOG_TIMEOUT_MS)) {
    stopAllMotors();
    Serial.println("[Seguridad] Sin señal: Motores detenidos.");
  }

  // Imprime cada 3 segundos en el Serial Monitor para confirmar que está viva
  if (millis() - lastHeartbeat > 3000) {
    lastHeartbeat = millis();
    Serial.printf("[OK] Wi-Fi '%s' ACTIVO -> http://%s\n", AP_SSID, WiFi.softAPIP().toString().c_str());
  }
}
