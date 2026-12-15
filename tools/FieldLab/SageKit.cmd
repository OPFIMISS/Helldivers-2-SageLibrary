@echo off
setlocal
cd /d "%~dp0..\Helldivers-2-SageLibrary"
python -X utf8 sagekit\manage.py check --install "%~dp0..\.."
if errorlevel 1 goto failed
python -X utf8 hf.py needs Field-Support-0.12 --kind api --limit 5
if errorlevel 1 goto failed
echo [PASS] SageKit
pause
exit /b 0
:failed
echo [FAIL] SageKit
pause
exit /b 1
