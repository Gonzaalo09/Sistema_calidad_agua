# Nodo sensor solar ESP32 — Modbus RS-485, red móvil, LoRa y hora sincronizada

Firmware ESP-IDF para un nodo sensor de campo. Consulta sensores
ambientales por Modbus RTU sobre RS-485, sella cada medida con la hora de
un RTC DS3231, la guarda en una microSD, la envía por red móvil a un
servidor y muestra en una pantalla OLED los últimos valores y el estado de
cada componente en lenguaje llano.

TFG de Ingeniería de Telecomunicaciones (UPM, rama electrónica), dentro de
un proyecto de cooperación internacional con despliegue previsto en
Guatemala (las pruebas de campo se hicieron en Perú). El nodo lo
operará personal sin formación para depurar firmware: el requisito que
guía el diseño es que **cualquier fallo se pueda identificar sin conectar
un ordenador**, mirando la pantalla del nodo o los datos transmitidos.

## Qué funciona hoy

Medida, pantalla de diagnóstico, microSD, envío por red móvil, puesta en
hora automática del RTC por GNSS o por red móvil (un nodo con SIM) y ciclo
de bajo consumo: el nodo duerme entre ciclos (deep sleep) y mide en los
múltiplos del periodo de UTC (rejilla). Validado en banco con la
T-SIM7000G y, tras la migración, con la T-SIM7600G (envío HTTP, hora por GNSS
y por CNTP, y ciclo en deep sleep). Lo que aún no se ha probado con la
7600G está en \"Limitaciones conocidas\". Pendiente, en este orden:
presupuesto de energía solar, enlace LoRa y sincronización de la hora entre
nodos. La actualización remota del firmware (OTA) está probada en banco en la
rama `ota-prueba` y no está integrada en `main` (ver \"Actualización remota
del firmware (OTA)\").

## Despliegue previsto (en desarrollo, no implementado)

Seis nodos LilyGo T-SIM7600G en dos grupos de tres, uno a cada lado de
una montaña. Entre los dos lados no hay visión directa, así que los
grupos no se comunican entre sí.

```
Lado A                                   Lado B
nodo ──LoRa──┐                           ┌──LoRa── nodo
             gateway A (SIM)   gateway B (SIM)
nodo ──LoRa──┘      │                │   └──LoRa── nodo
                    └── red móvil ───┴──> servidor
```

- Un **gateway** por grupo, el único con SIM. Los nodos le envían sus
  medidas por LoRa; si uno no le llega, las reenvía el otro nodo.
- El papel (gateway o nodo) se fija al preparar el nodo, según tenga SIM,
  y sale en pantalla.
- Todos llevan microSD. El gateway guarda también lo de sus nodos y lo
  sube al servidor.
- Hora: el gateway la toma de una referencia UTC (GNSS, y la red móvil
  como respaldo). Cada nodo corrige su reloj con el acuse de recibo de su
  propio envío, que trae las marcas de tiempo del padre; la corrección se
  aplica al ciclo siguiente y, entre envíos, el nodo sigue con su DS3231.
- Todos los nodos miden en los mismos instantes: los ciclos empiezan en
  múltiplos del periodo de UTC (rejilla común; hoy 10 min en las pruebas,
  el definitivo está por decidir). Dentro de un ciclo, cada
  sensor se lee en un instante distinto y el sello de tiempo es el del
  inicio del ciclo.
- Los dos grupos no se comunican entre sí: lo único que los relaciona es
  UTC, cada uno con la referencia de su propio gateway.

## Hardware

### Placas

| Etapa | Placa | Módulo | Módem |
|---|---|---|---|
| **Actual** (rama `main`) | **LilyGo T-SIM7600G** | ESP32-WROVER-E (16 MB de flash en la unidad de trabajo `9441F4`) | SIM7600G (LTE, WCDMA, GSM, GNSS) |
| Anterior (rama `t-sim7000g`) | LilyGo T-SIM7000G | ESP32-WROVER-B (4 MB flash, 8 MB PSRAM) | SIM7000G (LTE-M, NB-IoT, GPRS/EDGE, GNSS) |

**El firmware de `main` está hecho para la T-SIM7600G**, incluida la parte
del módem (comandos AT del manual V3.00 de SIMCom). La versión validada con
la T-SIM7000G se conserva en la rama `t-sim7000g` (etiqueta
`t-sim7000g-validada`) y no sirve tal cual para la 7600G (otro módem, otros
comandos AT). Los pines del
RS-485, el I2C, la microSD y la UART y el PWRKEY del módem son los mismos en
las dos placas; la 7600G usa además FLIGHTMODE (GPIO25, que el firmware pone
en alto) y STATUS (GPIO34, solo entrada).
Cuando el nodo funcione y esté comprobado en campo, se separará lo que
depende de la placa y del módem para que cambiar de placa sea más sencillo.
Hasta entonces, cambiar de placa exige reescribir la parte del módem y
revisar a mano los pines.

### Elementos

| Elemento | Detalle |
|---|---|
| RS-485 | Módulo RS485-TTL con auto-dirección, alimentado a 3,3 V. UART2 a 9600 8N1, **TX=GPIO19, RX=GPIO18** (16 y 17 están ocupados por la PSRAM del WROVER). Los pines `TX`/`RX` del header son la consola (UART0): no conectar ahí el RS-485 |
| Módem (T-SIM7600G) | SIM7600G por UART1 a 115200: TX del ESP32=GPIO27, RX=GPIO26; encendido (PWRKEY) por GPIO4; FLIGHTMODE por GPIO25 (el firmware tiene que ponerlo en alto); STATUS por GPIO34 (solo entrada). Hace falta SIM con datos y antena conectada. Para la hora por GNSS, antena GNSS activa en su conector: el firmware la alimenta con `AT+CVAUXS` |
| Módem (T-SIM7000G, rama `t-sim7000g`) | SIM7000G por UART1 a 115200: TX del ESP32=GPIO27, RX=GPIO26; encendido (PWRKEY) por GPIO4. No conectar nada a los pines 4 y 25 del header. Hace falta SIM con datos y antena conectada. Para la hora por GNSS, antena GNSS activa en su conector |
| Bus I2C | I2C_NUM_0, SDA=GPIO21, SCL=GPIO22 (igual en las dos placas) |
| RTC | DS3231 (0x68) con pila CR2032, 3,3 V. EEPROM 24C32 del módulo en 0x57 |
| OLED | SSD1306 128×64 de 0,96\" (0x3C), 3,3 V |
| Sensores | NPK (JXCT JXBS-3001-NPK-RS, mg/kg), oxígeno disuelto (REMOND, mg/L) y pH (REMOND). 12 V comunes de una fuente externa, GND común con la placa |
| MicroSD | Slot de la placa: CS=GPIO13, SCK=GPIO14, MOSI=GPIO15, MISO=GPIO2. El módulo externo no se usa. Los pines `SCLK`/`MISO`/`MOSI`/`CS` del header (18/19/23/5) **no** son el slot |

### Alimentación de la T-SIM7000G

Lo que sigue es de la T-SIM7000G; la alimentación de la T-SIM7600G todavía
no está documentada aquí.

- Se alimenta por USB-C (5 V), por la batería 18650 del portapilas o por
  el pin VBAT. El pin VBUS del header es la misma línea que el USB-C: solo
  tiene 5 V con el USB conectado. **Con batería sola no hay 5 V en ningún
  pin**: OLED, RTC y módulo RS-485 van al pin 3V3 de la placa.
- El conector solar (panel de 5–6 V) **solo carga la batería** (máx.
  500 mA). Sin batería, el panel no enciende la placa.
- Al conectar la batería por primera vez, pulsar el botón PWR para
  activarla.
- La placa puede reiniciarse al conectar o desconectar el USB con la
  batería puesta. Es normal (no hay conmutación sin cortes).
- Los sensores siguen a 12 V con su propia fuente. GND común con la placa.
- No conectar ni desconectar módulos de la alimentación de 3V3 con el nodo
  encendido: al quitar el RTC en caliente la placa se reinició por caída de
  tensión.

## Arquitectura

```
app_main ── RS-485 y cola (tarea_polling_init), estado_sistema, config_nodo (NVS), bus I2C, RTC, OLED, SD, módem ── crea las tareas

tarea_polling (5) ──cola_lecturas (1 elemento por ciclo)──> tarea_transmision (3) ──┬── tiempo ── modem (GNSS, CNTP) + RTC
      │                                                          │                  ├── modem ── servidor (HTTP)
      │                                                          │                  └── tarjeta_sd
      ├── tiempo ── RTC (DS3231) ──┐                             │ (estado de la red y de la SD)
      ▼                            ├── i2c_bus                   ▼
   estado_sistema  <───────────────┼─────────────────────────────┘
      ▲                            │
      └── tarea_pantalla (2) ──────┴── pantalla_oled ── u8g2
```

`cola_lecturas` tiene un único consumidor, y las tres tareas existen en
los dos modos de funcionamiento (ver \"Ciclo y gestión de energía\"). Cada elemento es un ciclo
completo de medida: la hora, el número `seq` y, por cada sensor, su estado
y sus valores (o ninguno si falló). Los demás lectores usan
`estado_sistema`, una tabla compartida protegida con mutex en la que cada
fuente publica su último valor, su estado y cuándo funcionó por última vez,
más un registro aparte con los datos de la red móvil. La tabla y el
registro están en la RTC slow memory del ESP32, así que sobreviven al deep
sleep (el mutex no: se crea en cada arranque).

### Componentes

| Componente | Contenido |
|---|---|
| `modbus` | Protocolo puro: CRC16, construcción de tramas (0x03) y decodificación según el tipo de dato |
| `sensores` | `TABLA_SENSORES` y el descriptor de cada sensor |
| `config_nodo` | ID del nodo (sacado de la MAC del chip) y, en la memoria interna (NVS), el número de ciclo `seq` y las marcas de la última sincronización de hora (`t_sync`, `t_gnss`) |
| `tarjeta_sd` | Tarjeta microSD por SPI con sistema de archivos FAT: montar, desmontar, escribir. Nunca formatea |
| `modem` | SIM7600G por comandos AT sobre UART1: encender, apagar (`AT+CPOF`), comprobar la SIM, esperar el registro en la red, abrir la conexión de datos (`CGDCONT`, `CGAUTH`), hacer un POST HTTP (`HTTPINIT`, `HTTPPARA`, `HTTPDATA`, `HTTPACTION`; devuelve el código del servidor o en qué paso falló), leer los datos de la red (operador, tecnología, señal, IP) y obtener la hora UTC por GNSS (`AT+CGPS`) o por CNTP (con `AT+CCLK`). Todo lo que habla AT está aquí |
| `i2c_bus` | Dueño único del bus I2C; cada chip registra su propio dispositivo |
| `RTC` | Driver propio del DS3231 en tres capas, siempre en UTC |
| `tiempo` | Decide si la hora del RTC es fiable y calcula el timestamp del país (`tiempo_ts_pais`); decide cuándo sincronizar y con qué fuente (GNSS o CNTP) y escribe el RTC (`tiempo_sincronizar`); espera la marca de la rejilla al despertar (`tiempo_esperar_marca`) y calcula cuánto dormir (`tiempo_segundos_hasta_despertar`). Ver \"Hora y sincronización\" y \"Ciclo y gestión de energía\" |
| `pantalla_oled` | Driver del SSD1306 sobre U8g2: callbacks de I2C y esperas, y primitivas de dibujo por líneas |
| `u8g2` | Librería de terceros (olikraus, BSD), copiada al repo para poder compilar sin internet |
| `estado_sistema` | Tabla de estado por fuente, con mutex, y registro de la red, en RTC slow memory. Usa tipos propios: no depende de ningún driver |
| `registro_csv` | Formato de la línea CSV y de la trama JSON, códigos de `tx` y el tipo `ciclo` que viaja por la cola. Sin hardware |
| `tareas` | `tarea_polling` (con `tarea_polling_init`, que prepara el RS-485 y la cola antes de crear las tareas), `tarea_transmision` y `tarea_pantalla` |

### Añadir o modificar un sensor

Solo se toca `sensores.c`: se añade una fila a `TABLA_SENSORES`, se
recompila y se graba. El número de sensores se calcula en compilación y un
`_Static_assert` corta el build si se supera el máximo.

Cada magnitud se identifica en los archivos de la microSD y en los datos
transmitidos por su nombre de columna, `nombre_fuente` + magnitud (por
ejemplo `NPK_Nitrogeno` u `OD_temperatura`). De ahí salen estas reglas
para quien mantenga el nodo:

- **Si se cambia el `nombre_fuente` de un sensor que ya existe, para la
  base de datos será un sensor distinto**: el histórico queda guardado con
  el nombre antiguo y los datos nuevos empiezan con el nombre nuevo.
- Reordenar las filas de la tabla, en cambio, no afecta a nada.
- `nombre_fuente` tiene que ser único en la tabla, corto (hasta 4
  caracteres, para que quepa en la pantalla) y **sin guion bajo `_`**:
  el servidor separa el sensor de la magnitud por el primer `_` del
  nombre de columna (`OD_OD_medida` → sensor `OD`, magnitud
  `OD_medida`). Los nombres de magnitud (`nombres_datos`) sí pueden
  llevarlo.
- Dos sensores pueden tener magnitudes con el mismo nombre (por ejemplo
  `temperatura`): el prefijo del sensor las distingue.
- Al añadir, quitar o renombrar un sensor, el nodo empieza solo un archivo
  nuevo en la microSD (`_2`, `_3`…), porque cambian las columnas. Si se
  vuelve a la configuración anterior, sigue escribiendo en el archivo
  original.

### Tarjeta microSD

#### Archivos de datos

Un archivo por día, en una carpeta por año, con el ID del nodo delante
para que no se mezclen tarjetas de nodos distintos:

```
/2026/125010_2026-09-29.csv      día normal
/2026/125010_2026-09-29_2.csv    mismo día, después de cambiar los sensores
/125010_SINHORA.csv              medidas tomadas con el RTC sin hora fiable
```

El día es el del país de despliegue: el archivo cambia a las 00:00 locales.
Cada línea es un ciclo de medida. Columnas, en orden:

| Columna | Contenido |
|---|---|
| `formato` | Versión del formato del archivo (hoy `1`) |
| `fecha` | Fecha y hora local legibles. Vacía si el RTC no tenía hora fiable |
| `ts` | La misma hora en segundos desde 1970 (0 sin hora fiable) |
| `nodo` | ID del nodo |
| `seq` | Número de ciclo: nunca se repite en un nodo. Un hueco es un ciclo que no llegó a la tarjeta |
| `rtc` | Estado de la hora: `1` válida, `10` caducada (se usa, pero sin la exactitud garantizada), `9` no fiable (aún sin sincronizar), `4` el RTC no contesta. Ver \"Hora y sincronización\" |
| `<sensor>_est` | Código de estado del sensor, y a continuación una columna por magnitud (`NPK_Nitrogeno`…). Si el sensor falló, sus valores quedan vacíos |
| `tx` | Resultado del envío de ese ciclo: código HTTP del servidor (`200` = guardado) o un código propio del nodo menor que 100. Ver \"Transmisión de datos\" |

**`ts` no siempre cae en la rejilla.** Lo normal es :00, :10, :20…, pero
hay tres excepciones: el primer ciclo tras encender o reiniciar el nodo
(hora cualquiera), un despertar tarde (unos segundos después de la marca) y
un ciclo sin hora válida (`ts` = 0). Si el nodo se salta una marca porque
el ciclo anterior duró demasiado, falta esa medida pero `seq` no deja
hueco: `seq` cuenta medidas, no marcas.

Abrir en Excel: **Datos → Desde texto/CSV**, delimitador **punto y coma**.
Los decimales van con **punto**: si Excel está en español y convierte
`17.298` en `17298` o lo deja como texto, hay que indicar el punto como
separador decimal (en \"Transformar datos\", cambiar el tipo de esas columnas
usando la configuración regional Inglés (Estados Unidos)).

#### Uso de la tarjeta

- Usar una tarjeta **microSDHC de 32 GB como máximo**. Probada con una
  SanDisk Ultra de 16 GB.
- **Formatear la tarjeta en FAT32 en un ordenador antes de meterla en el
  nodo**, aunque sea nueva. Las tarjetas de 64 GB o más vienen de fábrica en exFAT, y el
  nodo no las lee. En Windows: clic derecho sobre la tarjeta → Formatear →
  sistema de archivos FAT32. También sirve el programa *SD Memory Card
  Formatter* de la SD Association.
- **El nodo nunca formatea la tarjeta por su cuenta.** Si no puede leerla,
  solo lo avisa en pantalla (`SD SIN FORMATO` / `formatear FAT32 en PC`).
  Así, una tarjeta dañada por un corte de corriente no se borra, y lo que
  tenga se puede intentar recuperar en un ordenador.
- Sacar y meter la tarjeta **con el nodo sin alimentación**. Si se saca en
  marcha, el nodo lo detecta y la vuelve a montar al meterla, pero se
  arriesga a cortar una escritura a medias.
- **Sacar la tarjeta antes de grabar el firmware** (en las dos placas, el
  slot usa GPIO2, que interviene en el arranque). Con la tarjeta puesta, el
  ordenador puede no conseguir grabar la placa.

## Transmisión de datos

En cada ciclo, `tarea_transmision` sincroniza la hora si toca, construye
la trama, la envía, lee el estado de la red para la pantalla y después
guarda la línea en la microSD con el resultado en la columna `tx`. Un solo
intento por ciclo: lo que falle queda en la tarjeta con su `tx`.

1. Trama: un objeto JSON plano con las mismas claves que las columnas del
   CSV, salvo `fecha` y `tx`. Un sensor que falla, o un valor que no es un
   número, va como `null`.
2. Se comprueba que la SIM está lista (`AT+CPIN?`).
3. Se comprueba el registro en la red (`AT+CEREG?` para LTE y `AT+CGREG?`
   para GSM). Sin red no se intenta la conexión de datos.
4. Se prepara la conexión de datos: si el APN no está en el contexto 1
   (`AT+CGDCONT?`), se escribe con su usuario y su clave (`CGDCONT` y
   `CGAUTH`). Si ya hay IP, se usa; si no, se activa el contexto
   (`AT+CGACT`).
5. POST HTTP al servidor (`DOMINIO_SERVIDOR` y `RUTA_MEDIDAS` en
   `tarea_transmision.c`), con `HTTPINIT`, `HTTPPARA`, `HTTPDATA` y
   `HTTPACTION`. Sin seguridad por ahora: HTTP sin `s` y sin clave.

El módem se enciende en cada ciclo, en paralelo con la espera de la marca,
y se apaga (`modem_apagar`: `AT+CPOF`, espera de 15 s y comprobación de que
ya no contesta) antes de dormir. Si no se pudo apagar, el nodo duerme igual:
al despertar se pregunta con `AT` y solo se pulsa PWRKEY si no contesta,
porque el pulso conmuta el estado.

### Valor de `tx`

| `tx` | Significado | En pantalla | ¿Se reenviará más adelante? |
|---|---|---|---|
| 0 | No intentado | — | — |
| 200 | Guardado en el servidor (o ya estaba) | `ENVÍO OK hh:mm` | No |
| 400 | El servidor rechaza la trama: falta `nodo`, `seq`, `ts` o `rtc` | `TRAMA RECHAZADA` / `avisar al tecnico` | No |
| 403 | Dispositivo desactivado en la plataforma | `NODO DESACTIVADO` / `avisar al tecnico` | No |
| 409 | Mismo `(nodo, seq)` con otro contenido: va a incidencias | `SEQ DUPLICADO` / `avisar al tecnico` | No |
| 500 | Error del servidor o de su base de datos | `ERROR SERVIDOR` | Sí |
| 1 | La SIM no está lista | `SIN SIM` / `revisar SIM` | Sí |
| 2 | Sin red (ni LTE ni GSM registrados) | `SIN RED` / `revisar antena` | Sí |
| 3 | No se pudo activar la conexión de datos | `SIN DATOS` / `revisar saldo de SIM` | Sí |
| 4 | El módem no contesta | `MODEM NO CONTESTA` / `avisar al tecnico` | Sí |
| 5 | No se pudo conectar con el servidor | `SIN SERVIDOR` | Sí |
| 6 | El módem devolvió error durante el envío | `ERROR MODEM` / `avisar al tecnico` | Sí |
| 7 | No llegó la respuesta del servidor a tiempo | `SIN RESPUESTA` | Sí |
| 8 | La trama no cabe en el buffer | `TRAMA NO CABE` / `avisar al tecnico` | No |

Estos valores viajan en la tarjeta: no se cambian ni se reutilizan; los
nuevos se añaden con un número nuevo. El reenvío desde la tarjeta todavía
no existe.

Los códigos de `+HTTPACTION` que empiezan por 6 o 7 son errores del módem,
no códigos HTTP. El nodo los traduce a un `tx` propio y deja el código
original en el log:

| Código del módem | `tx` |
|---|---|
| 601, 603, 709, 712, 713, 714, 717 | 5 |
| 704, 705, 706, 718, 720 | 7 |
| Resto de 6xx y 7xx | 6 |

### Tiempos y consumo

- Registrarse en la red puede tardar hasta 2 min después de encender el
  módem (medido con la T-SIM7000G: 8–38 s en GSM, y 1 de 10 sin red en
  120 s). Sin red, los
  ciclos siguen guardándose en la microSD; cuando vuelve la cobertura, el
  ciclo siguiente se envía sin reiniciar el nodo (lo que falló antes queda
  solo en la tarjeta).
- T-SIM7000G: donde no hay LTE-M, el módem usa GSM/GPRS: un envío tarda
  2–3 s, pero pide picos de 2 A (0,6 A en LTE-M) y con batería baja puede
  reiniciar la placa.
- T-SIM7000G: tiempo despierto medido, ~121 s por ciclo (60 s de pantalla,
  8 s de apagado del módem, registro de 35–37 s, envío y SD). Los timeouts
  suman hasta ~700 s en el peor caso teórico.
- Mientras el nodo espera el GNSS (hasta 90 s) o un CNTP que falla (hasta
  ~52 s medidos con la T-SIM7000G) la transmisión se detiene y, con el
  muestreo de pruebas de 20 s (modo de depuración), se pueden perder ciclos
  por cola llena. Con 10 min no.
- T-SIM7600G (`9441F4`): el módem contesta a `AT` a los 13,5 s del pulso de
  encendido en unos casos y a los 17,5–18 s en otros, sin causa identificada
  (SIMCom da 13–14 s). Tras `AT+CPOF`, el pin STATUS ya vale 0 a los 16 s
  (primer instante comprobado, 5 de 5); el tiempo real de apagado no se ha
  medido.
- T-SIM7600G: justo después de encender, `AT+CPIN?` puede responder
  `+CME ERROR: 14` (SIM ocupada; 5 de 6 encendidos, resuelto en ~1 s) o, una
  vez, `+CME ERROR: 10` (SIM no insertada según el manual; causa sin
  determinar). El firmware reintenta ambos hasta 15 s.
- T-SIM7600G: el registro en LTE tarda 1–2 s desde que la SIM está lista, y
  el nodo pasa ~102–107 s despierto por ciclo (60 s de pantalla, 16 s de
  apagado del módem, espera de la marca y ciclo). Un envío HTTP correcto
  tarda 0,7–2 s en LTE. Con el servidor inalcanzable, el fallo llega a los
  40 s (`CONNECTTO`, `+HTTPACTION: 1,714,0`).
- Consumo medido en banco, a 5 V por USB, con 60 s de pantalla y sin GNSS
  ni CNTP en la cuenta: T-SIM7600G, 2,9 ± 0,6 mA dormida (el error es el
  del rango del multímetro) y 2,21 mAh por ciclo de 180 s; extrapolado a
  600 s, unos 370 ± 15 mAh al día (~1,85 Wh). T-SIM7000G, 4,81 mA dormida y
  390–440 mAh al día extrapolados. Una placa de cada tipo, en banco.

## Ciclo y gestión de energía

El nodo tiene dos modos, que se eligen con una sola constante en el
firmware (`MODO_DEPURACION`, en `tarea_polling.h`):

| | Modo normal (`MODO_DEPURACION` 0) | Modo de depuración |
|---|---|---|
| Ciclo | Uno cada `PERIODO_CICLO_S`, en los múltiplos de UTC | Uno cada `PERIODO_MUESTREO_MS` (20 s) desde el arranque, sin rejilla |
| Módem y pantalla | Se apagan al final del ciclo | Siempre encendidos |
| Deep sleep | Sí, entre ciclos | Nunca duerme |

**Antes de llevar un nodo al campo, comprobar que `MODO_DEPURACION` está a 0
y que `PERIODO_CICLO_S` (en `tiempo.c`) tiene el periodo definitivo**: en
las pruebas con la T-SIM7600G vale 180 s, y el periodo previsto para el
despliegue es 600 s, provisional.
El modo solo se indica en el log de arranque, no en pantalla: un nodo en
modo de depuración no se distingue en campo sin ordenador y no duerme
nunca.

### Ciclo en modo normal

1. El ESP32 despierta por su temporizador 15 s antes de la marca
   (`MARGEN_DESPERTAR_S`). Un despertar de deep sleep es un reset: el
   firmware arranca de nuevo, y solo se conserva la RTC slow memory.
2. Se enciende el módem y mientras se registra se espera la marca,
   sondeando el DS3231 cada 10 ms. La medida se toma en ese segundo exacto.
3. Se sincroniza la hora si toca, se envía, se guarda la línea en la
   microSD con su `tx` y se apaga el módem.
4. La pantalla sigue 60 s encendida para ver los errores y después se
   apaga el OLED.
5. Se calcula la siguiente marca (lo último del ciclo, después de cualquier
   escritura en el DS3231) y se duerme hasta 15 s antes de ella.

La marca es el instante UTC, múltiplo del periodo, en que se mide; el
despertar es la marca menos el margen. El periodo tiene que dividir 3600 s
para que las marcas caigan siempre en minutos redondos de la hora local
(Perú es UTC−5, múltiplo de 3600 s).

### Qué hace el nodo en cada situación

| Situación | Qué pasa |
|---|---|
| Arranque en frío (grabación, alimentación, RST, caída de tensión, abrir el monitor) | Ciclo inmediato, fuera de rejilla, para que haya datos en pantalla al instalar. Después, a la rejilla |
| Despertar normal | Espera la marca y mide en el segundo exacto |
| Despertar tarde (el DS3231 ya pasó la marca) | Mide al instante y anota el retraso en el log. La rejilla se mantiene |
| Ciclo más largo que el periodo | Se salta la marca: duerme hasta la primera marca posterior. Se pierde esa medida, la rejilla no |
| Sin hora válida al final del ciclo (GNSS y CNTP fallaron) | Duerme un periodo completo, sin rejilla. Regla solo del gateway; los datos se guardan igual en `_SINHORA.csv` con `ts` = 0 |
| El módem no se registra | Se duerme igual; el ciclo queda en la microSD con `tx` 2 |

### Pantalla tras despertar

`tabla` y `registro_red` están en RTC slow memory: al despertar se ve el
ciclo anterior con su hora (`ENVÍO OK hh:mm`, `SD OK, guardado hh:mm`,
`!hh:mm` en un sensor), no `SIN DATOS`. Tras un arranque en frío (la
memoria vuelve a 0) salen `!--:--`, `SD SIN DATOS` y `RED SIN DATOS` hasta
que el primer ciclo publica. Abrir `idf.py monitor` reinicia la placa y
borra ese estado; con `idf.py -p COMx monitor --no-reset` se ve el log
sin reiniciarla.

### Datos medidos

- La rejilla cae en el segundo exacto: tres despertares seguidos con `ts`
  en :x0:00.
- El oscilador RC con el que el ESP32 cuenta el sueño **adelanta ~1 %**
  (medido en banco, una placa de cada tipo y sueños de 4–10 min: 0,88–1,06 %
  en la T-SIM7000G y 1,20–1,37 % en la T-SIM7600G `9441F4`). Con 600 s, el
  margen
  de 15 s cubre un 2,5 %. Con un periodo de 1 h cubriría un 0,42 %: hay que
  revisar el margen cuando se fije el periodo.
- Memoria RTC usada: 836 B de 8 KB.

### Leer el log de un ciclo

| Línea | Qué significa |
|---|---|
| `arranque: en frio (causas 0x00000001)` | Encendido, grabación, RST o caída de tensión |
| `arranque: despertar por temporizador (causas 0x00000010)` | Despertar normal (el bootloader muestra antes `rst:0x5 (DEEPSLEEP_RESET)`) |
| `Sin marca: ciclo inmediato` | No hay marca guardada (arranque en frío o ciclo anterior sin hora): mide ya |
| `marca …, faltan N s` y `marca alcanzada a los N ms del arranque` | Espera normal. Cuanto más pase N de 15 000 ms, antes despertó el ESP32 (deriva del RC) |
| `despertar tarde: N s despues de la marca` | La deriva superó el margen de 15 s: mide ya |
| `ciclo largo: se saltan N marcas` | El ciclo duró más que el periodo |
| `hora no valida: sueño de un periodo, sin rejilla` | Sin hora fiable al terminar: el siguiente ciclo será `Sin marca` |
| `proxima marca M, duermo N s` | Última línea antes de dormir. `M` es la marca en segundos UTC |

### Probar los casos límite

En `tiempo.c` hay una copia comentada de `tiempo_segundos_hasta_despertar`
con código de prueba. Para usarla: comentar la función normal, descomentar
la de prueba y `#define PRUEBA_CASO n`, y poner `PERIODO_CICLO_S` en 300
para no esperar tanto. Hace falta un arranque en frío y al menos dos
despertares. Al terminar, dejarlo todo como estaba.

| `PRUEBA_CASO` | Qué provoca | Qué debe salir en el log |
|---|---|---|
| 1 | Alarga un periodo el ciclo (solo tras un despertar) | `ciclo largo: se saltan 1 marcas` |
| 2 | Duerme 30 s de más | En el despertar siguiente, `despertar tarde: ~15 s` |
| 3 | Simula que no hay hora válida | En el despertar siguiente, `Sin marca: ciclo inmediato` |

## Actualización remota del firmware (OTA)

**Estado: probada en banco, no integrada en `main`.** Se probó el 17/11/2026
con la T-SIM7600G (`9441F4`) por LTE de Claro. El código está en la rama
`ota-prueba`, que parte del commit `29c87a5` (`main` a esa fecha) y no de su
punta actual: es un archivo de la prueba, no una rama para fusionar tal cual.
Integrarla es una decisión pendiente: hasta entonces `main` se actualiza solo
por cable.

| Escenario probado | Resultado |
|---|---|
| Versión instalada por cable, `version.txt` igual | Consulta correcta; no descarga |
| Actualización por red (versiones 3 y 5) | 393 232 B grabados, reinicio y confirmación con HTTP 200 |
| Versión con la ruta del servidor errónea (404) | Se revierte sola y no la reintenta |
| Varios despertares tras actualizar | La versión confirmada se mantiene |

`seq` no se perdió en las pruebas (292 → 314).

**Cómo funciona en la rama de prueba:**

- El servidor publica `version.txt` (un entero) y `firmware.bin`. El nodo
  pregunta en cada ciclo en que el envío dio HTTP 200, y descarga si la
  versión publicada es mayor que la suya y distinta de la última que resultó
  inválida.
- La descarga usa los comandos HTTP del módem (`AT+HTTPACTION=0` y
  `AT+HTTPREAD`) en bloques de 1024 B. En LTE el límite es el UART, ~7,3–7,6
  KB/s.
- Dos slots de aplicación (`ota_0` y `ota_1`, 1984 KB cada uno) con la
  partición `nvs` en la misma dirección y tamaño que hoy (0x9000, 0x6000), así
  que `seq` se conserva.
- Rollback activado: la versión nueva se confirma tras guardar en la microSD y
  antes de dormir, solo si su envío dio HTTP 200. Si no, el nodo vuelve a la
  anterior. Si ese ciclo no tiene red, se revierte también un firmware bueno
  (asumido).

**Qué implica integrarla en `main`:**

- La tabla de particiones y el bootloader nuevos se graban **por cable antes
  de desplegar**. Un nodo desplegado con la tabla actual no podrá recibir
  nunca una OTA, así que la decisión hay que tomarla antes de grabar los nodos
  del despliegue.
- Cambia la fila \"Partition Table\" de la tabla de menuconfig (hoy \"No
  cambiar\") y se activa el rollback. Nunca activar *anti-rollback* ni nada
  de *Security features*: queman eFuses.
- Solo tiene sentido para los dos gateways (los nodos hijo no llevan SIM).
- **Nunca `idf.py erase-flash` en un nodo desplegado**: reiniciaría `seq` y la
  versión nueva no se confirmaría.

**Pendiente antes de poder desplegarla:**

- Seguridad: HTTP sin TLS ni firma; `esp_ota_end` solo comprueba integridad.
- Corte de alimentación a mitad de la descarga: sin probar.
- Servidor definitivo (la prueba usó uno de pruebas).
- Alternativa sin decidir: cambiar parámetros (`PERIODO_CICLO_S`,
  `PANTALLA_ENCENDIDA_S`, `PERIODO_GNSS_S`, `PERIODO_NTP_S`) en remoto con un
  campo en la respuesta del servidor, en lugar de un firmware nuevo.

## Conectar la placa al ordenador (una vez por PC)

El ESP32 no habla USB directamente: entre el USB-C y el ESP32 hay un chip
puente USB-serie. Windows necesita el driver de ese chip para crear un
puerto COM, y sin puerto COM no se puede grabar ni ver el log.

| Revisión de la T-SIM7000G | Chip puente | Driver |
|---|---|---|
| V1.6 (serigrafía \"20-4-15\") | CP2104 (Silicon Labs) | *CP210x Universal Windows Driver*, de la web de Silicon Labs |
| Revisiones posteriores | CH9102 (WCH) | *CH343SER*, de la web de WCH |

El chip puente de la T-SIM7600G no está comprobado aquí: si Windows no crea
el puerto COM, mirar en el Administrador de dispositivos qué chip aparece y
instalar su driver.

1. Conectar la placa con un cable **USB-A a USB-C** que transmita datos.
   Muchos cables solo cargan: la placa enciende (LED verde) pero el PC no
   la ve. LilyGo desaconseja los cables USB-C a USB-C.
2. Abrir el **Administrador de dispositivos** de Windows y desplegar
   **Puertos (COM y LPT)**.
   - Si aparece \"Silicon Labs CP210x USB to UART Bridge (COMx)\" o
     \"USB-Enhanced-SERIAL CH9102 (COMx)\", el driver ya está: ir al
     paso 4.
   - Si no aparece, desplegar **Otros dispositivos**. Si la placa está
     ahí con un triángulo amarillo, falta el driver: paso 3.
   - Si no aparece en ningún sitio, desenchufar y enchufar mirando qué
     entrada aparece y desaparece. Si no cambia nada, el problema es el
     cable o el puerto USB, no el driver.
3. Instalar el driver de la tabla: descomprimirlo, clic derecho sobre el
   archivo `.inf` → **Instalar**, y volver a conectar la placa.
4. Apuntar el número de COM. Es el que se pone en `-p COMx` en los
   comandos y en `.vscode/settings.json` (o con el botón de puerto de la
   extensión ESP-IDF de VS Code).

El número de COM lo asigna Windows y puede cambiar de un PC a otro, o si
se conecta la placa en otro puerto USB.

## Preparar un nodo antes de llevarlo al campo

En los comandos, `COMx` es el puerto de la placa (ver \"Conectar la placa
al ordenador\").

1. **Sacar la microSD**, **borrar la memoria del ESP32 y
   grabar el firmware definitivo**, para que el contador de ciclos `seq`
   empiece en 1 y no arrastre los números de las pruebas ni datos del
   firmware de fábrica:
   ```
   idf.py -p COMx erase-flash
   idf.py -p COMx flash
   ```
   Esto no borra la hora del RTC (la guarda con su pila) ni cambia el ID
   del nodo (viene del chip). Sí borra las marcas de sincronización, así
   que el nodo vuelve a sincronizar la hora en su primer arranque.
2. **Primer arranque, con la antena GNSS y la de red puestas y a cielo
   abierto**: el nodo pone en hora el RTC solo (ver \"Hora y
   sincronización\"). Las primeras medidas, hasta que termine, salen sin
   hora (`-- SIN HORA --` en pantalla). No hace falta ponerlo en hora a
   mano.
3. **Apuntar el ID del nodo** en una etiqueta pegada a la caja. Sale al
   arrancar, en el log (`ID del nodo: 125010`) y en la primera línea de la
   pantalla. Son 6 letras y números sacados del propio chip: no se
   configura y no se repite entre nodos. Si se cambia la placa de un nodo,
   la placa nueva trae un ID nuevo y hay que actualizar la etiqueta.
4. **Formatear la tarjeta microSD** en FAT32 (ver arriba) y volver a
   meterla.
5. **Dar de alta el nodo en la plataforma del servidor** con su ID. Si no,
   el servidor responde 403 (`NODO DESACTIVADO` en pantalla).
6. Si el nodo va a **otro país que no sea Perú**, hacer antes los cambios
   de \"Desplegar en otro país\".

**Una vez desplegado, no volver a usar `erase-flash` en ese nodo**: el
contador `seq` volvería a 1 y el servidor recibiría números repetidos.
Para actualizar el firmware basta con `idf.py -p COMx flash`, que no borra
el contador.

## Desplegar en otro país

El firmware está preparado para Perú, y el despliegue previsto es en
Guatemala. Para instalar nodos en otro país hay que revisar todo lo de esta
tabla **antes** de grabarlos. Si se añade al
proyecto algo más que dependa del país, se apunta aquí.

| Qué | Dónde se cambia | Cómo |
|---|---|---|
| Desfase horario del país | Firmware: `OFFSET_PAIS_S` en `tiempo.h` (componente `tiempo`) | Horas respecto a UTC × 3600, con signo. Perú (UTC−5): `(-5 * 3600)`. Guatemala (UTC−6; sin horario de verano, por confirmar): `(-6 * 3600)`. Ejemplo, Bolivia (UTC−4): `(-4 * 3600)` |
| El mismo desfase en el servidor | Servidor: campo `desfase_s` del nodo en la tabla de nodos | El mismo valor en segundos (Perú: `-18000`; Guatemala: `-21600`). Si no coincide con el del firmware, el servidor calculará mal la hora de todas las medidas de ese nodo |
| Servidor NTP | Firmware: `SERVIDOR_NTP` en el componente `tiempo` (hoy `south-america.pool.ntp.org`) | Servidor NTP de la región del despliegue (por ejemplo, otro del `pool.ntp.org`). Tiene que ser un servidor NTP de verdad: uno que no lo sea hace fallar la sincronización (con la SIM7600G no se ha probado qué código da). La zona del CNTP es siempre 0 (UTC) |
| Red móvil | Tarjeta SIM y firmware: `APN_RED`, `USUARIO_APN` y `CLAVE_APN` en `tarea_transmision.c` (hoy Claro Perú: `claro.pe`, `claro`, `claro`) | SIM de un operador local, con su APN, usuario y contraseña. Comprobar qué tecnología hay en la zona y que el módem de la placa admite sus bandas: SIM7600G: GSM 850/900/1800/1900, WCDMA B1/B2/B4/B5/B6/B8/B19 y LTE FDD B1/B2/B3/B4/B5/B7/B8/B12/B13/B18/B19/B20/B25/B26/B28 (SIMCom, Hardware Design V1.00, tabla 1, que sigue con más bandas LTE sin revisar). SIM7000G Cat-M1 en B1/B2/B3/B4/B5/B8/B12/B13/B18/B19/B20/B26/B28/B39 (Hardware Design V1.07), además de GSM/GPRS. En Perú, con la T-SIM7000G y en los sitios probados, solo había 2G; con la T-SIM7600G se registró en LTE (banda 28, y también la 2) en el banco |
| Servidor de datos | Firmware: `DOMINIO_SERVIDOR` y `RUTA_MEDIDAS` en `tarea_transmision.c` | Dominio (`http://dominio`, máx. 64 caracteres) y ruta de la API que recibe las medidas. El nodo debe estar dado de alta y activo en esa plataforma, o el servidor responde 403 |
| Idioma de la pantalla | Firmware: `estado_sistema.c` (`estado_sistema_texto`, `estado_sistema_accion`) y `tarea_pantalla.c` | Los mensajes están en español. Cada acción cabe en 23 caracteres. La fuente admite acentos y ñ (Latin-1), no otros alfabetos |

**Limitación: solo países sin horario de verano.** El desfase es fijo. En
un país que cambia la hora dos veces al año (por ejemplo España o la mayor parte de Chile),
las medidas quedarían con una hora de error durante la mitad del año. Para
esos países hace falta un cambio de diseño en el firmware, todavía no
hecho.

Después de cambiar el firmware, grabar con `idf.py -p COMx flash`. Si el
nodo es nuevo, seguir \"Preparar un nodo antes de llevarlo al campo\"
completo.

## Diagnóstico en pantalla

Dos páginas que rotan cada 5 s, repintadas cada segundo. La primera línea
de las dos es el reloj (día/mes y hora con segundos) y el ID del nodo: si
los segundos se quedan parados, el firmware está colgado.

```
16/10 16:41:10 ID:AC3D04     16/10 16:41:15 ID:AC3D04

NPK  84.0 117.0 235.0        Claro GSM -60dBm
OD   8.6 27.0 !16:20         IP 100.74.207.3
  OD: revisar cable/12V      ENVÍO OK 16:41
pH   7.7 27.1

                             SD OK, guardado 16:41
```

Página 1: un sensor averiado conserva sus últimos valores buenos, marcados
con la hora a la que se tomaron, y añade debajo la acción concreta a
realizar.

Página 2: operador, tecnología (`GSM`, `WCDMA` o `LTE`) y señal de la red
móvil; dirección IP (`IP --` sin conexión de datos); resultado del último
envío y, si hay algo que
se pueda arreglar en el sitio, la acción debajo (ver la tabla de `tx`).
Si un envío falla, aparece la hora del último envío correcto, por ejemplo:

```
SIN RED !16:20
  revisar antena
```

La línea de la SD dice la hora del último guardado correcto. Si la tarjeta
falla, muestra el fallo con esa hora y debajo qué hacer, por ejemplo:

```
SD NO DETECTADA !16:20
  meter o cambiar SD
```

`!--:--` significa que no se ha guardado (o enviado) nada desde que se
encendió el nodo.

Estado de la hora (primera línea y la siguiente de la página 1):

| Pantalla | Significado | Qué hacer |
|---|---|---|
| Reloj normal | Hora válida | — |
| Reloj y `  hora sin sincronizar` | Hora caducada: el RTC sigue contando y se usa, pero hace más de ~8 h que no se sincroniza | Nada: se arregla solo cuando haya GNSS o red. La causa sale en la página 2 |
| `-- SIN HORA -- ID:…` y `  esperando hora (red)` | El RTC contesta, pero la hora aún no es fiable (nodo nuevo o pila agotada) | Esperar a la primera sincronización; comprobar antenas |
| `-- SIN HORA -- ID:…` y `  RTC no contesta` | El RTC no responde | Revisar el módulo RTC y su cableado |

## Convención de tiempo

El RTC y cualquier referencia externa (GNSS, NTP) trabajan siempre en UTC.
El timestamp de cada medida es UTC + `OFFSET_PAIS_S`, es decir, la hora
local del país de despliegue, como `uint32_t` en segundos desde 1970.
Perú: −5 h, sin horario de verano. Para otro país, ver \"Desplegar en
otro país\".

### Hora y sincronización

Hoy, un nodo con SIM (el gateway del despliegue previsto) pone en hora el
DS3231 solo, con dos fuentes de UTC:

- **GNSS** (preferente): en el primer arranque de un nodo nuevo y después
  cada 2 días. Espera el fix hasta 90 s (en frío, en interior, se midieron
  ~71 s con la T-SIM7000G; en caliente, menos de 5 s; con la T-SIM7600G,
  en interior, un fix a los 81 s y dos intentos sin fix a los 90 s). Siempre
  escribe el RTC.
- **CNTP** (respaldo, por la red móvil): si el GNSS no consigue fix, en el
  mismo ciclo; y después cada 4 h desde la última sincronización correcta.
  Solo escribe el RTC si no tenía hora válida o si la diferencia con el
  servidor es de 2 s o más; si no, solo renueva la marca de sincronización.
  Un CNTP fallido no guarda nada y se reintenta en el ciclo siguiente. En la
  SIM7600G, `+CNTP: 0` es éxito pero no trae la hora: se lee después con
  `AT+CCLK?` (la zona va en cuartos de hora).

Las marcas de la última sincronización (`t_sync`, `t_gnss`) están en la
memoria interna y sobreviven a los reinicios.

El estado de la hora de cada medida va en la columna `rtc`:

| `rtc` | Caso | `ts` | Archivo |
|---|---|---|---|
| 1 | Válida: sincronizada hace menos de 28 571 s (~7,9 h) | Hora del RTC | Del día |
| 10 | Caducada: más de 28 571 s desde la última sincronización, pero el oscilador no se ha parado | Hora del RTC | Del día |
| 9 | No fiable: oscilador parado (OSF), nunca sincronizado o hora incoherente | 0 | `_SINHORA` |
| 4 | El RTC no contesta | 0 | `_SINHORA` |

28 571 s es el tiempo en que un DS3231 con 3,5 ppm acumula 0,1 s de error.
Es un criterio propio para marcar la hora como caducada, no un requisito
del sistema. Una hora caducada se sigue usando porque el DS3231 deriva
poco (~0,3 s al día), pero ya no tiene la exactitud garantizada: quien
analice los datos distingue esas medidas por `rtc` = 10.

La medida que se toma mientras el nodo espera la sincronización sale con
`ts` = 0 (se sella antes de sincronizar); las siguientes ya llevan hora.

#### Previsto para los nodos sin SIM (no implementado)

Un nodo sin SIM no tiene fuente de UTC propia: su referencia es el
gateway, no UTC. Corrige su DS3231 con las marcas de tiempo que le llegan
en el acuse de recibo de cada envío por LoRa, y la corrección se aplica al
ciclo siguiente. Si el acuse no llega, el nodo mide igual y sigue con su
DS3231.

Los ciclos de todos los nodos empiezan en múltiplos del periodo de UTC
(rejilla común, ya implementada en el gateway; ver \"Ciclo y gestión de
energía\"): el nodo despierta antes, espera a ese segundo en su DS3231 y
entonces mide. Así el sello de tiempo de un mismo ciclo coincide
entre nodos aunque sus relojes tengan diferencias de menos de un segundo.

No se fija una cota numérica de error, ni entre nodos ni frente a UTC: se
acepta el que resulte del mecanismo.

## Compilación

Proyecto estándar ESP-IDF v6.1 (target `esp32`, el mismo en las dos
placas). Desde un entorno ESP-IDF:

```
idf.py build
idf.py -p COMx flash monitor
```

Tras añadir un componente nuevo, ejecutar antes `idf.py reconfigure`.

Abrir el monitor reinicia la placa. Para ver el log sin reiniciarla:
`idf.py -p COMx monitor --no-reset`.

### Configuración del proyecto (menuconfig)

La configuración de ESP-IDF está en dos archivos del repositorio:
`sdkconfig` (completa, generada por menuconfig) y `sdkconfig.defaults`
(solo las opciones que el nodo cambia respecto a los valores por
defecto). Quien clona el proyecto ya tiene la configuración y no
necesita abrir menuconfig. Al cambiar una opción en menuconfig, ejecutar
después `idf.py save-defconfig` y guardar los dos archivos juntos. Al
pasar a otra versión de ESP-IDF, borrar `sdkconfig` y compilar: se
regenera a partir de `sdkconfig.defaults`. Esta tabla dice qué opciones
necesita el nodo y por qué.

menuconfig se abre en el ordenador, **sin la placa conectada**: edita
`sdkconfig`, y los cambios llegan a la placa al compilar y grabar.
Se abre con `idf.py menuconfig` (o el icono de engranaje \"SDK
Configuration Editor\" de la extensión ESP-IDF). Se navega con las flechas,
`S` guarda y `Q` sale. Después, `idf.py build`.

| Opción (ruta en menuconfig) | Valor | Por qué |
|---|---|---|
| Serial flasher config → Flash size | **4 MB** | Es la flash real del ESP32-WROVER-B (T-SIM7000G). La unidad `9441F4` de la T-SIM7600G (WROVER-E) tiene 16 MB: el firmware se compila para 4 MB y ESP-IDF avisa al arrancar, sin efecto. Con 2 MB el firmware funciona, pero ESP-IDF avisa al arrancar y solo usa la mitad |
| Partition Table → Partition Table | **Custom partition table CSV** (`partitions.csv`) | Dos slots de aplicación (`ota_0`, `ota_1`) para la actualización remota. **No mover ni encoger `nvs`** (0x9000, 0x6000): el nodo perdería el contador `seq` |
| Bootloader config → Application Rollback → Enable app rollback support | **Activada** | Una versión nueva solo se queda si su primer envío da HTTP 200; si no, el nodo vuelve solo a la anterior. **No activar** *anti-rollback* ni nada del menú *Security features*: queman eFuses y no tiene vuelta atrás |
| Component config → Hardware Settings → Chip revision → Minimum Supported ESP32 Revision | **Rev v0.0** (por defecto) | Hay placas con chips de revisión antigua (v1.0) y moderna (v3.1). Con el mínimo en v0.0 el firmware arranca en todas; con un mínimo mayor que el del chip (p. ej. v3.0 en una placa v1.0), el bootloader se niega a arrancar (`Image requires chip rev >= v3.0`) |
| Component config → ESP PSRAM → Support for external, SPI-connected RAM | **Desactivada** (por defecto) | El firmware no necesita la RAM externa. Pendiente de decisión definitiva |
| Component config → FAT Filesystem support → Long filename support | **Activada** (cualquier modo salvo \"No long filenames\") | Los archivos de la SD tienen nombres largos (`125010_2026-09-29.csv`). Sin esto no se pueden crear |

Si la placa no entra en modo de grabación (y la microSD ya está
fuera): unir IO0 con GND con un cable, pulsar RST, soltarlo, quitar el
cable y grabar.

Al arrancar, el log muestra la hora del RTC y sus registros de control y
estado, antes de escribir nada: `0Eh=0x1C (EOSC=0), 0Fh=0x08 (OSF=0)` es lo
normal. Con OSF = 1 el oscilador se paró (pila agotada o quitada): el nodo
no escribe nada en el RTC al arrancar, las medidas salen con `rtc` = 9 y
`ts` = 0, y la primera sincronización (GNSS o red) le devuelve la hora.

## Limitaciones conocidas

- El timestamp marca el **inicio del ciclo de muestreo**, no el instante
  exacto de cada medida: con tres sensores y timeouts de 1 s, la
  desviación puede llegar a 3 s. Error aceptado por diseño, también para
  el despliegue con varios nodos: los sensores de un ciclo se leen en
  instantes distintos y el sello es el del inicio del ciclo.
- El periodo definitivo no está decidido (menor de 1 h; 600 s provisional
  para el despliegue y 180 s en el código de las pruebas con la T-SIM7600G).
  Con periodos largos, el margen de despertar de 15 s puede
  quedarse corto por la deriva del oscilador RC (ver \"Ciclo y gestión de
  energía\").
- Deep sleep validado en banco con las dos placas, alimentado por USB.
  Consumo medido (ver \"Tiempos y consumo\"). Sin medir: presupuesto solar,
  el consumo del GNSS y los sensores tras despertar (NPK y pH no estaban
  conectados).
- La hora tiene resolución de 1 s. Con GNSS el error frente a UTC es de
  decenas de ms más el retardo del aviso del módem (sin medir); con CNTP
  solo, la hora llegaba atrasada entre 0,3 y 1,3 s (medido con la
  SIM7000G; con la SIM7600G, que lee la hora con `CCLK`, sin medir).
- El electrodo de oxígeno disuelto necesita 4 h de polarización tras
  cualquier corte de alimentación antes de dar medidas fiables.
- El NPK tarda hasta 10 s en estabilizarse al alimentarlo: la primera
  lectura después de conectarlo no es fiable.
- Transmisión: sin seguridad (HTTP sin clave ni cifrado) y el reenvío de
  lo que falle no está hecho.
- Sin actualización remota en `main`: cada cambio de firmware exige grabar por
  cable. La OTA está probada en la rama `ota-prueba` (ver \"Actualización
  remota del firmware (OTA)\"). Un nodo grabado con la tabla de particiones
  actual no podrá recibirla nunca.
- La T-SIM7000G se registra en GSM donde no hay LTE-M (todos los sitios
  probados), con picos de 2 A. La T-SIM7600G se registró en LTE en el banco;
  en 2G o 3G, la activación del contexto (`AT+CGACT`) no se ha probado.
- Si el módem deja de contestar, el nodo sigue midiendo y guardando en la
  microSD (`MODEM NO CONTESTA` en pantalla) y lo vuelve a intentar en el
  ciclo siguiente. Con la SIM7000G se vio dos veces un cuelgue en
  `AT+SHCONN` (70 s) sin causa determinada. `modem_apagar` no distingue un módem apagado de uno
  colgado ni usa el pin STATUS, así que el pulso de encendido siguiente
  podría apagarlo.
- El desfase horario es fijo: el nodo no sirve tal cual en países con
  horario de verano (ver \"Desplegar en otro país\").
- Conexión de datos de la SIM7600G: el APN se busca con `strstr` en la
  respuesta de `AT+CGDCONT?`, que recorre todos los contextos y acepta
  coincidencias parciales, así que el contexto 1 podría conservar un APN
  distinto sin que el nodo lo corrija. Además, `AT+CGAUTH` solo se envía
  cuando se reescribe el APN: si se cambian el usuario o la clave sin
  cambiar el APN, no se aplican. Hay que tenerlo en cuenta al probar con la
  SIM de Guatemala.
- `HTTPDATA` usa `MODEM_HTTPDATA_TIEMPO` = 1000. La definición del manual
  V3.00 dice segundos (10–65535), pero su ejemplo (10000) y el de la App
  Note de HTTP(S) V3.00 (1000) sugieren milisegundos: la unidad no está
  aclarada y no se ha medido.
- Sin probar con la T-SIM7600G: GNSS en frío tras `AT+CPOF`, un servidor que
  acepta la conexión y no contesta (si se suman `CONNECTTO` de 40 s y
  `RESPTO` de 30 s), CNTP con un servidor que no responde, la causa de
  `+CME ERROR: 10` y qué da `AT+CCLK` sin zona válida.
