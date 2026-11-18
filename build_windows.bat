@echo off
REM Compila VoxForge VST3 en Windows. Requisitos: Visual Studio 2022 (carga "Desarrollo para el escritorio con C++"), CMake y Git.
REM Ejecuta este archivo desde "x64 Native Tools Command Prompt for VS 2022".
cmake -B build -G "Visual Studio 17 2022" -A x64 || goto :error
cmake --build build --config Release --target VoxForge_VST3 --parallel || goto :error
echo.
echo LISTO: build\VoxForge_artefacts\Release\VST3\VoxForge.vst3
echo Copia esa carpeta a:  C:\Program Files\Common Files\VST3\
exit /b 0
:error
echo ERROR en la compilacion.
exit /b 1
