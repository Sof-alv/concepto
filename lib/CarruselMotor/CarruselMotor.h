#ifndef CARRUSEL_MOTOR_H
#define CARRUSEL_MOTOR_H

#include <Arduino.h>

enum class ModoPaso : uint8_t {
  MEDIO_PASO_4096,
  PASO_COMPLETO_2048
};

struct ConfigCarrusel {
  int pinIn1;
  int pinIn2;
  int pinIn3;
  int pinIn4;
  int pinHall;
  int hallEstadoActivo = LOW;
  int numCompartimientos = 21;
  ModoPaso modoPaso = ModoPaso::MEDIO_PASO_4096;
  int pasosOffsetHome = 0;
};

class CarruselMotor {
public:
  explicit CarruselMotor(const ConfigCarrusel& cfg);

  void begin();
  void update();

  void iniciarHoming();
  bool avanzarCompartimiento();
  void apagarBobinas();
  void setModoPaso(ModoPaso modo);

  bool imanDetectado() const;
  bool estaEnHoming() const;
  bool estaHomingCompletado() const;
  bool tieneErrorHoming() const;
  bool estaEnMovimiento() const;
  int getCompartimientoActual() const;
  int getNumCompartimientos() const;

private:
  ConfigCarrusel _cfg;

  int _pasosPorVuelta = 4096;
  int _longitudSecuencia = 8;
  unsigned long _intervaloPasoUs = 1500;
  int _maxPasosHoming = 4505;

  unsigned long _timerMotor = 0;
  int _pasosPendientes = 0;
  int _indiceSecuencia = 0;
  int _acumuladorResiduo = 0;
  int _compartimientoActual = 0;
  bool _enHoming = false;
  bool _homingCompletado = false;
  bool _errorHoming = false;
  int _pasosHomingEjecutados = 0;

  void actualizarParametrosModo();
  void darUnPaso();
  int calcularPasosSiguienteCompartimiento();
};

#endif
