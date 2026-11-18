# VoxForge – Suite de producción vocal (VST3, Windows)

Gate · Low Cut · De-Esser · Vocal Rider · EQ de 6 bandas · Compresor (Clean/Opto/FET) · Saturación · Air ·
Doubler · Delay (sync, ping-pong, ducking) · Reverb (5 tipos, ducking) · Limiter · 10 presets.

## Opción A – Sin instalar nada (recomendada)
1. Crea un repositorio en GitHub y sube esta carpeta.
2. Pestaña **Actions** → "Build VoxForge (Windows VST3)" → espera ~10 min.
3. Descarga el artefacto `VoxForge-Windows-VST3.zip`.

## Opción B – Compilar en tu PC
Requisitos: Visual Studio 2022 (carga "Desarrollo para el escritorio con C++"), CMake y Git.
Abre "x64 Native Tools Command Prompt for VS 2022" y ejecuta `build_windows.bat`.
(La primera vez descarga JUCE 8.0.6 automáticamente.)

## Instalar
Copia la carpeta `VoxForge.vst3` a `C:\Program Files\Common Files\VST3\` y re-escanea plugins en tu DAW.
También se genera `VoxForge.exe` (Standalone) para probar sin DAW.

## Notas
- Entrada mono o estéreo; salida mono o estéreo (mono → estéreo soportado).
- Sin latencia (no reporta retardo al DAW).
- No incluye: corrección de afinación, armonías ni breath control.
