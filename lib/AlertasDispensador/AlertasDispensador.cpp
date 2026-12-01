#include "AlertasDispensador.h"

AlertasDispensador::AlertasDispensador(const ConfigAlertas& cfg)
    : _cfg(cfg), _duracionTotalMs(cfg.fase1Ms + cfg.pausaMs + cfg.fase2Ms) {}

void AlertasDispensador::begin() {
  pinMode(_cfg.pinBoton, INPUT_PULLUP);
  pinMode(_cfg.pinLed, OUTPUT);
  digitalWrite(_cfg.pinLed, LOW);

  // 10 bits para coincidir directamente con la resolución interna de ledcWriteTone() (duty 50% = 512/1024)
  ledcAttach(_cfg.pinBuzzer, _cfg.buzzerFreqHz, 10);
  ledcWriteTone(_cfg.pinBuzzer, 0);
}

void AlertasDispensador::silenciarBuzzer() {
  if (_estadoTonoBuzzer) {
    _estadoTonoBuzzer = false;
    ledcWriteTone(_cfg.pinBuzzer, 0);
  }
}

void AlertasDispensador::activar() {
  _alertaActiva = true;
  _buzzerFinalizado = false;
  _inicioAlertaMs = millis();
  _timerBuzzer = _inicioAlertaMs;
  _estadoTonoBuzzer = true;
  digitalWrite(_cfg.pinLed, HIGH);
  ledcWriteTone(_cfg.pinBuzzer, _cfg.buzzerFreqHz);
}

void AlertasDispensador::desactivar() {
  _alertaActiva = false;
  _buzzerFinalizado = false;
  _estadoTonoBuzzer = false;
  digitalWrite(_cfg.pinLed, LOW);
  ledcWriteTone(_cfg.pinBuzzer, 0);
}

bool AlertasDispensador::update(bool permitirBotonEnEspera) {
  // 1. Control del ciclo del buzzer (2 min ON -> 1 min OFF -> 2 min ON -> apagado; LED sigue ON)
  if (_alertaActiva && !_buzzerFinalizado) {
    unsigned long transcurrido = millis() - _inicioAlertaMs;

    if (transcurrido >= _duracionTotalMs) {
      _buzzerFinalizado = true;
      silenciarBuzzer();
      Serial.println("[BUZZER] Tiempo máximo (5 min) alcanzado. Buzzer apagado, LED continúa encendido.");
    } else if (estaBuzzerEnPausa()) {
      silenciarBuzzer();
    } else if (millis() - _timerBuzzer >= _cfg.intervaloTonoMs) {
      _timerBuzzer = millis();
      _estadoTonoBuzzer = !_estadoTonoBuzzer;
      ledcWriteTone(_cfg.pinBuzzer, _estadoTonoBuzzer ? _cfg.buzzerFreqHz : 0);
    }
  }

  // 2. Lectura del pulsador físico con antirebote y detección de flanco de bajada
  bool desactivadoPorBoton = false;
  int lectura = digitalRead(_cfg.pinBoton);
  if (lectura != _ultimaLecturaBoton) {
    _timerDebounce = millis();
    _ultimaLecturaBoton = lectura;
  }

  if ((millis() - _timerDebounce) > _cfg.debounceMs) {
    if (lectura != _estadoEstableBoton) {
      _estadoEstableBoton = lectura;
      if (_estadoEstableBoton == LOW && (_alertaActiva || permitirBotonEnEspera)) {
        desactivar();
        desactivadoPorBoton = true;
      }
    }
  }

  return desactivadoPorBoton;
}

bool AlertasDispensador::estaActiva() const {
  return _alertaActiva;
}

bool AlertasDispensador::estaBuzzerEnPausa() const {
  if (!_alertaActiva || _buzzerFinalizado) return false;
  unsigned long transcurrido = millis() - _inicioAlertaMs;
  return (transcurrido >= _cfg.fase1Ms) &&
         (transcurrido < (_cfg.fase1Ms + _cfg.pausaMs));
}

bool AlertasDispensador::estaBuzzerFinalizado() const {
  return _alertaActiva && _buzzerFinalizado;
}
