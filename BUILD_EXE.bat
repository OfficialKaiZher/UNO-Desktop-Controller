@echo off
setlocal
cd /d "%~dp0"
echo ========================================
echo  BUILD BLUETOOTH DESKTOP CONTROLLER V2.0
echo ========================================
set "PYEXE="
where py >nul 2>nul
if not errorlevel 1 set "PYEXE=py"
if not defined PYEXE (
  where python >nul 2>nul
  if not errorlevel 1 set "PYEXE=python"
)
if not defined PYEXE if exist "%LOCALAPPDATA%\Programs\Python\Python314\python.exe" set "PYEXE=%LOCALAPPDATA%\Programs\Python\Python314\python.exe"
if not defined PYEXE if exist "%LOCALAPPDATA%\Programs\Python\Python313\python.exe" set "PYEXE=%LOCALAPPDATA%\Programs\Python\Python313\python.exe"
if not defined PYEXE (
 echo Python was not found. Install Python 3.12-3.14 and try again.
 pause
 exit /b 1
)
echo Using: %PYEXE%
%PYEXE% -m pip install --upgrade pip
if errorlevel 1 goto failed
%PYEXE% -m pip install bleak pycaw psutil screen-brightness-control pillow pyperclip pywin32 pyinstaller
if errorlevel 1 goto failed
%PYEXE% -m PyInstaller --noconfirm --clean --onefile --console --name BluetoothDesktopController --collect-all bleak --collect-all pycaw --collect-all comtypes --collect-all screen_brightness_control --collect-all psutil --collect-all PIL --collect-all pyperclip controller.py
if errorlevel 1 goto failed
echo.
echo BUILD COMPLETE!
echo EXE: %CD%\dist\BluetoothDesktopController.exe
echo Copy that EXE to another Windows 10/11 PC. Python is not needed there.
pause
exit /b 0
:failed
echo.
echo BUILD FAILED. Copy the error above and send it for troubleshooting.
pause
exit /b 1
