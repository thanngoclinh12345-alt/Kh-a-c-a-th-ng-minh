#include <SPI.h>
#include <MFRC522.h>
#include <LiquidCrystal.h>
#include <Servo.h>
// ================= PIN =================
#define LED_OPEN   PA11
#define LED_LOCK   PA12
#define BUZZER     PA8
#define SERVO_PIN  PB3

#define SS_PIN     PB12
#define RST_PIN    PB13

#define RS_PIN PB9
#define RW_PIN PB8
#define E_PIN  PB1

#define D4_PIN PB4
#define D5_PIN PB5
#define D6_PIN PB6
#define D7_PIN PB7

#define BL_PIN PB0

LiquidCrystal lcd(RS_PIN, E_PIN, D4_PIN, D5_PIN, D6_PIN, D7_PIN);
MFRC522 rfid(SS_PIN, RST_PIN);
Servo doorServo;

// ============= KEYPAD =================
const uint8_t rowPins[4]={PA0,PA1,PA2,PA3};
const uint8_t colPins[4]={PA4,PA5,PA6,PA7};

char keyMap[4][4]={
 {'1','2','3','A'},
 {'4','5','6','B'},
 {'7','8','9','C'},
 {'*','0','#','D'}
};

// ============= STATE ==================
enum SystemState{
  STATE_LOCK_INPUT,
  STATE_MENU,
  STATE_ADD_MASTER,
  STATE_ADD_MEMBER,
  STATE_DELETE_MEMBER,
  STATE_SLEEP
};

SystemState currentState=STATE_LOCK_INPUT;

// ============= PASSWORD ===============
String password="888888";
String inputPassword="";

// ============= RFID ===================
byte masterCard[4];
bool masterSaved=false;

byte memberCards[20][4];
int memberCount=0;

// ============= TIMER ==================
unsigned long lastAction=0;
bool lcdSleeping=false;

// ======================================

void beep(int ms){
  digitalWrite(BUZZER,HIGH);
  delay(ms);
  digitalWrite(BUZZER,LOW);
}

void beepError(){
  for(int i=0;i<3;i++){
    beep(100);
    delay(120);
  }
}

// ================= LED =================
void setDoor(bool open){

  if(open){
    digitalWrite(LED_OPEN,HIGH);   // LED mở sáng
    digitalWrite(LED_LOCK,LOW);    // LED khóa tắt
  }
  else{
    digitalWrite(LED_OPEN,LOW);    // LED mở tắt
    digitalWrite(LED_LOCK,HIGH);   // LED khóa sáng
  }
}

// ================= SERVO ===============
void openDoor(){

  setDoor(true);

  doorServo.write(90);   // MỞ CỬA

  lcd.clear();
  lcd.setCursor(0,0);
  lcd.print("CUA DANG MO");

  beep(100);

  for(int i=9;i>0;i--){

    lcd.setCursor(0,1);
    lcd.print("DONG SAU: ");
    lcd.print(i);
    lcd.print("s ");

    delay(1000);
  }

  doorServo.write(0);   // ĐÓNG CỬA

  setDoor(false);

  showLockScreen();
}

// ======================================

void showLockScreen(){

  lcd.display();
  lcd.clear();

  lcd.setCursor(0,0);
  lcd.print("NHAP MAT KHAU:");

  lcd.setCursor(0,1);

  inputPassword="";

  currentState=STATE_LOCK_INPUT;
}

void wakeLCD(){
  lcd.display();
  lcdSleeping=false;
  lastAction=millis();
}

void checkSleep(){

  if(millis()-lastAction>10000){
    lcd.noDisplay();
    lcdSleeping=true;
    currentState=STATE_SLEEP;
  }
}

// ======================================

bool compareUID(byte *a, byte *b){
  for(int i=0;i<4;i++){
    if(a[i]!=b[i]) return false;
  }
  return true;
}

bool isMember(byte *uid){

  for(int i=0;i<memberCount;i++){
    if(compareUID(uid,memberCards[i])) return true;
  }

  return false;
}

void addMember(byte *uid){

  if(memberCount>=20) return;

  memcpy(memberCards[memberCount],uid,4);
  memberCount++;
}

void removeMember(byte *uid){

  for(int i=0;i<memberCount;i++){

    if(compareUID(uid,memberCards[i])){

      for(int j=i;j<memberCount-1;j++){
        memcpy(memberCards[j],memberCards[j+1],4);
      }

      memberCount--;
      return;
    }
  }
}

// ======================================

char scanKeypad(){

  for(int r=0;r<4;r++){

    for(int i=0;i<4;i++){
      pinMode(rowPins[i],INPUT_PULLUP);
    }

    pinMode(rowPins[r],OUTPUT);
    digitalWrite(rowPins[r],LOW);

    for(int c=0;c<4;c++){

      pinMode(colPins[c],INPUT_PULLUP);

      if(digitalRead(colPins[c])==LOW){
        delay(180);
        while(digitalRead(colPins[c])==LOW);
        return keyMap[r][c];
      }
    }
  }

  return 0;
}

// ======================================

void handlePassword(char key){

  if(key>='0' && key<='9'){

    if(inputPassword.length()<6){

      inputPassword+=key;

      lcd.setCursor(0,1);

      for(int i=0;i<inputPassword.length();i++){
        lcd.print("*");
      }
    }
  }

  else if(key=='*'){

    inputPassword="";
    lcd.setCursor(0,1);
    lcd.print("                ");
  }

  else if(key=='#'){

    if(inputPassword==password){
      openDoor();
    }
    else{
      lcd.clear();
      lcd.print("SAI MAT KHAU");
      beepError();
      delay(1500);
      showLockScreen();
    }
  }

  else if(key=='A'){

    currentState=STATE_MENU;

    lcd.clear();
    lcd.setCursor(0,0);
    lcd.print("B:MASTER C:ADD");
    lcd.setCursor(0,1);
    lcd.print("D:DELETE");
  }
}

// ======================================

void handleMenu(char key){

  if(key=='B'){
    currentState=STATE_ADD_MASTER;
    lcd.clear();
    lcd.print("QUET MASTER...");
  }

  else if(key=='C'){
    currentState=STATE_ADD_MEMBER;
    lcd.clear();
    lcd.print("QUET MEMBER...");
  }

  else if(key=='D'){
    currentState=STATE_DELETE_MEMBER;
    lcd.clear();
    lcd.print("QUET THE XOA...");
  }

  else if(key=='*'){
    showLockScreen();
  }
}

// ======================================

void readRFID(){

  if(!rfid.PICC_IsNewCardPresent()) return;
  if(!rfid.PICC_ReadCardSerial()) return;

  byte *uid=rfid.uid.uidByte;

  wakeLCD();

  switch(currentState){

    case STATE_LOCK_INPUT:

      if((masterSaved && compareUID(uid,masterCard)) || isMember(uid)){
        openDoor();
      }
      else{
        lcd.clear();
        lcd.print("THE KHONG HOP LE");
        beepError();
        delay(1500);
        showLockScreen();
      }
      break;

    case STATE_ADD_MASTER:
      memcpy(masterCard,uid,4);
      masterSaved=true;
      lcd.clear();
      lcd.print("DA THEM MASTER");
      beep(100);
      delay(1500);
      showLockScreen();
      break;

    case STATE_ADD_MEMBER:
      addMember(uid);
      lcd.clear();
      lcd.print("DA THEM MEMBER");
      beep(100);
      delay(1500);
      showLockScreen();
      break;

    case STATE_DELETE_MEMBER:
      removeMember(uid);
      lcd.clear();
      lcd.print("DA XOA THE");
      beep(100);
      delay(1500);
      showLockScreen();
      break;

    default:
      break;
  }

  rfid.PICC_HaltA();
}

// ======================================

void setup(){

  disableDebugPorts();

  pinMode(RW_PIN,OUTPUT);
  digitalWrite(RW_PIN,LOW);

  pinMode(BL_PIN,OUTPUT);
  digitalWrite(BL_PIN,HIGH);

  pinMode(LED_OPEN,OUTPUT);
  pinMode(LED_LOCK,OUTPUT);
  pinMode(BUZZER,OUTPUT);

  setDoor(false);

  doorServo.attach(SERVO_PIN);
  doorServo.write(0);

  lcd.begin(16,2);

  Serial.begin(115200);

  SPI.begin();
  rfid.PCD_Init();

  lcd.clear();
  lcd.print("HE THONG KHOA");
  delay(1500);

  showLockScreen();

  lastAction=millis();
}

// ======================================

void loop(){

  char key=scanKeypad();

  if(key){

    wakeLCD();

    if(currentState==STATE_SLEEP){
      showLockScreen();
      return;
    }

    if(currentState==STATE_LOCK_INPUT){
      handlePassword(key);
    }
    else{
      handleMenu(key);
    }
  }

  readRFID();

  checkSleep();
}