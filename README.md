# 🤖 Selena Mecatrónica — UAV & UGV

![Platform](https://img.shields.io/badge/Plataforma-UAV%20%2B%20UGV-blue?style=for-the-badge)
![Controller](https://img.shields.io/badge/Flight%20Controller-Pixhawk%206X-orange?style=for-the-badge)
![MCU](https://img.shields.io/badge/UGV%20MCU-ESP32-green?style=for-the-badge)

Repositorio de documentación, diagramas, firmware y software de control para los sistemas robóticos **UAV (Vehículo Aéreo No Tripulado)** y **UGV (Vehículo Terrestre No Tripulado)** del proyecto de mecatrónica.

---

## 🧭 Contenido del Repositorio

| Sistema | Carpeta / Archivos principales | Descripción |
| :--- | :--- | :--- |
| **UGV — Sanbot Omni** | [`sanbot-omni-controller/`](./sanbot-omni-controller) | Base omnidireccional de 3 ruedas (Sanbot Elf) con firmware ESP32 (Wi-Fi, USB e IMU MPU-6050) y panel de control web. |
| **UAV — Pixhawk 6X** | `MANUAL DE MONTAJE PIXHAWK.docx`, `Guia_Rapida_Pixhawk6X.docx`, `Componentes Pixhawk 6X.docx`, `PIXHAWK 6X.docx` | Documentación técnica, montaje, componentes y guías rápidas del controlador de vuelo Pixhawk 6X. |
| **Sistema Robótico Eva** | `Resumen técnico del sistema robótico Eva.docx` | Resumen técnico general de la arquitectura del sistema robótico Eva. |
| **Óptica, Escaneo y Seguridad** | `camara.docx`, `lentes.docx`, `Guia_Escaner_3D_CRScanOtter.docx`, `Informe Técnico_ Extintores AVD para Baterías de Litio en Laboratorio V2.docx` | Documentación de cámaras, lentes, escáner 3D CR-Scan Otter y seguridad para baterías LiPo/Litio. |
| **Diagramas y Tutoriales** | `pixhawk6x_wiring_diagram.BTILi51L.png`, `simbologia_electronica.pdf`, `VIDEO TUTORIAL PIXHAWKS/`, `Video tutorial2/` | Diagramas de cableado, simbología electrónica y material audiovisual de apoyo. |

---

## 🚙 Vehículo Terrestre No Tripulado (UGV — Sanbot Omni Controller)

Módulo ubicado en [`sanbot-omni-controller/`](./sanbot-omni-controller) para el control omnidireccional de 3 motores sobre la plataforma **Sanbot Elf** utilizando **ESP32**.

### Características principales
- **Control por Wi-Fi (`sanbot_omni_controller.ino`):** Punto de acceso propio (`Sanbot-Omni-RC`) con servidor web integrado (puerto 80) y señales PWM de 10 kHz (8 bits).
- **Control por USB (`sanbot_omni_usb.ino`):** Comunicación serie a 115200 baud mediante tramas `M,m1,m2,m3` y *watchdog* de seguridad de 700 ms.
- **Control con IMU (`sanbot_omni_imu.ino`):** Integración con sensor **GY-521 (MPU-6050)** por bus I2C (`SDA: D21`, `SCL: D22`) para estabilización de rumbo (*modo brújula*).
- **Panel de control web (`gui_control/index.html`):** Interfaz gráfica servida localmente mediante `server_usb.ps1` (`http://localhost:8080/`) e iniciable con `INICIAR_CONTROL_USB.bat`.

### Diagrama de conexión UAV (Pixhawk 6X)

![Pixhawk 6X Wiring Diagram](./pixhawk6x_wiring_diagram.BTILi51L.png)
