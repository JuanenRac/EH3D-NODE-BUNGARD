# EH3D-NODE-BUNGARD: manual de usuario

[English](USER_MANUAL.md) · **Español** · [Deutsch](USER_MANUAL_deu.md) · [Français](USER_MANUAL_fra.md) · [Italiano](USER_MANUAL_ita.md) · [日本語](USER_MANUAL_jpn.md) · [中文](USER_MANUAL_zho.md) · [Português](USER_MANUAL_por.md)

**[Guía de cableado y grabación](WIRING_AND_FLASHING_spa.md)**

Firmware para un ESP32-S3 que ocupa el lugar del PC en el puerto RS-232 de la unidad de control de una taladradora y fresadora Bungard CCD. Un programa se conecta por TCP con un token, arma la máquina y envía los bytes de un movimiento; el nodo los encola y los envía al ritmo de la línea (38400 baudios 8N1). Además lee las lámparas de la máquina, gobierna un husillo y sirve un panel web. No planifica movimientos ni guarda trabajos propios.

Estado: las reglas se prueban en un ordenador y las imágenes compilan. **Nunca se ha grabado ni ejecutado en una placa, ni conectado a una máquina.**

## Cableado

**Todos los pines y conexiones siguientes son los que define el código. Ninguno se ha comprobado en una placa real: considérelos sin confirmar y verifíquelos con el esquema de su placa y con un polímetro.**

El nodo es el extremo DTE de un cable DB9 directo (no null-modem). **Un pin del ESP32 es de 3,3 V y el RS-232 ronda ±12 V: no los conecte nunca directamente.** Use un conversor MAX3232 alimentado a 3,3 V. Los pines 7 y 8 están unidos dentro de la unidad de control; el 2 y el 6 no se cablean.

| DB9 | Señal | GPIO |
|---|---|---|
| 3 | TXD | 17 |
| 4 | DTR | 15 |
| 1 | DCD | 16 |
| 9 | RI | 21 |
| 5 | GND | GND |

| Señal | GPIO | Significado |
|---|---|---|
| HOME X / Y / Z | 1 / 2 / 7 | Eje sobre su final de carrera. |
| ENABLE / TOOL | 8 / 38 | Máquina activa; herramienta (nunca se ha visto encendida). |
| Spindle PWM | 4 | PWM de 2000 Hz hacia un conversor PWM a 0-10 V. |
| Run FWD / REV | 5 / 6 | Giro adelante y atrás, nunca ambos a la vez. |
| E-stop | — | Sin pin por defecto en las placas S3; elíjalo en los ajustes. |
| RS-485 TX/RX/DE | — | Solo para `spindle.drive = modbus`; sin pines por defecto en las placas S3. |

- Lea cada lámpara a través de un transistor (10 k a la base de un NPN, colector al pin): una lámpara encendida pone el pin a nivel bajo. No ponga el LED de un optoacoplador directamente sobre una lámpara.
- No conecte nunca un pin directamente a la entrada del variador: use transistor, optoacoplador o relé, con una resistencia que lo mantenga apagado mientras el chip se reinicia. Masa común con el conversor y el variador.
- El botón de paro debe tener dos contactos: uno corta la línea de marcha del husillo y la de habilitación sin ningún microcontrolador (una placa portadora que solo existe como diseño), el otro llega al nodo como lazo normalmente cerrado a masa desde una entrada protegida.
- Placas: `s3-eth` (Waveshare ESP32-S3-ETH, W5500 en GPIO 9-14), `s3-wifi` (ESP32-S3-WROOM-1 N16R8). `p4-eth` es experimental, tiene otra tabla de pines y sus salidas de máquina quedan apagadas hasta activar `pinout.enabled`.

## Puesta en marcha

1. Obtenga la imagen de su placa (`s3-eth` o `s3-wifi`) de la release o constrúyala con ESP-IDF 5.5.5. `-complete.bin` se graba en la dirección 0 por cable; `-app.bin` es la que admite el panel. Ninguna imagen se ha grabado aún en una placa.
2. En la página Máquina ponga el token de acceso del enlace de control (8 a 64 caracteres imprimibles). Sin él el nodo rechaza ser controlado.
3. Un nodo sin usuarios abre la red Wi-Fi `EH3D-SETUP-xxxxxx`. Su contraseña es el código de configuración, que solo aparece en la consola USB (se repite cada 15 s).
4. Conéctese a ella, abra `http://192.168.4.1/`, introduzca el código y cree el administrador.
5. Configure la conexión (cable o la Wi-Fi a la que unirse) y el nombre del nodo.

Mantener BOOT 8 s dentro de los primeros 30 s tras encender borra ajustes y usuarios.

## Panel web

HTTP en el puerto 80 y HTTPS en el 443 con un certificado que el propio nodo genera (modo `http`, `both` o `https`; por defecto `both`). Ocho idiomas. Roles: administrador (todo) y lector (solo lee). Las contraseñas erróneas se frenan y se rechazan las peticiones desde redes no permitidas (`admin_sources`).

| Página | Significado |
|---|---|
| Status | Enlace, cola, lámparas, líneas de entrada, husillo; la única acción sobre la máquina es el **botón de parada** (cualquiera con sesión iniciada). La página avisa cuando la entrada de parada está pulsada y cuando el variador del husillo no responde. |
| Machine | Cuatro tarjetas: Enlace, Unidad de control, Lámparas, Husillo. Pines, puerto y cola se aplican tras reiniciar. |
| Network | Ethernet o Wi-Fi, DHCP o dirección fija, nombre de equipo, punto de acceso, redes de reserva. |
| Users | Crear, cambiar y borrar usuarios y roles; cambiar la propia contraseña (8 a 64 caracteres). |
| Firmware | Las dos ranuras de firmware; subir una imagen, instalar desde la release de GitHub, cambiar o copiar ranura. |
| Log | El registro del nodo. |
| System | Reinicio, borrado de fábrica, reinicio periódico, zona horaria y NTP, exportar e importar ajustes (la exportación contiene secretos: guárdela en privado). |
| Help | Un tema de ayuda por cada página. |

**Algunas cosas piden la contraseña otra vez.** La sesión abierta no basta para: crear un usuario, cambiar cualquier contraseña (también la propia), hacer administrador a alguien, restablecer el nodo de fábrica ni cambiar la entrada de parada (`estop.*`), lo que envían una parada y un reinicio (`stop.*`), los pines y su cableado (`pinout.enabled`, `uart.*`, `lamps.*`, `spindle.*`, `rs485.*`, `vfd.*` salvo `poll_ms`), los límites de silencio, vaciado y freno de tokens del enlace (`idle_ms`, `max_drain_s`, `max_bad_hellos`, `brake_*`), o activar `link.allow_open`, `link.allow_plain_token`, `link.finish_on_loss` o `update.allow_unsigned_upload`. El nodo pide la contraseña de quien ha iniciado sesión y la comprueba él mismo (`password_again` en el cuerpo de la petición; `current` al cambiar la contraseña propia). Las contraseñas erróneas cuentan para el mismo límite que el inicio de sesión, y la contraseña nunca se guarda ni se registra. También la piden exportar la configuración (el archivo lleva los secretos; `POST /api/v1/config/export`), borrar un usuario, cambiar el token de acceso (`link.token`) y cambiar un ajuste de red (`uplink`, `ip.*`, `ap.*`, `sta.*`, `node.id`, `node.hostname`, `web.*`, `link.port`). La parada de la máquina nunca la pide. Los demás ajustes se guardan como antes, igual que quitar un permiso. También la pide al activar `update.server_enabled` y al cambiar `update.server_key`.

## Interfaces

Enlace de control: una conexión TCP, puerto 5800, tramas `0xB5 | tipo | longitud | carga | CRC-16`. La conexión no va cifrada; el token se demuestra por HMAC y nunca se envía, y cada trama va sellada con un contador. Un programa cada vez.

| Trama | Significado |
|---|---|
| `0x0A HelloMac` | Inicio de sesión: HMAC-SHA256 del nonce del Challenge. |
| `0x0B Sealed` | Toda trama posterior, con contador y etiqueta. |
| `0x02 Arm / 0x03 Disarm` | Permitir o dejar de permitir movimientos; Disarm vacía la cola. |
| `0x05 Write` | Bytes para la unidad de control, solo armado. |
| `0x06 Abort` | Vacía la cola, apaga drivers y husillo, desarma. |
| `0x07 Ping` | Mantiene viva una sesión armada. |
| `0x08 Spindle` | Velocidad y sentido, opcionalmente al final de la cola. |
| `0x09 StopOnHome` | Vaciar la cola al encenderse la lámpara HOME de los ejes elegidos. |
| `0x81-0x86` | Info, Status (cada 200 ms), Rx, Error, HomeSeen, Challenge. Detalles en PROTOCOL.md. |

API del panel (requiere usuario identificado). Nunca mueve la máquina; `machine/stop` solo la detiene.

```text
GET  /api/v1/session status wifi/scan config machine machine/status machine/pins users log ota/progress ota/copy ota/check
POST /api/v1/setup login logout users config/export reboot factory-reset time machine/stop ota ota/signature ota/switch ota/copy ota/install ota/check
PUT  /api/v1/config machine account users/{name}
DELETE /api/v1/users/{name}
```

**Actualización enviada por EH3D-SERVER** (apagada de fábrica): `GET /api/v1/server-update` y `POST /api/v1/server-update/image`, sin inicio de sesión. Cada petición lleva una prueba hecha con la clave de este nodo y un número de un solo uso. La imagen solo se instala con la firma de las releases, para esta placa y más nueva, y se rechaza con la máquina armada. En el modo `https` estas dos rutas responden solo por HTTPS: registra el nodo en EH3D-SERVER con el esquema `https` y confirma la huella de su certificado. Solo probado en un ordenador.

## Ajustes

Se editan en el panel y se guardan en flash. Las claves cuelgan de `machine.`.

| Clave | Por defecto | Significado |
|---|---|---|
| `stop.drop_tx_fifo` | `off` | Una parada vacía la FIFO de transmisión antes de `0xC0` (no probado en placa; pide la contraseña; se aplica al reiniciar). |
| `stop.safe_state_on_restart` | `off` | `0xC0` al arrancar el nodo y antes de reiniciarlo (no probado en placa; pide la contraseña; se aplica al reiniciar). |
| `link.port` | `5800` | Puerto TCP del enlace de control. |
| `link.token` | — | Token de acceso, solo escritura. |
| `link.allow_open` | `off` | Aceptar control sin token (solo banco). |
| `link.allow_plain_token` | `off` | Aceptar también el token en claro. |
| `link.idle_ms` | `3000` | Una sesión armada en silencio este tiempo se detiene. |
| `link.hello_timeout_ms` | `5000` | Se cierra una conexión sin Hello válido. |
| `link.max_bad_hellos` | `5` | Hello erróneos antes de cerrar (0: sin límite). |
| `link.queue_bytes` | `262144` | Bytes que puede retener el nodo. |
| `link.finish_on_loss` | `off` | Si el programa desaparece, terminar el trabajo encolado en vez de parar. |
| `link.max_drain_s` | `600` | Tiempo máximo terminando solo, s. |
| `uart.rs232_inverted` | `on` | El conversor invierte las líneas de control. |
| `lamps.active_low` | `on` | Una lámpara encendida pone el pin a nivel bajo. |
| `spindle.max_rpm` | `24000` | Velocidad a señal máxima; 0: sin husillo. |
| `spindle.reverse_delay_ms` | `3000` | Tiempo parado antes de poder cambiar de sentido. |
| `spindle.dir_single` | `off` | Una línea de marcha y una de sentido. |
| `spindle.drive` | `analog` | `analog` o `modbus` (tramas sin confirmar). |
| `estop.enabled` | `off` | Leer la entrada de paro físico. |
| `pinout.enabled` | `on (s3) / off (p4)` | Interruptor general de los pines de máquina. |
| `selfcheck.enabled` | `on` | Autocomprobación del nodo. |
| `update.allow_unsigned_upload` | `off` | Aceptar una imagen subida sin firma (solo banco). |
| `update.server_enabled` | `off` | Aceptar una actualización enviada por EH3D-SERVER (pide la contraseña al activarla). |
| `update.server_key` | - | Clave que EH3D-SERVER creó para este nodo, 64 caracteres hexadecimales; solo escritura. |

## Seguridad y comportamiento de parada

- No se acepta nada antes de un inicio de sesión válido, ni bytes si no está armado.
- Una sesión armada silenciosa o caída (3 s) vacía la cola, envía `0xC0` (drivers apagados) y pone el husillo a 0, salvo que `finish_on_loss` esté activo.
- Hasta 128 bytes que ya estaban en la FIFO de transmisión (unos 33 ms) aún salen tras una parada. Con `stop.drop_tx_fifo` (o la opción de compilación `EH3D_STOP_DROPS_TX_FIFO`) activada, se descartan.
- Con `estop.enabled`, una pulsación o un cable roto detiene husillo, cola y drivers e impide armar hasta soltarlo. Viene desactivado.
- El husillo solo arranca armado, se limita a `max_rpm` y nunca invierte girando. No se aplica freno.
- El enclavamiento del husillo propio de la unidad de control se libera en cada parada tras haberlo arrancado; un nodo reiniciado no conoce su estado (sin confirmar en una máquina).
- El nodo solo ve los finales de carrera como lámparas; el referenciado depende de que la unidad de control detenga el eje.
- **Esto no es un sistema de seguridad.** El paro que protege a las personas debe cortar la máquina por sí mismo, sin firmware.

## Códigos de error

Trama de error (0x84) del enlace de control:

| Código | Significado |
|---|---|
| 1 | Sin sesión iniciada. |
| 2 | Token erróneo. |
| 3 | No armado. |
| 4 | Cola llena: espere sitio. |
| 5 | Trama errónea. |
| 6 | Control abierto rechazado. |
| 7 | Tiempo de inactividad agotado. |
| 8 | Sin salida de husillo. |
| 9 | Pare el husillo antes de invertir. |
| 10 | Husillo parado hace demasiado poco para invertir. |
| 11 | El nodo está terminando su trabajo. |
| 12 | Token enviado en claro; envíe la prueba. |
| 13 | Trama sellada con etiqueta o contador erróneos; conexión cerrada. |
| 14 | Trama en claro en una sesión sellada. |
| 15 | Paro de emergencia pulsado. |
| 16 | Bloqueado por el freno de tokens erróneos. |
| 17 | Se está instalando una imagen. |
| 18 | Alguien pulsó el botón de parada del panel: la máquina se detuvo y se desarmó. |

Códigos de autocomprobación (en `selfcheck_codes`; el veredicto es `ok`, `warn` o `fail`):

| Código | Gravedad | Significado |
|---|---|---|
| `BND-N01` | warn | La red no está activa. |
| `BND-S01` | warn | Sin token y control abierto apagado: control rechazado. |
| `BND-S02` | warn | Control abierto: cualquiera en la red puede mover. |
| `BND-S03` | info | Termina el trabajo si el programa se va. |
| `BND-S04` | warn | Tiempo de inactividad mayor que el límite. |
| `BND-Q01` | warn | Cola casi llena. |
| `BND-P01` | fail | Husillo por encima de la velocidad máxima. |
| `BND-P02` | info | Sin salida de husillo. |
| `BND-D01` | info | Terminando el trabajo que tiene. |
| `BND-C01` | info | Pines de máquina apagados. |
| `BND-C02` | warn | Tramas del variador RS-485 sin confirmar. |
| `BND-C03` | fail | El variador no responde: no se sabe si el husillo está parado. |
| `BND-E01` | warn | Pines activos y entrada de paro físico apagada. |
| `BND-U01` | warn | Se aceptan subidas sin firma (ajuste de banco). |

Rechazos del panel web:

| Código | Significado |
|---|---|
| `403 outside_network` | La petición viene de una red no permitida. |
| `403 forbidden` | Su rol no puede hacer esto. |
| `429 too_many_attempts` | Demasiadas contraseñas erróneas; espere `wait_s` segundos. |
| `403 password_again` | Esta acción pide la contraseña otra vez. |
| `403 wrong_password` | La contraseña repetida es incorrecta. |
| `invalid` | Algún ajuste es erróneo; `problems` nombra cada campo. |
| `422 would_lock_out` | La nueva lista de redes permitidas le dejaría fuera. |
| `409 not_newer` | La imagen no es más nueva que la que está en marcha. |
| `wrong_firmware` | La imagen es de otra placa, o no dice su placa (imagen antigua). |
| `409 machine_armed` | Un programa tiene la máquina armada: no se guardan ajustes y el reinicio espera. |

## Solución de problemas

| Síntoma | Qué revisar o hacer |
|---|---|
| No conoce el código de configuración. | Lea la consola USB; se imprime cada 15 s. |
| No se llega al nodo. | Tras 90 s sin dirección vuelve a abrir la red de configuración. Revise cable o Wi-Fi. |
| El programa es rechazado. | ¿Hay token? ¿Otro programa conectado? Vea el código de error. |
| Los ajustes no se guardan. | Desarme antes el programa (409 `machine_armed`). |
| La unidad de control ignora al nodo. | Revise el conversor, DTR y DCD, `rs232_inverted` y que el cable sea directo. TXD en reposo debe ser negativo en el DB9. |
| El husillo no arranca. | ¿Armado? ¿`max_rpm` mayor que 0? Alimentación del conversor, masa común, variador en control externo. |
| Una imagen nueva vuelve atrás sola. | Solo se confirma cuando el panel está activo y hay red; si no, el cargador regresa a la anterior. |

## Límites

- Una máquina, un husillo, un programa cada vez.
- El enlace y el panel en HTTP son para una red de taller de confianza, no para Internet.
- Los finales de carrera solo se ven como lámparas.
- Las tramas RS-485 del variador Huanyang HY02D223B salen de descripciones públicas y no están confirmadas.
- La subida por el panel comprueba firma y versión; una frecuencia mal puesta a mano en el variador puede dañar un husillo de 400 Hz.
- No hay Wi-Fi en el ESP32-P4.

## Sin probar en hardware

Todo lo que necesita hardware:

- Grabación, primera configuración y panel web en una placa.
- El enlace con una unidad de control real y cualquier movimiento de eje.
- Lámparas, husillo (analógico o RS-485), entrada de paro y terminar el trabajo al perder el programa.
- Actualización desde GitHub, vuelta atrás y la imagen `p4-eth`.

Antes del primer movimiento siga HARDWARE_CHECKLIST.md, sin herramienta y con una mano cerca del interruptor.
