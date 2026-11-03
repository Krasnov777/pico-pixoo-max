#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <string>
extern uint32_t fake_ms;
inline uint32_t millis() { return fake_ms; }
struct SerialStub { template <class... A> void printf(const char* f, A... a) { ::printf(f, a...); } void println(const char* s) { puts(s); } };
extern SerialStub Serial;
class String : public std::string { public: using std::string::string; String(const std::string& s) : std::string(s) {} };
