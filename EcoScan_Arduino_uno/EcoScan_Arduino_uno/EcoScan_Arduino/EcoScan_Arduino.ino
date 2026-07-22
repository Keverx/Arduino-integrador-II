#include <Servo.h>
#include <SoftwareSerial.h>

// ===== COMUNICACIÓN CON ESP32-CAM =====
SoftwareSerial espSerial(10, 11); // RX=10, TX=11

// ===== SERVOS =====
Servo servoCompuerta;  // La tapa principal donde se posa el residuo para la foto
Servo servoRampaIzq;   // Motor que desvía hacia el tacho Izquierdo (o Centro)
Servo servoRampaDer;   // Motor que desvía hacia el tacho Derecho (o Centro)

// Pines de conexión para los Servos (puedes cambiarlos según cómo estén conectados)
#define PIN_COMPUERTA  3
#define PIN_RAMPA_IZQ  4
#define PIN_RAMPA_DER  5

// --- Ángulos de la Compuerta Principal ---
#define COMPUERTA_CERRADA  0
#define COMPUERTA_ABIERTA  90

// --- Ángulos de las Rampas (Paredes móviles) ---
// NOTA: Ajusta estos valores numéricos (0 a 180) dependiendo de cómo 
// hayas atornillado físicamente los motores a las paredes.
#define RAMPA_IZQ_REPOSO   0
#define RAMPA_IZQ_ACTIVA   90  // Ángulo para desviar la basura
#define RAMPA_DER_REPOSO   0
#define RAMPA_DER_ACTIVA   90  // Ángulo para desviar la basura

// ===== BUZZER =====
#define BUZZER_PIN 13

// ===== VARIABLES =====
String etiqueta = "";

// ===== SETUP =====
void setup() {
  Serial.begin(9600);
  espSerial.begin(9600);

  pinMode(BUZZER_PIN, OUTPUT);

  // Conectar servos a sus pines
  servoCompuerta.attach(PIN_COMPUERTA);
  servoRampaIzq.attach(PIN_RAMPA_IZQ);
  servoRampaDer.attach(PIN_RAMPA_DER);

  // Posiciones iniciales (Cerrado y en reposo)
  servoCompuerta.write(COMPUERTA_CERRADA);
  servoRampaIzq.write(RAMPA_IZQ_REPOSO);
  servoRampaDer.write(RAMPA_DER_REPOSO);

  Serial.println("EcoScan Arduino listo (Modo: Compuerta + Rampas).");
}

// ===== CICLO MECÁNICO =====
void cicloMecanico(String tipo) {
  tone(BUZZER_PIN, 1000, 300);
  delay(400);

  Serial.println("Clasificación recibida. Preparando el camino...");

  // 1. PREPARAR EL CAMINO SEGÚN EL MATERIAL
  // (Puedes cambiar qué material va a qué lado intercambiando los nombres aquí)
  
  if (tipo == "plastico") {
    // Ejemplo: Plástico va al tacho Izquierdo
    servoRampaIzq.write(RAMPA_IZQ_ACTIVA);
    Serial.println("Camino listo para PLASTICO (Izquierda)");
  } 
  else if (tipo == "vidrio") {
    // Ejemplo: Vidrio va al Centro (asumimos que las rampas en reposo dejan caer al centro)
    Serial.println("Camino listo para VIDRIO (Centro)");
  } 
  else if (tipo == "papel") {
    // Ejemplo: Papel va al tacho Derecho
    servoRampaDer.write(RAMPA_DER_ACTIVA);
    Serial.println("Camino listo para PAPEL (Derecha)");
  }

  // Dar tiempo (medio segundo) para que las paredes lleguen a su posición
  delay(500);

  // 2. ABRIR LA COMPUERTA PRINCIPAL
  Serial.println("Abriendo compuerta principal para dejar caer...");
  servoCompuerta.write(COMPUERTA_ABIERTA);
  
  // 3. ESPERAR A QUE CAIGA EL RESIDUO
  delay(2000); // 2 segundos para que caiga por gravedad

  // 4. VOLVER TODO A LA NORMALIDAD
  servoCompuerta.write(COMPUERTA_CERRADA);
  delay(500); // Dar un momento a que cierre la compuerta antes de mover rampas
  servoRampaIzq.write(RAMPA_IZQ_REPOSO);
  servoRampaDer.write(RAMPA_DER_REPOSO);
  
  Serial.println("Mecanismo reiniciado y listo para el siguiente.");

  // Sonido de finalización
  tone(BUZZER_PIN, 1500, 300);
  delay(400);
  tone(BUZZER_PIN, 1500, 300);
}

// ===== LOOP =====
void loop() {
  // 1. Escuchar lo que manda el ESP32-CAM (Automático)
  if (espSerial.available() > 0) {
    etiqueta = espSerial.readStringUntil('\n');
    etiqueta.trim();

    if (etiqueta == "plastico" || etiqueta == "vidrio" || etiqueta == "papel") {
      Serial.print("Clasificado (Camara): ");
      Serial.println(etiqueta);
      cicloMecanico(etiqueta);
      etiqueta = ""; // Limpiar para la próxima lectura
    }
  }

  // 2. Escuchar lo que escribes en la computadora (Prueba Manual)
  if (Serial.available() > 0) {
    etiqueta = Serial.readStringUntil('\n');
    etiqueta.trim();

    if (etiqueta == "plastico" || etiqueta == "vidrio" || etiqueta == "papel") {
      Serial.print("Clasificado (Prueba Manual): ");
      Serial.println(etiqueta);
      cicloMecanico(etiqueta);
      etiqueta = ""; // Limpiar para la próxima lectura
    }
  }
}