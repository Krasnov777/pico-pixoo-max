// Home Assistant over its REST API with a long-lived token: reads the outside
// temperature sensor, a weather entity and up to four extra sensors, one
// small request at a time (round-robin), and backs off when HA is down.
#pragma once
#include <stdint.h>
#include "settings.h"

namespace ha {

struct Value {               // a sensor, formatted for the 3x5 font
    bool ok = false;
    char text[12] = "--";    // "21.4*C", "612PPM", "ON"
    char name[16] = "";
    float num = 0;
    bool numeric = false;
};

struct Weather {
    bool ok = false;
    char condition[20] = ""; // HA condition: "partlycloudy", "rainy", ...
    float temp = 0;
    char unit[4] = "C";
    int humidity = -1;
    float wind = -1;
    char wind_unit[8] = "";
};

enum class Status : uint8_t { Off, NoWifi, Connecting, Ok, AuthError, Unreachable };

void begin();
void reconfigure();          // after a settings change
void tick();                 // call from loop()
int  test();                 // GET /api/: HTTP status (200 = token OK), or <0

const Value&   temp();
const Weather& weather();
const Value&   extra(int i);
Status         status();
const char*    status_text();

}  // namespace ha
