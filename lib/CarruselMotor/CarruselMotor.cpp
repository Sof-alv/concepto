#include "CarruselMotor.h"

namespace {
  const int SECUENCIA_MEDIO_PASO[8][4] = {
    {1, 0, 0, 0}, {1, 1, 0, 0}, {0, 1, 0, 0}, {0, 1, 1, 0},
    {0, 0, 1, 0}, {0, 0, 1, 1}, {0, 0, 0, 1}, {1, 0, 0, 1}
  };

  const int SECUENCIA_PASO_COMPLETO[4][4] = {
    {1, 1, 0, 0}, {0, 1, 1, 0}, {0, 0, 1, 1}, {1, 0, 0, 1}
  };
}

CarruselMotor::CarruselMotor(const ConfigCarrusel& cfg) : _cfg(cfg) {
  actualizarParametrosModo();
}

void CarruselMotor::begin() {
  pinMode(_cfg.pinIn1, OUTPUT);
  pinMode(_cfg.pinIn2, OUTPUT);
  pinMode(_cfg.pinIn3, OUTPUT);
  pinMode(_cfg.pinIn4, OUTPUT);
  pinMode(_cfg.pinHall, _cfg.hallEstadoActivo == LOW ? INPUT_PULLUP : INPUT);
  apagarBobinas();
}

void CarruselMotor::setModoPaso(ModoPaso modo) {
  _cfg.modoPaso = modo;
  _indiceSecuencia = 0;
  _acumuladorResiduo = 0;
  actualizarParametrosModo();
}

void CarruselMotor::actualizarParametrosModo() {
  if (_cfg.modoPaso == ModoPaso::MEDIO_PASO_4096) {
    _pasosPorVuelta = 4096;
    _longitudSecuencia = 8;
    _intervaloPasoUs = 1500;
  } else {
    _pasosPorVuelta = 2048;
    _longitudSecuencia = 4;
    _intervaloPasoUs = 3000;
  }
  _maxPasosHoming = _pasosPorVuelta + (_pasosPorVuelta / 10);
}

void CarruselMotor::apagarBobinas() {
  digitalWrite(_cfg.pinIn1, LOW);
  digitalWrite(_cfg.pinIn2, LOW);
  digitalWrite(_cfg.pinIn3, LOW);
  digitalWrite(_cfg.pinIn4, LOW);
}

bool CarruselMotor::imanDetectado() const {
  return digitalRead(_cfg.pinHall) == _cfg.hallEstadoActivo;
}

void CarruselMotor::darUnPaso() {
  const int* paso = (_cfg.modoPaso == ModoPaso::MEDIO_PASO_4096)
                      ? SECUENCIA_MEDIO_PASO[_indiceSecuencia]
                      : SECUENCIA_PASO_COMPLETO[_indiceSecuencia];

  digitalWrite(_cfg.pinIn1, paso[0]);
  digitalWrite(_cfg.pinIn2, paso[1]);
  digitalWrite(_cfg.pinIn3, paso[2]);
  digitalWrite(_cfg.pinIn4, paso[3]);
  _indiceSecuencia = (_indiceSecuencia + 1) % _longitudSecuencia;
}

int CarruselMotor::calcularPasosSiguienteCompartimiento() {
  int pasos = _pasosPorVuelta / _cfg.numCompartimientos;
  _acumuladorResiduo += _pasosPorVuelta % _cfg.numCompartimientos;
  if (_acumuladorResiduo >= _cfg.numCompartimientos) {
    pasos++;
    _acumuladorResiduo -= _cfg.numCompartimientos;
  }
  return pasos;
}

void CarruselMotor::iniciarHoming() {
  _pasosPendientes = 0;
  _pasosHomingEjecutados = 0;
  _acumuladorResiduo = 0;
  _errorHoming = false;

  if (imanDetectado()) {
    _enHoming = false;
    _homingCompletado = true;
    _compartimientoActual = 1;
    if (_cfg.pasosOffsetHome > 0) {
      _pasosPendientes = _cfg.pasosOffsetHome;
    } else {
      apagarBobinas();
    }
    Serial.printf("[HOMING] Imán detectado en el punto inicial. Compartimiento: 1/%d\n",
                  _cfg.numCompartimientos);
  } else {
    _enHoming = true;
    _homingCompletado = false;
    _compartimientoActual = 0;
    _timerMotor = micros();
    Serial.println("[HOMING] Iniciando búsqueda de punto inicial con sensor Hall...");
  }
}

bool CarruselMotor::avanzarCompartimiento() {
  if (_enHoming) {
    Serial.println("[MOTOR] Homing en curso; no se puede avanzar todavía.");
    return false;
  }

  int pasos = calcularPasosSiguienteCompartimiento();
  _pasosPendientes += pasos;
  if (_homingCompletado) {
    _compartimientoActual = (_compartimientoActual % _cfg.numCompartimientos) + 1;
    Serial.printf("[MOTOR] Avanzando %d pasos -> Compartimiento %d/%d.\n",
                  pasos, _compartimientoActual, _cfg.numCompartimientos);
  } else {
    Serial.printf("[MOTOR] Avanzando %d pasos (sin referencia de homing).\n", pasos);
  }
  return true;
}

void CarruselMotor::update() {
  if (_enHoming) {
    if (imanDetectado()) {
      _enHoming = false;
      _homingCompletado = true;
      _compartimientoActual = 1;
      _acumuladorResiduo = 0;
      if (_cfg.pasosOffsetHome > 0) {
        _pasosPendientes = _cfg.pasosOffsetHome;
      } else {
        apagarBobinas();
      }
      Serial.printf("[HOMING] ¡Punto inicial encontrado tras %d pasos! Compartimiento: 1/%d\n",
                    _pasosHomingEjecutados, _cfg.numCompartimientos);
    } else if (micros() - _timerMotor >= _intervaloPasoUs) {
      _timerMotor = micros();
      darUnPaso();
      _pasosHomingEjecutados++;
      if (_pasosHomingEjecutados >= _maxPasosHoming) {
        _enHoming = false;
        _homingCompletado = false;
        _errorHoming = true;
        apagarBobinas();
        Serial.println("[HOMING ERROR] No se detectó el imán tras 1 vuelta completa.");
      }
    }
  } else if (_pasosPendientes > 0 && (micros() - _timerMotor >= _intervaloPasoUs)) {
    _timerMotor = micros();
    darUnPaso();
    _pasosPendientes--;
    if (_pasosPendientes == 0) {
      apagarBobinas();
    }
  }
}

bool CarruselMotor::estaEnHoming() const { return _enHoming; }
bool CarruselMotor::estaHomingCompletado() const { return _homingCompletado; }
bool CarruselMotor::tieneErrorHoming() const { return _errorHoming; }
bool CarruselMotor::estaEnMovimiento() const { return _enHoming || _pasosPendientes > 0; }
int CarruselMotor::getCompartimientoActual() const { return _compartimientoActual; }
int CarruselMotor::getNumCompartimientos() const { return _cfg.numCompartimientos; }
