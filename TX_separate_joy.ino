#include <esp_now.h>
#include <WiFi.h>

uint8_t broadcastAddress[] = {0x48, 0x3F, 0xDA, 0x69, 0xD9, 0x59};

// Joystick pins
const int joyLR = 35;
const int joyFB = 34;

// Calibrated centers
const int centerLR = 2896;
const int centerFB = 2960;

// Zones
const int deadZone     = 300;
const int activateZone = 900;

enum ControlState {
  STOP,
  FB_ACTIVE,
  LR_ACTIVE
};

ControlState state = STOP;
char lastCommand = 'S';
unsigned long lastSent = 0;

bool inDeadzone(int val, int center) {
  return abs(val - center) < deadZone;
}

void setup() {
  Serial.begin(115200);

  pinMode(joyLR, INPUT);
  pinMode(joyFB, INPUT);

  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  esp_now_init();

  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, broadcastAddress, 6);
  peer.channel = 0;
  peer.encrypt = false;
  esp_now_add_peer(&peer);

  Serial.println("State-latched joystick control active 🔒");
}

void loop() {
  int lrVal = analogRead(joyLR);
  int fbVal = analogRead(joyFB);

  int lrDiff = lrVal - centerLR;
  int fbDiff = fbVal - centerFB;

  char command = 'S';

  switch (state) {

    case STOP:
      if (abs(fbDiff) > activateZone) {
        state = FB_ACTIVE;
      } else if (abs(lrDiff) > activateZone) {
        state = LR_ACTIVE;
      }
      break;

    case FB_ACTIVE:
      if (inDeadzone(fbVal, centerFB) && inDeadzone(lrVal, centerLR)) {
        state = STOP;
      }
      break;

    case LR_ACTIVE:
      if (inDeadzone(fbVal, centerFB) && inDeadzone(lrVal, centerLR)) {
        state = STOP;
      }
      break;
  }

  // Output command based on locked state
  if (state == FB_ACTIVE) {
    command = (fbDiff > 0) ? 'F' : 'B';
  }
  else if (state == LR_ACTIVE) {
    command = (lrDiff > 0) ? 'R' : 'L';
  }
  else {
    command = 'S';
  }

  if (command != lastCommand || millis() - lastSent > 300) {
    esp_now_send(broadcastAddress, (uint8_t *)&command, 1);
    lastCommand = command;
    lastSent = millis();
  }

  Serial.print("LR=");
  Serial.print(lrVal);
  Serial.print(" FB=");
  Serial.print(fbVal);
  Serial.print(" STATE=");
  Serial.print(state);
  Serial.print(" CMD=");
  Serial.println(command);

  delay(40);
}
