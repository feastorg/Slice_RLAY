#include <Arduino.h>
#include <bsc_parse.h>
#include <limits.h>

// Uses globals from rlay_gen1.ino:
// RELAY_PINS, g_relays, g_refVoltage, g_streamIntervalMs, g_estop

// === Simple line-buffered parser ===
static const size_t BUF_SZ = 64;
static char lineBuf[BUF_SZ];
static size_t lineLen = 0; // stops at BUF_SZ, which marks a line too long
static const unsigned long RX_IDLE_MS = 100;
static const unsigned long RX_LINE_MS = 5000; // a line that stops for longer is dropped
static bool rxOverrun = false; // dropping input until the line is idle
static uint8_t rxOld = 0;      // unread bytes from before the last e-stop release
static bool rxStale = false;   // the line in hand has a byte from before it

// A line begun before an e-stop, or while it lasted, must not run after it: a
// relay may close again only on a new command.
static void pollStale()
{
    static uint8_t stops = 0;
    if (g_estop.asserted() || g_estop.count() == stops)
        return;
    stops = g_estop.count();
    rxOld = Serial.available();
    rxStale = lineLen > 0;
}

static void setRelay(uint8_t idx, bool on)
{
    if (idx < 1 || idx > 4)
    {
        Serial.println(F("ERR Bad index"));
        return;
    }
    const uint8_t i = idx - 1;
    // A stop can come after this pass has read the e-stop. With interrupts off
    // it is either seen here, or opens the relay again as soon as they are on.
    noInterrupts();
    const bool stopped = on && (g_estop.asserted() || g_stopEdge);
    if (!stopped)
    {
        g_relays[i] = on;
        digitalWrite(RELAY_PINS[i], on ? HIGH : LOW);
    }
    interrupts();
    Serial.println(stopped ? F("ERR: ESTOP") : F("OK"));
}

static bool equalsToken(const char *a, const char *b)
{
    // Case-insensitive compare
    while (*a && *b)
    {
        char ca = *a >= 'a' && *a <= 'z' ? *a - 32 : *a;
        char cb = *b >= 'a' && *b <= 'z' ? *b - 32 : *b;
        if (ca != cb)
            return false;
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

// A relay or channel number, 0 if it is not a number from 1 to 4.
static uint8_t parseIndex(const char *s)
{
    long v;
    return bsc::parseLong(s, 1, 4, &v) ? (uint8_t)v : 0;
}

// A full receive buffer may have lost bytes, and what is left can join up into
// a command that was never sent: SET 1 ON and SET 2 OFF into SET 2 ON. So
// nothing from before the line has been idle for RX_IDLE_MS is used. The lost
// bytes may have been a SET ... OFF, so all four relays are released, the state
// they are in at reset and in an e-stop. The core gives no sign of a loss, but
// the buffer stays full until it is read, so this runs every pass.
static void pollOverrun()
{
    static unsigned long lastRx = 0;
    if (!rxOverrun)
    {
        if (Serial.available() < SERIAL_RX_BUFFER_SIZE - 1)
            return;
        rxOverrun = true;
        lineLen = 0;
        rxStale = false;
        allRelaysOff();
        Serial.println(F("ERR: OVERRUN, all relays off"));
        lastRx = millis();
    }
    while (Serial.available())
    {
        Serial.read();
        lastRx = millis();
    }
    if (millis() - lastRx >= RX_IDLE_MS)
    {
        rxOverrun = false;
        rxOld = 0; // those were dropped with the rest
    }
}

static uint8_t offSeen = 0; // how much of a SET # OFF is at the end of what was read

// Follows every byte of the lines. At the end of one that ends in SET <1-4> OFF it
// opens that relay, whatever is before it, and returns true: refused behind a cut
// line, it would leave the relay closed.
static bool takeOff(char c)
{
    static uint8_t idx;
    static const char want[] = "SET # OFF"; // # is the relay, a blank any number of them
    if (c == '\r' || c == '\0')
        return false;
    c = c == '\t' ? ' ' : toupper(c);
    if (c == '\n' && offSeen == 9)
    {
        offSeen = 0;
        setRelay(idx, false);
        return true;
    }
    if (c == ' ' && (offSeen == 4 || offSeen == 6 || offSeen == 9))
        return false;
    if (offSeen == 4 && c >= '1' && c <= '4')
    {
        idx = c - '0';
        offSeen++;
    }
    else if (offSeen < 9 && c == want[offSeen])
        offSeen++;
    else
        offSeen = c == 'S';
    return false;
}

static void refuseStale() { Serial.println(F("ERR: STALE, send it again")); }

// Half a line would wait for ever: its rest, or just a line end, would run it hours
// later. Only an OFF at its end counts, and half an OFF with its rest.
static bool dropCut()
{
    static unsigned long lastByte = 0;
    if (!Serial.available())
        return false;
    const bool cut = lineLen && millis() - lastByte >= RX_LINE_MS;
    lastByte = millis();
    if (!cut)
        return false;
    lineLen = 0;
    rxStale = false;
    if (offSeen == 9)
        takeOff('\n');
    else
        Serial.println(F("ERR: line cut, send it again"));
    return true;
}

// At most one line per loop pass. Of the stale ones only SET <1-4> OFF counts.
void serialCommandInput()
{
    pollStale();
    pollOverrun();
    if (rxOverrun || dropCut())
        return;

    while (Serial.available())
    {
        char c = (char)Serial.read();
        if (rxOld)
        {
            rxOld--;
            rxStale = true;
        }
        if (takeOff(c))
        {
            lineLen = 0;
            rxStale = false;
            return;
        }
        if (c == '\r')
            continue;
        if (c == '\0')
            lineLen = BUF_SZ; // it would end the line early
        if (c != '\n')
        {
            if (lineLen < BUF_SZ)
                lineBuf[lineLen++] = c;
            continue;
        }

        const bool stale = rxStale && lineLen;
        rxStale = false;
        if (lineLen == BUF_SZ)
        {
            lineLen = 0;
            if (stale)
                refuseStale();
            else
                Serial.println(F("ERR Line too long"));
            return;
        }
        lineBuf[lineLen] = '\0';
        lineLen = 0;

        // Tokenize
        if (lineBuf[0] == '\0')
            return; // empty line
        uint8_t words = 0;
        for (const char *p = lineBuf; *p; p++)
            if (*p != ' ' && *p != '\t' && (p == lineBuf || p[-1] == ' ' || p[-1] == '\t'))
                words++;
        char *saveptr = nullptr;
        char *cmd = strtok_r(lineBuf, " \t", &saveptr);
        if (!cmd)
            return;

        if (stale && !equalsToken(cmd, "SET"))
        {
            refuseStale();
            return;
        }
        const bool alone = equalsToken(cmd, "HELP") || equalsToken(cmd, "PINS");
        if (words > (alone ? 1 : equalsToken(cmd, "SET") ? 3 : 2))
        {
            Serial.println(F("ERR Too many words"));
            return;
        }

        // HELP
        if (equalsToken(cmd, "HELP"))
        {
            printHelp();
            return;
        }

        // PINS
        if (equalsToken(cmd, "PINS"))
        {
            printPins();
            return;
        }

        // SET <1-4> <ON|OFF>
        if (equalsToken(cmd, "SET"))
        {
            char *tokIdx = strtok_r(nullptr, " \t", &saveptr);
            char *tokVal = strtok_r(nullptr, " \t", &saveptr);
            if (stale && !(tokVal && equalsToken(tokVal, "OFF")))
            {
                refuseStale();
                return;
            }
            if (!tokIdx || !tokVal)
            {
                Serial.println(F("ERR Usage: SET <1-4> <ON|OFF>"));
                return;
            }
            uint8_t idx = parseIndex(tokIdx);
            if (equalsToken(tokVal, "ON"))
            {
                setRelay(idx, true);
            }
            else if (equalsToken(tokVal, "OFF"))
            {
                setRelay(idx, false);
            }
            else
            {
                Serial.println(F("ERR Use ON|OFF"));
            }
            return;
        }

        // GET <1-4|ALL>
        if (equalsToken(cmd, "GET"))
        {
            char *tok = strtok_r(nullptr, " \t", &saveptr);
            if (!tok)
            {
                Serial.println(F("ERR Usage: GET <1-4|ALL>"));
                return;
            }
            if (equalsToken(tok, "ALL"))
            {
                printStatusAll();
            }
            else
            {
                uint8_t idx = parseIndex(tok);
                printStatus(idx);
            }
            return;
        }

        // READ <1-4|ALL>
        if (equalsToken(cmd, "READ"))
        {
            char *tok = strtok_r(nullptr, " \t", &saveptr);
            if (!tok)
            {
                Serial.println(F("ERR Usage: READ <1-4|ALL>"));
                return;
            }
            if (equalsToken(tok, "ALL"))
            {
                printReadAll();
            }
            else
            {
                uint8_t idx = parseIndex(tok);
                printRead(idx);
            }
            return;
        }

        // REF <volts>
        if (equalsToken(cmd, "REF"))
        {
            char *tok = strtok_r(nullptr, " \t", &saveptr);
            if (!tok)
            {
                Serial.println(F("ERR Usage: REF <volts>"));
                return;
            }
            float v;
            if (!bsc::parseFloat(tok, 0.0f, 50.0f, &v) || v == 0.0f)
            {
                Serial.println(F("ERR Out of range"));
                return;
            }
            g_refVoltage = v;
            Serial.println(F("OK"));
            return;
        }

        // STREAM <ms|OFF>
        if (equalsToken(cmd, "STREAM"))
        {
            char *tok = strtok_r(nullptr, " \t", &saveptr);
            if (!tok)
            {
                Serial.println(F("ERR Usage: STREAM <ms|OFF>"));
                return;
            }
            if (equalsToken(tok, "OFF"))
            {
                g_streamIntervalMs = 0;
                Serial.println(F("OK"));
            }
            else
            {
                long ms;
                if (!bsc::parseLong(tok, 10, LONG_MAX, &ms))
                {
                    Serial.println(F("ERR Min 10ms"));
                    return;
                }
                g_streamIntervalMs = (unsigned long)ms;
                Serial.println(F("OK"));
            }
            return;
        }

        // Unknown
        Serial.print(F("ERR Unknown: "));
        Serial.println(cmd);
        return;
    }
}
