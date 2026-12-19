@echo off
setlocal
python "%~dp0build.py" --open %*
if errorlevel 1 pause
