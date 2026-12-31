@echo off
setlocal
where cl >nul 2>nul
if errorlevel 1 (
  if defined VCVARS64 (
    call "%VCVARS64%" >nul
  ) else (
    call "%ProgramFiles%\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
  )
)
if not exist build mkdir build
cl /nologo /std:c++17 /O2 /EHsc /utf-8 /W3 /Fo:build\ /Fe:build\sprocket_to_design.exe sprocket_to_design.cpp
if errorlevel 1 exit /b 1
echo built build\sprocket_to_design.exe
