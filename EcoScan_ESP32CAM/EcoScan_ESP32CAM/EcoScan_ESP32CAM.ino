#include <Chirale_TensorFlowLite.h>
#include "model_data.h"
#include "model_settings.h"
#include "esp_camera.h"
#include "tensorflow/lite/micro/micro_interpreter.h"
#include "tensorflow/lite/micro/micro_mutable_op_resolver.h"
#include "tensorflow/lite/schema/schema_generated.h"

#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>

// ===== CREDENCIALES WI-FI =====
const char* ssid = "POCO M5s";
const char* password = "hola123123";

// ===== URL DE TU BACKEND =====
// TODO: Reemplaza "tu-subdominio.com" con tu dominio real
const char* backendUrl = "https://ecoscan.duckdns.org/api/v1/reciclar";

// TODO: Define el ID de tu Tacho (debe coincidir con la BD del backend)
const int TACHO_ID = 1;

// ===== CONFIGURACIÓN CÁMARA AI THINKER ESP32-CAM =====
#define PWDN_GPIO_NUM     32
#define RESET_GPIO_NUM    -1
#define XCLK_GPIO_NUM      0
#define SIOD_GPIO_NUM     26
#define SIOC_GPIO_NUM     27
#define Y9_GPIO_NUM       35
#define Y8_GPIO_NUM       34
#define Y7_GPIO_NUM       39
#define Y6_GPIO_NUM       36
#define Y5_GPIO_NUM       21
#define Y4_GPIO_NUM       19
#define Y3_GPIO_NUM       18
#define Y2_GPIO_NUM        5
#define VSYNC_GPIO_NUM    25
#define HREF_GPIO_NUM     23
#define PCLK_GPIO_NUM     22

// ===== FLASH =====
#define FLASH_PIN 4

// ===== ULTRASONIDO =====
#define TRIG_PIN 12
#define ECHO_PIN 13
#define DISTANCIA_UMBRAL 15  // cm
#define TIMEOUT_US 30000

// ===== TENSORFLOW LITE =====
namespace {
  const tflite::Model* model = nullptr;
  tflite::MicroInterpreter* interpreter = nullptr;
  TfLiteTensor* input = nullptr;
  // AUMENTADO a 300 KB para evitar el error de "Failed to resize buffer"
  constexpr int kTensorArenaSize = 300 * 1024; 
  static uint8_t* tensor_arena = nullptr;
}

// ===== SETUP =====
void setup() {
  Serial.begin(9600);
  delay(3000);

  // ===== CONECTAR AL WI-FI =====
  Serial.print("Conectando a Wi-Fi...");
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nConectado a la red Wi-Fi!");

  // Flash
  pinMode(FLASH_PIN, OUTPUT);
  digitalWrite(FLASH_PIN, LOW);

  // Ultrasonido
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);

  // PSRAM para tensor arena
  tensor_arena = (uint8_t*)ps_malloc(kTensorArenaSize);
  if (!tensor_arena) {
    Serial.println("ERROR: No hay PSRAM disponible");
    return;
  }

  // Inicializar cámara
  camera_config_t config;
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer   = LEDC_TIMER_0;
  config.pin_d0       = Y2_GPIO_NUM;
  config.pin_d1       = Y3_GPIO_NUM;
  config.pin_d2       = Y4_GPIO_NUM;
  config.pin_d3       = Y5_GPIO_NUM;
  config.pin_d4       = Y6_GPIO_NUM;
  config.pin_d5       = Y7_GPIO_NUM;
  config.pin_d6       = Y8_GPIO_NUM;
  config.pin_d7       = Y9_GPIO_NUM;
  config.pin_xclk     = XCLK_GPIO_NUM;
  config.pin_pclk     = PCLK_GPIO_NUM;
  config.pin_vsync    = VSYNC_GPIO_NUM;
  config.pin_href     = HREF_GPIO_NUM;
  config.pin_sccb_sda = SIOD_GPIO_NUM;
  config.pin_sccb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn     = PWDN_GPIO_NUM;
  config.pin_reset    = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_GRAYSCALE;
  config.frame_size   = FRAMESIZE_96X96;
  config.fb_count     = 1;
  config.fb_location  = CAMERA_FB_IN_PSRAM;
  config.grab_mode    = CAMERA_GRAB_WHEN_EMPTY;

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.println("ERROR: Camara no iniciada");
    return;
  }

  // Inicializar modelo TFLite
  model = tflite::GetModel(g_model_data);

  static tflite::MicroMutableOpResolver<7> resolver;
  resolver.AddAveragePool2D();
  resolver.AddConv2D();
  resolver.AddDepthwiseConv2D();
  resolver.AddReshape();
  resolver.AddSoftmax();
  resolver.AddFullyConnected();
  resolver.AddDequantize();

  static tflite::MicroInterpreter static_interpreter(
    model, resolver, tensor_arena, kTensorArenaSize);
  interpreter = &static_interpreter;

  interpreter->AllocateTensors();
  input = interpreter->input(0);

  Serial.println("EcoScan listo.");
}

// ===== MEDIR DISTANCIA =====
float medirDistancia() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  long duracion = pulseIn(ECHO_PIN, HIGH, TIMEOUT_US);
  if (duracion == 0) return 999;
  return duracion * 0.034 / 2.0;
}

// ===== CLASIFICAR =====
void clasificarBasura() {
  // Encender flash
  digitalWrite(FLASH_PIN, HIGH);
  delay(200);

  camera_fb_t* fb = esp_camera_fb_get();

  // Apagar flash
  digitalWrite(FLASH_PIN, LOW);

  if (!fb) {
    Serial.println("ERROR_CAMARA");
    return;
  }

  // Copiar imagen al tensor de entrada
  for (int i = 0; i < kNumCols * kNumRows; i++) {
    input->data.int8[i] = (int8_t)(fb->buf[i] - 128);
  }
  esp_camera_fb_return(fb);

  // Correr inferencia
  interpreter->Invoke();

  // Leer resultado
  TfLiteTensor* output = interpreter->output(0);

  int8_t max_score = -128;
  int max_index = 0;

  for (int i = 0; i < kCategoryCount; i++) {
    if (output->data.int8[i] > max_score) {
      max_score = output->data.int8[i];
      max_index = i;
    }
  }

  // Mandar etiqueta al Arduino
  String etiqueta = kCategoryLabels[max_index];
  Serial.println(etiqueta);

  // ===== MANDAR DATO AL BACKEND =====
  if (WiFi.status() == WL_CONNECTED) {
    WiFiClientSecure client;
    client.setInsecure(); // Ignora la verificación de SSL para evitar bloqueos
    
    HTTPClient http;
    http.begin(client, backendUrl);
    http.addHeader("Content-Type", "application/json");

    // Crear el JSON con el dato a enviar
    String jsonDatos = "{\"tacho_id\":" + String(TACHO_ID) + ",\"material\":\"" + etiqueta + "\"}";
    
    // Hacer la petición POST
    int httpResponseCode = http.POST(jsonDatos);

    if (httpResponseCode > 0) {
      Serial.print("Dato enviado al backend. Codigo HTTP: ");
      Serial.println(httpResponseCode);
    } else {
      Serial.print("Error al enviar HTTP: ");
      Serial.println(httpResponseCode);
    }
    http.end();
  } else {
    Serial.println("Error en la conexión Wi-Fi, no se envió al backend.");
  }
}

// ===== LOOP =====
void loop() {
  float distancia = medirDistancia();

  if (distancia > 0 && distancia < DISTANCIA_UMBRAL) {
    delay(300);
    clasificarBasura();
    delay(3000);
  }

  delay(100);
}
