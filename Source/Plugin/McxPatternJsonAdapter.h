#pragma once

#include "../DSP/Core/McxEngine.h"
#include "../Sequencer/McxPatternSequencer.h"
#include <juce_core/juce_core.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace abdmcx
{

namespace detail
{
[[nodiscard]] inline int mapMotionTargetNameToParamId(const juce::String& name) noexcept
{
    if (name == "cutoff") return 0;
    if (name == "resonance") return 1;
    if (name == "pan") return 7;
    if (name == "sendA") return 8;
    if (name == "sendB") return 9;
    if (name == "sendC") return 47;
    if (name == "sendD") return 48;
    return -1;
}

[[nodiscard]] inline int mapGrooveMode(const juce::String& m) noexcept
{
    if (m == "custom") return 1;
    if (m == "off") return 2;
    return 0;
}

[[nodiscard]] inline int mapGrooveAlgorithm(const juce::String& a) noexcept
{
    if (a == "tr909") return 1;
    if (a == "sp1200") return 2;
    if (a == "triplet") return 3;
    if (a == "dilla") return 4;
    return 0;
}

[[nodiscard]] inline juce::String motionTargetName(int paramId) noexcept
{
    switch (paramId)
    {
        case 0: return "cutoff";
        case 1: return "resonance";
        case 7: return "pan";
        case 8: return "sendA";
        case 9: return "sendB";
        case 47: return "sendC";
        case 48: return "sendD";
        default: return juce::String::formatted("param%d", paramId);
    }
}

[[nodiscard]] inline std::uint32_t motionHashFromLaneKey(const juce::String& key) noexcept
{
    const auto hex = key.startsWith("lane_") ? key.substring(5) : juce::String();
    if (hex.length() != 8) return 0u;
    std::uint32_t value = 0u;
    for (int i = 0; i < 8; ++i)
    {
        const auto c = hex[i];
        int digit = 0;
        if (c >= '0' && c <= '9') digit = static_cast<int>(c - '0');
        else if (c >= 'a' && c <= 'f') digit = static_cast<int>(c - 'a') + 10;
        else if (c >= 'A' && c <= 'F') digit = static_cast<int>(c - 'A') + 10;
        else return 0u;
        value = (value << 4) | static_cast<std::uint32_t>(digit);
    }
    return value != 0u ? value : 1u;
}

[[nodiscard]] inline juce::String motionLaneKey(const McxPatternSequencer::MotionLane& lane) noexcept
{
    const auto knownName = motionTargetName(lane.paramId);
    if (lane.paramId >= 0
        && lane.paramHash == McxPatternSequencer::hashMotionParamId(knownName.toStdString())) return knownName;
    if (lane.paramHash != 0u)
        return "lane_" + juce::String::formatted("%08X", lane.paramHash);
    return knownName;
}
} // namespace detail

/**
 * @brief Converts a WebView2 pattern DTO into McxPatternSequencer double-buffer (lock-free).
 */
inline void importPatternJson(McxEngine& engine, int partIdx, const juce::DynamicObject& obj) noexcept
{
    if (partIdx < 0 || partIdx >= McxEngine::kNumParts)
        return;

    auto& seq = engine.sequencer();
    if (obj.hasProperty("bars"))
        seq.setBars(static_cast<int>(obj.getProperty("bars")));
    if (obj.hasProperty("ppq"))
        seq.setPpq(static_cast<int>(obj.getProperty("ppq")));

    McxPatternSequencer::PartPattern pat {};
    const int totalTicks = std::max(1, seq.getTotalTicks());

    if (const auto notesVar = obj.getProperty("notes"); notesVar.isArray())
    {
        if (const auto* arr = notesVar.getArray())
        {
            for (const auto& item : *arr)
            {
                if (!item.isObject() || pat.eventCount >= McxPatternSequencer::kMaxEventsPerPart)
                    continue;
                const auto* nObj = item.getDynamicObject();
                if (!nObj) continue;

                auto& ev = pat.events[static_cast<std::size_t>(pat.eventCount++)];
                ev.startTick = std::clamp(static_cast<int>(nObj->getProperty("startTick")), 0, totalTicks - 1);
                ev.durationTicks = std::max(1, static_cast<int>(nObj->getProperty("durationTicks")));
                ev.midiNote = static_cast<std::uint8_t>(std::clamp(static_cast<int>(nObj->getProperty("midiNote")), 0, 127));
                ev.velocity = static_cast<std::uint8_t>(std::clamp(static_cast<int>(nObj->getProperty("velocity")), 1, 127));
                ev.slide = static_cast<bool>(nObj->getProperty("slide"));
                ev.active = true;
            }
        }
    }

    if (const auto motionVar = obj.getProperty("motion"); motionVar.isObject())
    {
        if (const auto* mObj = motionVar.getDynamicObject())
        {
            int laneIdx = 0;
            for (const auto& prop : mObj->getProperties())
            {
                if (laneIdx >= McxPatternSequencer::kMaxMotionLanes) break;
                const auto keyStr = prop.name.toString();
                const int paramId = detail::mapMotionTargetNameToParamId(keyStr);
                const auto keyHash = detail::motionHashFromLaneKey(keyStr);
                const auto pHash = keyHash != 0u ? keyHash
                                                 : McxPatternSequencer::hashMotionParamId(keyStr.toStdString());
                if ((paramId < 0 && pHash == 0u) || !prop.value.isArray()) continue;
                const auto* pts = prop.value.getArray();
                if (!pts) continue;

                auto& lane = pat.motionLanes[static_cast<std::size_t>(laneIdx++)];
                lane.paramId = paramId;
                lane.paramHash = pHash;
                for (const auto& ptVar : *pts)
                {
                    if (!ptVar.isObject() || lane.count >= McxPatternSequencer::kMaxMotionPoints)
                        continue;
                    const auto* ptObj = ptVar.getDynamicObject();
                    if (!ptObj) continue;
                    lane.points[static_cast<std::size_t>(lane.count++)] = {
                        std::clamp(static_cast<int>(ptObj->getProperty("tick")), 0, totalTicks - 1),
                        static_cast<float>(ptObj->getProperty("value"))
                    };
                }
            }
        }
    }

    seq.replacePartPattern(partIdx, pat);
}

inline void applyPatternDtoToEngine(McxEngine& engine, int partIdx, const juce::DynamicObject& obj) noexcept
{
    importPatternJson(engine, partIdx, obj);
}

/**
 * @brief Exports up to kMaxMotionLanes lanes by their full parameter name or by their
 *        exact uint32 hash (lane_XXXXXXXX). Bounded arrays prevent memory saturation.
 */
inline juce::var exportPatternJson(const McxEngine& engine, int partIdx)
{
    juce::DynamicObject::Ptr root = new juce::DynamicObject();
    root->setProperty("part", partIdx);
    if (partIdx < 0 || partIdx >= McxEngine::kNumParts) return juce::var(root.get());

    const auto& seq = engine.sequencer();
    McxPatternSequencer::PartPattern pat {};
    if (!seq.copyPartPattern(partIdx, pat)) return juce::var(root.get());
    root->setProperty("bars", seq.getBars());
    root->setProperty("ppq", seq.getPpq());

    juce::Array<juce::var> notes;
    notes.ensureStorageAllocated(std::min<int>(pat.eventCount, McxPatternSequencer::kMaxEventsPerPart));
    for (int i = 0; i < pat.eventCount && i < McxPatternSequencer::kMaxEventsPerPart; ++i)
    {
        const auto& ev = pat.events[static_cast<std::size_t>(i)];
        if (!ev.active) continue;
        juce::DynamicObject::Ptr note = new juce::DynamicObject();
        note->setProperty("startTick", ev.startTick);
        note->setProperty("durationTicks", ev.durationTicks);
        note->setProperty("midiNote", static_cast<int>(ev.midiNote));
        note->setProperty("velocity", static_cast<int>(ev.velocity));
        note->setProperty("slide", ev.slide);
        notes.add(juce::var(note.get()));
    }
    root->setProperty("notes", notes);

    juce::DynamicObject::Ptr motion = new juce::DynamicObject();
    for (int laneIdx = 0; laneIdx < McxPatternSequencer::kMaxMotionLanes; ++laneIdx)
    {
        const auto& lane = pat.motionLanes[static_cast<std::size_t>(laneIdx)];
        if (lane.count <= 0) continue;
        juce::Array<juce::var> points;
        points.ensureStorageAllocated(std::min<int>(lane.count, McxPatternSequencer::kMaxMotionPoints));
        for (int pointIdx = 0; pointIdx < lane.count && pointIdx < McxPatternSequencer::kMaxMotionPoints; ++pointIdx)
        {
            const auto& pt = lane.points[static_cast<std::size_t>(pointIdx)];
            juce::DynamicObject::Ptr point = new juce::DynamicObject();
            point->setProperty("tick", pt.tick);
            point->setProperty("value", std::isfinite(pt.value) ? pt.value : 0.0f);
            points.add(juce::var(point.get()));
        }
        motion->setProperty(detail::motionLaneKey(lane), points);
    }
    root->setProperty("motion", juce::var(motion.get()));
    return juce::var(root.get());
}

} // namespace abdmcx
