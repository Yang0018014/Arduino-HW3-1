const bool COMMON_ANODE = false;

const int PIN_RED    = 3;   
const int PIN_GREEN  = 4;   
const int PIN_BLUE   = 5;  
const int PIN_BUTTON = 2;   

const unsigned long DEBOUNCE_DELAY    = 30;  
const unsigned long LONG_PRESS_MS     = 600;  
const unsigned long DOUBLE_CLICK_MS   = 400;  
const unsigned long BLINK_INTERVAL_MS   = 250;  
const unsigned long BREATHE_PERIOD_MS = 2400; 
const unsigned long RAINBOW_STEP_MS   = 25;   

enum Mode {
  MODE_CONSTANT = 0,
  MODE_BLINK,
  MODE_BREATHING,
  MODE_RAINBOW,
  MODE_COUNT
};

struct ColorRGB {
  uint8_t r;
  uint8_t g;
  uint8_t b;
};

const ColorRGB COLORS[] = {
  {255, 0, 0},    
  {0, 255, 0},     
  {0, 0, 255},     
  {255, 180, 0},   
  {0, 255, 255},   
  {255, 0, 255},   
  {255, 255, 255}  
};
const int COLOR_COUNT = sizeof(COLORS) / sizeof(COLORS[0]);

Mode currentMode = MODE_CONSTANT;
int currentColorIndex = 0;

int lastRawReading = HIGH;
int stableButtonState = HIGH;
unsigned long lastDebounceTime = 0;
unsigned long buttonPressStart = 0;
bool isButtonPressed = false;
bool longPressTriggered = false;

bool waitingSecondClick = false;
unsigned long firstClickReleaseTime = 0;

unsigned long lastBlinkToggle = 0;
bool blinkStateOn = true;
unsigned long lastRainbowUpdate = 0;
uint8_t rainbowHue = 0;

void writeRGB(uint8_t r, uint8_t g, uint8_t b) {
  if (COMMON_ANODE) {
    r = 255 - r;
    g = 255 - g;
    b = 255 - b;
  }
  analogWrite(PIN_RED, r);
  analogWrite(PIN_GREEN, g);
  analogWrite(PIN_BLUE, b);
}

ColorRGB wheel(uint8_t pos) {
  pos = 255 - pos;
  ColorRGB c;
  if (pos < 85) {
    c.r = 255 - pos * 3;
    c.g = 0;
    c.b = pos * 3;
  } else if (pos < 170) {
    pos -= 85;
    c.r = 0;
    c.g = pos * 3;
    c.b = 255 - pos * 3;
  } else {
    pos -= 170;
    c.r = pos * 3;
    c.g = 255 - pos * 3;
    c.b = 0;
  }
  return c;
}

void handleShortClick() {
  if (currentMode == MODE_RAINBOW) {
    currentMode = MODE_CONSTANT;
  }
  currentColorIndex = (currentColorIndex + 1) % COLOR_COUNT;
  blinkStateOn = true;
  lastBlinkToggle = millis();
  Serial.print("Short Click -> Color Index: ");
  Serial.println(currentColorIndex);
}

void handleLongPress() {
  if (currentMode == MODE_RAINBOW) {
    currentMode = MODE_CONSTANT;
  } else {
    currentMode = static_cast<Mode>((currentMode + 1) % 3);
  }
  blinkStateOn = true;
  lastBlinkToggle = millis();
  Serial.print("Long Press -> Mode: ");
  Serial.println(currentMode);
}

void handleDoubleClick() {
  if (currentMode == MODE_RAINBOW) {
    currentMode = MODE_CONSTANT;
  } else {
    currentMode = MODE_RAINBOW;
  }
  Serial.print("Double Click -> Mode: ");
  Serial.println(currentMode);
}

void updateButton(unsigned long now) {
  int reading = digitalRead(PIN_BUTTON);

  if (reading != lastRawReading) {
    lastDebounceTime = now;
  }
  lastRawReading = reading;

  if ((now - lastDebounceTime) > DEBOUNCE_DELAY) {
    if (reading != stableButtonState) {
      stableButtonState = reading;

      if (stableButtonState == LOW) {
        isButtonPressed = true;
        longPressTriggered = false;
        buttonPressStart = now;
      } else if (stableButtonState == HIGH && isButtonPressed) {
        isButtonPressed = false;
        unsigned long pressDuration = now - buttonPressStart;

        if (!longPressTriggered && pressDuration < LONG_PRESS_MS) {
          if (waitingSecondClick && (now - firstClickReleaseTime) <= DOUBLE_CLICK_MS) {
            waitingSecondClick = false;
            handleDoubleClick();
          } else {
            waitingSecondClick = true;
            firstClickReleaseTime = now;
          }
        }
      }
    }
  }

  if (isButtonPressed && !longPressTriggered && (now - buttonPressStart) >= LONG_PRESS_MS) {
    longPressTriggered = true;
    waitingSecondClick = false;
    handleLongPress();
  }

  if (waitingSecondClick && (now - firstClickReleaseTime) > DOUBLE_CLICK_MS) {
    waitingSecondClick = false;
    handleShortClick();
  }
}

void updateLight(unsigned long now) {
  ColorRGB base = COLORS[currentColorIndex];

  switch (currentMode) {
    case MODE_CONSTANT: {
      writeRGB(base.r, base.g, base.b);
      break;
    }

    case MODE_BLINK: {
      if (now - lastBlinkToggle >= BLINK_INTERVAL_MS) {
        lastBlinkToggle = now;
        blinkStateOn = !blinkStateOn;
      }
      if (blinkStateOn) {
        writeRGB(base.r, base.g, base.b);
      } else {
        writeRGB(0, 0, 0);
      }
      break;
    }

    case MODE_BREATHING: {
      unsigned long phase = now % BREATHE_PERIOD_MS;
      float halfPeriod = BREATHE_PERIOD_MS / 2.0f;
      float brightnessRatio = (phase <= halfPeriod)
          ? (phase / halfPeriod)
          : ((BREATHE_PERIOD_MS - phase) / halfPeriod);

      uint8_t r = static_cast<uint8_t>(base.r * brightnessRatio);
      uint8_t g = static_cast<uint8_t>(base.g * brightnessRatio);
      uint8_t b = static_cast<uint8_t>(base.b * brightnessRatio);
      writeRGB(r, g, b);
      break;
    }

    case MODE_RAINBOW: {
      if (now - lastRainbowUpdate >= RAINBOW_STEP_MS) {
        lastRainbowUpdate = now;
        rainbowHue++;
      }
      ColorRGB rc = wheel(rainbowHue);
      writeRGB(rc.r, rc.g, rc.b);
      break;
    }

    default:
      break;
  }
}

void setup() {
  pinMode(PIN_RED, OUTPUT);
  pinMode(PIN_GREEN, OUTPUT);
  pinMode(PIN_BLUE, OUTPUT);
  pinMode(PIN_BUTTON, INPUT_PULLUP);

  Serial.begin(9600);
  writeRGB(COLORS[currentColorIndex].r, COLORS[currentColorIndex].g, COLORS[currentColorIndex].b);
}

void loop() {
  unsigned long now = millis();
  updateButton(now);
  updateLight(now);
}
