@echo off
setlocal
cd /d "%~dp0"
echo ConsoleGrid 0.30: recommended model preparation is on Mac.
echo On Windows, this also works if Python 3 and NumPy are already installed.
where py >nul 2>nul
if errorlevel 1 (
  echo Python launcher missing. Use prepare_model.py on Mac.
  pause
  exit /b 1
)
py -3 prepare_model.py --download 110
if errorlevel 1 (
  echo Preparation failed. Check Python/NumPy or prepare on Mac.
  pause
  exit /b 1
)
echo Copy matching tokenizer.bin from the previous project beside model.cgq.
pause
