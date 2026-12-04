@echo off
setlocal
cd /d "%~dp0"
where cl >nul 2>&1
if errorlevel 1 (
  echo Open an x64 Native Tools Command Prompt for Visual Studio 2022 first.
  exit /b 1
)
if not exist build mkdir build
pushd build
cl /nologo /std:c++17 /EHsc /W4 /WX /O2 /I..\include ..\src\core.cpp ..\src\catalog.cpp ..\src\inspect.cpp /Fe:camo_inspect.exe
if errorlevel 1 goto failed
cl /nologo /std:c++17 /EHsc /W4 /WX /O2 /I..\include ..\src\core.cpp ..\src\catalog.cpp ..\tests\core_tests.cpp /Fe:camo_tests.exe
if errorlevel 1 goto failed
camo_tests.exe
if errorlevel 1 goto failed
popd
exit /b 0
:failed
popd
exit /b 1
