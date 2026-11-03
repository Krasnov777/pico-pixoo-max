#pragma once
#include "Arduino.h"
struct File { explicit operator bool() const { return false; } void close() {} size_t write(const uint8_t*, size_t) { return 0; } int read() { return -1; } size_t readBytes(char*, size_t) { return 0; } size_t write(uint8_t) { return 0; } };
struct FS { bool begin() { return true; } void format() {} File open(const char*, const char*) { return File(); } bool remove(const char*) { return true; } };
extern FS LittleFS;
