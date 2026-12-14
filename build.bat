@echo off
rem Compila o MadCatOTR no Windows (precisa do Visual Studio 2022 com "Desenvolvimento para desktop com C++" e do CMake).
rem Resultado: build\MadCatOTR_artefacts\Release\MadCatOTR.exe
cmake -B build -A x64 || exit /b 1
cmake --build build --config Release --parallel || exit /b 1
build\Release\eq_tests.exe || exit /b 1
echo.
echo Pronto: build\MadCatOTR_artefacts\Release\MadCatOTR.exe
