@echo off
rem Сборка из текущего каталога; журнал сохраняется в logs.
setlocal
cd /d "%~dp0"
if not exist logs mkdir logs
set PYTHONUTF8=1
set PYTHONUNBUFFERED=1
py -3.11 -B build_native.py > logs\build.log 2>&1
set RC=%ERRORLEVEL%
echo BUILD_EXITCODE=%RC%
if "%RC%"=="0" (echo BUILD_RESULT=PASS) else (echo BUILD_RESULT=FAIL)
echo LOG=logs\build.log
exit /b %RC%
