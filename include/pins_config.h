#ifndef PINS_CONFIG_H
#define PINS_CONFIG_H

// =========================================================
// MAPA DE PINES POR MICROCONTROLADOR (seleccionado desde platformio.ini)
// =========================================================

#if defined(BOARD_ESP32_C3) || defined(CONFIG_IDF_TARGET_ESP32C3)
  #define PLACA_NOMBRE "ESP32-C3"

  // Periféricos (según esquemático PCB ESP32-C3)
  constexpr int PIN_LED    = 0;  // IO0  -> LED
  constexpr int PIN_BOTON  = 1;  // IO1  -> BUTTON
  constexpr int PIN_BUZZER = 3;  // IO3  -> BUZZER
  constexpr int PIN_HALL   = 10; // IO10 -> HALL

  // Motor paso a paso 28BYJ-48 (orden estándar de bobinas: BLUE, PINK, YELLOW, ORANGE)
  // Si gira en sentido contrario al deseado, invierte el orden a 7, 6, 5, 4.
  constexpr int PIN_IN1 = 4; // IO4 -> GPIO4 -> BLUE
  constexpr int PIN_IN2 = 5; // IO5 -> GPIO3 -> PINK
  constexpr int PIN_IN3 = 6; // IO6 -> GPIO2 -> YELLOW
  constexpr int PIN_IN4 = 7; // IO7 -> GPIO1 -> ORANGE

#elif defined(BOARD_ESP32_S3) || defined(CONFIG_IDF_TARGET_ESP32S3)
  #define PLACA_NOMBRE "ESP32-S3"

  // Periféricos (prueba de concepto en protoboard ESP32-S3)
  constexpr int PIN_BOTON  = 19; // Pulsador físico
  constexpr int PIN_LED    = 21; // LED indicador
  constexpr int PIN_BUZZER = 4;  // Buzzer pasivo (PWM LEDC)
  constexpr int PIN_HALL   = 16; // Sensor de efecto Hall para homing

  // Motor paso a paso 28BYJ-48 (ULN2003)
  constexpr int PIN_IN1 = 5;
  constexpr int PIN_IN2 = 6;
  constexpr int PIN_IN3 = 7;
  constexpr int PIN_IN4 = 15;

#else
  #error "Placa no soportada: selecciona el entorno esp32-s3-devkitc-1 o esp32-c3-devkitm-1 en platformio.ini"
#endif

#endif
