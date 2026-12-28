# Sanbot Omni Controller (UGV)

Proyecto de vehículo terrestre no tripulado (UGV) omnidireccional desarrollado a partir de la base de 3 ruedas omnidireccionales del robot **Sanbot Elf**, controlado mediante **ESP32**.

---

## Estructura del proyecto

- `esp32_firmware/sanbot_omni_controller.ino` — Firmware ESP32 con punto de acceso Wi-Fi (`Sanbot-Omni-RC`, clave `12345678`) y servidor web integrado en el puerto `80`.
- `esp32_firmware/sanbot_omni_usb/sanbot_omni_usb.ino` — Firmware ESP32 para control por cable USB serie (`115200` baud) sin depender de Wi-Fi.
- `esp32_firmware/sanbot_omni_imu/sanbot_omni_imu.ino` — Firmware ESP32 DevKit V1 con punto de acceso Wi-Fi (`RobotESP32`), soporte para sensor **IMU GY-521 (MPU-6050)** por I2C y control de rumbo (*modo brújula*).
- `gui_control/index.html` — Panel de control web para operar el robot.
- `server_usb.ps1` — Servidor HTTP local en PowerShell (`http://localhost:8080/`) que sirve `gui_control/index.html`.
- `INICIAR_CONTROL_USB.bat` — Lanzador en Windows para iniciar `server_usb.ps1` y abrir el panel en el navegador.

---

## Pinout de conexiones (ESP32)

### 1. Firmwares `sanbot_omni_controller.ino` y `sanbot_omni_usb.ino`

| Rueda | Posición | PWM (10 kHz) | DIR (3.3 V) | EN (3.3 V) |
| :--- | :--- | :---: | :---: | :---: |
| **M1 (Moto Center)** | Frente (`0°`) | GPIO `25` | GPIO `26` | GPIO `27` |
| **M2 (Moto Left)** | Atrás Izq (`120°`) | GPIO `14` | GPIO `12` / `18` (`M2_DIR_ALT`) | GPIO `13` |
| **M3 (Moto Right)** | Atrás Der (`240°`) | GPIO `32` | GPIO `33` | GPIO `23` |

- `LED_AZUL`: GPIO `2` (LED integrado del ESP32; indica recepción de señal).

### 2. Firmware con IMU `sanbot_omni_imu.ino` (ESP32 DevKit V1)

| Motor / Sensor | Función | Pines ESP32 |
| :--- | :--- | :--- |
| **M0 (Center — Atrás)** | PWM / DIR / EN | `D32` / `D25` / `D33` |
| **M1 (Left)** | PWM / DIR / EN | `D26` / `D14` / `D27` |
| **M2 (Right)** | PWM / DIR / EN | `D13` / `RX2 (16)` / `D4` |
| **IMU GY-521 (MPU-6050)** | `VCC` / `GND` / `SDA` / `SCL` (I2C `0x68`) | `3V3` / `GND` / `D21` / `D22` |

---

## Notas técnicas y soluciones implementadas en el código

- **Frecuencia y polaridad PWM:** Los drivers internos de los motores Sanbot trabajan a **10 kHz** (resolución de 8 bits, `0..255`). En `sanbot_omni_imu.ino` está configurado `PWM_INVERTIDO = true` (100% equivale a motor parado) y `MIN_PWM = 40`.
- **Pin alternativo en M2 (`M2_DIR_ALT = 18`):** En `sanbot_omni_controller.ino` y `sanbot_omni_usb.ino`, la dirección de M2 se replica en el GPIO `18` (recomendado en comentarios sobre el GPIO `12`).
- **Control por USB ante fallos de Wi-Fi (`sanbot_omni_usb.ino`):** Permite controlar el robot incluso si el módulo Wi-Fi del ESP32 está dañado. Recibe tramas `M,m1,m2,m3\n` (paro con `M,0,0,0\n`) e incluye un *watchdog* de `700 ms` que detiene los motores si se pierde la comunicación.
- **Compatibilidad ESP32 Arduino Core 2.x / 3.x:** `sanbot_omni_usb.ino` detecta `ESP_ARDUINO_VERSION` para usar `ledcWrite(pinPwm, duty)` en v3.0+ o `ledcWrite(ch, duty)` en versiones anteriores.
- **Precaución eléctrica (12 V vs 3.3 V):** En los conectores de motor de Sanbot, el hilo 6 corresponde a `GND` y el hilo 7 a `12 V` — **nunca conectar el hilo de 12 V al ESP32**.

---

## Uso rápido (Modo USB)

1. Carga `esp32_firmware/sanbot_omni_usb/sanbot_omni_usb.ino` en el ESP32 y conéctalo por USB al PC.
2. Ejecuta `INICIAR_CONTROL_USB.bat` (levanta `server_usb.ps1` en `http://localhost:8080/` y abre el navegador).
