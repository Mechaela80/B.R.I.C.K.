#pragma once
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <ctime>
#include <iostream>
#include <map>
#include <vector>
#include <ArduinoJson.h>
#include "PinMap.h"
using std::min;
constexpr double PI = 3.141592653589793, TWO_PI = 2 * PI;
uint32_t tick = 100;
uint32_t millis()
{
    return tick;
}
void delay(uint32_t ms)
{
    tick += ms;
}
time_t fakeNow(time_t *)
{
    return 1800000000 + tick / 1000;
}
#define time fakeNow
bool getLocalTime(tm *t, int)
{
    auto n = fakeNow(nullptr);
    return localtime_r(&n, t);
}
void configTime(int, int, const char *, const char *) {}
uint32_t esp_random()
{
    static uint32_t n = 0;
    return ++n;
}
#define ps_malloc malloc
#define constrain(x, lo, hi) std::clamp((x), (lo), (hi))
#define isAlphaNumeric(c) std::isalnum((unsigned char)c)

struct String : std::string
{
    using std::string::string;
    size_t write(const uint8_t *p, size_t n)
    {
        append((const char *)p, n);
        return n;
    }
    size_t write(uint8_t c)
    {
        push_back(c);
        return 1;
    }
    String() = default;
    String(const std::string &s) : std::string(s) {}
    template <typename T, typename = std::enable_if_t<std::is_integral_v<T>>>
    explicit String(T n) : std::string(std::to_string(n))
    {
    }
    bool isEmpty() const
    {
        return empty();
    }
    int indexOf(char c) const
    {
        return int(find(c));
    }
    int indexOf(const String &s) const
    {
        return int(find(s));
    }
    void toLowerCase()
    {
        for (char &c : *this)
            c = std::tolower((unsigned char)c);
    }
    void trim()
    {
        size_t s = 0;
        while (s < size() && std::isspace((unsigned char)(*this)[s]))
            ++s;
        size_t e = size();
        while (e > s && std::isspace((unsigned char)(*this)[e - 1]))
            --e;
        assign(substr(s, e - s));
    }
    bool equalsIgnoreCase(const String &other) const
    {
        if (size() != other.size())
            return false;
        for (size_t i = 0; i < size(); ++i)
            if (std::tolower((unsigned char)(*this)[i]) != std::tolower((unsigned char)other[i]))
                return false;
        return true;
    }
    String substring(unsigned start, unsigned end) const
    {
        return substr(start, end - start);
    }
};
String operator+(const String &a, int b)
{
    return String(a + String(b));
}
void convertFromJson(JsonVariantConst v, String &s)
{
    s = v.as<std::string>();
}
void convertToJson(const String &s, JsonVariant v)
{
    v.set(std::string(s));
}

struct Preferences
{
    static inline std::map<std::string, String> data;
    bool begin(const char *, bool, const char *)
    {
        return true;
    }
    String getString(const char *k, const char *fallback)
    {
        return data.count(k) ? data[k] : String(fallback);
    }
    size_t putString(const char *k, String s)
    {
        data[k] = s;
        return s.size();
    }
    size_t getBytesLength(const char *k)
    {
        return data.count(k) ? data[k].size() : 0;
    }
    size_t getBytes(const char *k, void *p, size_t n)
    {
        n = min(n, data.at(k).size());
        memcpy(p, data.at(k).data(), n);
        return n;
    }
    size_t putBytes(const char *k, const void *p, size_t n)
    {
        data[k] = String((const char *)p, n);
        return n;
    }
    bool putBool(const char *k, bool b)
    {
        data[k] = b ? "1" : "0";
        return true;
    }
    bool getBool(const char *k, bool fallback)
    {
        return data.count(k) ? data[k] == "1" : fallback;
    }
    bool clear()
    {
        data.clear();
        return true;
    }
};

constexpr int HIGH = 1, LOW = 0, OUTPUT = 1, ESP_OK = 0, I2S_GPIO_UNUSED = -1;
bool pins[50]{};
void pinMode(int, int) {}
void digitalWrite(int pin, bool on)
{
    pins[pin] = on;
}
using gpio_num_t = int;
using i2s_chan_handle_t = int;
struct i2s_chan_config_t
{
    int dma_frame_num;
    bool auto_clear;
};
struct i2s_std_config_t
{
    int clk_cfg, slot_cfg;
    struct
    {
        int mclk, bclk, ws, dout, din;
    } gpio_cfg;
};
#define I2S_CHANNEL_DEFAULT_CONFIG(...)                                                                  \
    {                                                                                                    \
    }
#define I2S_STD_CLK_DEFAULT_CONFIG(...) 0
#define I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(...) 0
int i2s_new_channel(void *, int *, int *)
{
    return 0;
}
int i2s_channel_init_std_mode(int, void *)
{
    return 0;
}
int i2s_channel_enable(int)
{
    return 0;
}
int i2s_channel_disable(int)
{
    return 0;
}
std::vector<int32_t> frames;
size_t cursor = 0, written = 0;
int i2s_channel_read(int, void *p, size_t n, size_t *bytes, int)
{
    if (cursor + n / 4 > frames.size())
        return -1;
    memcpy(p, frames.data() + cursor, n);
    cursor += n / 4;
    *bytes = n;
    return 0;
}
void i2s_channel_write(int, void *, size_t n, size_t *bytes, int)
{
    *bytes = n;
    written += n;
}

struct Stream
{
    virtual size_t write(const uint8_t *, size_t) = 0;
    virtual size_t write(uint8_t) = 0;
    virtual int available() = 0, read() = 0, peek() = 0;
};
struct NetworkClientSecure
{
    static inline bool wsOpen = false;
    static inline std::vector<uint8_t> wsTx, wsRx;
    static inline size_t wsRxPos = 0;
    void useBuiltinCACertBundle() {}
    void setTimeout(int) {}
    bool connect(const char *, uint16_t)
    {
        wsOpen = true;
        return true;
    }
    bool connected()
    {
        return wsOpen;
    }
    void stop()
    {
        wsOpen = false;
    }
    size_t write(const uint8_t *p, size_t n)
    {
        wsTx.insert(wsTx.end(), p, p + n);
        return n;
    }
    int available()
    {
        return wsRxPos < wsRx.size() ? int(wsRx.size() - wsRxPos) : 0;
    }
    int read()
    {
        return wsRxPos < wsRx.size() ? wsRx[wsRxPos++] : -1;
    }
    int read(uint8_t *dst, size_t n)
    {
        size_t avail = wsRxPos < wsRx.size() ? wsRx.size() - wsRxPos : 0;
        size_t take = min(n, avail);
        if (take)
        {
            memcpy(dst, wsRx.data() + wsRxPos, take);
            wsRxPos += take;
        }
        return int(take);
    }
};
struct HTTPClient
{
    static inline int status = 200, calls = 0;
    static inline String payload, lastUrl, lastBody;
    static inline std::vector<String> replies;
    void setTimeout(int) {}
    bool begin(NetworkClientSecure &, String url)
    {
        lastUrl = url;
        return true;
    }
    void addHeader(String, String) {}
    int POST(uint8_t *body, size_t len)
    {
        ++calls;
        lastBody = body && len ? String((const char *)body, len) : "";
        if (!replies.empty())
        {
            payload = replies.back();
            replies.pop_back();
        }
        return status;
    }
    int GET()
    {
        ++calls;
        return status;
    }
    int writeToStream(Stream *stream)
    {
        return stream->write((const uint8_t *)payload.data(), payload.size());
    }
};
using TaskHandle_t = int;
constexpr int pdTRUE = 1, pdPASS = 1, portMAX_DELAY = -1;
int xTaskCreatePinnedToCore(void (*)(void *), const char *, int, void *, int, int *h, int)
{
    *h = 1;
    return 1;
}
void xTaskNotifyGive(int) {}
struct Yield
{
};
void ulTaskNotifyTake(int, int)
{
    static bool run = true;
    run = !run;
    if (run)
        throw Yield{};
}

constexpr int WIFI_ALL_CHANNEL_SCAN = 1;
constexpr int HTTP_GET = 0, HTTP_POST = 1, DIGEST_AUTH = 1, WIFI_AP = 1, WIFI_STA = 2;
struct WebServer
{
    WebServer(int) {}
    int code = 0;
    String input, output;
    bool auth = true;
    String arg(String)
    {
        return input;
    }
    String header(String k)
    {
        return k == "X-Brick" ? "1" : "";
    }
    bool authenticate(String, String)
    {
        return auth;
    }
    void requestAuthentication(int, String, String)
    {
        code = 401;
    }
    void send(int c, String, String s)
    {
        code = c;
        output = s;
    }
    void send_P(int, String, const char *) {}
    void sendHeader(String, String) {}
    void collectHeaders(const char **, int) {}
    void on(String, int, void (*)()) {}
    void onNotFound(void (*)()) {}
    void begin() {}
    void stop() {}
    void handleClient() {}
};
struct DNSServer
{
    void start(int, String, int) {}
    void processNextRequest() {}
};
struct
{
    bool online = true;
    bool isConnected()
    {
        return online;
    }
    void disconnect()
    {
        online = false;
    }
    void mode(int) {}
    void softAP(String, String, int, bool, int) {}
    int softAPIP()
    {
        return 0;
    }
    void persistent(bool) {}
    void begin(String, String) {}
    int retries = 0;
    void reconnect() { ++retries; }
    void setScanMethod(int) {}
    void setAutoReconnect(bool) {}
} WiFi;
struct
{
    void begin(String) {}
    void end() {}
    void addService(String, String, int) {}
} MDNS;
struct
{
    void begin(int) {}
} Serial;
struct
{
    void restart()
    {
        assert(false);
    }
} ESP;
int random(int)
{
    return 0;
}
