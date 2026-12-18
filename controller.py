# Bluetooth Desktop Controller V2.0 - Windows companion
# Build into BluetoothDesktopController.exe with BUILD_EXE.bat
import sys
sys.coinit_flags = 0  # Keep Bleak/COM in MTA on Windows.

import asyncio
import ctypes
import os
import subprocess
import time
import traceback
from pathlib import Path

from bleak import BleakScanner, BleakClient
from pycaw.pycaw import AudioUtilities
import psutil
import screen_brightness_control as sbc
from PIL import ImageGrab
import pyperclip
import win32clipboard
import win32con

DEVICE_NAME = "UNO Desktop Controller"
COMMAND_UUID = "19B10001-E8F2-537E-4F6C-D104768A1214"  # PC -> Arduino
RESPONSE_UUID = "19B10002-E8F2-537E-4F6C-D104768A1214" # Arduino -> PC
user32 = ctypes.windll.user32

VK_CONTROL=0x11; VK_ALT=0x12; VK_LWIN=0x5B; VK_C=0x43; VK_D=0x44; VK_TAB=0x09
VK_RETURN=0x0D; VK_ESCAPE=0x1B; VK_MEDIA_NEXT=0xB0; VK_MEDIA_PREVIOUS=0xB1; VK_MEDIA_PLAY_PAUSE=0xB3
SCREENSHOT_DIR = Path.home() / "Pictures" / "Desktop Controller"
SCREENSHOT_DIR.mkdir(parents=True, exist_ok=True)

def press_key(key):
    user32.keybd_event(key, 0, 0, 0); user32.keybd_event(key, 0, 2, 0)

def press_combo(*keys):
    for key in keys: user32.keybd_event(key, 0, 0, 0)
    for key in reversed(keys): user32.keybd_event(key, 0, 2, 0)

def audio_endpoint(): return AudioUtilities.GetSpeakers().EndpointVolume
def get_volume(ep): return max(0,min(100,round(ep.GetMasterVolumeLevelScalar()*100)))
def get_muted(ep): return bool(ep.GetMute())
def set_volume(ep,value): ep.SetMasterVolumeLevelScalar(max(0,min(100,int(value)))/100.0,None)

brightness_cache = -1

def brightness_value():
    try:
        values=sbc.get_brightness()
        return int(values[0] if isinstance(values,list) else values)
    except Exception: return -1

def change_brightness(delta):
    global brightness_cache
    try:
        # Use the last known value; avoid a slow monitor query on every button press.
        if brightness_cache >= 0:
            target=max(0,min(100,brightness_cache+delta))
            if target != brightness_cache:
                brightness_cache=target
                sbc.set_brightness(target)
        else:
            print("Brightness unavailable: this display does not expose software brightness control.")
    except Exception as exc: print("Brightness error:",exc)

def save_screenshot():
    path=SCREENSHOT_DIR/time.strftime("Screenshot_%Y%m%d_%H%M%S.png")
    ImageGrab.grab(all_screens=True).save(path)
    print("Screenshot saved:",path)
    return path

def copy_screenshot():
    image=ImageGrab.grab(all_screens=True).convert("RGB")
    import io
    stream=io.BytesIO(); image.save(stream,"BMP"); dib=stream.getvalue()[14:]; stream.close()
    win32clipboard.OpenClipboard()
    try:
        win32clipboard.EmptyClipboard(); win32clipboard.SetClipboardData(win32con.CF_DIB,dib)
    finally: win32clipboard.CloseClipboard()
    print("Screenshot copied to clipboard.")

def type_text(text):
    if not text: return
    previous=None
    try: previous=pyperclip.paste()
    except Exception: pass
    pyperclip.copy(text); time.sleep(0.12); press_combo(VK_CONTROL,0x56); time.sleep(0.15)
    if previous is not None:
        try: pyperclip.copy(previous)
        except Exception: pass

def open_uri(uri): os.startfile(uri)

def run_command(command, ep):
    print("COMMAND:",command)
    if command=="VOL_UP": set_volume(ep,get_volume(ep)+2)
    elif command=="VOL_DOWN": set_volume(ep,get_volume(ep)-2)
    elif command=="MUTE": ep.SetMute(not get_muted(ep),None)
    elif command=="PLAY_PAUSE": press_key(VK_MEDIA_PLAY_PAUSE)
    elif command=="NEXT": press_key(VK_MEDIA_NEXT)
    elif command=="PREVIOUS": press_key(VK_MEDIA_PREVIOUS)
    elif command=="BRIGHT_UP": change_brightness(5)
    elif command=="BRIGHT_DOWN": change_brightness(-5)
    elif command=="LOCK": user32.LockWorkStation()
    elif command=="SLEEP": ctypes.windll.powrprof.SetSuspendState(False,True,False)
    elif command=="SHUTDOWN": subprocess.Popen(["shutdown","/s","/t","10"])
    elif command=="RESTART": subprocess.Popen(["shutdown","/r","/t","10"])
    elif command=="SCREENSHOT": save_screenshot()
    elif command=="COPY_SCREENSHOT": copy_screenshot()
    elif command=="SNIPPING": open_uri("ms-screenclip:")
    elif command=="WIFI_SETTINGS": open_uri("ms-settings:network-wifi")
    elif command=="BLUETOOTH_SETTINGS": open_uri("ms-settings:bluetooth")
    elif command=="WINDOWS_SETTINGS": open_uri("ms-settings:")
    elif command=="FILE_EXPLORER": subprocess.Popen(["explorer.exe"])
    elif command=="NOTEPAD": subprocess.Popen(["notepad.exe"])
    elif command=="CALCULATOR": subprocess.Popen(["calc.exe"])
    elif command=="TASK_MANAGER": subprocess.Popen(["taskmgr.exe"])
    elif command=="SHOW_DESKTOP": press_combo(VK_LWIN,VK_D)
    elif command=="ALT_TAB": press_combo(VK_ALT,VK_TAB)
    elif command=="CTRL_C": press_combo(VK_CONTROL,VK_C)
    elif command=="ENTER": press_key(VK_RETURN)
    elif command=="ESC": press_key(VK_ESCAPE)
    elif command=="WIN": press_key(VK_LWIN)
    elif command.startswith("TYPE:"): type_text(command[5:])
    else: print("Unknown command:",command)

def metric_battery():
    try:
        b=psutil.sensors_battery()
        return int(b.percent) if b else -1
    except Exception: return -1

async def main():
    print("========================================")
    print(" BLUETOOTH DESKTOP CONTROLLER V2.0")
    print("========================================")
    global brightness_cache
    ep=audio_endpoint(); psutil.cpu_percent(interval=None)
    brightness_cache=await asyncio.to_thread(brightness_value)
    print("Searching for",DEVICE_NAME,"...")
    found=await BleakScanner.discover(timeout=12)
    device=next((d for d in found if d.name==DEVICE_NAME),None)
    if device is None:
        print("Arduino not found. Check power and Bluetooth advertising.")
        input("Press Enter to close..."); return
    print("Found:",device.address,"Connecting...")
    async with BleakClient(device) as client:
        print("CONNECTED!")
        async def send_status():
            global brightness_cache
            # Monitor brightness discovery can be slow, so keep it off the BLE event loop.
            brightness_cache=await asyncio.to_thread(brightness_value)
            vals=[f"VOL:{get_volume(ep)}",f"MUTED:{int(get_muted(ep))}",f"BRIGHT:{brightness_cache}",f"CPU:{int(psutil.cpu_percent(interval=None))}",f"RAM:{int(psutil.virtual_memory().percent)}",f"BAT:{metric_battery()}",f"NAME:{os.environ.get('COMPUTERNAME','Windows PC')[:20]}"]
            for value in vals:
                await client.write_gatt_char(COMMAND_UUID,value.encode("utf-8"),response=True)
                await asyncio.sleep(0.035)
        command_queue=asyncio.Queue()
        async def receive(sender,data):
            command=data.decode("utf-8",errors="replace").strip()
            print("ARDUINO:",command)
            command_queue.put_nowait(command)

        async def command_worker():
            while client.is_connected:
                command=await command_queue.get()
                try:
                    if command.startswith("VOL_SET:"):
                        await asyncio.to_thread(set_volume,ep,int(command.split(":",1)[1]))
                    else:
                        await asyncio.to_thread(run_command,command,ep)
                except Exception as exc:
                    print("Action failed:",exc)
                finally:
                    command_queue.task_done()

        worker_task=asyncio.create_task(command_worker())
        await client.start_notify(RESPONSE_UUID,receive)
        await client.write_gatt_char(COMMAND_UUID,b"PC_READY",response=True)
        await send_status()
        print("Ready. Keep this window open. Screenshots:",SCREENSHOT_DIR)
        last=time.monotonic()
        while client.is_connected:
            await asyncio.sleep(0.25)
            if time.monotonic()-last>=3:
                try: await send_status()
                except Exception as exc: print("Status update error:",exc)
                last=time.monotonic()
    print("Arduino disconnected.")

if __name__=="__main__":
    try: asyncio.run(main())
    except KeyboardInterrupt: print("Stopped.")
    except Exception: traceback.print_exc(); input("Press Enter to close...")
