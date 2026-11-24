#include "ComunicacionesMQTT.h"

#include <ArduinoJson.h>
#include <sys/time.h>
#include <time.h>

ComunicacionesMQTT::ComunicacionesMQTT(const ConfigMQTT& cfg)
    : _cfg(cfg), _client(_espClient) {
  String prefijo = String(_cfg.prefijoTopicos);
  _topicoHorarios = prefijo + "/horarios";
  _topicoSyncHora = prefijo + "/sync_hora";
  _topicoComando  = prefijo + "/comando";
  _topicoEstado   = prefijo + "/estado";
  _topicoToma     = prefijo + "/toma";
}

void ComunicacionesMQTT::begin() {
  _preferences.begin("dispensador", true);
  _hora1 = _preferences.getString("t1", "08:00");
  _hora2 = _preferences.getString("t2", "14:00");
  _hora3 = _preferences.getString("t3", "20:00");
  _preferences.end();

  WiFi.begin(_cfg.wifiSsid, _cfg.wifiPass);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\n[WIFI] Conectado!");

  configTime(_cfg.gmtOffsetSec, 0, "pool.ntp.org", "time.nist.gov");
  _client.setServer(_cfg.mqttServer, _cfg.mqttPort);
  _client.setCallback([this](char* topic, byte* payload, unsigned int length) {
    this->procesarMensaje(topic, payload, length);
  });
}

void ComunicacionesMQTT::update() {
  if (!_client.connected()) {
    reconectarMQTT();
  }
  _client.loop();
}

void ComunicacionesMQTT::reconectarMQTT() {
  while (!_client.connected()) {
    String clientId = "ESP32S3-Sofia-" + String(random(0xffff), HEX);
    if (_client.connect(clientId.c_str())) {
      _client.subscribe(_topicoHorarios.c_str());
      _client.subscribe(_topicoSyncHora.c_str());
      _client.subscribe(_topicoComando.c_str());
    } else {
      delay(2000);
    }
  }
}

void ComunicacionesMQTT::procesarMensaje(char* topic, byte* payload, unsigned int length) {
  String msg = "";
  msg.reserve(length);
  for (unsigned int i = 0; i < length; i++) {
    msg += (char)payload[i];
  }
  String topicoStr = String(topic);
  Serial.println("[MQTT RX] " + topicoStr + " -> " + msg);

  if (topicoStr == _topicoHorarios) {
    JsonDocument doc;
    if (!deserializeJson(doc, msg)) {
      _hora1 = doc["t1"] | _hora1;
      _hora2 = doc["t2"] | _hora2;
      _hora3 = doc["t3"] | _hora3;
      _preferences.begin("dispensador", false);
      _preferences.putString("t1", _hora1);
      _preferences.putString("t2", _hora2);
      _preferences.putString("t3", _hora3);
      _preferences.end();
      Serial.printf("[FLASH] Guardados -> %s | %s | %s\n",
                    _hora1.c_str(), _hora2.c_str(), _hora3.c_str());
      if (_cbHorariosGuardados) _cbHorariosGuardados();
    }
  } else if (topicoStr == _topicoSyncHora) {
    JsonDocument doc;
    if (!deserializeJson(doc, msg)) {
      long epoch = doc["epoch"] | 0;
      if (epoch > 1700000000) {
        struct timeval tv = { .tv_sec = epoch, .tv_usec = 0 };
        settimeofday(&tv, NULL);
        setenv("TZ", _cfg.zonaHoraria, 1);
        tzset();
        Serial.println("[RTC] Hora calibrada: " + obtenerHoraActual());
      }
    }
  } else if (topicoStr == _topicoComando) {
    JsonDocument doc;
    if (!deserializeJson(doc, msg)) {
      String accion = doc["accion"] | "";
      if (accion == "APAGAR_ALARMA") {
        if (_cbApagarAlarma) _cbApagarAlarma();
      } else if (accion == "APLAZAR") {
        int mins = doc["minutos"] | 5;
        if (mins < 1) mins = 5;
        if (_cbAplazar) _cbAplazar(mins);
      } else if (accion == "HOMING") {
        if (_cbHoming) _cbHoming();
      }
    }
  }
}

void ComunicacionesMQTT::onApagarAlarma(std::function<void()> cb) { _cbApagarAlarma = cb; }
void ComunicacionesMQTT::onAplazar(std::function<void(int)> cb) { _cbAplazar = cb; }
void ComunicacionesMQTT::onHoming(std::function<void()> cb) { _cbHoming = cb; }
void ComunicacionesMQTT::onHorariosGuardados(std::function<void()> cb) { _cbHorariosGuardados = cb; }

String ComunicacionesMQTT::obtenerHoraActual(bool soloMinutos) const {
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo, 20)) return "SIN_HORA";
  char buffer[10];
  strftime(buffer, sizeof(buffer), soloMinutos ? "%H:%M" : "%H:%M:%S", &timeinfo);
  return String(buffer);
}

String ComunicacionesMQTT::calcularHoraFutura(int minutosExtra) const {
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo, 20)) return "";
  time_t ahora = mktime(&timeinfo);
  ahora += (minutosExtra * 60);
  struct tm* futura = localtime(&ahora);
  char buffer[10];
  strftime(buffer, sizeof(buffer), "%H:%M", futura);
  return String(buffer);
}

bool ComunicacionesMQTT::coincideHorarioProgramado(const String& horaHHMM) const {
  return (horaHHMM == _hora1 || horaHHMM == _hora2 || horaHHMM == _hora3);
}

void ComunicacionesMQTT::publicarEstado(const EstadoTelemetria& estado) {
  String jsonEstado = "{\"hora\":\"" + obtenerHoraActual() +
                      "\",\"estado\":\"" + estado.estadoTxt +
                      "\",\"alerta\":" + (estado.alerta ? "true" : "false") +
                      ",\"compartimiento\":" + String(estado.compartimiento) +
                      ",\"totalCompartimientos\":" + String(estado.totalCompartimientos) +
                      ",\"homing\":" + (estado.homing ? "true" : "false") + "}";
  _client.publish(_topicoEstado.c_str(), jsonEstado.c_str());
}

void ComunicacionesMQTT::publicarToma(const String& origen) {
  String jsonToma = "{\"hora\":\"" + obtenerHoraActual() + "\",\"origen\":\"" + origen + "\"}";
  _client.publish(_topicoToma.c_str(), jsonToma.c_str());
  Serial.println("[ALERTA APAGADA] " + jsonToma);
}

String ComunicacionesMQTT::getHora1() const { return _hora1; }
String ComunicacionesMQTT::getHora2() const { return _hora2; }
String ComunicacionesMQTT::getHora3() const { return _hora3; }
