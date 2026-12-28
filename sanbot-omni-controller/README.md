# Sanbot Omni Controller (UGV)

Proyecto de vehículo terrestre no tripulado (UGV) omnidireccional desarrollado a partir de la base de 3 ruedas omnidireccionales del robot **Sanbot Elf**, controlado mediante **ESP32**.

## Estructura del proyecto

- `esp32_firmware/sanbot_omni_controller.ino` — Firmware ESP32 con punto de acceso Wi-Fi (`Sanbot-Omni-RC`) y servidor web integrado (puerto 80) para control PWM a 10 kHz (8 bits) de los 3 motores.
- `esp32_firmware/sanbot_omni_usb/sanbot_omni_usb.ino` — Firmware ESP32 para control por cable USB serie (115200 baud, comandos `M,m1,m2,m3` y *watchdog* de 700 ms).
- `esp32_firmware/sanbot_omni_imu/sanbot_omni_imu.ino` — Firmware ESP32 DevKit V1 con soporte para sensor **IMU GY-521 (MPU-6050)** por I2C (`SDA: D21`, `SCL: D22`), control de rumbo (*modo brújula*) y servidor web Wi-Fi.
- `gui_control/index.html` — Panel de control web para operar el robot.
- `server_usb.ps1` — Servidor HTTP local en PowerShell (`http://localhost:8080/`) que sirve la interfaz `gui_control/index.html`.
- `INICIAR_CONTROL_USB.bat` — Script de inicio rápido en Windows para abrir el panel de control por USB.

## Uso rápido (Modo USB)

1. Carga `esp32_firmware/sanbot_omni_usb/sanbot_omni_usb.ino` en el ESP32 y conéctalo por USB al PC.
2. Ejecuta `INICIAR_CONTROL_USB.bat` (inicia `server_usb.ps1` en `http://localhost:8080/` y abre el navegador).
