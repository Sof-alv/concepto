#include <Arduino.h>
#include <pins_config.h>
#include <CarruselMotor.h>
#include <AlertasDispensador.h>
#include <ComunicacionesMQTT.h>

// =========================================================
// CONFIGURACIÓN GENERAL DEL DISPENSADOR (ESP32-S3 / ESP32-C3)
// Los pines se seleccionan automáticamente en include/pins_config.h
// según el entorno elegido en platformio.ini.
// =========================================================
#define HOMING_AL_INICIO true // true: busca punto inicial al encender; false: solo desde la web

// Cambiar entre ModoPaso::MEDIO_PASO_4096 y ModoPaso::PASO_COMPLETO_2048
const ModoPaso MODO_PASO_MOTOR = ModoPaso::MEDIO_PASO_4096;

ConfigCarrusel cfgCarrusel = {
  .pinIn1 = PIN_IN1,
  .pinIn2 = PIN_IN2,
  .pinIn3 = PIN_IN3,
  .pinIn4 = PIN_IN4,
  .pinHall = PIN_HALL,       // Sensor de efecto Hall
  .hallEstadoActivo = LOW,   // LOW para A3144/KY-003 (con pull-up); HIGH si tu módulo activa en HIGH
  .numCompartimientos = 21,
  .modoPaso = MODO_PASO_MOTOR,
  .pasosOffsetHome = 0       // Pasos extra tras detectar el imán para alinear compartimiento 1
};

ConfigAlertas cfgAlertas = {
  .pinLed = PIN_LED,
  .pinBuzzer = PIN_BUZZER,
  .pinBoton = PIN_BOTON,
  .buzzerFreqHz = 2700,
  .intervaloTonoMs = 400,
  .fase1Ms = 2UL * 60UL * 1000UL, // 2 min sonando
  .pausaMs = 1UL * 60UL * 1000UL, // 1 min en silencio
  .fase2Ms = 2UL * 60UL * 1000UL, // 2 min sonando (máx. 5 min; LED sigue encendido)
  .debounceMs = 50
};

ConfigMQTT cfgMQTT = {
  .wifiSsid = "Main-OpenWrt-PCI",
  .wifiPass = "banano2026",
  .mqttServer = "broker.emqx.io",
  .mqttPort = 1883,
  .prefijoTopicos = "sofia_unal_2026/dispensador",
  .zonaHoraria = "COT5",
  .gmtOffsetSec = -18000
};

CarruselMotor carrusel(cfgCarrusel);
AlertasDispensador alertas(cfgAlertas);
ComunicacionesMQTT comms(cfgMQTT);

String horaAplazada = "";
String ultimoMinutoDisparado = "";
unsigned long timerTelemetria = 0;

void desactivarAlerta(const String& origen) {
  alertas.desactivar();
  horaAplazada = "";
  comms.publicarToma(origen);
}

void activarAlerta(bool moverMotor) {
  alertas.activar();
  if (moverMotor) {
    carrusel.avanzarCompartimiento();
  } else {
    Serial.println("[ALARMA APLAZADA] Recordatorio reactivado (sin mover el motor).");
  }
}

void setup() {
  Serial.begin(115200);
  Serial.println("\n[SISTEMA] Iniciando dispensador en placa: " PLACA_NOMBRE);

  carrusel.begin();
  alertas.begin();

  comms.onHorariosGuardados([]() {
    horaAplazada = ""; // Limpia aplazamientos previos al guardar nuevos horarios
  });

  comms.onApagarAlarma([]() {
    desactivarAlerta("WEB_REMOTO");
  });

  comms.onAplazar([](int mins) {
    alertas.desactivar();
    horaAplazada = comms.calcularHoraFutura(mins);
    Serial.println("[APLAZADO] Alarma pospuesta +" + String(mins) + " min para las " + horaAplazada);
  });

  comms.onHoming([]() {
    carrusel.iniciarHoming();
  });

  comms.begin();

  #if HOMING_AL_INICIO
    carrusel.iniciarHoming();
  #endif
}

void loop() {
  // No intenta reconectar MQTT mientras el motor se mueve para evitar pausas en los pasos
  comms.update(!carrusel.estaEnMovimiento());

  // 1. DISPARO DE HORARIO PROGRAMADO O APLAZADO
  String horaHHMM = comms.obtenerHoraActual(true);
  if (horaHHMM != "SIN_HORA" && horaHHMM != ultimoMinutoDisparado) {
    bool coincideNormal   = comms.coincideHorarioProgramado(horaHHMM);
    bool coincideAplazada = (horaAplazada != "" && horaHHMM == horaAplazada);

    if (coincideNormal || coincideAplazada) {
      ultimoMinutoDisparado = horaHHMM;
      horaAplazada = "";
      // Solo mueve el motor en el horario programado; al aplazar solo reactiva LED y buzzer
      activarAlerta(coincideNormal);
    }
  }

  // 2. MOTOR PASO A PASO Y HOMING CON SENSOR HALL
  carrusel.update();

  // 3. BUZZER (2-1-2 min), LED Y PULSADOR FÍSICO
  if (alertas.update(horaAplazada != "")) {
    horaAplazada = "";
    comms.publicarToma("BOTON_FISICO");
  }

  // 4. TELEMETRÍA MQTT CADA 2 SEGUNDOS (solo si hay conexión al broker)
  if (millis() - timerTelemetria >= 2000) {
    timerTelemetria = millis();
    if (!comms.mqttConectado()) return;

    String estadoTxt;
    if (carrusel.estaEnHoming()) {
      estadoTxt = "CALIBRANDO (HOMING)";
    } else if (alertas.estaActiva()) {
      if (alertas.estaBuzzerFinalizado()) {
        estadoTxt = "ALERTA ACTIVA (Solo LED)";
      } else if (alertas.estaBuzzerEnPausa()) {
        estadoTxt = "ALERTA ACTIVA (Buzzer en pausa)";
      } else {
        estadoTxt = "ALERTA ACTIVA";
      }
    } else if (carrusel.tieneErrorHoming()) {
      estadoTxt = "ERROR HOMING (Sin imán)";
    } else if (horaAplazada != "") {
      estadoTxt = "APLAZADA (" + horaAplazada + ")";
    } else {
      estadoTxt = "REPOSO";
    }

    EstadoTelemetria telemetria = {
      .estadoTxt = estadoTxt,
      .alerta = alertas.estaActiva(),
      .compartimiento = carrusel.getCompartimientoActual(),
      .totalCompartimientos = carrusel.getNumCompartimientos(),
      .homing = carrusel.estaHomingCompletado()
    };
    comms.publicarEstado(telemetria);
  }
}