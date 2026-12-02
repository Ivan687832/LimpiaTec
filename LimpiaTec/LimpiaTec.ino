// Librerias necesarias en Arduino IDE:
// - PubSubClient (Nick O'Leary)
// - ArduinoJson (Benoit Blanchon)
// - ESP32Servo (Kevin Harrington)

#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <ESP32Servo.h>

// Configuracion WiFi (hotspot del celular)
const char* ssid = "iPhone_Diego";
const char* password = "diego1234";

// Configuracion MQTT
const char* mqtt_server = "broker.hivemq.com";
const int mqtt_port = 1883;
const char* topic_cmd = "robot/command";
const char* topic_dist = "robot/distancia";

// Pines del puente H L298N
const int IN1 = 23;
const int IN2 = 22;
const int IN3 = 32;
const int IN4 = 33;

// Pines del sensor ultrasonico HC-SR04
const int TRIG_PIN = 19;
const int ECHO_PIN = 18;

// Pines de los servos (brazo y garra)
const int SERVO_BRAZO_PIN = 16;
const int SERVO_GARRA_PIN = 17;

// Angulos de los servos (ajusta si tu mecanica pide otros valores)
const int BRAZO_ARRIBA = 120;
const int BRAZO_ABAJO = 35;
const int GARRA_ABIERTA = 90;
const int GARRA_CERRADA = 25;

// Distancia limite para frenado automatico (en cm)
const int DISTANCIA_ALERTA = 15;

WiFiClient espClient;
PubSubClient client(espClient);
Servo servoBrazo;
Servo servoGarra;

bool avanzando = false;
unsigned long ultimoEnvioSensor = 0;
const unsigned long intervaloSensor = 250;

// --- CONTROL DE MOTORES ---

void detener() {
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, LOW);
  avanzando = false;
}

void avanzar() {
  digitalWrite(IN1, HIGH);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, HIGH);
  digitalWrite(IN4, LOW);
  avanzando = true;
}

void retroceder() {
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, HIGH);
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, HIGH);
  avanzando = false;
}

void girarDerecha() {
  digitalWrite(IN1, HIGH);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, HIGH);
  avanzando = false;
}

void girarIzquierda() {
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, HIGH);
  digitalWrite(IN3, HIGH);
  digitalWrite(IN4, LOW);
  avanzando = false;
}

// --- RUTINA AUTOMATICA: DEJAR EN LA BASURA ---

void rutinaBasura() {
  detener();
  servoBrazo.write(BRAZO_ARRIBA);
  delay(500);

  // Avanza hacia la zona de basura
  avanzar();
  delay(1200);
  detener();
  delay(300);

  // Gira hacia el contenedor
  girarDerecha();
  delay(600);
  detener();
  delay(300);

  // Baja el brazo y suelta la hoja
  servoBrazo.write(BRAZO_ABAJO);
  delay(500);
  servoGarra.write(GARRA_ABIERTA);
  delay(500);

  // Sube el brazo y retrocede un poco
  servoBrazo.write(BRAZO_ARRIBA);
  delay(400);
  retroceder();
  delay(800);
  detener();
}

// --- SENSOR ULTRASONICO CON FILTRO DE MEDIANA ---

int leerDistanciaRaw() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  long duracion = pulseIn(ECHO_PIN, HIGH, 25000);
  if (duracion == 0) return -1;

  int dist = duracion * 0.034 / 2;
  if (dist < 2 || dist > 400) return -1;
  return dist;
}

int leerDistanciaFiltrada() {
  const int N = 5;
  int lecturas[N];
  int validas = 0;

  for (int i = 0; i < N; i++) {
    int d = leerDistanciaRaw();
    if (d > 0) {
      lecturas[validas++] = d;
    }
    delay(10);
  }

  if (validas == 0) return -1;

  // Ordenamiento burbuja simple para sacar la mediana
  for (int i = 0; i < validas - 1; i++) {
    for (int j = i + 1; j < validas; j++) {
      if (lecturas[j] < lecturas[i]) {
        int temp = lecturas[i];
        lecturas[i] = lecturas[j];
        lecturas[j] = temp;
      }
    }
  }

  return lecturas[validas / 2];
}

// --- CONEXION WIFI Y MQTT ---

void conectarWiFi() {
  WiFi.begin(ssid, password);
  Serial.print("Conectando a WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi conectado. IP: " + WiFi.localIP().toString());
}

void callbackMQTT(char* topic, byte* payload, unsigned int length) {
  StaticJsonDocument<200> doc;
  DeserializationError error = deserializeJson(doc, payload, length);

  if (error) {
    Serial.println("Error al leer JSON");
    return;
  }

  const char* cmd = doc["comando"];
  if (!cmd) return;

  String comando = String(cmd);
  Serial.println("Comando recibido: " + comando);

  if (comando == "forward") {
    avanzar();
  } else if (comando == "backward") {
    retroceder();
  } else if (comando == "CW") {
    girarDerecha();
  } else if (comando == "CCW") {
    girarIzquierda();
  } else if (comando == "stop") {
    detener();
  } else if (comando == "arm_up") {
    servoBrazo.write(BRAZO_ARRIBA);
  } else if (comando == "arm_down") {
    servoBrazo.write(BRAZO_ABAJO);
  } else if (comando == "claw_open") {
    servoGarra.write(GARRA_ABIERTA);
  } else if (comando == "claw_close") {
    servoGarra.write(GARRA_CERRADA);
  } else if (comando == "rectangle") {
    rutinaBasura();
  }
}

void reconectarMQTT() {
  while (!client.connected()) {
    String clientId = "LimpiaTEC-ESP32-" + String(random(0xffff), HEX);
    if (client.connect(clientId.c_str())) {
      Serial.println("Conectado a HiveMQ");
      client.subscribe(topic_cmd);
    } else {
      delay(2000);
    }
  }
}

// --- SETUP Y LOOP ---

void setup() {
  Serial.begin(115200);

  // Configurar pines de motores
  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT);
  pinMode(IN4, OUTPUT);
  detener();

  // Configurar pines del ultrasonico
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);

  // Configurar servos
  servoBrazo.attach(SERVO_BRAZO_PIN);
  servoGarra.attach(SERVO_GARRA_PIN);
  servoBrazo.write(BRAZO_ARRIBA);
  servoGarra.write(GARRA_ABIERTA);

  // Iniciar red y MQTT
  conectarWiFi();
  client.setServer(mqtt_server, mqtt_port);
  client.setCallback(callbackMQTT);
}

void loop() {
  if (!client.connected()) {
    reconectarMQTT();
  }
  client.loop();

  // Leer sensor y publicar cada 250 ms
  unsigned long ahora = millis();
  if (ahora - ultimoEnvioSensor >= intervaloSensor) {
    ultimoEnvioSensor = ahora;

    int distancia = leerDistanciaFiltrada();
    String estado = "verde";

    // Frenado automatico si detecta obstaculo al frente
    if (distancia > 0 && distancia <= DISTANCIA_ALERTA) {
      estado = "rojo";
      if (avanzando) {
        detener();
        Serial.println("Frenado automatico activado");
      }
    }

    // Armar y enviar JSON a Node-RED
    StaticJsonDocument<128> doc;
    doc["distancia"] = distancia;
    doc["estado"] = estado;

    char buffer[128];
    serializeJson(doc, buffer);
    client.publish(topic_dist, buffer);
  }
}
