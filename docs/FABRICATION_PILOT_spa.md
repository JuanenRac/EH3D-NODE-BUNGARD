# EH3D-NODE-BUNGARD: piloto de fabricación

[English](FABRICATION_PILOT.md) · **Español** · [Deutsch](FABRICATION_PILOT_deu.md) · [Français](FABRICATION_PILOT_fra.md) · [Italiano](FABRICATION_PILOT_ita.md) · [日本語](FABRICATION_PILOT_jpn.md) · [中文](FABRICATION_PILOT_zho.md) · [Português](FABRICATION_PILOT_por.md)

> **Nada de esto se ha probado en una placa ni en una máquina. El lote que vuelve es simulado.**

Un solo proyecto `.eh3d` lleva este nodo desde sus fuentes hasta los resultados de un lote: las ramas `code` (fuentes de la versión), `firmware` (las imágenes compiladas, sus direcciones y las órdenes de esptool), `assembly`, `test` (la autoprueba y la lista de comprobación física) y `product`.

## 1. Crear el paquete

Hace falta Python 3.12 o posterior, git, este repositorio con sus etiquetas de versión, la carpeta de una versión compilada (`dist/release-0.2.0`) y el programa `eh3d-project` de [EH3D-COMMON](https://github.com/JuanenRac/EH3D-COMMON). El piloto solo incluye la placa `s3-eth`. Desde la raíz del repositorio:

```powershell
py -3 -I tools\fabrication_pilot.py --project-tool C:\path\eh3d-project.exe --dist dist\release-0.2.0 --out ..\bungard-pilot
```

El guion no compila, no graba y no envía nada. La carpeta de salida debe estar vacía y fuera del repositorio. Se detiene si una imagen del paquete no es el archivo de `dist/` según su SHA-256.

| Archivo | Qué es |
|---|---|
| `pilot.eh3d` | El proyecto del propietario, con los resultados del lote simulado importados |
| `factory.eh3d` | Paquete firmado del perfil `ems`: `firmware`, `assembly`, `test`, `product`; sin fuentes |
| `return.eh3d` | Lo que devuelve la fábrica (simulado) |
| `PILOT_REPORT.txt` | SHA-256 de las imágenes y lo que salió y volvió |
| `keys/` | Claves de firma de prueba, sin contraseña |

Las claves son de usar y tirar. No use nunca las claves de las versiones y borre la carpeta al terminar. Una devolución sin la clave de la fábrica se rechaza; el guion lo comprueba.

## 2. Prueba física (F-1), pendiente

Es la prueba en una placa real. **No** se ha hecho. Use solo lo que trae el paquete, en un ordenador sin este repositorio:

1. Comprobar el paquete: `eh3d-project verify factory.eh3d --require-project-signature --pubkey owner.key.pub`.
2. Sacar el firmware y el plan de pruebas: `eh3d-project extract-branch factory.eh3d firmware fw` y `eh3d-project extract-branch factory.eh3d test test`.
3. Tomar una placa ESP32-S3-ETH nueva sin nada conectado. Seguir `fw/esptool_steps.txt`: buscar el puerto, grabar, verificar, pulsar RESET.
4. Abrir la consola serie USB (115200), crear el administrador con el código de puesta en marcha y poner el token de acceso. La versión mostrada debe ser la del paquete.
5. Ejecutar la autoprueba de solo lectura: `python test/selftest.py --host NODE --token TOKEN`.
6. Solo con el cableado de los pasos de montaje, sin herramienta y con la parada de emergencia a mano: ejecutarla con `--active` y seguir `test/HARDWARE_CHECKLIST.md`.
7. Escribir el lote: `lots/<lot>/lot.json`, `units.jsonl` e `issues.jsonl` con lo que pasó de verdad (códigos de operario y puesto, nunca nombres), meterlo en una copia del paquete con `fabrication create ... production`, exportarlo con `--profile return` y su propia clave, e importarlo con `import-results`.

## 3. Límites

**Bloqueo conocido:** con las imágenes de la versión 0.2.0 el guion se detiene en la rama `firmware`. `eh3d-project` responde `the file holds a private key`, porque la biblioteca TLS que va dentro de las imágenes contiene los textos de cabecera PEM (no llevan ninguna clave). Hasta que EH3D-COMMON los distinga, no se puede crear un paquete con las imágenes reales. El resto del recorrido se ejecutó con imágenes inventadas.

Las imágenes son las de la versión indicada, así que los cambios de `main` posteriores no van en el paquete. El paso `verify` solo demuestra que la flash contiene el archivo. Las firmas de las imágenes van incluidas, pero grabar por cable no las comprueba. El cableado está en [WIRING_AND_FLASHING_spa.md](WIRING_AND_FLASHING_spa.md).
