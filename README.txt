BLUETOOTH DESKTOP CONTROLLER V2.0

FILES
- Bluetooth_Desktop_Controller_V2.0.ino : upload to Arduino UNO R4 WiFi
- controller.py                         : Windows BLE companion source
- BUILD_EXE.bat                         : rebuilds the Windows one-file EXE
- requirements.txt                      : Python dependencies

ARDUINO
1. Open the .ino file in Arduino IDE.
2. Select Arduino UNO R4 WiFi.
3. Ensure ArduinoBLE and DIYables_TFT_Touch_Shield 2.2.1 are installed.
4. Upload the sketch.

WINDOWS EXE
1. Run BUILD_EXE.bat on the Windows PC that will build the EXE.
2. Allow it to install the required build packages.
3. The output is dist\BluetoothDesktopController.exe.
4. Run that EXE with Bluetooth enabled while the Arduino is powered.
5. Keep the EXE running while controlling the PC.

IMPORTANT
- The existing V1 EXE cannot gain V2 features by itself. Rebuild it using this updated source.
- The build step needs internet access and Python on the build PC. The finished EXE does not require Python on the PC where it runs.
- Brightness depends on monitor support. Unsupported displays report N/A.
- Battery reports N/A on desktop PCs without a battery.
- Shutdown/restart are confirmed on the touchscreen and begin a 10-second Windows countdown.
- Normal applications cannot inject the secure Ctrl+Alt+Delete sequence. The keyboard page provides Windows key, Ctrl+C, Enter, Escape and Alt+Tab instead.
- Test first with the PC awake and save your work before trying power controls.
