#include "McxEngine.h"

#include <algorithm>
#include <cmath>

namespace abdmcx
{

namespace
{
/** Drum pads arrive either as raw 0..15 indices or as GM notes 36..51. */
[[nodiscard]] int drumPadIndexForNote(int note) noexcept
{
    if (note >= 0 && note < 16) return note;
    if (note >= 36 && note < 52) return note - 36;
    return -1;
}
} // namespace

void McxEngine::emitExternalNoteOn(int partIdx, const McxPartState& p, int note, float velocity, std::int32_t sampleOffset) noexcept
{
    const int clampedNote = std::clamp(note, 0, 127);
    const std::uint8_t outNote = p.isDrumKit
        ? p.drumRemapper.slotToExternal[static_cast<std::size_t>(p.drumRemapper.inputToSlot[static_cast<std::size_t>(clampedNote)])]
        : static_cast<std::uint8_t>(clampedNote);
    const float velClamped = std::clamp(velocity, 0.0f, 1.0f);
    const std::uint8_t velByte = static_cast<std::uint8_t>(std::clamp<int>(static_cast<int>(std::lround(velClamped * 127.0f)), 1, 127));
    if (partIdx >= 0 && partIdx < kNumParts)
    {
        auto& mp = partMidiPeaks_[static_cast<std::size_t>(partIdx)];
        mp = std::max(mp, velClamped);
    }
    if (outboundQueue_ != nullptr)
        outboundQueue_->push(HardwareMirrorRouter::makeNoteOn(p.midiChannel, outNote, velByte, sampleOffset, p.midiPortIndex));
}

void McxEngine::emitExternalNoteOff(int /*partIdx*/, const McxPartState& p, int note, std::int32_t sampleOffset) noexcept
{
    const int clampedNote = std::clamp(note, 0, 127);
    const std::uint8_t outNote = p.isDrumKit
        ? p.drumRemapper.slotToExternal[static_cast<std::size_t>(p.drumRemapper.inputToSlot[static_cast<std::size_t>(clampedNote)])]
        : static_cast<std::uint8_t>(clampedNote);
    if (outboundQueue_ != nullptr)
        outboundQueue_->push(HardwareMirrorRouter::makeNoteOff(p.midiChannel, outNote, sampleOffset, p.midiPortIndex));
}

void McxEngine::dispatchNoteOnToOutputs(int partIdx, int note, float velocity, float eventAccent, std::int32_t sampleOffset) noexcept
{
    const auto& p = part(partIdx);
    if (HardwareMirrorRouter::routesToInternal(p.routeMode))
        triggerInternalVoice(partIdx, note, velocity, eventAccent);
    if (HardwareMirrorRouter::routesToExternal(p.routeMode))
        emitExternalNoteOn(partIdx, p, note, velocity, sampleOffset);
}

void McxEngine::dispatchNoteOffToOutputs(int partIdx, int note, std::int32_t sampleOffset) noexcept
{
    const auto& p = part(partIdx);
    if (HardwareMirrorRouter::routesToInternal(p.routeMode))
        releaseInternalVoice(partIdx, note);
    if (HardwareMirrorRouter::routesToExternal(p.routeMode))
        emitExternalNoteOff(partIdx, p, note, sampleOffset);
}

void McxEngine::triggerPartNoteOn(int partIndex, int inputNote, float velocity, std::int32_t sampleOffset) noexcept
{
    const int idx = std::clamp(partIndex, 0, kNumParts - 1);
    auto& p = parts_[static_cast<std::size_t>(idx)];
    if (!p.enabled) return;

    const int rawIn = std::clamp(inputNote, 0, 127);
    int effNote = (p.followGlobalTranspose && !p.isDrumKit) ? transposer_.processNote(rawIn) : rawIn;
    if (p.isDrumKit)
    {
        const int padIdx = drumPadIndexForNote(rawIn);
        if (padIdx >= 0)
        {
            const int vel127 = static_cast<int>(std::lround(std::clamp(velocity, 0.0f, 1.0f) * 127.0f));
            effNote = p.resolveDrumPadLayerNote(padIdx, vel127, effNote);
        }
    }
    const int prevLatched = static_cast<int>(p.latchedNoteMap[static_cast<std::size_t>(rawIn)]);
    if (prevLatched >= 0 && prevLatched != effNote)
    {
        if (p.arp.isEnabled()) p.arp.noteOff(prevLatched);
        else dispatchNoteOffToOutputs(idx, prevLatched, sampleOffset);
    }
    p.latchedNoteMap[static_cast<std::size_t>(rawIn)] = static_cast<std::int8_t>(effNote);
    const bool isMidiDuckSrc = (scConfig_.sourcePart >= 0) ? (idx == scConfig_.sourcePart) : ((p.isDrumKit || idx == 9) && (rawIn == 35 || rawIn == 36));
    if (midiDuckEnabled_ && isMidiDuckSrc) triggerSidechainDuck(std::clamp(velocity, 0.4f, 1.0f));
    if (p.arp.isEnabled()) p.arp.noteOn(effNote, velocity);
    else dispatchNoteOnToOutputs(idx, effNote, velocity, accentAmount_, sampleOffset);
}

void McxEngine::releasePartNoteOff(int partIndex, int inputNote, std::int32_t sampleOffset) noexcept
{
    const int idx = std::clamp(partIndex, 0, kNumParts - 1);
    auto& p = parts_[static_cast<std::size_t>(idx)];
    if (!p.enabled) return;

    const int rawIn = std::clamp(inputNote, 0, 127);
    int effNote = static_cast<int>(p.latchedNoteMap[static_cast<std::size_t>(rawIn)]);
    if (effNote < 0)
        effNote = (p.followGlobalTranspose && !p.isDrumKit) ? transposer_.processNote(rawIn) : rawIn;
    p.latchedNoteMap[static_cast<std::size_t>(rawIn)] = -1;
    if (p.arp.isEnabled()) p.arp.noteOff(effNote);
    else dispatchNoteOffToOutputs(idx, effNote, sampleOffset);
}

void McxEngine::triggerInternalNoteOnly(int partIndex, int midiNote, float velocity) noexcept
{
    const int idx = std::clamp(partIndex, 0, kNumParts - 1);
    auto& p = parts_[static_cast<std::size_t>(idx)];
    if (!p.enabled || !HardwareMirrorRouter::routesToInternal(p.routeMode)) return;
    const int clampedNote = std::clamp(midiNote, 0, 127);
    if (p.arp.isEnabled()) p.arp.noteOn(clampedNote, velocity);
    else triggerInternalVoice(idx, clampedNote, velocity, accentAmount_);
}

void McxEngine::releaseInternalNoteOnly(int partIndex, int midiNote) noexcept
{
    const int idx = std::clamp(partIndex, 0, kNumParts - 1);
    auto& p = parts_[static_cast<std::size_t>(idx)];
    if (!p.enabled || !HardwareMirrorRouter::routesToInternal(p.routeMode)) return;
    const int clampedNote = std::clamp(midiNote, 0, 127);
    if (p.arp.isEnabled()) p.arp.noteOff(clampedNote);
    else releaseInternalVoice(idx, clampedNote);
}

void McxEngine::triggerNote(int partIndex, int midiNote, float velocity, std::int32_t sampleOffset) noexcept
{
    const int idx = std::clamp(partIndex, 0, kNumParts - 1);
    auto& p = parts_[static_cast<std::size_t>(idx)];
    if (!p.enabled) return;

    const int clampedNote = std::clamp(midiNote, 0, 127);
    if (p.arp.isEnabled()) p.arp.noteOn(clampedNote, velocity);
    else dispatchNoteOnToOutputs(idx, clampedNote, velocity, accentAmount_, sampleOffset);

    if (HardwareMirrorRouter::routesToExternal(p.routeMode))
    {
        if (p.isDrumKit)
        {
            const int mappedSlot = static_cast<int>(p.drumRemapper.inputToSlot[static_cast<std::size_t>(clampedNote)]);
            const std::uint8_t extNote = p.drumRemapper.slotToExternal[static_cast<std::size_t>(mappedSlot)];
            const auto& slot = p.drumSlots[static_cast<std::size_t>(mappedSlot)];
            const auto levelByte = static_cast<std::uint8_t>(std::clamp(std::lround(slot.level * 127.0f), 0L, 127L));
            mirrorRouter_.emitDrumKeyNrpn(p.midiChannel, 26, extNote, levelByte, sampleOffset, p.midiPortIndex);
        }
        else
        {
            const auto cutoffByte = static_cast<std::uint8_t>(std::clamp(std::lround(p.partials[0].cutoffHz / 20000.0f * 100.0f + 14.0f), 14L, 114L));
            mirrorRouter_.emitNrpn(p.midiChannel, 1, 32, cutoffByte, sampleOffset, p.midiPortIndex);
        }
    }
}

void McxEngine::releaseNote(int partIndex, int midiNote, std::int32_t sampleOffset) noexcept
{
    const int idx = std::clamp(partIndex, 0, kNumParts - 1);
    auto& p = parts_[static_cast<std::size_t>(idx)];
    if (!p.enabled) return;

    const int clampedNote = std::clamp(midiNote, 0, 127);
    if (p.arp.isEnabled()) p.arp.noteOff(clampedNote);
    else dispatchNoteOffToOutputs(idx, clampedNote, sampleOffset);
}

} // namespace abdmcx
