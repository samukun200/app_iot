/*
  ===================================================================================
  Proyecto IoT - Firmware ESP32 con Sensor de Movimiento (PIR)
  Transmisión Bluetooth Serial Cifrada AES-128-CBC hacia App Android
  ===================================================================================

  Descripción:
  Este sketch para ESP32 utiliza un sensor de movimiento PIR (HC-SR501 / RCWL-0516)
  para detectar presencia física. Cuando se detecta movimiento, genera un paquete JSON
  con la telemetría, lo encripta en tiempo real mediante AES-128-CBC (cumpliendo norma ISO 27001),
  lo codifica en Base64 y lo transmite vía Bluetooth Serial (RFCOMM) a la aplicación Android.

  Conexión Hardware (ESP32):
  - Sensor PIR HC-SR501:
      VCC  -> 5V o 3.3V del ESP32
      GND  -> GND del ESP32
      OUT  -> GPIO 13 del ESP32
  - LED Indicador (opcional / integrado):
      Anodo (+) -> GPIO 2 (LED_BUILTIN en la mayoría de placas ESP32)

  Librerías requeridas en Arduino IDE:
  - BluetoothSerial (Incluida en el core ESP32 de Arduino)
  - ArduinoJson (Instalar desde el Gestor de Librerías - v6 o v7)
  - mbedtls (Incluida de forma nativa en el ESP32 SDK)
  ===================================================================================
*/

#include "BluetoothSerial.h"
#include "mbedtls/aes.h"
#include "mbedtls/base64.h"
#include <ArduinoJson.h>

BluetoothSerial SerialBT;

// ---------------------------------------------------------------------------------
// Configuración de Hardware y Pines
// ---------------------------------------------------------------------------------
const int PIR_PIN = 13;      // Pin digital conectado a la salida (OUT) del sensor PIR
const int LED_PIN = 2;       // LED indicador de movimiento (GPIO2)

// ---------------------------------------------------------------------------------
// Claves Cifradas AES-128-CBC (Deben ser idénticas a BluetoothSecurityUtils.kt)
// ---------------------------------------------------------------------------------
const char AES_KEY[17]     = "OT_SECURE_KEY_16"; // Clave secreta compartida de 16 bytes
const char AES_IV_INIT[17] = "OT_SECURE_IV_16b"; // Vector de Inicialización (IV) de 16 bytes

// ---------------------------------------------------------------------------------
// Variables Globales de Estado
// ---------------------------------------------------------------------------------
bool lastMotionState = false;
unsigned long lastSendTime = 0;
const unsigned long SEND_INTERVAL = 1000; // Intervalo de refresco en ms (1 segundo)

/**
 * Cifra un texto plano en formato JSON utilizando AES-128-CBC con relleno PKCS7 (PKCS5)
 * y retorna el resultado codificado en formato Base64.
 */
String encryptAES(String plainText) {
  int plainLen = plainText.length();
  int blockSize = 16;
  int padding = blockSize - (plainLen % blockSize);
  int paddedLen = plainLen + padding;

  // Relleno PKCS7 / PKCS5
  unsigned char paddedText[paddedLen];
  memcpy(paddedText, plainText.c_str(), plainLen);
  for (int i = plainLen; i < paddedLen; i++) {
    paddedText[i] = (unsigned char)padding;
  }

  // Copia del Vector de Inicialización (mbedtls modifica el IV durante la operación)
  unsigned char iv[16];
  memcpy(iv, AES_IV_INIT, 16);

  unsigned char ciphertext[paddedLen];
  memset(ciphertext, 0, paddedLen);

  // Inicializar contexto AES mbedtls
  mbedtls_aes_context aes;
  mbedtls_aes_init(&aes);
  mbedtls_aes_setkey_enc(&aes, (const unsigned char*)AES_KEY, 128);
  mbedtls_aes_crypt_cbc(&aes, MBEDTLS_AES_ENCRYPT, paddedLen, iv, paddedText, ciphertext);
  mbedtls_aes_free(&aes);

  // Codificación a Base64
  size_t base64Len = 0;
  mbedtls_base64_encode(NULL, 0, &base64Len, ciphertext, paddedLen);

  unsigned char base64Output[base64Len + 1];
  mbedtls_base64_encode(base64Output, base64Len + 1, &base64Len, ciphertext, paddedLen);
  base64Output[base64Len] = '\0';

  return String((char*)base64Output);
}

/**
 * Descifra una trama cifrada recibida en Base64 mediante AES-128-CBC.
 */
String decryptAES(String inputBase64) {
  unsigned char iv[16];
  memcpy(iv, AES_IV_INIT, 16);

  size_t out_len = 0;
  unsigned char ciphertext[256];
  mbedtls_base64_decode(ciphertext, sizeof(ciphertext), &out_len, (const unsigned char*)inputBase64.c_str(), inputBase64.length());

  unsigned char decryptedText[256];
  memset(decryptedText, 0, sizeof(decryptedText));

  mbedtls_aes_context aes;
  mbedtls_aes_init(&aes);
  mbedtls_aes_setkey_dec(&aes, (const unsigned char*)AES_KEY, 128);
  mbedtls_aes_crypt_cbc(&aes, MBEDTLS_AES_DECRYPT, out_len, iv, ciphertext, decryptedText);
  mbedtls_aes_free(&aes);

  // Descartar Relleno PKCS7
  if (out_len > 0) {
    int padLen = decryptedText[out_len - 1];
    if (padLen > 0 && padLen <= 16) {
      out_len -= padLen;
    }
  }
  decryptedText[out_len] = '\0';

  return String((char*)decryptedText);
}

void setup() {
  Serial.begin(115200);

  // Configuración de Pines I/O
  pinMode(PIR_PIN, INPUT);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

  // Iniciar el servidor Bluetooth Serial con nombre visible
  SerialBT.begin("ESP32_PIR_SENSOR");

  Serial.println("\n==================================================");
  Serial.println("  ESP32 Motion Sensor - Bluetooth Serial SPP");
  Serial.println("  Nombre Bluetooth: ESP32_PIR_SENSOR");
  Serial.println("  Estado: Esperando conexión desde App Android...");
  Serial.println("==================================================\n");
}

void loop() {
  // 1. Lectura del estado del sensor de movimiento PIR
  bool motionDetected = (digitalRead(PIR_PIN) == HIGH);

  // Encender LED cuando se detecta movimiento
  digitalWrite(LED_PIN, motionDetected ? HIGH : LOW);

  unsigned long now = millis();

  // 2. Transmitir si hay cambio de estado o transcurrió el intervalo mínimo
  if (motionDetected != lastMotionState || (now - lastSendTime >= SEND_INTERVAL)) {
    lastMotionState = motionDetected;
    lastSendTime = now;

    // Construcción del objeto JSON de telemetría
    StaticJsonDocument<200> doc;
    doc["status"] = motionDetected;          // Estado general (true = Activo / false = Inactivo)
    doc["motion"] = motionDetected;          // Indicador específico de movimiento
    doc["rpm"] = motionDetected ? 90 : 0;     // Nivel de RPM simulación de maquinaria impulsada por sensor
    doc["timestamp"] = now;                  // Estampa de tiempo en milisegundos

    String jsonString;
    serializeJson(doc, jsonString);

    // Cifrar el JSON en AES-128-CBC + Base64
    String encryptedPayload = encryptAES(jsonString);

    // Enviar trama por el socket Bluetooth Serial finalizando en salto de línea '\n'
    SerialBT.println(encryptedPayload);

    // Log por puerto Serial USB para depuración
    Serial.println("--------------------------------------------------");
    Serial.print("[JSON Plano]: ");
    Serial.println(jsonString);
    Serial.print("[TX BT Cifrado AES]: ");
    Serial.println(encryptedPayload);
  }

  // 3. Procesar comandos o respuestas entrantes desde la App Android (si los hay)
  if (SerialBT.available()) {
    String rxData = SerialBT.readStringUntil('\n');
    rxData.trim();
    if (rxData.length() > 0) {
      Serial.print("[RX BT Cifrado Recibido]: ");
      Serial.println(rxData);
      String decryptedJSON = decryptAES(rxData);
      Serial.print("[RX JSON Descifrado]: ");
      Serial.println(decryptedJSON);
    }
  }

  delay(50);
}
