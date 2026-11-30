#pragma once

/* ABDMCX0X -- JSON codec for McxBankLayoutState: banks, 64-bit pin mask, mute/solo and bank names.
   Split out of McxBankLayout.h on 2026-11-28 to pay its line-limit debt; that header includes this
   one at the end, so the type is always declared before these definitions. See
   DOCS/AUDITORIA_LIMITES_LINEAS.md */

#include "SynthCore/MiniJsonParser.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>

namespace abdmcx
{

inline void McxBankLayoutState::appendJsonEscaped(std::ostringstream& os, std::string_view text)
{
    for (const char ch : text)
    {
        const unsigned char uch = static_cast<unsigned char>(ch);
        if (ch == '\\') os << "\\\\";
        else if (ch == '"') os << "\\\"";
        else if (ch == '\n') os << "\\n";
        else if (ch == '\r') os << "\\r";
        else if (ch == '\t') os << "\\t";
        else if (uch >= 0x20u && uch != 0x7Fu) os << ch;
    }
}

inline std::string McxBankLayoutState::serializeJson() const
{
    const int bCount = std::clamp(bankCount, 1, kMaxBanks);
    const int act = std::clamp(activeBank, 0, bCount - 1);
    std::ostringstream os;
    os << "{\"bankCount\":" << bCount
       << ",\"activeBank\":" << act
       << ",\"banks\":[";
    for (int b = 0; b < bCount; ++b)
    {
        if (b > 0) os << ',';
        os << '[';
        for (int s = 0; s < kSlotsPerBank; ++s)
        {
            if (s > 0) os << ',';
            os << static_cast<int>(slots[static_cast<std::size_t>(b)][static_cast<std::size_t>(s)]);
        }
        os << ']';
    }
    os << "],\"pinnedMask64\":["
       << static_cast<unsigned int>((pinnedMask >> 0) & 0xFFFFull) << ','
       << static_cast<unsigned int>((pinnedMask >> 16) & 0xFFFFull) << ','
       << static_cast<unsigned int>((pinnedMask >> 32) & 0xFFFFull) << ','
       << static_cast<unsigned int>((pinnedMask >> 48) & 0xFFFFull) << "]"
       << ",\"bankMuteMask\":" << static_cast<unsigned int>(bankMuteMask)
       << ",\"bankSoloMask\":" << static_cast<unsigned int>(bankSoloMask)
       << ",\"bankNames\":[";
    for (int b = 0; b < bCount; ++b)
    {
        if (b > 0) os << ',';
        os << '"';
        appendJsonEscaped(os, bankNames[static_cast<std::size_t>(b)]);
        os << '"';
    }
    os << "]}";
    return os.str();
}

inline bool McxBankLayoutState::deserializeJson(std::string_view jsonText)
{
    if (jsonText.empty()) return false;
    abd::synth::json::JsonValue root;
    if (!abd::synth::json::parseJson(jsonText, root) || !root.isObject())
        return false;

    const auto* banksVal = root.find("banks");
    if (banksVal == nullptr || !banksVal->isArray() || banksVal->arrVal.empty())
        return false;

    std::array<std::array<std::int8_t, kSlotsPerBank>, kMaxBanks> nextSlots {};
    for (auto& bRow : nextSlots) bRow.fill(-1);

    const int arrCount = static_cast<int>(banksVal->arrVal.size());
    const int parsedBankCount = std::clamp(root.getInt("bankCount", arrCount), 1, std::min(kMaxBanks, arrCount));
    std::uint64_t seenMask = 0ull;

    for (int b = 0; b < parsedBankCount; ++b)
    {
        const auto& rowVal = banksVal->arrVal[static_cast<std::size_t>(b)];
        if (!rowVal.isArray()) continue;
        const int lim = std::min(kSlotsPerBank, static_cast<int>(rowVal.arrVal.size()));
        for (int s = 0; s < lim; ++s)
        {
            const auto& cell = rowVal.arrVal[static_cast<std::size_t>(s)];
            if (!cell.isNumber()) continue;
            const int pid = static_cast<int>(cell.numVal);
            if (pid >= 0 && pid < kMaxParts)
            {
                const std::uint64_t bit = (1ull << pid);
                if ((seenMask & bit) == 0ull)
                {
                    seenMask |= bit;
                    nextSlots[static_cast<std::size_t>(b)][static_cast<std::size_t>(s)] = static_cast<std::int8_t>(pid);
                }
            }
        }
    }

    std::uint64_t nextPinned = 0x000000000000FFFFull;
    if (const auto* pinArr = root.find("pinnedMask64"); pinArr && pinArr->isArray())
    {
        nextPinned = 0ull;
        const int words = std::min(4, static_cast<int>(pinArr->arrVal.size()));
        for (int w = 0; w < words; ++w)
        {
            const auto& item = pinArr->arrVal[static_cast<std::size_t>(w)];
            if (!item.isNumber()) continue;
            const std::uint64_t word = static_cast<std::uint64_t>(std::clamp(static_cast<int>(item.numVal), 0, 65535));
            nextPinned |= (word << (w * 16));
        }
    }

    const auto nextBankMute = static_cast<std::uint8_t>(std::clamp(root.getInt("bankMuteMask", 0), 0, 255));
    const auto nextBankSolo = static_cast<std::uint8_t>(std::clamp(root.getInt("bankSoloMask", 0), 0, 255));
    std::array<std::string, kMaxBanks> nextNames {};
    if (const auto* namesArr = root.find("bankNames"); namesArr && namesArr->isArray())
    {
        const int lim = std::min(kMaxBanks, static_cast<int>(namesArr->arrVal.size()));
        for (int b = 0; b < lim; ++b)
        {
            const auto& item = namesArr->arrVal[static_cast<std::size_t>(b)];
            if (item.isString())
                nextNames[static_cast<std::size_t>(b)] = sanitizeBankName(item.strVal);
        }
    }

    bankCount = parsedBankCount;
    activeBank = std::clamp(root.getInt("activeBank", 0), 0, bankCount - 1);
    slots = nextSlots;
    pinnedMask = nextPinned;
    bankMuteMask = nextBankMute;
    bankSoloMask = nextBankSolo;
    bankNames = std::move(nextNames);
    return true;
}

} // namespace abdmcx
