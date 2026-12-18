/*
  BLUETOOTH DESKTOP CONTROLLER V2.0
  Arduino UNO R4 WiFi + DIYables 3.5in HX8357D shield
  Library: DIYables_TFT_Touch_Shield 2.2.1, ArduinoBLE

  Four pages: HOME / SYSTEM / TOOLS / KEYBOARD
  Preserves V1.2 BLE UUIDs, device name, landscape layout and calibration.
  Ghost-touch prevention: raw pressure must be > 0 before accepting touch.
*/
#include <ArduinoBLE.h>
#include <DIYables_TFT_Touch_Shield.h>

DIYables_TFT_HX8357D_Shield TFT_display;
#define SCREEN_W 480
#define SCREEN_H 320
#define LEFT_X 136
#define RIGHT_X 907
#define TOP_Y 942
#define BOT_Y 139

// Refined dark-mode palette (RGB565)
#define BG 0x0863       // deep midnight navy
#define PANEL 0x10C5    // dark card surface
#define PANEL2 0x1127   // raised button surface
#define EDGE 0x222B     // subtle blue-grey borders
#define CYAN 0x365E     // bright cyan accent
#define WHITE 0xDF5E    // soft white
#define GREY 0x84B5     // muted secondary text
#define GREEN 0x1E31    // connected / success
#define RED 0xFAEE      // destructive actions
#define YELLOW 0xFE4A   // confirmation accent
#define DARK 0x0884     // deep text / button ink

BLEService desktopService("19B10000-E8F2-537E-4F6C-D104768A1214");
BLEStringCharacteristic commandCharacteristic("19B10001-E8F2-537E-4F6C-D104768A1214", BLEWrite, 80);
BLEStringCharacteristic responseCharacteristic("19B10002-E8F2-537E-4F6C-D104768A1214", BLERead | BLENotify, 80);

bool pcConnected = false, touchHeld = false, muted = false;
bool confirmPower = false;
int pendingPowerAction = 0; // 1 shutdown, 2 restart
int currentPage = 0;
int volumePercent = 50, brightnessPercent = -1, cpuPercent = -1, ramPercent = -1, batteryPercent = -1;
char pcName[22] = "Waiting for PC";
char typedText[41] = "";
uint8_t typedLength = 0;
unsigned long lastTouchTime = 0, lastTouchPoll = 0;

void sendCommand(const char *cmd) {
  if (!pcConnected) return;
  responseCharacteristic.writeValue(cmd);
  Serial.print("TX: "); Serial.println(cmd);
}
void sendText() {
  if (!typedLength || !pcConnected) return;
  char msg[80];
  snprintf(msg, sizeof(msg), "TYPE:%s", typedText);
  responseCharacteristic.writeValue(msg);
  typedText[0] = '\0'; typedLength = 0;
  drawPage();
}
void centerText(const char *s, int cx, int y, uint8_t size, uint16_t color) {
  TFT_display.setTextSize(size); TFT_display.setTextColor(color);
  TFT_display.setCursor(cx - (int)strlen(s) * 6 * size / 2, y); TFT_display.print(s);
}
void panel(int x,int y,int w,int h) {
  TFT_display.fillRoundRect(x,y,w,h,9,PANEL);
  TFT_display.drawRoundRect(x,y,w,h,9,EDGE);
}
void button(int x,int y,int w,int h,const char *s,uint16_t fill=PANEL2,uint16_t ink=WHITE) {
  TFT_display.fillRoundRect(x,y,w,h,7,fill);
  TFT_display.drawRoundRect(x,y,w,h,7,fill==CYAN?CYAN:EDGE);
  TFT_display.setTextSize(1); TFT_display.setTextColor(ink);
  TFT_display.setCursor(x+(w-(int)strlen(s)*6)/2,y+(h-8)/2); TFT_display.print(s);
}
void header() {
  TFT_display.fillRect(0,0,480,42,BG);
  TFT_display.setTextSize(2); TFT_display.setTextColor(WHITE);
  TFT_display.setCursor(12,10); TFT_display.print("DESKTOP CONTROL");
  TFT_display.setTextSize(1); TFT_display.setTextColor(CYAN);
  TFT_display.setCursor(202,16); TFT_display.print("V2.0");
  TFT_display.fillCircle(452,19,7,EDGE);
  TFT_display.fillCircle(452,19,4,pcConnected?GREEN:RED);
  TFT_display.fillRoundRect(12,39,456,2,1,CYAN);
}
void navigation() {
  const char *labels[4]={"HOME","SYSTEM","TOOLS","KEYBOARD"};
  TFT_display.fillRect(0,280,480,40,BG);
  for(int i=0;i<4;i++) {
    int x=7+i*118;
    if(i==currentPage) {
      TFT_display.fillRoundRect(x,282,110,30,8,CYAN);
      TFT_display.setTextColor(DARK);
    } else {
      TFT_display.fillRoundRect(x,282,110,30,8,PANEL);
      TFT_display.drawRoundRect(x,282,110,30,8,EDGE);
      TFT_display.setTextColor(GREY);
    }
    TFT_display.setTextSize(1);
    TFT_display.setCursor(x+(110-(int)strlen(labels[i])*6)/2,293);
    TFT_display.print(labels[i]);
  }
  TFT_display.setTextSize(1); TFT_display.setTextColor(pcConnected?GREEN:GREY);
  TFT_display.setCursor(12,267); TFT_display.print(pcConnected?"BLUETOOTH CONNECTED":"WAITING FOR WINDOWS EXE");
}
void drawVolume() {
  char v[10]; snprintf(v,sizeof(v),"%d%%",volumePercent);
  TFT_display.fillRect(120,82,240,39,PANEL);
  centerText(v,240,88,3,WHITE);
  TFT_display.fillRoundRect(25,79,70,43,7,PANEL2);
  centerText("-",60,91,3,WHITE);
  TFT_display.fillRoundRect(385,79,70,43,7,PANEL2);
  centerText("+",420,91,3,WHITE);
  button(174,124,132,18,muted?"UNMUTE":"MUTE",muted?RED:PANEL2,WHITE);
}
void drawHome() {
  panel(12,49,456,94);
  TFT_display.setTextSize(1); TFT_display.setTextColor(GREY); TFT_display.setCursor(25,58); TFT_display.print("WINDOWS MASTER VOLUME");
  drawVolume();
  panel(12,153,456,96);
  TFT_display.setTextColor(GREY); TFT_display.setCursor(25,161); TFT_display.print("MEDIA CONTROL");
  button(48,181,105,50,"|<<",PANEL2,WHITE);
  button(187,181,105,50,"> ||",CYAN,DARK);
  button(327,181,105,50,">>|",PANEL2,WHITE);
}
void drawSystem() {
  panel(12,49,220,91); TFT_display.setTextColor(GREY); TFT_display.setTextSize(1); TFT_display.setCursor(23,58); TFT_display.print("DISPLAY BRIGHTNESS");
  char b[16]; if(brightnessPercent<0) strcpy(b,"N/A"); else snprintf(b,sizeof(b),"%d%%",brightnessPercent);
  centerText(b,122,78,2,WHITE); button(24,106,82,26,"BRIGHT -"); button(138,106,82,26,"BRIGHT +");
  panel(244,49,224,91); TFT_display.setTextColor(GREY); TFT_display.setCursor(256,58); TFT_display.print("PC MONITOR");
  char line[28]; TFT_display.setTextColor(WHITE);
  if(cpuPercent<0) strcpy(line,"CPU: N/A"); else snprintf(line,sizeof(line),"CPU: %d%%",cpuPercent); TFT_display.setCursor(258,78); TFT_display.print(line);
  if(ramPercent<0) strcpy(line,"RAM: N/A"); else snprintf(line,sizeof(line),"RAM: %d%%",ramPercent); TFT_display.setCursor(258,94); TFT_display.print(line);
  if(batteryPercent<0) strcpy(line,"BAT: N/A"); else snprintf(line,sizeof(line),"BAT: %d%%",batteryPercent); TFT_display.setCursor(258,110); TFT_display.print(line);
  panel(12,151,456,102); TFT_display.setTextColor(GREY); TFT_display.setCursor(24,159); TFT_display.print("POWER CONTROLS");
  button(24,182,94,30,"LOCK",PANEL2,WHITE); button(132,182,94,30,"SLEEP",PANEL2,WHITE); button(240,182,94,30,"SHUT DOWN",RED,WHITE); button(348,182,94,30,"RESTART",RED,WHITE);
  TFT_display.setTextColor(WHITE); TFT_display.setCursor(24,226); TFT_display.print("PC: "); TFT_display.print(pcName);
}
void drawTools() {
  panel(12,49,456,204); TFT_display.setTextSize(1); TFT_display.setTextColor(GREY); TFT_display.setCursor(24,59); TFT_display.print("WINDOWS TOOLS & SHORTCUTS");
  button(24,82,200,38,"SCREENSHOT"); button(256,82,200,38,"SNIPPING TOOL");
  button(24,130,200,38,"COPY SCREENSHOT"); button(256,130,200,38,"WI-FI SETTINGS");
  button(24,178,200,38,"BLUETOOTH SETTINGS"); button(256,178,200,38,"WINDOWS SETTINGS");
  button(24,224,98,22,"NOTEPAD"); button(130,224,98,22,"CALCULATOR"); button(236,224,98,22,"TASK MANAGER"); button(342,224,114,22,"FILE EXPLORER");
}
void drawKeyboard() {
  panel(12,49,456,65); TFT_display.setTextSize(1); TFT_display.setTextColor(GREY); TFT_display.setCursor(24,57); TFT_display.print("TYPE TEXT (MAX 40 CHARACTERS)");
  TFT_display.fillRoundRect(24,75,432,30,5,DARK); TFT_display.drawRoundRect(24,75,432,30,5,EDGE); TFT_display.setTextSize(2); TFT_display.setTextColor(WHITE); TFT_display.setCursor(31,82); TFT_display.print(typedText);
  const char *r1="QWERTYUIOP", *r2="ASDFGHJKL", *r3="ZXCVBNM";
  for(int i=0;i<10;i++){ char k[2]={r1[i],0}; button(18+i*45,122,41,28,k); }
  for(int i=0;i<9;i++){ char k[2]={r2[i],0}; button(40+i*45,154,41,28,k); }
  for(int i=0;i<7;i++){ char k[2]={r3[i],0}; button(84+i*45,186,41,28,k); }
  button(18,220,80,28,"SPACE"); button(105,220,80,28,"BACK"); button(192,220,80,28,"CLEAR"); button(279,220,80,28,"ENTER"); button(366,220,90,28,"SEND",CYAN,DARK);
  // Extra useful keys
  button(18,251,100,24,"ESC"); button(126,251,100,24,"WIN"); button(234,251,100,24,"CTRL + C"); button(342,251,114,24,"ALT + TAB");
}
void drawPage() {
  TFT_display.fillScreen(BG); header();
  if(currentPage==0) drawHome(); else if(currentPage==1) drawSystem(); else if(currentPage==2) drawTools(); else drawKeyboard();
  navigation();
}
void drawConfirm() {
  TFT_display.fillScreen(BG); header(); panel(35,75,410,160);
  centerText(pendingPowerAction==1?"SHUT DOWN PC?":"RESTART PC?",240,100,2,YELLOW);
  centerText("Windows will start a 10-second countdown.",240,137,1,WHITE);
  button(72,174,140,40,"CANCEL"); button(268,174,140,40,"CONFIRM",RED,WHITE);
}
// Small status-only redraws prevent incoming BLE updates from flashing the whole screen.
void drawBrightnessValue() {
  TFT_display.fillRect(55,76,135,25,PANEL);
  char b[16];
  if(brightnessPercent<0) strcpy(b,"N/A");
  else snprintf(b,sizeof(b),"%d%%",brightnessPercent);
  centerText(b,122,78,2,WHITE);
}
void drawMonitorValues() {
  TFT_display.fillRect(255,75,205,58,PANEL);
  char line[28]; TFT_display.setTextSize(1); TFT_display.setTextColor(WHITE);
  if(cpuPercent<0) strcpy(line,"CPU: N/A"); else snprintf(line,sizeof(line),"CPU: %d%%",cpuPercent);
  TFT_display.setCursor(258,78); TFT_display.print(line);
  if(ramPercent<0) strcpy(line,"RAM: N/A"); else snprintf(line,sizeof(line),"RAM: %d%%",ramPercent);
  TFT_display.setCursor(258,94); TFT_display.print(line);
  if(batteryPercent<0) strcpy(line,"BAT: N/A"); else snprintf(line,sizeof(line),"BAT: %d%%",batteryPercent);
  TFT_display.setCursor(258,110); TFT_display.print(line);
}
void drawPCName() {
  TFT_display.fillRect(48,220,410,19,PANEL);
  TFT_display.setTextSize(1); TFT_display.setTextColor(WHITE);
  TFT_display.setCursor(24,226); TFT_display.print("PC: "); TFT_display.print(pcName);
}
void drawConnectionStatus() {
  TFT_display.fillRect(10,264,460,17,BG);
  TFT_display.setTextSize(1); TFT_display.setTextColor(pcConnected?GREEN:GREY);
  TFT_display.setCursor(12,267);
  TFT_display.print(pcConnected?"BLUETOOTH CONNECTED":"WAITING FOR WINDOWS EXE");
  TFT_display.fillCircle(452,19,6,pcConnected?GREEN:RED);
}
void receiveWindowsMessage() {
  if(!commandCharacteristic.written()) return;
  String m=commandCharacteristic.value();
  if(m=="PC_READY") return;
  if(m.startsWith("VOL:")) {
    int nextValue=constrain(m.substring(4).toInt(),0,100);
    if(nextValue!=volumePercent) { volumePercent=nextValue; if(!confirmPower && currentPage==0) drawVolume(); }
  } else if(m.startsWith("MUTED:")) {
    bool nextMuted=m.substring(6).toInt()==1;
    if(nextMuted!=muted) { muted=nextMuted; if(!confirmPower && currentPage==0) drawVolume(); }
  } else if(m.startsWith("BRIGHT:")) {
    int nextValue=m.substring(7).toInt();
    if(nextValue!=brightnessPercent) { brightnessPercent=nextValue; if(!confirmPower && currentPage==1) drawBrightnessValue(); }
  } else if(m.startsWith("CPU:")) {
    int nextValue=m.substring(4).toInt();
    if(nextValue!=cpuPercent) { cpuPercent=nextValue; if(!confirmPower && currentPage==1) drawMonitorValues(); }
  } else if(m.startsWith("RAM:")) {
    int nextValue=m.substring(4).toInt();
    if(nextValue!=ramPercent) { ramPercent=nextValue; if(!confirmPower && currentPage==1) drawMonitorValues(); }
  } else if(m.startsWith("BAT:")) {
    int nextValue=m.substring(4).toInt();
    if(nextValue!=batteryPercent) { batteryPercent=nextValue; if(!confirmPower && currentPage==1) drawMonitorValues(); }
  } else if(m.startsWith("NAME:")) {
    String n=m.substring(5); char nextName[sizeof(pcName)]; n.toCharArray(nextName,sizeof(nextName));
    if(strcmp(nextName,pcName)!=0) { strcpy(pcName,nextName); if(!confirmPower && currentPage==1) drawPCName(); }
  }
}
void addChar(char c) { if(typedLength>=40) return; typedText[typedLength++]=c; typedText[typedLength]='\0'; drawPage(); }
void handleTouchAction(int x,int y) {
  if(confirmPower) {
    if(y>=165 && y<=225 && x>=60 && x<=220){ confirmPower=false; pendingPowerAction=0; drawPage(); }
    else if(y>=165 && y<=225 && x>=260 && x<=420){ sendCommand(pendingPowerAction==1?"SHUTDOWN":"RESTART"); confirmPower=false; pendingPowerAction=0; drawPage(); }
    return;
  }
  if(y>=282){ currentPage=constrain(x/120,0,3); drawPage(); return; }
  if(currentPage==0) {
    if(y>=78 && y<=123 && x<105) sendCommand("VOL_DOWN");
    else if(y>=78 && y<=123 && x>375) sendCommand("VOL_UP");
    else if(y>=120 && y<=145 && x>=165 && x<=315) sendCommand("MUTE");
    else if(y>=175 && y<=238){ if(x<165) sendCommand("PREVIOUS"); else if(x<315) sendCommand("PLAY_PAUSE"); else sendCommand("NEXT"); }
  } else if(currentPage==1) {
    if(y>=102 && y<=136){ if(x<115) sendCommand("BRIGHT_DOWN"); else if(x<230) sendCommand("BRIGHT_UP"); }
    else if(y>=178 && y<=218){ if(x<125) sendCommand("LOCK"); else if(x<235) sendCommand("SLEEP"); else if(x<340){pendingPowerAction=1;confirmPower=true;drawConfirm();} else {pendingPowerAction=2;confirmPower=true;drawConfirm();} }
  } else if(currentPage==2) {
    if(y>=80 && y<=123){ if(x<240) sendCommand("SCREENSHOT"); else sendCommand("SNIPPING"); }
    else if(y>=128 && y<=171){ if(x<240) sendCommand("COPY_SCREENSHOT"); else sendCommand("WIFI_SETTINGS"); }
    else if(y>=176 && y<=219){ if(x<240) sendCommand("BLUETOOTH_SETTINGS"); else sendCommand("WINDOWS_SETTINGS"); }
    else if(y>=220 && y<=251){ if(x<126) sendCommand("NOTEPAD"); else if(x<232) sendCommand("CALCULATOR"); else if(x<338) sendCommand("TASK_MANAGER"); else sendCommand("FILE_EXPLORER"); }
  } else {
    if(y>=120 && y<=151){ int i=(x-18)/45; if(i>=0&&i<10) addChar("QWERTYUIOP"[i]); }
    else if(y>=152 && y<=183){ int i=(x-40)/45; if(i>=0&&i<9) addChar("ASDFGHJKL"[i]); }
    else if(y>=184 && y<=216){ int i=(x-84)/45; if(i>=0&&i<7) addChar("ZXCVBNM"[i]); }
    else if(y>=218 && y<=250){
      if(x<100) addChar(' ');
      else if(x<190){ if(typedLength){typedText[--typedLength]='\0';drawPage();} }
      else if(x<278){ typedLength=0;typedText[0]='\0';drawPage(); }
      else if(x<365) sendCommand("ENTER"); else sendText();
    } else if(y>=250 && y<=280){ if(x<120) sendCommand("ESC"); else if(x<230) sendCommand("WIN"); else if(x<340) sendCommand("CTRL_C"); else sendCommand("ALT_TAB"); }
  }
}
void handleTouch() {
  int rx,ry,pressure; TFT_display.readTouchRaw(rx,ry,pressure);
  if(pressure<=0){ touchHeld=false; return; }
  int x,y; if(!TFT_display.getTouch(x,y)) return;
  if(touchHeld) return;
  touchHeld=true;
  if(millis()-lastTouchTime<150) return;
  lastTouchTime=millis(); handleTouchAction(x,y);
}
void setup() {
  Serial.begin(115200); delay(500);
  TFT_display.begin(); TFT_display.setRotation(1);
  TFT_display.setTouchCalibration(LEFT_X,RIGHT_X,TOP_Y,BOT_Y);
  drawPage();
  if(!BLE.begin()){ TFT_display.fillScreen(BG); centerText("BLUETOOTH ERROR",240,145,2,RED); while(true) delay(1000); }
  BLE.setLocalName("UNO Desktop Controller"); BLE.setDeviceName("UNO Desktop Controller");
  BLE.setAdvertisedService(desktopService);
  desktopService.addCharacteristic(commandCharacteristic); desktopService.addCharacteristic(responseCharacteristic);
  BLE.addService(desktopService); responseCharacteristic.writeValue("UNO READY"); BLE.advertise();
  Serial.println("Bluetooth Desktop Controller V2.0 ready.");
}
void loop() {
  BLE.poll(); BLEDevice central=BLE.central(); bool connectedNow=central && central.connected();
  if(connectedNow!=pcConnected){ pcConnected=connectedNow; drawConnectionStatus(); if(!pcConnected) BLE.advertise(); }
  if(pcConnected){ receiveWindowsMessage(); if(millis()-lastTouchPoll>=25){lastTouchPoll=millis();handleTouch();} }
  else { int x,y,p; TFT_display.readTouchRaw(x,y,p); if(p<=0) touchHeld=false; }
}
