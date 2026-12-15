@echo off
setlocal
cd /d "%~dp0"
chcp 65001 >nul
python -X utf8 nova_review.py
pause
