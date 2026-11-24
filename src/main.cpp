#include <Arduino.h>
#include <CarruselMotor.h>
#include <AlertasDispensador.h>
#include <ComunicacionesMQTT.h>

// =========================================================
// CONFIGURACIÓN GENERAL DE LA PRUEBA DE CONCEPTO (ESP32-S3)
// =========================================================
#define HOMING_AL_INICIO true // true: busca punto inicial al encender; false: solo desde la web

// Cambiar entre ModoPaso::MEDIO_PASO_4096 y ModoPaso::PASO_COMPLETO_2048
const ModoPaso MODO_PASO_MOTOR = ModoPaso::MEDIO_PASO_4096;

ConfigCarrusel cfgCarrusel = {
  .pinIn1 = 5,
  .pinIn2 = 6,
  .pinIn3 = 7,
  .pinIn4 = 15,
  .pinHall = 16,             // Sensor de efecto Hall (ajustar según conexión)
  .hallEstadoActivo = LOW,   // LOW para A3144/KY-003 (con pull-up); HIGH si tu módulo activa en HIGH
  .numCompartimientos = 21,
  .modoPaso = MODO_PASO_MOTOR,
  .pasosOffsetHome = 0       // Pasos extra tras detectar el imán para alinear compartimiento 1
};

ConfigAlertas cfgAlertas = {
  .pinLed = 21,
  .pinBuzzer = 4,
  .pinBoton = 19,
  .buzzerFreqHz = 2700,
  .intervaloTonoMs = 400,
  .fase1Ms = 2UL * 60UL * 1000UL, // 2 min sonando
  .pausaMs = 1UL * 60UL * 1000UL, // 1 min en silencio
  .fase2Ms = 2UL * 60UL * 1000UL, // 2 min sonando (máx. 5 min; LED sigue encendido)
  .debounceMs = 50
};

ConfigMQTT cfgMQTT = {
  .wifiSsid = "Sas",
  .wifiPass = "1357924680",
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
  comms.update();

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

  // 4. TELEMETRÍA MQTT CADA 2 SEGUNDOS
  if (millis() - timerTelemetria >= 2000) {
    timerTelemetria = millis();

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