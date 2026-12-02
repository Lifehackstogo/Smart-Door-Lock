// Educational prototype only. Not a certified security system.
// Wi-Fi clients can issue lock/unlock commands without additional authentication.

#include <SPI.h>
#include <MFRC522.h>
#include <Servo.h>

#define SS_PIN 10
#define RST_PIN 9
#define SERVO_PIN 6

#define RED_LED 2
#define YELLOW_LED 3
#define GREEN_LED 4
#define BUZZER 5

MFRC522 rfid(SS_PIN, RST_PIN);
Servo doorServo;

const byte authorizedUID[] = {
  0xDE, 0xAD, 0xBE, 0xEF // Example only: replace with your own RFID UID
};

const byte rowPins[4] = {A0, A1, A2, A3};
const byte colPins[4] = {A4, A5, 7, 8};

const char keys[4][4] = {
  {'1','2','3','A'},
  {'4','5','6','B'},
  {'7','8','9','C'},
  {'*','0','#','D'}
};

const char correctPIN[] = "1234"; // Example PIN: change before use
char enteredPIN[9] = "";
byte pinLength = 0;

char lastRawKey = 0;
char stableKey = 0;

unsigned long keyChanged = 0;
unsigned long unlockStart = 0;
unsigned long alarmStart = 0;
unsigned long lastStatus = 0;

const int LOCKED = 0;
const int UNLOCKED = 90;
const unsigned long unlockTime = 5000;

bool doorOpen = false;
bool alarmActive = false;

void setLEDs(bool r, bool y, bool g) {
  digitalWrite(RED_LED, r);
  digitalWrite(YELLOW_LED, y);
  digitalWrite(GREEN_LED, g);
}

void sendStatus() {
  unsigned long elapsed = millis() - unlockStart;

  if (doorOpen && elapsed < unlockTime) {
    Serial.print("STATE:OPEN:");
    Serial.println((unlockTime - elapsed + 999) / 1000);
  } else {
    Serial.println("STATE:LOCKED:0");
  }
}

void lockDoor() {
  doorServo.write(LOCKED);
  doorOpen = false;
  alarmActive = false;

  digitalWrite(BUZZER, LOW);
  setLEDs(HIGH, LOW, LOW);

  sendStatus();
}

void unlockDoor() {
  alarmActive = false;
  doorOpen = true;
  unlockStart = millis();

  doorServo.write(UNLOCKED);
  setLEDs(LOW, LOW, HIGH);

  sendStatus();
}

void accessDenied() {
  Serial.println("ACCESS DENIED");

  if (!doorOpen) {
    alarmActive = true;
    alarmStart = millis();


  }
}

void clearPIN() {
  pinLength = 0;
  enteredPIN[0] = '\0';
}

char scanKeypad() {
  char detected = 0;
  byte count = 0;

  for (byte r = 0; r < 4; r++) {
    digitalWrite(rowPins[r], LOW);
    pinMode(rowPins[r], OUTPUT);

    delayMicroseconds(10);

    for (byte c = 0; c < 4; c++) {
      if (digitalRead(colPins[c]) == LOW) {
        detected = keys[r][c];
        count++;
      }
    }

    pinMode(rowPins[r], INPUT);
  }

  return count == 1 ? detected : 0;
}

void handleKeypad() {
  char rawKey = scanKeypad();

  if (rawKey != lastRawKey) {
    lastRawKey = rawKey;
    keyChanged = millis();
  }

  if (millis() - keyChanged < 30) return;
  if (rawKey == stableKey) return;

  stableKey = rawKey;

  if (!stableKey) return;

  char key = stableKey;

  if (key == '*') {
    clearPIN();
  }

  else if (key == '#') {
    if (strcmp(enteredPIN, correctPIN) == 0) {
      Serial.println("PIN ACCEPTED");
      unlockDoor();
    } else {
      accessDenied();
    }

    clearPIN();
  }

  else if (key == 'D') {
    clearPIN();
    lockDoor();
  }

  else if (key >= '0' && key <= '9') {
    if (pinLength < 8) {
      enteredPIN[pinLength++] = key;
      enteredPIN[pinLength] = '\0';
    }
  }
}

void handleRFID() {
  if (!rfid.PICC_IsNewCardPresent()) return;
  if (!rfid.PICC_ReadCardSerial()) return;

  bool authorized = (rfid.uid.size == 4);

  if (authorized) {
    for (byte i = 0; i < 4; i++) {
      if (rfid.uid.uidByte[i] != authorizedUID[i]) {
        authorized = false;
        break;
      }
    }
  }

  if (authorized) {
    Serial.println("RFID ACCEPTED");
    unlockDoor();
  } else {
    accessDenied();
  }

  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();
}

void handleWiFi() {
  static char buffer[24];
  static byte pos = 0;
  static bool overflow = false;

  while (Serial.available()) {
    char c = Serial.read();

    if (c == '\n') {
      buffer[pos] = '\0';

      if (!overflow) {
        if (strcmp(buffer, "UNLOCK") == 0) {
          unlockDoor();
        }
        else if (strcmp(buffer, "LOCK") == 0) {
          lockDoor();
        }
        else if (strcmp(buffer, "STATUS") == 0) {
          sendStatus();
        }
      }

      pos = 0;
      overflow = false;
    }
    else if (c != '\r') {
      if (pos < sizeof(buffer) - 1) {
        buffer[pos++] = c;
      } else {
        overflow = true;
      }
    }
  }
}

void setup() {
  Serial.begin(9600);

  SPI.begin();
  rfid.PCD_Init();

  pinMode(RED_LED, OUTPUT);
  pinMode(YELLOW_LED, OUTPUT);
  pinMode(GREEN_LED, OUTPUT);
  pinMode(BUZZER, OUTPUT);

  digitalWrite(BUZZER, LOW);

  for (byte i = 0; i < 4; i++) {
    pinMode(rowPins[i], INPUT);
    pinMode(colPins[i], INPUT_PULLUP);
  }

  doorServo.attach(SERVO_PIN);

  Serial.println("LIFEHACKSTOGO");
  Serial.println("SMART DOOR LOCK V5");

  lockDoor();
}

void loop() {
  unsigned long now = millis();

  if (doorOpen) {
    unsigned long elapsed = now - unlockStart;

    if (elapsed >= unlockTime) {
      lockDoor();
    } else {
      digitalWrite(BUZZER, elapsed < 150);

      if (elapsed >= 4000) {
        setLEDs(LOW, HIGH, LOW);
      } else {
        setLEDs(LOW, LOW, HIGH);
      }
    }
  }

  if (alarmActive) {
    unsigned long elapsed = now - alarmStart;

    if (elapsed >= 1200) {
      alarmActive = false;
      digitalWrite(BUZZER, LOW);
      setLEDs(HIGH, LOW, LOW);
    } else {
      bool pulse = (elapsed % 400) < 200;

      setLEDs(pulse, LOW, LOW);
      digitalWrite(BUZZER, pulse);
    }
  }

  handleWiFi();
  handleKeypad();
  handleRFID();

  if (millis() - lastStatus >= 500) {
    lastStatus = millis();
    sendStatus();
  }
}
