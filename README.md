# FLAKITO TIME FX

*Time Manipulation, Volume Shaping & Rhythmic Effects* — plugin VST3 (y Standalone) para Windows, hecho con JUCE 8.

## Qué hace

Procesa el audio en tiempo real con dos curvas sincronizadas al tempo y a la posición del host:

- **TIME**: una curva de retardo de lectura sobre un buffer circular de 16 s (interpolación Hermite).
  Permite media velocidad, tape stop, freeze, reversa, stutter (1/2 a 1/16) y reversa por rebanadas.
- **VOLUME**: una curva de ganancia con ciclo propio (gates, trance gates, tremolo, sidechain, fades, patrones…).
- **Controles**: TIME amount, VOLUME amount, ATT/REL (suavizado de la ganancia), TNS (tensión de la curva),
  TRIG SYNC (largo del ciclo TIME: 1/8 a 4 beats), HOLD (congela la fase), MIX y OUT.
- **Librería**: 36 presets TIME (Basic 1–12, Complex 1–12, Chaos 1–12) y 36 presets VOLUME.
  Los Basic y todos los de volumen están definidos a mano; los Complex y Chaos se generan
  con semilla fija (siempre producen lo mismo) combinando velocidades, saltos y repeticiones.
- Si el host está detenido, usa un reloj interno a su último BPM (o 120) para poder probarlo.

## Compilar

### Opción A — GitHub Actions (sin instalar nada)
1. Sube esta carpeta a tu repositorio (incluye `.github/workflows/build.yml`).
2. En la pestaña **Actions** corre el workflow *Build VST3 (Windows)*.
3. Descarga el artefacto `FlakitoTimeFX-VST3-Windows`: contiene `Flakito Time FX.vst3`.

### Opción B — Local
Requisitos: Visual Studio 2022 (carga de trabajo C++), CMake 3.22+ y Git.

```
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```
Resultado: `build/FlakitoTimeFX_artefacts/Release/VST3/Flakito Time FX.vst3`

## Instalar
Copia la carpeta `Flakito Time FX.vst3` a `C:\Program Files\Common Files\VST3\` y reescanea plugins en Cubase / FL Studio.

## Estado y pendientes
- Es una primera versión: el código aún **no se ha compilado ni probado en un DAW**. Si el compilador marca errores, pásalos y se corrigen.
- Las curvas se pueden elegir y modificar con los controles, pero **todavía no se dibujan a mano** en el editor.
- Pendientes: editor de curvas con puntos arrastrables, presets de usuario, redimensionado de la interfaz, ajuste de la calidad del anti-click en saltos.

## Licencia
JUCE se distribuye bajo AGPLv3 o licencia comercial. Para distribuir el plugin hay que cumplir una de las dos.
