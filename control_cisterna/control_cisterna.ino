// Control de bomba de cisterna con sensor de presion MPS20N0040D + HX710B

#include <Arduino.h>   // necesario para que VS Code reconozca las funciones de Arduino
#include <EEPROM.h>    // memoria donde se guardan los niveles ALTO y BAJO

//////////////////////////////////////////////////////////////////////////////
//                                                                          //
//  #####  AJUSTES DEL USUARIO: ESTO ES LO QUE PUEDES MODIFICAR  #####      //
//                                                                          //
//  Cambia solo el valor que va detras del signo =, guarda y vuelve a       //
//  subir el programa al Nano.                                              //
//                                                                          //
//  Los niveles ALTO y BAJO NO estan aqui: se guardan con los pulsadores    //
//  (explicado mas abajo, despues de los ajustes).                          //
//                                                                          //
//////////////////////////////////////////////////////////////////////////////

// ---- 1. TIEMPOS DE PROTECCION DE LA BOMBA ----

// Minutos maximos que la bomba puede estar en marcha seguida. Si los supera
// (atasco, tuberia obstruida, sensor mal...) se para. Ponlo un poco por encima
// de lo que tarda en un ciclo normal.
// Este es el valor de partida: despues se puede subir y bajar con los pulsadores
// (ver apartado 3). Si cambias este numero y vuelves a subir el programa, manda
// el numero nuevo y se olvida lo ajustado con los pulsadores.
const unsigned long MINUTOS_MAX_MARCHA = 2;

// Minutos que espera, tras pararse por ese fallo, antes de volver a intentarlo.
const unsigned long MINUTOS_PAUSA_TRAS_FALLO = 10;

// ---- 2. RELE ----

// Con que senal se activa el rele:
//   true  = con LOW (lo normal en los modulos chinos)
//   false = con HIGH
// Si el rele hace justo lo contrario de lo que debe, cambia este valor.
const bool RELE_ACTIVO_EN_BAJO = true;

// ---- 3. PULSADORES ----

// Segundos que hay que mantener apretado un pulsador para guardar un nivel.
const unsigned long SEGUNDOS_PULSACION = 2;

// Ajuste del tiempo maximo de marcha con los pulsadores:
//   manteniendo BAJO, cada toque de ALTO SUBE el tiempo
//   manteniendo ALTO, cada toque de BAJO BAJA el tiempo
// Segundos que hay que mantener el primero antes de empezar a dar toques.
// Tiene que ser mayor que SEGUNDOS_PULSACION: si se suelta antes de este tiempo
// se guarda el nivel, y a partir de este tiempo ya no.
const unsigned long SEGUNDOS_AJUSTE_TIEMPO = 10;

// Segundos que sube o baja el tiempo con cada toque.
const unsigned int SEGUNDOS_POR_TOQUE = 30;

// Limites: con los pulsadores no se puede bajar ni subir mas de esto.
const unsigned int SEGUNDOS_MINIMO_MARCHA = 30;
const unsigned int MINUTOS_LIMITE_MARCHA  = 10;

// ---- 4. LECTURA DEL SENSOR ----

// Velocidad del sensor:
//   true  = rapida: 40 lecturas por segundo (responde antes, algo mas de ruido)
//   false = lenta:  10 lecturas por segundo (mas estable)
const bool SENSOR_RAPIDO = true;

// Numero de lecturas que se promedian antes de decidir. Mas lecturas = mas
// estable frente al oleaje, pero responde mas despacio. Recomendado: de 3 a 30.
// Con 5 tarda unos 0,13 s en modo rapido y 0,5 s en modo lento.
const byte NUM_MUESTRAS = 5;

// ---- 5. MENSAJES EN EL TERMINAL (Monitor Serie) ----

// Lecturas continuas en el terminal:
//   true  = muestra el valor del sensor, los niveles ALTO y BAJO guardados en
//           memoria y el estado del motor
//   false = no las muestra (los avisos de error y de nivel guardado salen siempre)
const bool MOSTRAR_SENSOR = false;

// ---- 6. PINES DEL ARDUINO NANO ----
// Cambialos solo si conectas los cables en otros pines.

const byte PIN_DOUT       = 2;   // Lee los datos del sensor (OUT del modulo HX710B)
const byte PIN_SCK        = 3;   // Manda el reloj al sensor (SCK del modulo HX710B)
const byte PIN_MODO       = 4;   // Puente de modo (a GND): elige si arranca con ALTO o con BAJO
const byte PIN_BOTON_ALTO = 5;   // Pulsador para guardar el nivel ALTO (a GND)
const byte PIN_BOTON_BAJO = 6;   // Pulsador para guardar el nivel BAJO (a GND)
const byte PIN_RELE       = 7;   // Enciende y apaga la bomba (IN del modulo rele)
const byte PIN_LED        = 13;  // LED de aviso (LED "L" de la placa)

//////////////////////////////////////////////////////////////////////////////
//                                                                          //
//  #####  FIN DE LOS AJUSTES: DE AQUI HACIA ABAJO NO TOQUES NADA  #####    //
//                                                                          //
//////////////////////////////////////////////////////////////////////////////

/*
  Control de bomba de cisterna con sensor de presion MPS20N0040D + HX710B

  SENSOR: el chip del modulo es el HX710B (HX710 version B).
    En la serigrafia la "B" final parece un "8" y se lee "7108": es el mismo chip.
    No es el HX710A (que mide temperatura en lugar de tension); para leer la
    presion los dos funcionan igual, pero este programa esta hecho para el HX710B.
  Placa: Arduino Nano 3 clonico con chip ATmega168 (entorno PlatformIO: nano).
         Tambien vale para Nano/UNO con ATmega328P con los mismos pines.

  CONEXIONES
    Modulo sensor:  VCC -> 5V   GND -> GND   OUT -> D2   SCK -> D3
    Modulo rele:    VCC -> 5V   GND -> GND   IN  -> D7
    Puente de modo: entre D4 y GND (ver abajo)
    Pulsador ALTO:  entre D5 y GND
    Pulsador BAJO:  entre D6 y GND
    LED alarma:     LED interno D13 (parpadea si hay fallo)

  PUENTE DE MODO (D4)
    SIN puente  -> la bomba ARRANCA con nivel BAJO y PARA con nivel ALTO
    CON puente  -> la bomba ARRANCA con nivel ALTO y PARA con nivel BAJO
                   (D4 unido a GND)
    Se puede cambiar con el Arduino encendido: al cambiarlo, la bomba se para
    y vuelve a decidir segun el nuevo modo.

  COMO DECIRLE LOS NIVELES (sin tocar el programa ni usar ordenador)
    1. Llena la cisterna hasta el nivel ALTO que quieres.
       Manten pulsado el boton ALTO 2 segundos (ajustable en SEGUNDOS_PULSACION) -> el LED parpadea 3 veces: guardado.
    2. Vacia la cisterna hasta el nivel BAJO que quieres.
       Manten pulsado el boton BAJO 2 segundos -> el LED parpadea 3 veces: guardado.
    Suelta el boton al ver el destello del LED (a los 2 segundos). Si llegas a
    los 10 segundos no se guarda el nivel: se pasa a ajustar el tiempo de marcha.
    Los valores quedan en la memoria EEPROM: no se pierden al quitar la luz.
    Para cambiarlos, repite el paso con el boton que quieras.
    Mientras falte alguno de los dos niveles, la bomba NO funciona y el LED
    hace un parpadeo lento.

  COMO CAMBIAR EL TIEMPO MAXIMO DE MARCHA CON LOS PULSADORES
    SUBIR: manten BAJO 10 segundos (el LED se queda encendido) y, sin soltarlo,
           toca ALTO: cada toque suma 30 segundos.
    BAJAR: manten ALTO 10 segundos (el LED se queda encendido) y, sin soltarlo,
           toca BAJO: cada toque resta 30 segundos.
    El LED se apaga un momento con cada toque que cuenta; si no se apaga, se ha
    llegado al limite. Al soltar se guarda en la EEPROM y el LED da un parpadeo
    largo por cada 30 segundos (4 parpadeos = 2 minutos).
    Si sueltas sin tocar el otro boton, solo te muestra el tiempo actual.
    La bomba se para durante el ajuste y los niveles guardados no cambian.

  NIVELES DESDE EL ORDENADOR
    Con ordenador tambien se puede: en el Monitor Serie (9600 baudios) envia
    la letra A para guardar el nivel actual como ALTO, o B para BAJO.

    Da igual que los valores del sensor suban o bajen con el agua: el
    programa compara los dos numeros y sabe en que sentido van.
*/

// ---------------- VALORES INTERNOS ----------------
const unsigned int SEGUNDOS_MARCHA_INICIAL = MINUTOS_MAX_MARCHA * 60UL;
const unsigned int SEGUNDOS_LIMITE_MARCHA  = MINUTOS_LIMITE_MARCHA * 60U;
const unsigned long PAUSA_TRAS_FALLO  = MINUTOS_PAUSA_TRAS_FALLO * 60UL * 1000UL;
const unsigned long TIEMPO_PULSACION  = SEGUNDOS_PULSACION * 1000UL;
const unsigned long TIEMPO_AJUSTE     = SEGUNDOS_AJUSTE_TIEMPO * 1000UL;
const unsigned long ANTIRREBOTE       = 40;   // ms
static_assert(SEGUNDOS_AJUSTE_TIEMPO > SEGUNDOS_PULSACION,
              "SEGUNDOS_AJUSTE_TIEMPO tiene que ser mayor que SEGUNDOS_PULSACION");
const byte PULSOS_EXTRA = SENSOR_RAPIDO ? 3 : 1;   // ver leerHX710B()

// ---------------- NIVELES (se cargan de la EEPROM) ----------------
long NIVEL_ALTO = 0;
long NIVEL_BAJO = 0;
bool altoGuardado = false;
bool bajoGuardado = false;

// Posiciones en la EEPROM
const byte MARCA = 0xA5;           // indica que el dato es valido
const int EE_MARCA_ALTO = 0, EE_ALTO = 1;
const int EE_MARCA_BAJO = 5, EE_BAJO = 6;
const int EE_MARCA_TIEMPO = 10, EE_TIEMPO = 11, EE_TIEMPO_INICIAL = 13;

// ---------------- ESTADO ----------------
unsigned int segundosMaxMarcha = SEGUNDOS_MARCHA_INICIAL;   // ajustable con los pulsadores
bool motorEncendido = false;
bool enFallo = false;
bool modoAnterior = false;
unsigned long inicioMarcha = 0;
unsigned long inicioFallo = 0;

// Lee un valor del HX710B (24 bits). Devuelve false si el sensor no responde.
bool leerHX710B(long &valor) {
  unsigned long t0 = millis();
  while (digitalRead(PIN_DOUT) == HIGH) {     // espera a que haya dato listo
    if (millis() - t0 > 500) return false;
  }
  long v = 0;
  noInterrupts();
  for (byte i = 0; i < 24; i++) {
    digitalWrite(PIN_SCK, HIGH);
    delayMicroseconds(1);
    v = (v << 1) | digitalRead(PIN_DOUT);
    digitalWrite(PIN_SCK, LOW);
    delayMicroseconds(1);
  }
  // Pulsos extra: eligen como sera la siguiente lectura de presion
  //   1 pulso  (25 en total) = 10 Hz
  //   3 pulsos (27 en total) = 40 Hz
  for (byte i = 0; i < PULSOS_EXTRA; i++) {
    digitalWrite(PIN_SCK, HIGH);
    delayMicroseconds(1);
    digitalWrite(PIN_SCK, LOW);
    delayMicroseconds(1);
  }
  interrupts();

  if (v & 0x800000) v |= 0xFF000000;  // extender signo (complemento a 2)
  valor = v;
  return true;
}

// Promedio de varias lecturas. Devuelve false si alguna falla.
bool leerNivel(long &nivel) {
  long suma = 0;
  for (byte i = 0; i < NUM_MUESTRAS; i++) {
    long v;
    if (!leerHX710B(v)) return false;
    suma += v;
  }
  nivel = suma / NUM_MUESTRAS;
  return true;
}

void ponerMotor(bool encender) {
  if (encender && !motorEncendido) inicioMarcha = millis();
  motorEncendido = encender;
  bool salida = RELE_ACTIVO_EN_BAJO ? !encender : encender;
  digitalWrite(PIN_RELE, salida ? HIGH : LOW);
}

// ¿Esta el agua en el nivel alto / bajo?
// Funciona tanto si el valor sube como si baja con el nivel del agua.
bool nivelAlto(long n) {
  return (NIVEL_ALTO > NIVEL_BAJO) ? (n >= NIVEL_ALTO) : (n <= NIVEL_ALTO);
}
bool nivelBajo(long n) {
  return (NIVEL_ALTO > NIVEL_BAJO) ? (n <= NIVEL_BAJO) : (n >= NIVEL_BAJO);
}

// true = puente puesto = arranca con nivel ALTO (vaciar)
// false = sin puente   = arranca con nivel BAJO
bool modoVaciar() {
  return digitalRead(PIN_MODO) == LOW;
}

bool calibrado() {
  return altoGuardado && bajoGuardado && NIVEL_ALTO != NIVEL_BAJO;
}

void parpadear(byte veces) {
  for (byte i = 0; i < veces; i++) {
    digitalWrite(PIN_LED, HIGH); delay(150);
    digitalWrite(PIN_LED, LOW);  delay(150);
  }
}

void cargarNiveles() {
  if (EEPROM.read(EE_MARCA_ALTO) == MARCA) { EEPROM.get(EE_ALTO, NIVEL_ALTO); altoGuardado = true; }
  if (EEPROM.read(EE_MARCA_BAJO) == MARCA) { EEPROM.get(EE_BAJO, NIVEL_BAJO); bajoGuardado = true; }
}

void mostrarTiempoMarcha() {
  Serial.print(F("Tiempo maximo de marcha: "));
  Serial.print(segundosMaxMarcha);
  Serial.println(F(" segundos"));
}

// Usa el tiempo guardado con los pulsadores, salvo que despues se haya cambiado
// MINUTOS_MAX_MARCHA en el programa: entonces manda el del programa.
void cargarTiempoMarcha() {
  if (EEPROM.read(EE_MARCA_TIEMPO) != MARCA) return;
  unsigned int guardado, inicial;
  EEPROM.get(EE_TIEMPO, guardado);
  EEPROM.get(EE_TIEMPO_INICIAL, inicial);
  if (inicial == SEGUNDOS_MARCHA_INICIAL) segundosMaxMarcha = guardado;
}

void guardarTiempoMarcha() {
  EEPROM.put(EE_TIEMPO, segundosMaxMarcha);
  EEPROM.put(EE_TIEMPO_INICIAL, SEGUNDOS_MARCHA_INICIAL);
  EEPROM.update(EE_MARCA_TIEMPO, MARCA);
  Serial.println(F(">>> Tiempo guardado."));
}

// Sube o baja un paso. Devuelve false si se saldria de los limites.
bool cambiarTiempoMarcha(bool subir) {
  if (subir) {
    if (segundosMaxMarcha + SEGUNDOS_POR_TOQUE > SEGUNDOS_LIMITE_MARCHA) return false;
    segundosMaxMarcha += SEGUNDOS_POR_TOQUE;
  } else {
    if (segundosMaxMarcha < SEGUNDOS_MINIMO_MARCHA + SEGUNDOS_POR_TOQUE) return false;
    segundosMaxMarcha -= SEGUNDOS_POR_TOQUE;
  }
  mostrarTiempoMarcha();
  return true;
}

// Un parpadeo largo por cada SEGUNDOS_POR_TOQUE del tiempo maximo de marcha
void mostrarTiempoConLed() {
  delay(700);
  for (unsigned int s = SEGUNDOS_POR_TOQUE; s <= segundosMaxMarcha; s += SEGUNDOS_POR_TOQUE) {
    digitalWrite(PIN_LED, HIGH); delay(400);
    digitalWrite(PIN_LED, LOW);  delay(400);
  }
}

void guardarNivel(bool alto, long valor) {
  ponerMotor(false);   // por seguridad, se para mientras se ajusta
  if (alto) {
    NIVEL_ALTO = valor; altoGuardado = true;
    EEPROM.put(EE_ALTO, valor); EEPROM.write(EE_MARCA_ALTO, MARCA);
    Serial.print(F(">>> Nivel ALTO guardado: "));
  } else {
    NIVEL_BAJO = valor; bajoGuardado = true;
    EEPROM.put(EE_BAJO, valor); EEPROM.write(EE_MARCA_BAJO, MARCA);
    Serial.print(F(">>> Nivel BAJO guardado: "));
  }
  Serial.println(valor);
  if (altoGuardado && bajoGuardado && NIVEL_ALTO == NIVEL_BAJO) {
    Serial.println(F("AVISO: ALTO y BAJO son iguales. Guarda de nuevo con el agua a distinta altura."));
  }
  parpadear(3);
}

// Vigila un pulsador ("pin") y, mientras esta apretado, tambien el otro ("otro").
//   - Desde SEGUNDOS_PULSACION (destello del LED): si se suelta, devuelve true
//     (hay que guardar el nivel).
//   - Desde SEGUNDOS_AJUSTE_TIEMPO (LED fijo, motor parado): ya no se guarda
//     nivel. Cada toque del otro pulsador sube o baja el tiempo maximo de marcha.
// Si se ha tocado el otro pulsador tampoco se guarda nivel.
bool pulsacionLarga(byte pin, byte otro, bool subir) {
  if (digitalRead(pin) == HIGH) return false;
  const unsigned int tiempoInicial = segundosMaxMarcha;
  unsigned long t0 = millis();
  unsigned long ultimoApretado = t0;     // ultima vez que se vio apretado "pin"
  unsigned long ultimoCambioOtro = t0;
  bool otroApretado = false;
  bool otroUsado = false;
  bool ajustando = false;
  digitalWrite(PIN_LED, LOW);

  // Se da por soltado cuando lleva ANTIRREBOTE ms seguidos sin contacto
  while (millis() - ultimoApretado < ANTIRREBOTE) {
    if (digitalRead(pin) == LOW) ultimoApretado = millis();

    if (!ajustando && ultimoApretado - t0 >= TIEMPO_AJUSTE) {
      ajustando = true;
      ponerMotor(false);   // por seguridad, se para mientras se ajusta
      digitalWrite(PIN_LED, HIGH);
    }
    if (!ajustando) {      // destello corto: ya se puede soltar para guardar el nivel
      unsigned long t = ultimoApretado - t0;
      digitalWrite(PIN_LED, t >= TIEMPO_PULSACION && t < TIEMPO_PULSACION + 200);
    }

    bool lectura = (digitalRead(otro) == LOW);
    if (lectura != otroApretado && millis() - ultimoCambioOtro >= ANTIRREBOTE) {
      otroApretado = lectura;
      ultimoCambioOtro = millis();
      if (otroApretado) {
        otroUsado = true;
        // El LED se apaga durante el toque solo si el toque ha contado
        if (ajustando && cambiarTiempoMarcha(subir)) digitalWrite(PIN_LED, LOW);
      } else if (ajustando) {
        digitalWrite(PIN_LED, HIGH);
      }
    }
  }

  if (!otroUsado && !ajustando) return ultimoApretado - t0 >= TIEMPO_PULSACION;

  // Espera a que se suelte tambien el otro, para que no cuente como pulsacion suya
  unsigned long t1 = millis();
  while (millis() - t1 < ANTIRREBOTE) {
    if (digitalRead(otro) == LOW) t1 = millis();
  }
  if (ajustando) {
    digitalWrite(PIN_LED, LOW);
    if (segundosMaxMarcha != tiempoInicial) guardarTiempoMarcha();
    mostrarTiempoConLed();
  }
  return false;
}

void setup() {
  pinMode(PIN_DOUT, INPUT);
  pinMode(PIN_SCK, OUTPUT);
  digitalWrite(PIN_SCK, LOW);
  pinMode(PIN_RELE, OUTPUT);
  pinMode(PIN_LED, OUTPUT);
  pinMode(PIN_MODO, INPUT_PULLUP);
  pinMode(PIN_BOTON_ALTO, INPUT_PULLUP);
  pinMode(PIN_BOTON_BAJO, INPUT_PULLUP);
  modoAnterior = modoVaciar();
  ponerMotor(false);
  Serial.begin(9600);
  Serial.println(F("Control de cisterna iniciado"));
  cargarNiveles();
  cargarTiempoMarcha();
  mostrarTiempoMarcha();
  Serial.print(F("Nivel ALTO: "));
  if (altoGuardado) Serial.println(NIVEL_ALTO); else Serial.println(F("sin guardar"));
  Serial.print(F("Nivel BAJO: "));
  if (bajoGuardado) Serial.println(NIVEL_BAJO); else Serial.println(F("sin guardar"));
}

void loop() {
  bool vaciar = modoVaciar();
  if (vaciar != modoAnterior) {        // se ha cambiado el puente
    ponerMotor(false);
    modoAnterior = vaciar;
    Serial.println(F("Puente cambiado: motor parado, nuevo modo activo."));
  }

  long nivel;
  bool lecturaOk = leerNivel(nivel);

  if (!lecturaOk) {
    // Sensor desconectado o averiado: parar motor y avisar
    ponerMotor(false);
    digitalWrite(PIN_LED, !digitalRead(PIN_LED));
    Serial.println(F("ERROR: el sensor no responde. Revisa cables OUT/SCK."));
    delay(500);
    return;
  }

  // ¿Se quiere guardar el nivel actual?
  // (o, combinando los dos pulsadores, cambiar el tiempo maximo de marcha)
  if (pulsacionLarga(PIN_BOTON_ALTO, PIN_BOTON_BAJO, false)) guardarNivel(true, nivel);
  if (pulsacionLarga(PIN_BOTON_BAJO, PIN_BOTON_ALTO, true))  guardarNivel(false, nivel);
  while (Serial.available()) {
    char c = toupper(Serial.read());
    if (c == 'A') guardarNivel(true, nivel);
    if (c == 'B') guardarNivel(false, nivel);
  }

  if (!calibrado()) {
    ponerMotor(false);
    digitalWrite(PIN_LED, (millis() / 1000) % 2);  // parpadeo lento
  } else if (enFallo) {
    ponerMotor(false);
    digitalWrite(PIN_LED, (millis() / 250) % 2);  // parpadeo rapido
    if (millis() - inicioFallo >= PAUSA_TRAS_FALLO) {
      enFallo = false;
      Serial.println(F("Fin de pausa por fallo, se reintenta."));
    }
  } else {
    digitalWrite(PIN_LED, LOW);

    bool hayQueArrancar = vaciar ? nivelAlto(nivel) : nivelBajo(nivel);
    bool hayQueParar    = vaciar ? nivelBajo(nivel) : nivelAlto(nivel);

    if (!motorEncendido && hayQueArrancar) {
      ponerMotor(true);
    } else if (motorEncendido && hayQueParar) {
      ponerMotor(false);
    }

    if (motorEncendido && millis() - inicioMarcha >= segundosMaxMarcha * 1000UL) {
      ponerMotor(false);
      enFallo = true;
      inicioFallo = millis();
      Serial.println(F("FALLO: la bomba supero el tiempo maximo de marcha."));
    }
  }

  if (!MOSTRAR_SENSOR) return;   // lo que sigue es solo para el terminal

  Serial.print(vaciar ? F("[Modo: arranca ALTO] ") : F("[Modo: arranca BAJO] "));
  Serial.print(F("Sensor: "));
  Serial.print(nivel);
  Serial.print(F("   ALTO: "));
  if (altoGuardado) Serial.print(NIVEL_ALTO); else Serial.print(F("sin guardar"));
  Serial.print(F("   BAJO: "));
  if (bajoGuardado) Serial.print(NIVEL_BAJO); else Serial.print(F("sin guardar"));
  Serial.print(F("   Motor: "));
  Serial.print(motorEncendido ? F("EN MARCHA") : F("PARADO"));
  if (enFallo) Serial.print(F("   [EN PAUSA POR FALLO]"));
  if (!calibrado()) Serial.print(F("   [SIN CALIBRAR: guarda niveles ALTO y BAJO]"));
  Serial.println();
}
