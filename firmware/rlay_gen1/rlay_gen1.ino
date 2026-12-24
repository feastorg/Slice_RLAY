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

// === Setup ===
void setup()
{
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
    Serial.println(F("READY"));
    Serial.println(F("Type HELP"));
}

// === Loop (non-blocking) ===
void loop()
{
    onEstop(g_estop.poll(millis()));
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
