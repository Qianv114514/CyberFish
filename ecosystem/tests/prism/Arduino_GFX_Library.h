#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>

constexpr int OUTPUT=1, LOW=0, HIGH=1, BLACK=0, FSPI=0, GFX_NOT_DEFINED=-1, ST7789_COLMOD=0x3a;
inline unsigned clockUs{}, bands{};
inline std::array<uint16_t, 240*240> capture{};
inline unsigned micros() { return clockUs; }
inline void delay(unsigned) {}
inline void pinMode(int,int) {}
inline void digitalWrite(int,int) {}
struct MockEsp {
    unsigned getFreeHeap() { return 123456; }
    unsigned getFreePsram() { return 7000000; }
    unsigned getPsramSize() { return 8388608; }
};
inline MockEsp ESP;
struct MockSerial {
    std::string output;
    int input=-1;
    int available() { return input>=0; }
    int read() { int c=input; input=-1; return c; }
    void begin(unsigned baud) { if (baud!=115200) std::abort(); }
    template<typename... Args> void printf(const char* fmt, Args... args) {
        char buffer[256]{};
        std::snprintf(buffer,sizeof(buffer),fmt,args...);
        output+=buffer;
    }
};
inline MockSerial Serial;
struct Arduino_ESP32SPI {
    Arduino_ESP32SPI(int,int,int,int,int,int) {}
    void beginWrite() {}
    void endWrite() {}
    void writeC8D8(int,int) {}
    void writeCommand(int) {}
    void write(int) {}
};
struct Arduino_ST7789 {
    int offset;
    Arduino_ST7789(Arduino_ESP32SPI*,int,int,bool,int,int,int,int row,int,int):offset(row) {}
    bool begin(int hz) { return hz==40000000; }
    void fillScreen(int) {}
    void draw16bitRGBBitmap(int x,int y,uint16_t* data,int w,int h) {
        if (x || offset || y!=int(bands)*12 || w!=240 || h!=12 || bands>=20) std::abort();
        std::copy_n(data,w*h,capture.begin()+w*y);
        ++bands;
        clockUs+=1000;
    }
};
