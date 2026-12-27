# Control de bomba de cisterna con Arduino y sensor HX710B

**Sensor: HX710B** (módulo de presión MPS20N0040D + HX710B). **Placa:** Arduino Nano.

Controla el motor (220 V AC) de la bomba de un baño de sótano, que eleva el agua unos 2 m hasta la cloaca de la calle. La cisterna del inodoro está siempre llena: al tirar de ella el agua baja, la bomba arranca con el nivel BAJO y expulsa el agua hacia la calle; la cisterna se vuelve a llenar y, al llegar al nivel ALTO, la bomba se para. Sustituye al antiguo presostato de membrana de goma, que se deterioró y ya no tiene repuesto.

La bomba se enciende y se apaga entre dos niveles de agua (ALTO y BAJO), que se guardan con pulsadores, sin tocar el programa.

## Vídeo

Simulación del funcionamiento, explicada paso a paso (5 min 29 s): https://youtu.be/rz9ZY9sdAxM

[![Ver el vídeo en YouTube](https://i.ytimg.com/vi/rz9ZY9sdAxM/hqdefault.jpg)](https://youtu.be/rz9ZY9sdAxM)

## Material

- Arduino Nano 3 clónico con chip **ATmega168** (también vale uno con ATmega328P)
- Módulo sensor de presión **MPS20N0040D + HX710B** (0–40 kPa). Ver la nota sobre el chip HX710B más abajo.
- Módulo de relé de 5 V, mejor con optoacoplador (o relé + contactor, según el motor)
- 2 pulsadores normalmente abiertos
- 1 puente (jumper) o interruptor
- Opcional: LED de 5 mm + resistencia de 220 Ω, para ver la alarma desde fuera de la caja
- Tubo rígido de PVC (15–20 mm), manguerita fina y caja estanca IP65
- Fuente de 5 V (cargador USB) para el Arduino

### El chip del sensor es el HX710B

- El conversor del módulo es el **HX710B** (HX710, versión **B**).
- En la serigrafía del chip la **B** final parece un **8**, y se lee "7108". Es el mismo chip: **"7108" no existe**.
- No hay que confundirlo con el **HX710A**. Los dos leen la presión igual, pero el A mide temperatura como segundo canal y el B mide tensión. Este programa está hecho para el **HX710B**.

## Conexiones

![Esquema de conexiones](docs/esquema_conexiones.svg)

El esquema también está en PNG para imprimir: [docs/esquema_conexiones.png](docs/esquema_conexiones.png).

| Pin del Nano | Conexión |
|---|---|
| 5V / GND | VCC / GND del sensor y del relé |
| D2 | OUT del sensor |
| D3 | SCK del sensor |
| D4 | Puente de modo (a GND) |
| D5 | Pulsador ALTO (a GND) |
| D6 | Pulsador BAJO (a GND) |
| D7 | IN del relé |
| D13 | LED de aviso (el LED "L" de la placa, o uno externo) |

**Relé → motor:** COM a la fase (después del magnetotérmico), NO a un borne del motor y el neutro directo al otro borne. Usa siempre **NO**: si el Arduino falla, el motor se para.

## Montaje del sensor

El sensor mide presión de **aire** y **no puede mojarse**.

1. Mete un tubo rígido vertical en la cisterna, abierto por abajo y casi hasta el fondo.
2. Cierra el tubo arriba y conecta una manguerita hasta el sensor, colocado **fuera** de la cisterna y más alto que ella.
3. Al subir el agua se comprime el aire del tubo y el sensor lo mide.

Todo tiene que quedar **hermético**: si hay una fuga de aire, la lectura se desvía.

## Puente de modo (D4)

| Puente | La bomba arranca con | y para con |
|---|---|---|
| Sin puente | nivel BAJO | nivel ALTO |
| Con puente (D4 a GND) | nivel ALTO | nivel BAJO |

- **Sin puente (el caso de este proyecto):** cisterna de inodoro que siempre está llena. La bomba arranca cuando se vacía y se para cuando se ha vuelto a llenar.
- **Con puente:** depósito que se va llenando y que la bomba tiene que vaciar, por ejemplo un pozo de achique.

Comprueba cuál es tu caso antes de dejarlo funcionando.

## Guardar los niveles

1. Lleva el agua al nivel **alto** que quieres y mantén el **pulsador ALTO 2 segundos**. El LED parpadea 3 veces.
2. Lleva el agua al nivel **bajo** que quieres y mantén el **pulsador BAJO 2 segundos**. El LED parpadea 3 veces.

- A los 2 segundos el LED da un **destello**: suelta entonces y se guarda el nivel. Si sigues hasta los 10 segundos (LED encendido fijo), el nivel no se guarda y pasas a ajustar el tiempo máximo de marcha.
- Los niveles se guardan en la EEPROM y no se pierden al quitar la luz.
- Para cambiar un nivel, repite su paso.
- Con un portátil también se puede: en el Monitor Serie (9600 baudios) envía `A` para guardar el nivel actual como ALTO o `B` para BAJO.

## Cambiar el tiempo máximo de marcha con los pulsadores

Es el tiempo que la bomba puede funcionar seguida antes de pararse por avería. De fábrica son 2 minutos y se cambia de 30 en 30 segundos, sin ordenador:

| Para | Mantén apretado 10 segundos | Y, sin soltarlo, toca |
|---|---|---|
| **Subir** 30 s por toque | BAJO | ALTO |
| **Bajar** 30 s por toque | ALTO | BAJO |

1. Mantén el primer pulsador hasta que el **LED se quede encendido** (10 segundos). La bomba se para mientras ajustas.
2. Sin soltarlo, da los toques que quieras al otro. El LED se apaga un momento con cada toque que cuenta. Si no se apaga, has llegado al límite (mínimo 30 segundos, máximo 10 minutos).
3. Suelta los dos. El tiempo queda guardado y el LED da **un parpadeo largo por cada 30 segundos**: 4 parpadeos son 2 minutos, 5 son 2 minutos y medio.

- El tiempo no se pierde al quitar la luz.
- Los niveles ALTO y BAJO no cambian al hacer este ajuste.
- Para **consultar** el tiempo sin cambiarlo, mantén cualquiera de los dos 10 segundos, suéltalo sin tocar el otro y cuenta los parpadeos largos.
- Si cambias `MINUTOS_MAX_MARCHA` en el código y vuelves a subir el programa, manda ese valor nuevo.
- Con el sensor desconectado los pulsadores no responden.

## Qué indica el LED

| LED | Significado |
|---|---|
| Apagado | Funcionamiento normal |
| Destello corto con un pulsador apretado | Han pasado 2 segundos: suelta para guardar el nivel |
| 3 parpadeos rápidos | Nivel guardado |
| Encendido fijo con un pulsador apretado | Listo para cambiar el tiempo máximo de marcha con el otro pulsador |
| Parpadeos largos al soltar los pulsadores | Tiempo máximo de marcha: uno por cada 30 segundos |
| Parpadeo lento (1 s) | Falta guardar el nivel ALTO o el BAJO: la bomba no funciona |
| Parpadeo rápido continuo | Fallo: la bomba superó el tiempo máximo de marcha. Pausa de 10 min y reintento |
| Parpadeo irregular y la bomba parada | El sensor no responde: revisa los cables OUT y SCK |

## Protecciones del programa

- **Tiempo máximo de marcha** (2 min, ajustable con los pulsadores o en `MINUTOS_MAX_MARCHA`): si se supera, para la bomba y lo reintenta a los 10 minutos.
- **Sensor desconectado:** para el motor.
- **Niveles sin guardar:** la bomba no arranca.
- **Promedio de 5 lecturas:** evita que la bomba arranque y pare por oleaje del agua.

## Subir el programa

No hace falta instalar ninguna librería: el HX710B se lee directamente y `EEPROM.h` viene incluida.

Los Nano clónicos usan el chip USB **CH340**. Si Windows no muestra un puerto COM al conectar el Nano, instala el driver CH340 (CH341SER).

### Opción A: VS Code + PlatformIO (recomendada)

1. Abre la carpeta del proyecto en VS Code con la extensión PlatformIO instalada.
2. En la barra azul de abajo, pulsa **✓ (Build)** para compilar y **→ (Upload)** para subir.
3. Pulsa **🔌 (Serial Monitor)** para ver los mensajes a 9600 baudios. Para ver también las lecturas del sensor, pon antes `MOSTRAR_SENSOR` a `true`.

**La placa se detecta sola.** Al pulsar **→**, el script `scripts/detectar_placa.py` busca el Nano por USB, pregunta a su bootloader qué chip lleva y ajusta el chip, la velocidad y el puerto. No hay que elegir nada: conecta el Nano que quieras y pulsa **→**.

| Placa detectada | Velocidad |
|---|---|
| Nano con **ATmega168** (2 LEDs, la de este proyecto) | 19200 |
| Nano con **ATmega328P**, bootloader antiguo (clónico) | 57600 |
| Nano con **ATmega328P**, bootloader nuevo | 115200 |

En el terminal aparece una línea como `PLACA DETECTADA: Nano con ATmega168 en COM3 (bootloader a 19200 baudios)`.

Si sale un **AVISO** en lugar de esa línea:
- **"no hay ningún Nano conectado":** Windows no reconoce la placa. Reconéctala o cambia el cable.
- **"su bootloader no responde":** cierra el Monitor Serie (tiene el puerto ocupado) y vuelve a pulsar **→**.

El botón **✓** (solo compilar) compila para ATmega168 sin tocar la placa.

### Opción B: Arduino IDE

1. Abre `control_cisterna/control_cisterna.ino`.
2. Elige **Placa: Arduino Nano** y **Procesador: ATmega168**. Con un Nano de ATmega328P, elige **ATmega328P (Old Bootloader)**.
3. Elige el puerto COM del Nano y pulsa **Subir**.

## Ajustes en el código

Todo lo que se puede cambiar está agrupado al principio de `control_cisterna.ino`, entre dos recuadros de `/////`: **«ESTO ES LO QUE PUEDES MODIFICAR»** y **«DE AQUI HACIA ABAJO NO TOQUES NADA»**. Cada ajuste lleva un comentario con su función. Cambia el valor, guarda y vuelve a subir el programa.

| Ajuste | Valor por defecto | Para qué sirve |
|---|---|---|
| `MINUTOS_MAX_MARCHA` | 2 | Minutos máximos seguidos de bomba en marcha. Ponlo un poco por encima de lo que tarda un ciclo normal. Es el valor de partida: luego se ajusta con los pulsadores |
| `MINUTOS_PAUSA_TRAS_FALLO` | 10 | Minutos de espera antes de reintentar tras un fallo |
| `RELE_ACTIVO_EN_BAJO` | `true` | Ponlo a `false` si el relé funciona al revés |
| `SEGUNDOS_PULSACION` | 2 | Segundos que hay que mantener un pulsador para guardar un nivel |
| `SEGUNDOS_AJUSTE_TIEMPO` | 10 | Segundos que hay que mantener un pulsador para poder cambiar el tiempo máximo de marcha con el otro. Tiene que ser mayor que `SEGUNDOS_PULSACION` |
| `SEGUNDOS_POR_TOQUE` | 30 | Segundos que sube o baja el tiempo máximo de marcha con cada toque |
| `SEGUNDOS_MINIMO_MARCHA` | 30 | Tiempo más bajo al que se puede llegar con los pulsadores |
| `MINUTOS_LIMITE_MARCHA` | 10 | Tiempo más alto al que se puede llegar con los pulsadores |
| `SENSOR_RAPIDO` | `true` | `true`: el sensor mide 40 veces por segundo y responde antes. `false`: 10 veces por segundo, más estable |
| `NUM_MUESTRAS` | 5 | Lecturas que se promedian. Más lecturas dan más estabilidad, pero la respuesta es más lenta |
| `MOSTRAR_SENSOR` | `false` | `true` muestra continuamente en el terminal el valor del sensor, los niveles ALTO y BAJO guardados y el estado del motor. `false` no los muestra; los avisos y errores salen siempre |
| `PIN_...` | ver tabla de conexiones | Solo si conectas los cables en otros pines |

Los niveles ALTO y BAJO no están en el código: se guardan con los pulsadores.

## Seguridad

Para la parte de 220 V, trabaja siempre con la luz cortada. La instalación necesita magnetotérmico, diferencial y toma de tierra en el motor, y todo dentro de una caja estanca: el sótano es húmedo.

## Licencia

[MIT](LICENSE): puedes usarlo, modificarlo y compartirlo libremente, manteniendo el aviso de licencia. Se ofrece sin garantía.
