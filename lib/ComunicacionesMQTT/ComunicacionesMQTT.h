#ifndef COMUNICACIONES_MQTT_H
#define COMUNICACIONES_MQTT_H

#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <Preferences.h>
#include <functional>

struct ConfigMQTT {
  const char* wifiSsid;
  const char* wifiPass;
  const char* mqttServer;
  int mqttPort = 1883;
  const char* prefijoTopicos = "sofia_unal_2026/dispensador";
  const char* zonaHoraria = "COT5";
  long gmtOffsetSec = -18000;
};

struct EstadoTelemetria {
  String estadoTxt;
  bool alerta;
  int compartimiento;
  int totalCompartimientos;
  bool homing;
};

class ComunicacionesMQTT {
public:
  explicit ComunicacionesMQTT(const ConfigMQTT& cfg);

  void begin();
  void update();

  void onApagarAlarma(std::function<void()> cb);
  void onAplazar(std::function<void(int)> cb);
  void onHoming(std::function<void()> cb);
  void onHorariosGuardados(std::function<void()> cb);

  String obtenerHoraActual(bool soloMinutos = false) const;
  String calcularHoraFutura(int minutosExtra) const;
  bool coincideHorarioProgramado(const String& horaHHMM) const;

  void publicarEstado(const EstadoTelemetria& estado);
  void publicarToma(const String& origen);

  String getHora1() const;
  String getHora2() const;
  String getHora3() const;

private:
  ConfigMQTT _cfg;
  WiFiClient _espClient;
  PubSubClient _client;
  Preferences _preferences;

  String _topicoHorarios;
  String _topicoSyncHora;
  String _topicoComando;
  String _topicoEstado;
  String _topicoToma;

  String _hora1 = "08:00";
  String _hora2 = "14:00";
  String _hora3 = "20:00";

  std::function<void()> _cbApagarAlarma;
  std::function<void(int)> _cbAplazar;
  std::function<void()> _cbHoming;
  std::function<void()> _cbHorariosGuardados;

  void reconectarMQTT();
  void procesarMensaje(char* topic, byte* payload, unsigned int length);
};

#endif
