# EH3D-NODE-BUNGARD: guía de cableado y grabación

[English](WIRING_AND_FLASHING.md) · **Español** · [Deutsch](WIRING_AND_FLASHING_deu.md) · [Français](WIRING_AND_FLASHING_fra.md) · [Italiano](WIRING_AND_FLASHING_ita.md) · [日本語](WIRING_AND_FLASHING_jpn.md) · [中文](WIRING_AND_FLASHING_zho.md) · [Português](WIRING_AND_FLASHING_por.md)

[Manual de usuario](USER_MANUAL_spa.md)

> **Nada de lo que se describe aquí se ha probado en una placa, un módulo ni una máquina.** Todo sale del código fuente, de sus ajustes y de los archivos publicados. Compruebe cada pin con el esquema de su placa y con un polímetro, quite la herramienta y tenga una mano en el interruptor general. Nada de esto es un sistema de seguridad.

*Traducción sin revisión de un hablante nativo; la referencia es la página en inglés.*

Este nodo ocupa el lugar del PC en el puerto RS-232 de la unidad de control de una máquina Bungard CCD. Detalle completo del cableado: [WIRING.md](WIRING.md).

## 1. Qué necesita

- Una placa ESP32-S3: **s3-eth** (Waveshare ESP32-S3-ETH, W5500, cable) o **s3-wifi** (ESP32-S3-WROOM-1 N16R8, solo Wi-Fi). 16 MB de flash y PSRAM octal. Cada imagen es para una sola placa.
- Un cable USB de datos y un ordenador con Python.
- Un conversor RS-232 MAX3232 alimentado a 3,3 V y un cable DB9 directo (no null-modem).
- Para las lámparas, cinco transistores NPN; para el husillo, un conversor de PWM a 0-10 V y dos relés u optoacopladores.

## 2. Placa y alimentación

Alimente la placa por USB-C o por su pin de 5 V; la placa Ethernet también admite PoE si lleva el módulo PoE. Nunca PoE y 5 V a la vez.

En el código existe un perfil `p4-eth` (ESP32-P4); es experimental y no se publica ninguna imagen suya. La placa portadora de [BOARD.md](BOARD.md) es un diseño en papel.

## 3. Cableado: entradas y salidas

El nodo es el extremo DTE del cable. **Un pin del ESP32 es de 3,3 V y el RS-232 ronda ±12 V: no los conecte nunca directamente.** Estos son los pines de fábrica de las placas S3; todos se cambian en el panel (página Máquina).

| Pin DB9 | Señal | GPIO | A través del MAX3232 |
|---|---|---|---|
| 3 | TXD | 17 | T1IN → T1OUT |
| 4 | DTR | 15 | T2IN → T2OUT |
| 1 | DCD | 16 | R1OUT ← R1IN |
| 9 | RI | 21 | R2OUT ← R2IN |
| 5 | GND | GND | GND |

| Señal | GPIO | Sentido |
|---|---|---|
| HOME X / HOME Y / HOME Z | 1 / 2 / 7 | entrada |
| ENABLE / TOOL | 8 / 38 | entrada |
| PWM de velocidad del husillo | 4 | salida |
| FWD / REV | 5 / 6 | salida |

- Los pines 7 y 8 del DB9 van unidos dentro de la unidad de control; el 2 y el 6 no se usan.
- Lámparas: ánodo de la lámpara → 10 kΩ → base de un NPN, emisor a masa, colector al pin. Una lámpara encendida pone el pin a nivel bajo. No ponga el LED de un optoacoplador directamente sobre una lámpara.
- Husillo: PWM (2000 Hz) al conversor 0-10 V y su salida a VI y ACM del variador. FWD y REV cierran FOR y REV contra DCM mediante relé u optoacoplador, nunca directamente; añada una resistencia de 10 kΩ que mantenga cada uno apagado mientras el chip arranca.
- Una las masas del nodo, los conversores y la máquina. Ponga `spindle.max_rpm` a 0 si no hay husillo.
- Antes del primer arranque coteje los parámetros del variador de [WIRING.md](WIRING.md) con su manual: una frecuencia errónea puede dañar el husillo.

## 4. Parada física

**La entrada de parada viene desactivada de fábrica** (`machine.estop.enabled` apagado y sin pin elegido en las placas S3). Hasta que la active, el nodo no lee ningún botón y el autodiagnóstico avisa con `BND-E01` mientras los pines de máquina estén activos. Para usarla:

1. Cablee un contacto **normalmente cerrado (NC)** entre un GPIO libre y masa, a través de un optoacoplador o una entrada protegida.
2. En el panel, página Máquina, active la parada de emergencia, elija el pin y deje desactivado *activa a nivel bajo*.
3. Guarde y reinicie. Pulsado o cable cortado = parada. Suelte el botón y vuelva a armar desde el programa.

- Con un contacto normalmente abierto (NO) active `estop.active_low`; entonces un cable cortado **no** se detecta.
- Un cable en cortocircuito a masa no se detecta.
- El botón debe cortar además el variador y la unidad de control **por sí mismo**, con un segundo contacto y sin microcontrolador. La entrada del nodo nunca es la única parada.

## 5. Grabación del firmware

Las órdenes siguientes usan el archivo `s3-eth`. Para la placa Wi-Fi cambie `s3-eth` por `s3-wifi`.

Descargue `eh3d-node-bungard-0.2.2-s3-eth-complete.bin` y `eh3d-node-bungard-0.2.2-s3-eth-complete.bin.sha256` en una misma carpeta desde la [última release](https://github.com/JuanenRac/EH3D-NODE-BUNGARD/releases/latest) (0.2.2 al escribir esto; use los nombres más recientes).

Compruebe la descarga en PowerShell. Los dos valores deben ser iguales; si no, no use el archivo.

```powershell
(Get-FileHash .\eh3d-node-bungard-0.2.2-s3-eth-complete.bin -Algorithm SHA256).Hash.ToLower()
Get-Content .\eh3d-node-bungard-0.2.2-s3-eth-complete.bin.sha256
```

Instale esptool, conecte la placa con un cable USB de datos y busque su puerto en el Administrador de dispositivos (`COM5` es un ejemplo). Si el puerto no aparece, mantenga BOOT, pulse RESET y suelte BOOT. `flash_id` debe responder antes de grabar nada.

```powershell
py -m pip install esptool
py -m esptool --chip esp32s3 -p COM5 flash_id
py -m esptool --chip esp32s3 -p COM5 write_flash 0x0 eh3d-node-bungard-0.2.2-s3-eth-complete.bin
```

El archivo `-complete.bin` se graba en la dirección `0x0` y **borra los ajustes y usuarios guardados**. El `-app.bin` es solo para la página Firmware del panel, con el nodo ya funcionando.

Los archivos `.sig` son las firmas que el firmware comprueba en sus propias actualizaciones; la grabación por cable no las comprueba, así que compruebe el SHA-256.

### Imágenes sin marca de placa y recuperación por cable

A partir de la versión siguiente a la 0.2.0, el nodo rechaza toda imagen de firmware que no diga su placa (`wrong_firmware`): un fichero enviado desde el panel, una versión de GitHub, una imagen enviada por EH3D-SERVER y el arranque de la otra ranura. **Las imágenes ya publicadas (hasta la 0.2.0) no llevan marca y se rechazan**, así que un nodo con el firmware nuevo no puede volver a ellas desde el panel. Un nodo con un firmware anterior se actualiza al nuevo como siempre.

Para volver a una imagen antigua, o recuperar un nodo que no se puede actualizar por la red, usa el cable: graba el `-complete.bin` de tu placa con las órdenes de arriba (`write_flash 0x0`). El cable no comprueba la marca. Sobrescribe los ajustes y usuarios guardados, así que exporta antes los ajustes si el nodo aún responde. No probado en una placa.

## 6. Primer arranque

El registro y el código de instalación salen por el **puerto USB nativo** del chip (GPIO 19/20), a 115200 baudios, en cualquier monitor serie. En una placa con dos tomas USB use la nativa, no la del puente USB-serie.

1. Abra el monitor serie y reinicie la placa. Mientras no haya usuario, el código de instalación se escribe cada 15 segundos.
2. Conéctese a la red Wi-Fi `EH3D-SETUP-xxxxxx`; su contraseña es ese código.
3. Abra `http://192.168.4.1/`, escriba el código y cree el administrador.
4. Elija la vía de acceso (cable o la Wi-Fi a la que unirse) y el nombre del nodo.
5. En la página Máquina ponga el token de acceso del enlace de control (8 a 64 caracteres imprimibles). Sin él el nodo rechaza ser controlado.

Mantener BOOT 8 segundos dentro de los primeros 30 segundos tras dar corriente borra ajustes y usuarios.

## 7. Cómo comprobarlo

- El registro serie muestra el nombre `EH3D-NODE-BUNGARD` y la versión; la página Firmware del panel muestra la misma.
- Antes de conectar la máquina: en el DB9, TXD en reposo debe ser negativo.
- Página Estado: las lámparas HOME cambian cuando los ejes están en sus finales de carrera.
- Con la parada activada: pulse el botón y después suelte uno de sus cables; ambos deben mostrar parada y el armado debe rechazarse.
- Autoprueba de solo lectura desde un ordenador, en una copia del repositorio:

```powershell
python tools/selftest.py --host NODE --token TOKEN --user admin --password PASS
```

Con `--active` gira el husillo y cronometra las paradas: solo sin herramienta. Siga [HARDWARE_CHECKLIST.md](HARDWARE_CHECKLIST.md); si falla un paso de parada, no ejecute trabajos.

## 8. Lo que no se sabe

- El pinout completo de la unidad de control en eurocard y de su tarjeta de interfaz, más allá de las señales del DB9 y los ánodos de las lámparas citados.
- Las tramas del variador Huanyang HY02D223B por RS-485: escritas a partir de descripciones públicas y sin confirmar. Mantenga `spindle.drive = analog`.
- Si esos pines están libres en el conector de su placa y cuánto puede dar la fuente de 5 V de la caja.
