#ifndef ALERTAS_DISPENSADOR_H
#define ALERTAS_DISPENSADOR_H

#include <Arduino.h>

struct ConfigAlertas {
  int pinLed;
  int pinBuzzer;
  int pinBoton;
  int buzzerFreqHz = 2700;
  unsigned long intervaloTonoMs = 400;
  // Restricción del buzzer: 2 min ON -> 1 min OFF -> 2 min ON (máximo 5 min)
  unsigned long fase1Ms = 2UL * 60UL * 1000UL;
  unsigned long pausaMs = 1UL * 60UL * 1000UL;
  unsigned long fase2Ms = 2UL * 60UL * 1000UL;
  unsigned long debounceMs = 50;
};

class AlertasDispensador {
public:
  explicit AlertasDispensador(const ConfigAlertas& cfg);

  void begin();
  void activar();
  void desactivar();

  // Actualiza ciclo del buzzer y pulsador físico.
  // Retorna true una sola vez si se desactivó mediante el botón físico.
  bool update(bool permitirBotonEnEspera = false);

  bool estaActiva() const;
  bool estaBuzzerEnPausa() const;
  bool estaBuzzerFinalizado() const;

private:
  ConfigAlertas _cfg;
  unsigned long _duracionTotalMs = 0;

  bool _alertaActiva = false;
  bool _buzzerFinalizado = false;
  bool _estadoTonoBuzzer = false;

  unsigned long _inicioAlertaMs = 0;
  unsigned long _timerBuzzer = 0;

  int _ultimaLecturaBoton = HIGH;
  int _estadoEstableBoton = HIGH;
  unsigned long _timerDebounce = 0;

  void silenciarBuzzer();
};

#endif
