#include <Arduino.h>
#include <avr/interrupt.h>
#include "buzz.hpp"
#include "led.hpp"

#define SW_0 2
#define SW_NO 9

#define BUZZ 11
#define PRESCALER 128

uint16_t notes[] = {262, 294, 330, 349, 392, 440, 494};
uint16_t sharps[] = {277, 311, 349, 370, 415, 466, 524};
typedef enum notes {
  C = 0,
  D,
  E,
  F,
  G,
  A,
  B,
  UNDEF,
} notes_t;

volatile byte sw_event = 0x00;
volatile byte sw_prev = 0x06;
volatile unsigned long last_press = 0;

// 0000 0011
ISR(PCINT0_vect) {
  byte now = PINB & 0x06;
  byte edge = sw_prev & ~now;
  sw_prev = now;

  if (millis() - last_press < 200) {
    return;
  }
  last_press = millis();

  sw_event = edge >> 1;
}

void turn_off_buzz(void);
void control_buzzer(byte event);

void setup(void) {
  Serial.begin(9600);
  for (int i = 0; i < SW_NO; ++i) {
    pinMode(SW_0 + i, INPUT_PULLUP);
  }
  pinMode(BUZZ, OUTPUT);

  PCICR |= (1 << PCIE0);            // PCIE2(PCINT16~23)
  PCMSK0 = (1 << PB1) | (1 << PB2); // PB1, PB2
}

void loop(void) {
  noInterrupts();
  byte event = sw_event;
  sw_event = 0x00;
  sw_prev = 0x06;
  interrupts();

  if (event) {
    Serial.print("event=");
    Serial.println(event);
  }
  control_buzzer(event);

  // delay(100);
}

void turn_off_buzz(void) {
  set_oc(&TCCR2A, false);
  digitalWrite(BUZZ, LOW);
}

void control_buzzer(byte event) {
  static bool oct_on = false;
  static bool sharp_on = false;
  static bool buzz_on = false;
  static notes_t prev_note = UNDEF;

  bool sharp = event & 0x01;
  bool oct = event & 0x02;
  sharp_on = (!sharp_on && sharp) || (sharp_on && !sharp);
  oct_on = (!oct_on && oct) || (oct_on && !oct);
  byte sw_notes = ~(((PIND & 0xFC) >> 2) | ((PINB & (1 << PINB0)) << 6));
  notes_t note = UNDEF;
  for (byte i = 0; i < SW_NO - 2; ++i) {
    if ((sw_notes >> i) & 1) {
      note = (notes_t)i;
    }
  }

  if (buzz_on && note == UNDEF) {
    buzz_on = false;
    turn_off_buzz();
  } else if (prev_note != note) {
    if (buzz_on) {
      buzz_on = false;
      turn_off_buzz();
    }
    buzz_on = true;

    uint16_t freq = sharp_on ? sharps[note] : notes[note];
    if (oct_on) {
      freq *= 2;
    }
    setup_timer2a_ctc(true, PRESCALER, freq);

    Serial.print("CDEFGAB-"[note]);
    Serial.print("\0#"[sharp_on]);
    Serial.println("45"[oct_on]);
  }
  prev_note = note;
}
