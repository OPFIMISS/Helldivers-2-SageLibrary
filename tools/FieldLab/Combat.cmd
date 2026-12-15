@echo off
setlocal
cd /d "%~dp0"
python -X utf8 lab.py check --only combat --open
if errorlevel 1 pause
