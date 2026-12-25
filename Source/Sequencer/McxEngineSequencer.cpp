#include "../DSP/Core/McxEngine.h"
#include "McxPatternSequencer.h"
#include "McxSongAndScenes.h"

#include <algorithm>
#include <cmath>

namespace abdmcx
{

McxEngine::~McxEngine() noexcept = default;

void McxEngine::initSequencer() noexcept
{
    sequencer_ = std::make_unique<McxPatternSequencer>();
    songAndScenes_ = std::make_unique<McxSongAndScenes>();
}

void McxEngine::prepareSequencer(double sr) noexcept
{
    midiClock_.prepare(sr);
    if (sequencer_) sequencer_->prepare(sr);
}

void McxEngine::resetSequencer() noexcept
{
    midiClock_.reset();
    prevHostPlaying_ = false;
    prevHostPpqPos_ = -1.0;
    if (sequencer_) sequencer_->reset();
    if (songAndScenes_) songAndScenes_->reset();
}

McxPatternSequencer& McxEngine::sequencer() noexcept { return *sequencer_; }
const McxPatternSequencer& McxEngine::sequencer() const noexcept { return *sequencer_; }
McxSongAndScenes& McxEngine::songAndScenes() noexcept { return *songAndScenes_; }
const McxSongAndScenes& McxEngine::songAndScenes() const noexcept { return *songAndScenes_; }

std::uint64_t McxEngine::captureCurrentMuteMask() const noexcept
{
    std::uint64_t mask = 0ull;
    for (int i = 0; i < kNumParts; ++i)
        if (parts_[static_cast<std::size_t>(i)].mute)
            mask |= (1ull << i);
    return mask;
}

void McxEngine::applySceneStateNow(std::uint64_t muteMask, int transposeSemitones) noexcept
{
    for (int i = 0; i < kNumParts; ++i)
        parts_[static_cast<std::size_t>(i)].mute = ((muteMask & (1ull << i)) != 0ull);
    const int clampedTr = std::clamp(transposeSemitones, -24, 24);
    setGlobalTranspose(clampedTr);
    if (songAndScenes_) songAndScenes_->recordAppliedState(muteMask, clampedTr);
}

void McxEngine::triggerScene(int sceneIndex, bool immediate) noexcept
{
    if (!songAndScenes_) return;
    const bool running = sequencer_ && sequencer_->isRunning();
    const auto act = songAndScenes_->triggerScene(sceneIndex, running, immediate);
    if (act.applied) applySceneStateNow(act.muteMask, act.transposeSemitones);
}

void McxEngine::captureCurrentToScene(int sceneIndex) noexcept
{
    if (!songAndScenes_) return;
    const auto mask = captureCurrentMuteMask();
    const int tr = transposer_.getTransposeSemitones();
    songAndScenes_->setScene(sceneIndex, mask, tr);
    songAndScenes_->recordAppliedState(mask, tr);
}

void McxEngine::setSongModeEnabled(bool enabled) noexcept
{
    if (!songAndScenes_) return;
    songAndScenes_->setSongMode(enabled);
    if (enabled && sequencer_ && !sequencer_->isRunning())
    {
        const auto act = songAndScenes_->onTransportStart(0);
        if (act.applied) applySceneStateNow(act.muteMask, act.transposeSemitones);
    }
}

void McxEngine::setSongLoopEnabled(bool loop) noexcept
{
    if (songAndScenes_) songAndScenes_->setSongLoop(loop);
}

void McxEngine::jumpSongBlock(int blockIndex, bool immediate) noexcept
{
    if (!songAndScenes_) return;
    const bool running = sequencer_ && sequencer_->isRunning();
    const auto act = songAndScenes_->jumpToSongBlock(blockIndex, running, immediate);
    if (act.applied) applySceneStateNow(act.muteMask, act.transposeSemitones);
}

void McxEngine::setMuteQuantizeToBar(bool enabled) noexcept
{
    if (!songAndScenes_) return;
    songAndScenes_->quantizedMute().setQuantizeEnabled(enabled);
    if (!enabled) flushQueuedMutesNow();
}

void McxEngine::togglePartMuteQuantized(int partIdx, bool forceImmediate) noexcept
{
    if (partIdx < 0 || partIdx >= kNumParts || !songAndScenes_) return;
    auto& qm = songAndScenes_->quantizedMute();
    if (!qm.isQuantizeEnabled() || forceImmediate || !isSequencerRunning())
    {
        auto& p = parts_[static_cast<std::size_t>(partIdx)];
        p.mute = !p.mute;
        if (p.mute) p.solo = false;
        qm.clearPartBit(partIdx);
        songAndScenes_->recordAppliedState(captureCurrentMuteMask(), transposer_.getTransposeSemitones());
        qm.recordApplied(bankLayout_.bankMuteMask);
        return;
    }
    (void)qm.queuePartToggle(partIdx);
}

void McxEngine::toggleBankMuteQuantized(int bankIdx, bool forceImmediate) noexcept
{
    if (bankIdx < 0 || bankIdx >= McxBankLayoutState::kMaxBanks || !songAndScenes_) return;
    auto& qm = songAndScenes_->quantizedMute();
    if (!qm.isQuantizeEnabled() || forceImmediate || !isSequencerRunning())
    {
        const bool nextMuted = !bankLayout_.isBankMuted(bankIdx);
        bankLayout_.setBankMuted(bankIdx, nextMuted);
        if (nextMuted) bankLayout_.setBankSoloed(bankIdx, false);
        qm.clearBankBit(bankIdx);
        songAndScenes_->recordAppliedState(captureCurrentMuteMask(), transposer_.getTransposeSemitones());
        qm.recordApplied(bankLayout_.bankMuteMask);
        return;
    }
    (void)qm.queueBankToggle(bankIdx);
}

void McxEngine::flushQueuedMutesNow() noexcept
{
    if (!songAndScenes_) return;
    std::uint64_t qPart = 0ull;
    std::uint8_t qBank = 0u;
    if (!songAndScenes_->quantizedMute().consumePending(qPart, qBank)) return;
    for (int i = 0; i < kNumParts; ++i)
    {
        if ((qPart & (1ull << static_cast<unsigned>(i))) == 0ull) continue;
        auto& p = parts_[static_cast<std::size_t>(i)];
        p.mute = !p.mute;
        if (p.mute) p.solo = false;
    }
    for (int b = 0; b < McxBankLayoutState::kMaxBanks; ++b)
    {
        if ((qBank & static_cast<std::uint8_t>(1u << static_cast<unsigned>(b))) == 0u) continue;
        const bool nextMuted = !bankLayout_.isBankMuted(b);
        bankLayout_.setBankMuted(b, nextMuted);
        if (nextMuted) bankLayout_.setBankSoloed(b, false);
    }
    songAndScenes_->recordAppliedState(captureCurrentMuteMask(), transposer_.getTransposeSemitones());
    songAndScenes_->quantizedMute().recordApplied(bankLayout_.bankMuteMask);
}

void McxEngine::setSequencerRecordConfig(int mode01, int countInBars, int quantizeSteps) noexcept
{
    if (!sequencer_) return;
    sequencer_->setRecordMode(mode01 == 1 ? McxPatternSequencer::RecordMode::Replace : McxPatternSequencer::RecordMode::Overdub);
    sequencer_->setCountInBars(countInBars);
    sequencer_->setRecordQuantizeSteps(quantizeSteps);
}

void McxEngine::recordLiveInputNoteOn(int partIndex, int midiNote, float velocity) noexcept
{
    if (!sequencer_ || !sequencer_->isRecording()) return;
    const int idx = std::clamp(partIndex, 0, kNumParts - 1);
    const auto note = static_cast<std::uint8_t>(std::clamp(midiNote, 0, 127));
    const auto vel = static_cast<std::uint8_t>(std::clamp<int>(static_cast<int>(std::lround(velocity * 127.0f)), 1, 127));
    sequencer_->recordLiveNoteOn(idx, note, vel);
}

void McxEngine::recordLiveInputNoteOff(int partIndex, int midiNote) noexcept
{
    if (!sequencer_ || !sequencer_->isRecording()) return;
    const int idx = std::clamp(partIndex, 0, kNumParts - 1);
    const auto note = static_cast<std::uint8_t>(std::clamp(midiNote, 0, 127));
    sequencer_->recordLiveNoteOff(idx, note);
}

} // namespace abdmcx
