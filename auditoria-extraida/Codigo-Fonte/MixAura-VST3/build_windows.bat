@echo off
REM ============================================================
REM  MixAura Vocal Premium - compilacao do VST3 (Windows x64)
REM  Requisitos: Visual Studio 2022 (C++), CMake 3.22+, Git
REM ============================================================
setlocal
cd /d "%~dp0"

where cmake >nul 2>nul || (echo [ERRO] CMake nao encontrado. Instale em https://cmake.org/download/ & pause & exit /b 1)
where git >nul 2>nul || (echo [ERRO] Git nao encontrado. Instale em https://git-scm.com/ & pause & exit /b 1)

set JUCE_ARG=
if exist "%~dp0JUCE\CMakeLists.txt" set JUCE_ARG=-DJUCE_PATH="%~dp0JUCE"

echo [1/2] Configurando projeto...
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 %JUCE_ARG%
if errorlevel 1 (echo [ERRO] Falha na configuracao. & pause & exit /b 1)

echo [2/2] Compilando em Release...
cmake --build build --config Release --target MixAura_VST3
if errorlevel 1 (echo [ERRO] Falha na compilacao. & pause & exit /b 1)

echo.
echo ============================================================
echo  PRONTO! Plugin gerado em:
echo  build\MixAura_artefacts\Release\VST3\MixAura Vocal Premium.vst3
echo.
echo  Copie a pasta "MixAura Vocal Premium.vst3" para:
echo  C:\Program Files\Common Files\VST3
echo ============================================================
pause
