/*
  Relay + Analog Input Test
  Control-only via Serial. Non-blocking. Professional split across 3 files.
  Relays: SW1..SW4 → D9, D8, D7, D6
  Analogs: A_IN1..A_IN4 → A0..A3
  Baud: 115200

  E-stop on D2, LOW = stop: all relays off, and none comes back on release
  until a new SET.

  Commands (case-insensitive):
    HELP
    PINS
    SET <1-4> <ON|OFF>
    GET <1-4|ALL>
    READ <1-4|ALL>
    REF <volts>
    STREAM <ms|OFF>
*/

#include <Arduino.h>
#include <avr/wdt.h>
#include <bread_slice_core.h>

// === Pins ===
const uint8_t RELAY_PINS[4] = {9, 8, 7, 6};      // SW1..SW4
const uint8_t ANALOG_PINS[4] = {A0, A1, A2, A3}; // A_IN1..A_IN4

// No internal pull-up: it would hold an open e-stop line at run
bsc::EStop g_estop(2, bsc::EStop::NoPullUp);

// === Config ===
const uint16_t ADC_MAX = 1023;
float g_refVoltage = 11.90f;          // Adjustable via REF command
unsigned long g_streamIntervalMs = 0; // 0 = OFF
const uint32_t BAUD = 115200;

// === State ===
bool g_relays[4] = {false, false, false, false};
unsigned long g_lastStreamAt = 0;

// === Prototypes (implemented across files) ===
void serialCommandInput();
void printHelp();
void printPins();
void printStatus(uint8_t idx); // 1..4
void printStatusAll();
void printRead(uint8_t idx); // 1..4
void printReadAll();
void printCSVAnalogLine();

void allRelaysOff()
{
    for (uint8_t i = 0; i < 4; i++)
    {
        g_relays[i] = false;
        digitalWrite(RELAY_PINS[i], LOW);
    }
}

// The hardware cuts the coils by itself. This keeps them from coming back on
// release.
void onEstop(bsc::EStop::Event e)
{
    if (e != bsc::EStop::Pressed)
        return;
    allRelaysOff();
    Serial.println(F("ERR: ESTOP, all relays off"));
}

// A stop can be shorter than a loop pass. The hardware drops the coils for as
// long as it lasts, so without this they would close again.
volatile bool g_stopEdge = false;
void estopISR()
{
    g_stopEdge = true;
    for (uint8_t i = 0; i < 4; i++)
        digitalWrite(RELAY_PINS[i], LOW);
}

// What reset the Nano, from the flags in MCUSR. optiboot clears them before the
// sketch starts, so behind it this is usually "unknown".
const __FlashStringHelper *resetCause(uint8_t flags)
{
    if (flags & _BV(WDRF)) return F("watchdog");
    if (flags & _BV(PORF)) return F("power-on");
    if (flags & _BV(BORF)) return F("brown-out");
    if (flags & _BV(EXTRF)) return F("reset pin");
    return F("unknown");
}

// === Setup ===
void setup()
{
    // The flag of a watchdog reset keeps the watchdog on, at 16 ms, whatever
    // wdt_disable() does. Without a bootloader nothing else clears it.
    const uint8_t resetFlags = MCUSR;
    MCUSR = 0;
    wdt_disable();
    Serial.begin(BAUD);
    for (uint8_t i = 0; i < 4; i++)
    {
        pinMode(RELAY_PINS[i], OUTPUT);
        digitalWrite(RELAY_PINS[i], LOW);
        pinMode(ANALOG_PINS[i], INPUT);
    }
    g_estop.begin();
    // Sampled through the boot second, so a line held LOW at power-up is
    // asserted before loop() runs
    bsc::bootWait(g_estop, 1000, onEstop);
    attachInterrupt(digitalPinToInterrupt(2), estopISR, FALLING);
    Serial.println(); // ends a line that the reset cut short
    Serial.println(F("READY"));
    Serial.print(F("Relays off. Reset: "));
    Serial.println(resetCause(resetFlags));
    Serial.println(F("Type HELP"));
    // The longest loop pass is 13.6 ms in simulation
    wdt_enable(WDTO_250MS);
}

// === Loop (non-blocking) ===
void loop()
{
    wdt_reset();
    noInterrupts();
    const bool edge = g_stopEdge;
    g_stopEdge = false;
    interrupts();
    onEstop(g_estop.update(edge || digitalRead(2) == LOW, millis()));
    serialCommandInput();

    if (g_streamIntervalMs > 0)
    {
        const unsigned long now = millis();
        if (now - g_lastStreamAt >= g_streamIntervalMs)
        {
            printCSVAnalogLine();
            g_lastStreamAt = now;
        }
    }
}
