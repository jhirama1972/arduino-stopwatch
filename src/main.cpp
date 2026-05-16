#include <Arduino.h>
#include <Wire.h>
#include <U8g2lib.h>

#define BUTTON_PIN    2
#define BUTTON_PIN_MASK _BV(PD2)
#define BUTTON_DEBOUNCE_TICKS 3 // 30ms at 10ms timer interval
#define TIMER1_COMPARE_VALUE 2499 // 16MHz / 64 / 2500 = 100Hz -> 10ms
#define SERIAL_BAUDRATE 115200
#define TIME_BUF_SIZE 16
#define CENTISECONDS_PER_SECOND 100
#define SECONDS_PER_MINUTE 60

U8G2_SSD1306_128X32_UNIVISION_F_HW_I2C u8g2(U8G2_R0, /* reset=*/ U8X8_PIN_NONE);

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

  static bool firstDraw = true;
  static bool prevRunning = false;
  bool statusChanged = (running != prevRunning) || firstDraw;
  firstDraw = false;
  prevRunning = running;

  uint32_t secondsTotal = centis / CENTISECONDS_PER_SECOND;
  uint8_t minutes = secondsTotal / SECONDS_PER_MINUTE;
  uint8_t seconds = secondsTotal % SECONDS_PER_MINUTE;
  uint8_t centiseconds = centis % CENTISECONDS_PER_SECOND;

  char buf[TIME_BUF_SIZE];
  snprintf(buf, sizeof(buf), "%02u:%02u.%02u", minutes, seconds, centiseconds);

  // 時刻エリア(tile rows 0-1, 上16px)のみ転送
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_9x15_tf);
  u8g2.setCursor(0, 11);
  u8g2.print(buf);
  u8g2.updateDisplayArea(0, 0, 16, 2);

  // 状態エリア(tile rows 2-3, 下16px)は変化時のみ転送
  if (statusChanged) {
    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_6x10_tf);
    u8g2.setCursor(0, 28);
    u8g2.print(running ? F("RUN") : F("STOP"));
    u8g2.updateDisplayArea(0, 2, 16, 2);
  }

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

  u8g2.setBusClock(400000);
  if (!u8g2.begin()) {
    Serial.println(F("U8G2 init failed"));
    for (;;);
  }

  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_9x15_tf);
  u8g2.setCursor(0, 11);
  u8g2.print(F("00:00.00"));
  u8g2.setFont(u8g2_font_6x10_tf);
  u8g2.setCursor(0, 28);
  u8g2.print(F("STOP"));
  u8g2.sendBuffer();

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
