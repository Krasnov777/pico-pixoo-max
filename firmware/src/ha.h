// Home Assistant over its REST API with a long-lived token: reads the outside
// temperature/humidity, a weather entity and up to four rooms (temperature +
// humidity), one small request at a time (round-robin), and backs off when HA
// is down. Two binary_sensors (doorbell, door) are watched every few seconds
// and turned into events for the notification overlay.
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
enum class Event : uint8_t { None, Doorbell, DoorOpen, DoorClosed };

void begin();
void reconfigure();          // after a settings change
void tick();                 // call from loop()
int  test();                 // GET /api/: HTTP status (200 = token OK), or <0
Event take_event();          // the last doorbell/door change, once

const Value&   temp();
const Value&   humidity();   // outside; falls back to the weather entity's humidity
const Weather& weather();
const Value&   room_temp(int i);
const Value&   room_hum(int i);
Status         status();
const char*    status_text();
uint16_t       last_ms();    // duration of the last request (diagnostics)

}  // namespace ha
