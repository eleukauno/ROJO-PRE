# ROJO PRE (111)


**Novedad:** ventana escalable. Arrastrá la esquina de abajo a la derecha (60 % a 200 %); el tamaño se guarda con el proyecto.

Preamp clase A al estilo de los módulos de consola británica de los 70: transformador de entrada, amplificador clase A y transformador de salida. Suma armónicos pares e impares, más cuerpo en los graves y saturación a medida que subís la ganancia.

## Descargar

- **Windows:** https://github.com/eleukauno/ROJO-PRE/raw/main/descargas/ROJO-PRE-Windows.zip
- **Mac:** https://github.com/eleukauno/ROJO-PRE/raw/main/descargas/ROJO-PRE-macOS.zip

Se actualizan solos cada vez que se compila una versión nueva.

## Controles

| Control | Qué hace |
|---|---|
| **GAIN** | Selector por pasos de 5 dB (-10 a +30). Más ganancia = más color y saturación |
| **IMPEDANCIA** | 300 = más grave y más oscuro. 1200 = abierto, con más presencia |
| **HIGH PASS** | OFF, 50, 80, 160, 300 Hz |
| **OUTPUT** | Volumen de salida |
| **AUTO GAIN** | Mantiene el mismo volumen que entró: subís GAIN y solo cambia el color |
| **FASE** | Invierte la polaridad |

El VU marca 0 a -18 dBFS RMS, como en una consola.

Presets: Limpio, Calor suave, Voz gorda, Voz brillante, Batería empujada, 808/Bajo grueso, Saturado, Rojo vivo (destruido).

## Instalar

- **Windows:** copiá `ROJO-PRE.vst3` a `C:\Program Files\Common Files\VST3`
- **Mac:** `ROJO-PRE.vst3` → `/Library/Audio/Plug-Ins/VST3` y `ROJO-PRE.component` → `/Library/Audio/Plug-Ins/Components`

## Compilar a mano

```
cmake -B build
cmake --build build --config Release
```
