#include <EEPROM.h>

// Yet another MIDI clock pedal Arduino Nano project
// (C) 2026 Niels Ott <niels@drni.de>
// Code under the terms of GNU GPL v3

#define LED 3 // LED output for blinking LED, must be PWM-capable
#define TAP 2 // Button input, must be interrupt-capable

#define PWM_ON 10 // LED brightness

#define MAX_DELAY 1000  // minimum 30 BPM in MIDI
#define MIN_DELAY 250   // maximum 240 BPM in MIDI

#define MIDI_SERIAL Serial // set to what is your serial port on your specific Arduino board

#define LED_BLINK_TIME 30 // one led blink is this long (msec)

#define DEBOUNCE_TIME 180   // msecs if debounce time for lousy buttons

#define TAP_TIMEOUT_MILLIS 2*MAX_DELAY // taps longer than this will not be counted

#define EEPROM_ADDR 0   // store tempo to this address

static unsigned long lastMillis = 0;
static unsigned long midiBeatMicros = 20833; // corresponds to 120bpm in the measure of 24 beats per quarter node
static unsigned long lastBounceMillis = 0;

static byte midiBeatsCounter = 0;

// stores a delay value of unsigned long to eeprom
void storeToEeprom(unsigned long delayValue) {

  EEPROM.put(EEPROM_ADDR, delayValue);
  
}

// reads a delay value of unsigned long from eeprom
unsigned long readFromEeprom() {

  unsigned long result = 0;
  EEPROM.get(EEPROM_ADDR, result);
  return result;

}

// update the tempo from a tap interval
// (note that inside this function, the main cpu clock may not run when called from the interrupt handler)
void updateTempo(unsigned long quarterNoteMillis, boolean storeTempo=true) {

  midiBeatMicros = (quarterNoteMillis * 1000) / 24;

  midiBeatsCounter = 0;

  if ( storeTempo ) {
    storeToEeprom(quarterNoteMillis);
  }  
 
}


// do an accurate microseconds delay
// (microsecond delays longer than 16383 will not be accurate, so split into ms and µs parts)
void accurateMicroDelay(unsigned long t) {
  
  delay(t / 1000);
  delayMicroseconds(t % 1000);
  
}

// puts a tap delay time into the valid min/max range for midi and returns the result
unsigned long putDelayInValidRange(unsigned long delayTime) {
  
      if (delayTime < MIN_DELAY) {
        return(MIN_DELAY);
      }
      
      if ( delayTime > MAX_DELAY ) {
        return(MAX_DELAY);
      }

      return(delayTime);  
 
}

// interrupt handler that is called when the button goes on LOW (is pushed)
// (note that inside this function, the main cpu clock does not run)
void tapHit() {

  // compute difference between last button press and now
  unsigned long now = millis();
  unsigned long bounceDiff = now - lastBounceMillis;
  lastBounceMillis = now;
  
  boolean buttonState = digitalRead(TAP);

  // if the difference was not too short (if it was not a bouce if the button)...
  if ( (bounceDiff > DEBOUNCE_TIME) && (buttonState == LOW) ) {

    unsigned long diff = now - lastMillis;
    lastMillis = now;

    // do several checks and set the correct new tempo
    if (diff <= TAP_TIMEOUT_MILLIS) {
      updateTempo(putDelayInValidRange(diff));
    }  
  } 
  
}

// send one single MIDI Clock Beat (24 are needed per quarter note)
void sendMidiBeat() {

  MIDI_SERIAL.write(0xF8);

}

void setup() {

  // set pin modes properly
  pinMode(TAP, INPUT_PULLUP);

  // install interrupt handler for the tap button / foot switch
  attachInterrupt(digitalPinToInterrupt(TAP), tapHit, FALLING);  
  
  // MIDI baud rate
  MIDI_SERIAL.begin(31250);  

  updateTempo(putDelayInValidRange(readFromEeprom()), false);

}

void loop() {

    //
    // One loop corresponds to 1 midi beat, which is a quarter note / 24
    //
    // Send out 24 MIDI "beats" per quarter note
    //

    if (midiBeatsCounter == 0) {
        // first midi beat: include LED blink
      analogWrite(LED, PWM_ON);
      if ( midiBeatMicros > LED_BLINK_TIME * 1000 ) {
        accurateMicroDelay(LED_BLINK_TIME *1000 );
        analogWrite(LED, 0);
        accurateMicroDelay(midiBeatMicros - LED_BLINK_TIME *1000 );
      } else {
        accurateMicroDelay(midiBeatMicros);
        analogWrite(LED, 0);
      }
    } else {
      accurateMicroDelay(midiBeatMicros);  
    }
    sendMidiBeat();

    midiBeatsCounter++;
    if (midiBeatsCounter > 23) {
      midiBeatsCounter = 0;
    }

}
