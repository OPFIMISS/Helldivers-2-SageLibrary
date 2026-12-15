@echo off
setlocal
cd /d "%~dp0"
python -X utf8 lab.py check --open
if errorlevel 1 pause
