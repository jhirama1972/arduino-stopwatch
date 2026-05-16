#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 32
#define OLED_RESET    -1
#define OLED_I2C_ADDRESS 0x3C
#define BUTTON_PIN    2
#define BUTTON_PIN_MASK _BV(PD2)
#define BUTTON_DEBOUNCE_TICKS 3 // 30ms at 10ms timer interval
#define TIMER1_COMPARE_VALUE 2499 // 16MHz / 64 / 2500 = 100Hz -> 10ms
#define SERIAL_BAUDRATE 115200
#define TIME_BUF_SIZE 16
#define CENTISECONDS_PER_SECOND 100
#define SECONDS_PER_MINUTE 60

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

volatile uint32_t stopwatchCentis = 0;
volatile bool stopwatchRunning = false;
volatile bool updateDisplayRequest = false;
volatile bool buttonEventPending = false;
volatile uint8_t buttonDebounceTicks = 0;

void setupTimer1() {
  noInterrupts();
  TCCR1A = 0;
  TCCR1B = 0;
  TCNT1 = 0;
  OCR1A = TIMER1_COMPARE_VALUE; // 16MHz / 64 / 2500 = 100Hz -> 10ms
  TCCR1B |= (1 << WGM12);
  TCCR1B |= (1 << CS11) | (1 << CS10);
  TIMSK1 |= (1 << OCIE1A);
  interrupts();
}

ISR(TIMER1_COMPA_vect) {
  if (stopwatchRunning) {
    stopwatchCentis++;
    if (stopwatchCentis % 10 == 0) {
      updateDisplayRequest = true;
    }
  }

  if (buttonEventPending) {
    if (++buttonDebounceTicks >= BUTTON_DEBOUNCE_TICKS) {
      buttonEventPending = false;
      buttonDebounceTicks = 0;
      if ((PIND & BUTTON_PIN_MASK) == 0) {
        stopwatchRunning = !stopwatchRunning;
        updateDisplayRequest = true;
      }
    }
  }
}

void buttonISR() {
  buttonEventPending = true;
  buttonDebounceTicks = 0;
}

void drawStopwatch(uint32_t centis, bool running) {
  unsigned long startTime = micros();

  uint32_t secondsTotal = centis / CENTISECONDS_PER_SECOND;
  uint8_t minutes = secondsTotal / SECONDS_PER_MINUTE;
  uint8_t seconds = secondsTotal % SECONDS_PER_MINUTE;
  uint8_t centiseconds = centis % CENTISECONDS_PER_SECOND;

  display.clearDisplay();
  display.setTextSize(2);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);
  char buf[TIME_BUF_SIZE];
  snprintf(buf, sizeof(buf), "%02u:%02u.%02u", minutes, seconds, centiseconds);
  display.println(buf);

  display.setTextSize(1);
  display.setCursor(0, 24);
  if (running) {
    display.println(F("RUN"));
  } else {
    display.println(F("STOP"));
  }
  display.display();

  unsigned long elapsed = micros() - startTime;
  Serial.print(F("drawStopwatch time: "));
  Serial.print(elapsed);
  Serial.println(F(" us"));
}

void setup() {
  Serial.begin(SERIAL_BAUDRATE);
  delay(100);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(BUTTON_PIN), buttonISR, FALLING);

  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_I2C_ADDRESS)) {
    Serial.println(F("SSD1306 allocation failed"));
    for (;;);
  }

  display.clearDisplay();
  display.setTextSize(2);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);
  display.println(F("00:00.00"));
  display.setTextSize(1);
  display.setCursor(0, 24);
  display.println(F("STOP"));
  display.display();

  setupTimer1();
}

void loop() {
  if (updateDisplayRequest) {
    noInterrupts();
    uint32_t centis = stopwatchCentis;
    bool running = stopwatchRunning;
    updateDisplayRequest = false;
    interrupts();
    drawStopwatch(centis, running);
  }
}
