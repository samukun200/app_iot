# 🔌 Firmware ESP32 - Sensor de Movimiento (PIR) + Bluetooth Cifrado AES

Este directorio contiene el firmware completo escrito para placas de desarrollo **ESP32** (usando el entorno Arduino). Permite detectar movimiento físico a través de un sensor **PIR HC-SR501** y transmitir los eventos cifrados en tiempo real a la **Aplicación Móvil Android**.

---

## 🛠️ Requisitos de Hardware

1. **Placa ESP32:** ESP32 WROOM-32, ESP32 WROVER o compatible (debe contar con soporte para Bluetooth Clásico SPP).
2. **Sensor de Movimiento PIR:** Modelo **HC-SR501** o **RCWL-0516**.
3. **LED Indicador (Opcional):** LED interno de la placa (GPIO 2) o un LED externo con resistencia de 220Ω.
4. **Cables Dupont y Protoboard.**

---

## 📐 Esquema de Conexiones (Pinout)

| Componente | Pin Sensor PIR | Pin ESP32 | Descripción |
| :--- | :--- | :--- | :--- |
| **PIR HC-SR501** | `VCC` | `5V` (ó `3.3V`) | Alimentación del sensor |
| **PIR HC-SR501** | `GND` | `GND` | Tierra común |
| **PIR HC-SR501** | `OUT` | `GPIO 13` | Entrada digital de detección de movimiento |
| **LED Indicador** | `+` (Ánodo) | `GPIO 2` | Indicador visual de activación |

---

## 💻 Configuración en Arduino IDE

1. **Instalar el soporte para ESP32:**
   * Ve a **Archivo > Preferencias**.
   * Agrega el siguiente enlace en *Gestor de URLs Adicionales de Tarjetas*:
     `https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json`
   * Ve a **Herramientas > Placa > Gestor de Tarjetas**, busca `esp32` e instala la última versión por Espressif.

2. **Instalar Librería Requerida:**
   * Abre **Herramientas > Administrar Bibliotecas...**
   * Busca e instala **ArduinoJson** (versión 6.x o 7.x).
   * *Nota:* Las librerías `BluetoothSerial` y `mbedtls` vienen preinstaladas de forma nativa en el paquete del ESP32.

3. **Seleccionar Placa y Puerto:**
   * Selecciona tu placa (ej. *ESP32 Dev Module*).
   * Selecciona el puerto COM correspondiente a tu tarjeta ESP32.

---

## 🔐 Seguridad y Protocolo de Comunicación

El firmware implementa las mismas especificaciones de cifrado definidas en la app Android ([BluetoothSecurityUtils.kt](file:///C:/Users/samue/OneDrive/Documentos/GitHub/app_iot/app/src/main/java/com/example/myapplication/util/BluetoothSecurityUtils.kt)):

* **Perfil Bluetooth:** Serial Port Profile (SPP) / RFCOMM (`UUID: 00001101-0000-1000-8000-00805F9B34FB`).
* **Algoritmo de Cifrado:** **AES-128-CBC** con relleno PKCS7 (PKCS5).
* **Clave Secreta:** `"OT_SECURE_KEY_16"` *(16 bytes)*
* **Vector de Inicialización (IV):** `"OT_SECURE_IV_16b"` *(16 bytes)*
* **Formato de Transmisión:** Cadena cifrada Base64 delimitada por `\n`.

### Estructura del JSON Transmitido
```json
{
  "status": true,
  "motion": true,
  "rpm": 90,
  "timestamp": 12450
}
```

---

## 📱 ¿Cómo conectar con la App Móvil Android?

1. Sube el sketch `esp32_motion_sensor.ino` a tu ESP32.
2. Abre la app Android e ingresa al **Modo Operador** o **Modo Supervisor**.
3. Presiona el botón **Buscar Dispositivos Bluetooth Emparejados** o conéctate directamente seleccionando el dispositivo llamado **`ESP32_PIR_SENSOR`** (o introduciendo la dirección MAC de tu ESP32).
4. Al pasar la mano por el sensor PIR, la app recibirá la trama descifrada y mostrará el estado de la maquinaria como **ENCENDIDA / MOVIMIENTO DETECTADO** y las RPM asignadas en tiempo real.
