#pragma once
// McxDryBridgeCommon.h — Helpers JUCE-free del puente WebUI (choc::json, Base64, log, banks dir).
// Límite: < 250 líneas.
#include <choc/text/choc_JSON.h>

#include <array>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace abdmcx {

inline std::string jsonEscape(std::string_view s)
{
    std::string out;
    out.reserve(s.size() + 8);
    for (char c : s)
    {
        switch (c)
        {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (static_cast<unsigned char>(c) < 0x20u)
                {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned>(static_cast<unsigned char>(c)));
                    out += buf;
                }
                else
                {
                    out.push_back(c);
                }
                break;
        }
    }
    return out;
}

inline bool jsonBool(const choc::value::Value& obj, std::string_view key, bool fallback = false)
{
    if (!obj.isObject() || !obj.hasObjectMember(key)) return fallback;
    const auto v = obj[key];
    if (v.isBool()) return v.getBool();
    if (v.isInt() || v.isFloat()) return v.getWithDefault<double>(fallback ? 1.0 : 0.0) != 0.0;
    return fallback;
}

inline std::string wrapNativeEvent(std::string_view dataJson)
{
    return "{\"__abdEvents\":[{\"event\":\"onNativeTelemetry\",\"data\":" +
           std::string(dataJson) + "}]}";
}

inline std::string wrapNativeEvents(const std::vector<std::string>& events)
{
    std::ostringstream os;
    os << "{\"__abdEvents\":[";
    for (std::size_t i = 0; i < events.size(); ++i)
    {
        if (i > 0) os << ",";
        os << "{\"event\":\"onNativeTelemetry\",\"data\":" << events[i] << "}";
    }
    os << "]}";
    return os.str();
}

inline std::string base64Encode(const std::uint8_t* data, std::size_t len)
{
    static constexpr const char* table = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve(((len + 2) / 3) * 4);
    for (std::size_t i = 0; i < len; i += 3)
    {
        std::uint32_t b = 0;
        std::size_t n = 0;
        for (std::size_t j = 0; j < 3 && i + j < len; ++j)
        {
            b = (b << 8) | data[i + j];
            ++n;
        }
        b <<= (3 - n) * 8;
        for (std::size_t j = 4; j-- > 0;)
        {
            if (j < 4 - (3 - n)) out.push_back(table[(b >> (j * 6)) & 0x3F]);
            else out.push_back('=');
        }
    }
    return out;
}

inline std::string base64Decode(std::string_view s)
{
    static constexpr std::uint8_t table[256] = {
        255,255,255,255, 255,255,255,255, 255,255,255,255, 255,255,255,255,
        255,255,255,255, 255,255,255,255, 255,255,255,255, 255,255,255,255,
        255,255,255,255, 255,255,255,255, 255,255,255, 62, 255,255,255, 63,
         52, 53, 54, 55,  56, 57, 58, 59,  60, 61,255,255, 255,255,255,255,
        255,  0,  1,  2,   3,  4,  5,  6,   7,  8,  9, 10,  11, 12, 13, 14,
         15, 16, 17, 18,  19, 20, 21, 22,  23, 24, 25,255, 255,255,255,255,
        255, 26, 27, 28,  29, 30, 31, 32,  33, 34, 35, 36,  37, 38, 39, 40,
         41, 42, 43, 44,  45, 46, 47, 48,  49, 50, 51,255, 255,255,255,255,
        255,255,255,255, 255,255,255,255, 255,255,255,255, 255,255,255,255,
        255,255,255,255, 255,255,255,255, 255,255,255,255, 255,255,255,255,
        255,255,255,255, 255,255,255,255, 255,255,255,255, 255,255,255,255,
        255,255,255,255, 255,255,255,255, 255,255,255,255, 255,255,255,255,
        255,255,255,255, 255,255,255,255, 255,255,255,255, 255,255,255,255,
        255,255,255,255, 255,255,255,255, 255,255,255,255, 255,255,255,255,
        255,255,255,255, 255,255,255,255, 255,255,255,255, 255,255,255,255,
        255,255,255,255, 255,255,255,255, 255,255,255,255, 255,255,255,255
    };
    std::string out;
    std::uint32_t b = 0;
    std::size_t n = 0;
    for (char c : s)
    {
        if (c == '=' || c == ' ' || c == '\n' || c == '\r' || c == '\t') continue;
        std::uint8_t v = table[(unsigned char)c];
        if (v == 255) continue;
        b = (b << 6) | v;
        ++n;
        if (n == 4)
        {
            out.push_back(static_cast<char>((b >> 16) & 0xFF));
            out.push_back(static_cast<char>((b >> 8) & 0xFF));
            out.push_back(static_cast<char>(b & 0xFF));
            b = 0; n = 0;
        }
    }
    if (n == 2) out.push_back(static_cast<char>((b >> 4) & 0xFF));
    else if (n == 3)
    {
        out.push_back(static_cast<char>((b >> 10) & 0xFF));
        out.push_back(static_cast<char>((b >> 2) & 0xFF));
    }
    return out;
}

inline void writeDryDiagLog(std::string_view tag, std::string_view message)
{
    static std::mutex logMutex;
    std::lock_guard<std::mutex> lock(logMutex);
    const auto logPath = std::filesystem::temp_directory_path() / "ABDMCX0X_dry.log";
    std::ofstream ofs(logPath, std::ios::app);
    if (ofs)
        ofs << "[" << tag << "] " << message << "\n";
}

inline std::string resolveWorkingDir()
{
    std::vector<std::filesystem::path> candidates;
    const std::filesystem::path cwd = std::filesystem::current_path();
    candidates.push_back(cwd / "WebUI" / "public");
    candidates.push_back(cwd / "WebUI" / "dist");
    candidates.push_back(cwd);
    candidates.push_back(cwd / ".." / ".." / "WebUI" / "public");
    candidates.push_back(cwd / ".." / ".." / "WebUI" / "dist");
    if (const char* banksEnv = std::getenv("ABDSYNTHS_BANKS_DIR"); banksEnv && *banksEnv)
        candidates.emplace_back(std::filesystem::path(banksEnv));
    for (const auto& c : candidates)
    {
        std::error_code ec;
        if (std::filesystem::is_directory(c / "banks", ec) || std::filesystem::is_directory(c / "Banks", ec))
            return c.lexically_normal().generic_string();
    }
    return {};
}

inline std::string resolveBanksDir() { return resolveWorkingDir(); }

} // namespace abdmcx
