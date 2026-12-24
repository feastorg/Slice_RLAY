// The serial commands: what is refused, and a full receive buffer, which
// releases every relay. Also the e-stop on D2 and the
// watchdog.
#include <vector> // before the macros of Arduino.h
#include <Arduino.h>
#include "check.h"
#include "late_byte.h"
#include "../../rlay_gen1/rlay_gen1.ino"
#include "../../rlay_gen1/serialPrintOutput.ino"
#include "../../rlay_gen1/serialCommandInput.ino"

static void run(int ms)
{
    while (ms--)
    {
        hostMs++;
        loop();
    }
}
static std::string send(const std::string &s)
{
    Serial.out.clear();
    Serial.in += s + "\n";
    run(1);
    return Serial.out;
}
static bool relays(int a, int b, int c, int d)
{
    return hostLevel[9] == a && hostLevel[8] == b && hostLevel[7] == c && hostLevel[6] == d &&
           g_relays[0] == a && g_relays[1] == b && g_relays[2] == c && g_relays[3] == d;
}

static int disables;
static void onDisable()
{
    disables++;
    CHECK(!hostWdtOn && hostMode[9] == -1); // off, and before anything else in setup()
}

int main()
{
    hostOnWdtDisable = onDisable;
    // The e-stop held at power-up: no internal pull-up, and no relay closes.
    for (int pin = 6; pin <= 9; pin++)
        hostLevel[pin] = HIGH;
    hostMsStep = 1;
    setup();
    hostMsStep = 0;
    CHECK(disables == 1 && MCUSR == 0);
    CHECK(hostWdtOn && hostWdtTimeout == WDTO_250MS && hostWdtResets == 0);
    CHECK(Serial.out.find("\r\nREADY\r\nRelays off. Reset: watchdog\r\nType HELP\r\n") != std::string::npos);
    run(3);
    CHECK(hostWdtResets == 3);
    CHECK(hostMode[2] == INPUT);
    CHECK(Serial.out.find("ERR: ESTOP, all relays off\r\n") < Serial.out.find("READY")); // in the boot second
    for (int pin = 6; pin <= 9; pin++)
        CHECK(hostLevel[pin] == LOW);
    CHECK(send("SET 1 ON") == "ERR: ESTOP\r\n");
    CHECK(send("SET 1 OFF") == "OK\r\n");
    CHECK(relays(0, 0, 0, 0));
    hostLevel[2] = HIGH;
    run(30);
    CHECK(relays(0, 0, 0, 0));

    // The board's pin map: SW1 to SW4 on D9 to D6, A_IN1 to A_IN4 on A0 to A3.
    // Each relay switches its own pin and no other.
    for (int ch = 1; ch <= 4; ch++)
    {
        CHECK(hostMode[10 - ch] == OUTPUT);
        const std::string n = std::to_string(ch);
        send("SET " + n + " ON");
        CHECK(relays(ch == 1, ch == 2, ch == 3, ch == 4));
        send("SET " + n + " OFF");
        hostAnalog[A0 + ch - 1] = 1023;
        CHECK(send("READ " + n) == "A" + n + "=11.900\r\n");
        hostAnalog[A0 + ch - 1] = 0;
        CHECK(send("READ " + n) == "A" + n + "=0.000\r\n");
    }
    CHECK(hostMode[10] == -1 && hostMode[11] == -1); // not connected
    CHECK(send("PINS").substr(0, 34) == "Relays: 1:D9  2:D8  3:D7  4:D6\r\nAn");

    // The commands, with the replies they have always had.
    CHECK(send("SET 1 ON") == "OK\r\n");
    CHECK(send("set 3 on\r") == "OK\r\n");
    CHECK(relays(1, 0, 1, 0));
    CHECK(send("GET ALL") == "SW1=ON\r\nSW2=OFF\r\nSW3=ON\r\nSW4=OFF\r\n");
    CHECK(send("SET 3 OFF") == "OK\r\n");
    CHECK(send("GET 3") == "SW3=OFF\r\n");
    CHECK(send("REF 5.5") == "OK\r\n");
    CHECK(send("STREAM 20").substr(0, 4) == "OK\r\n" && g_streamIntervalMs == 20);
    CHECK(send("STREAM OFF") == "OK\r\n" && g_streamIntervalMs == 0);

    // Malformed numbers are refused and change nothing.
    for (const char *bad : {"SET 0 ON", "SET 5 ON", "SET 258 ON", "SET 2x ON", "SET 2", "SET 2 ONN", "GET 257", "READ x",
                            "SET 2 ON x", "SET 2 ON SET 3 ON", "GET 1 2", "HELP me",
                            "REF 5 5", "STREAM 20 1", "REF 5x", "REF nan", "REF 0", "REF 51", "STREAM 9", "STREAM 20x", "ON"})
        CHECK(send(bad).substr(0, 4) == "ERR ");
    CHECK(relays(1, 0, 0, 0) && g_refVoltage == 5.5f && g_streamIntervalMs == 0);
    // A long line is refused whole: its end is not a command of its own.
    Serial.in = std::string(62, 'x');
    run(1);
    CHECK(send("xSET 2 ON") == "ERR Line too long\r\n");
    CHECK(relays(1, 0, 0, 0));

    // Nor does a zero byte end a line early.
    CHECK(send(std::string("SET 2 ON\0", 9)) == "ERR Line too long\r\n");
    CHECK(relays(1, 0, 0, 0));

    // Two commands at once are both taken, one per pass.
    Serial.in = "SET 2 ON\nSET 4 ON\n";
    run(1);
    CHECK(relays(1, 1, 0, 0));
    run(1);
    CHECK(relays(1, 1, 0, 1));

    // 62 bytes waiting are safe. 63 fill the buffer, so bytes may be lost: the
    // relays go off, and nothing in hand or waiting is used.
    Serial.in = std::string(62, '\n');
    run(1);
    CHECK(relays(1, 1, 0, 1));
    run(62);
    Serial.in = "SET 3 "; // half a line in hand
    run(1);
    Serial.out.clear();
    Serial.in = "SET 1 ON\n" + std::string(54, '\n');
    run(1);
    CHECK(relays(0, 0, 0, 0));
    CHECK(Serial.out == "ERR: OVERRUN, all relays off\r\n");
    CHECK(Serial.in.empty());
    // Nothing is taken until the line has been idle for 100 ms.
    Serial.out.clear();
    for (int i = 0; i < 6; i++)
    {
        Serial.in = "SET 1 ON\n";
        run(99);
    }
    CHECK(relays(0, 0, 0, 0) && Serial.out.empty());
    run(2);
    CHECK(send("ON").substr(0, 4) == "ERR "); // the rest of the half line
    CHECK(relays(0, 0, 0, 0));
    CHECK(send("SET 1 ON") == "OK\r\n");
    CHECK(relays(1, 0, 0, 0));

    // One LOW sample of the e-stop opens every relay. Release closes none; it
    // takes 25 ms HIGH and a new SET.
    for (const char *on : {"SET 2 ON", "SET 3 ON", "SET 4 ON"})
        send(on);
    CHECK(relays(1, 1, 1, 1));
    Serial.out.clear();
    hostLevel[2] = LOW;
    run(1);
    CHECK(relays(0, 0, 0, 0));
    CHECK(Serial.out == "ERR: ESTOP, all relays off\r\n");
    CHECK(send("SET 2 ON") == "ERR: ESTOP\r\n");
    hostLevel[2] = HIGH;
    run(10);
    CHECK(send("SET 2 ON") == "ERR: ESTOP\r\n");
    run(100);
    CHECK(relays(0, 0, 0, 0));
    CHECK(send("SET 2 ON") == "OK\r\n");
    CHECK(relays(0, 1, 0, 0));

    // A line that was begun before a stop, or during one, does not run after it.
    // One begun after the release does.
    struct { const char *before, *during, *after; } split[] = {{"SET 1 O", "", "N\n"}, {"", "SET 1 O", "N\n"}, {"SET 1 ON", "", "\n"}};
    for (const auto &l : split)
    {
        Serial.out.clear();
        Serial.in = l.before;
        run(1);
        hostLevel[2] = LOW;
        run(50);
        Serial.in = l.during;
        run(1);
        hostLevel[2] = HIGH;
        run(100);
        Serial.in = std::string(l.after) + "SET 4 ON\n";
        run(1);
        CHECK(relays(0, 0, 0, 0));
        CHECK(Serial.out == "ERR: ESTOP, all relays off\r\nERR: STALE, send it again\r\n");
        run(1);
        CHECK(relays(0, 0, 0, 1));
    }
    // A SET ... OFF counts whatever is before it in its line, a cut one or too much, and a
    // zero byte does not hide it. With more text behind it, it does nothing.
    struct { std::string off; int r1, r4; } ends[] = {
        {"SET 1 OFF", 0, 1}, {"set\t4  off \r", 1, 0}, {std::string("SET 1 OFF\0", 10), 0, 1}, {"SET 5 OFF", 1, 1}, {"SET 0 OFF", 1, 1}, {"SET 1 OFF 4", 1, 1},
        {"SET 1 OFFF", 1, 1}, {"SET 1OFF", 1, 1}, {"SET1 OFF", 1, 1}, {"SET 11 OFF", 1, 1}, {"SET 1 OF", 1, 1}, {"STREAM OFF", 1, 1}, {"OFF", 1, 1}};
    for (const std::string &cut : {std::string(), std::string("SET 1 "), std::string("SET 1 ON"), std::string("SET 1 O"), std::string("S"), std::string("SE"), std::string("SET "),
                                   std::string("SET 2"), std::string("SET\0", 4), std::string(63, 'x'), std::string(90, '7')})
        for (const auto &e : ends)
        {
            if (e.off == "OFF" && cut == "SET 1 ")
                continue; // that is SET 1 OFF
            send("SET 1 ON");
            send("SET 4 ON");
            Serial.in = cut.substr(0, 50);
            run(1);
            Serial.in = cut.size() > 50 ? cut.substr(50) : "";
            run(1);
            const std::string reply = send(e.off);
            CHECK(relays(e.r1, 0, 0, e.r4) && (reply == "OK\r\n") == (e.r1 + e.r4 < 2 || (cut.empty() && e.off == "STREAM OFF")));
            CHECK(send("SET 1 ON") == "OK\r\n" && g_relays[0]); // the next line is a new one
        }
    send("SET 1 OFF");
    send("SET 4 OFF");

    // Half a line that stops for 5 s is dropped: neither its rest nor a line end runs it.
    // A SET ... OFF in it counts, also with its rest only.
    struct { const char *half, *rest, *reply; int r1, r4; } cuts[] = {
        {"SET 4 ON", "\n", "ERR: line cut", 1, 0}, {"SET 4 O", "N\n", "ERR: line cut", 1, 0}, {"SET 4", "SET 4 ON\n", "ERR: line cut", 1, 1},
        {"7777777777777777777777777777777777777777777777777777777777777777777777", "SET 4 ON\n", "ERR: line cut", 1, 1}, {"SET 1 OFF", "\n", "OK\r\n", 0, 0},
        {"SET 4 SET 1 OFF ", "SET 4 ON\n", "OK\r\n", 0, 1}, {"SET 1 O", "FF\n", "ERR: line cut", 0, 0}};
    for (const auto &c : cuts)
    {
        send("SET 1 ON");
        const std::string half = c.half;
        for (size_t i = 0; i < half.size(); i += 40)
        {
            Serial.in = half.substr(i, 40);
            run(1);
        }
        Serial.out.clear();
        run(4900);
        CHECK(relays(1, 0, 0, 0) && Serial.out.empty());
        run(200);
        CHECK(Serial.out.find(c.reply) == 0); // with nothing behind it
        if (strstr(c.half, "OFF"))
            CHECK(relays(0, 0, 0, 0));
        Serial.in = c.rest;
        run(2);
        CHECK(relays(c.r1, 0, 0, c.r4));
        send("SET 4 OFF");
    }
    send("SET 1 OFF");
    // What is left of an old line does not make the next one old.
    Serial.in = "SET 1 O";
    run(2);
    hostLevel[2] = LOW;
    run(5);
    hostLevel[2] = HIGH;
    run(5000);
    Serial.in = "SET 1 ON\n";
    run(2);
    CHECK(relays(1, 0, 0, 0));
    run(6000);
    CHECK(send("SET 1 OFF") == "OK\r\n"); // nor does a pause between two lines
    run(6000);
    CHECK(send("SET 2 ON") == "OK\r\n");
    send("SET 2 OFF");
    // One typed slowly counts.
    for (const char *k : {"SET 1", " ", "O", "N", "\n"})
    {
        run(4900);
        Serial.in = k;
        run(1);
    }
    CHECK(relays(1, 0, 0, 0));
    send("SET 1 OFF");
    // A byte that is there when the 5 s end, but not read yet, is not late.
    Serial.in = "SET 1 O";
    run(1);
    hostMs += 5000;
    CHECK(send("N") == "OK\r\n" && relays(1, 0, 0, 0));
    lateByte::test(run, [] { return hostLevel[7] == HIGH; }, "SET 3 ON", "\n", "SET 3 ON\n", "SET 1 SET 3 OFF");
    lateByte::cuts(run, [] { return std::vector<int>(hostLevel + 6, hostLevel + 10); }, {"SET 1 ON", "SET 3 ON", "\tset  4  on "});

    // Each SET ... OFF in a line counts, as when the line end between two was lost, and no
    // other relay opens.
    struct { const char *line; int r[4]; } several[] = {
        {"SET 1 OFFSET 2 OFF", {0, 0, 1, 1}}, {"SET 1 OFF SET 2 OFF", {0, 0, 1, 1}}, {"set 4 off x SET 2 OFF", {1, 0, 1, 0}}, {"SET 3 OFFSET 3 OFF", {1, 1, 0, 1}},
        {"SET 1 OFFSET 2 ONSET 4 OFF", {0, 1, 1, 0}}, {"SET 1 OFFSET 2 OFFSET 3 OFFSET 4 OFF", {0, 0, 0, 0}}, {"SET 1 OFSET 2 OFF", {1, 0, 1, 1}},
        {"SET 5 OFFSET 2 OFF", {1, 0, 1, 1}}, {"SET 0 OFFSET 2 OFF", {1, 0, 1, 1}}};
    for (const auto &s : several)
    {
        const auto all = [] {
            for (const char *on : {"SET 1 ON", "SET 2 ON", "SET 3 ON", "SET 4 ON"})
                send(on);
        };
        all();
        CHECK(send(s.line) == "OK\r\n" && relays(s.r[0], s.r[1], s.r[2], s.r[3]));
        // Nothing of a line that is refused, cut or dropped is left for the next one.
        all();
        CHECK(send("SET 1 OFF x") == "ERR Too many words\r\n" && relays(1, 1, 1, 1));
        CHECK(send("SET 2 OFF") == "OK\r\n" && relays(1, 0, 1, 1));
        Serial.in = "SET 1 OFF x";
        run(5100);
        CHECK(send("SET 2 OFF") == "OK\r\n" && relays(1, 0, 1, 1));
        CHECK(send("SET 1 OFFSET 2 ON") == "ERR Too many words\r\n" && relays(1, 0, 1, 1));
        Serial.in = "SET 1 OFF x";
        run(1);
        Serial.in = std::string(63, 'x');
        run(150);
        Serial.in = "SET 1 ON"; // in two pieces, so that no line end has come since
        run(1);
        Serial.in = "SET 2 OFF\n";
        run(1);
        CHECK(relays(0, 0, 0, 0));
    }
    // A relay that is not there is refused as such, and nothing opens.
    for (const char *on : {"SET 1 ON", "SET 2 ON", "SET 4 ON"})
        send(on);
    for (const char *bad : {"SET 5 OFF", "SET 0 OFF", "SET 9 OFF"})
        CHECK(send(bad) == "ERR Bad index\r\n" && relays(1, 1, 0, 1));
    CHECK(send("SET 1 SET 5 OFF") == "ERR Too many words\r\n" && relays(1, 1, 0, 1));
    CHECK(send("SET 1 SET 0 OFF") == "ERR Too many words\r\n" && relays(1, 1, 0, 1));
    Serial.in = std::string(63, 'x');
    run(200);

    // Of these lines a SET ... OFF still counts. It closes nothing, and no other
    // line does anything.
    struct { const char *before, *after, *reply; bool opens; } offs[] = {
        {"SET 1 O", "FF\n", "OK\r\n", true}, {"set 1 off", "\n", "OK\r\n", true}, {"", "SET 1 OFF\n", "OK\r\n", true},
        {"SET 2", " OFF\n", "OK\r\n", false}, {"SET 1 OFF", " x\n", "ERR Too many words\r\n", false},
        {"SET 1 OF", "FSET 1 ON\n", "ERR Too many words\r\n", false}, {"SET 9", " OFF\n", "ERR Bad index\r\n", false},
        {"SET 1", "\n", "ERR: STALE, send it again\r\n", false}, {"OF", "F\n", "ERR: STALE, send it again\r\n", false},
        {"STREAM ", "OFF\n", "ERR: STALE, send it again\r\n", false}, {"HE", "LP\n", "ERR: STALE, send it again\r\n", false},
        {"SET 1 OFF                               ", "                              \n", "OK\r\n", true},
        {"SET 2 ON", "SET 1 OFF\n", "OK\r\n", true}};
    for (const auto &l : offs)
    {
        Serial.in = l.before;
        run(1);
        hostLevel[2] = LOW;
        run(50);
        hostLevel[2] = HIGH;
        run(24);
        if (!*l.before)
            Serial.in = "SET 1 "; // unread when the release is seen
        run(1);
        run(20);
        g_relays[0] = true; // as if something newer closed it, to see what the line does
        digitalWrite(9, HIGH);
        Serial.out.clear();
        Serial.in += *l.before ? l.after : "OFF\n";
        run(1);
        CHECK(relays(l.opens ? 0 : 1, 0, 0, 0));
        CHECK(Serial.out == l.reply);
        CHECK(send("SET 1 ON") == "OK\r\n"); // the next line is a new one
        send("SET 1 OFF");
    }

    // A stop that ends while bytes are still being dropped does not make the
    // first line after them an old one.
    Serial.in = std::string(63, 'x');
    hostLevel[2] = LOW;
    run(50);
    hostLevel[2] = HIGH;
    for (int i = 0; i < 60; i++)
    {
        Serial.in += "SET 1 ON\n";
        run(1);
    }
    run(150);
    CHECK(relays(0, 0, 0, 0));
    CHECK(send("SET 4 ON") == "OK\r\n");
    CHECK(relays(0, 0, 0, 1));

    // Bytes that still waited in the receive buffer when the stop ended.
    hostLevel[2] = LOW;
    run(1);
    hostLevel[2] = HIGH;
    run(25);
    Serial.out.clear();
    Serial.in = "SET 1 ON\nSET 2 O"; // unread when the pass begins that sees the release
    run(1);
    Serial.in += "N\nSET 3 ON\n";
    run(3);
    CHECK(relays(0, 0, 1, 0));
    CHECK(Serial.out == "ERR: STALE, send it again\r\nERR: STALE, send it again\r\nOK\r\n");

    // A stop shorter than a loop pass: the interrupt opens the relays, and the
    // next pass holds them open as after any other stop.
    Serial.out.clear();
    hostIsr();
    CHECK(hostLevel[7] == LOW);
    run(1);
    CHECK(relays(0, 0, 0, 0) && Serial.out == "ERR: ESTOP, all relays off\r\n");
    CHECK(send("SET 3 ON") == "ERR: ESTOP\r\n");
    run(30);
    CHECK(relays(0, 0, 0, 0));
    CHECK(send("SET 3 ON") == "OK\r\n" && relays(0, 0, 1, 0));

    // A stop that comes while a SET is being handled, after the pass has read the
    // e-stop: the relay does not close, not even until the next pass.
    send("SET 3 OFF");
    Serial.out.clear();
    hostIsr();
    setRelay(1, true);
    CHECK(relays(0, 0, 0, 0) && Serial.out == "ERR: ESTOP\r\n");
    run(100);
    CHECK(send("SET 1 ON") == "OK\r\n" && relays(1, 0, 0, 0));
    return checkReport("test_serial");
}
