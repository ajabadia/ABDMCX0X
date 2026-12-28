#include "McxEngine.h"
#include "../../Sequencer/McxPatternSequencer.h"

#include <algorithm>
#include <cmath>
#include <memory>

namespace abdmcx
{

void McxEngine::setFocusedPart(int partIndex) noexcept
{
    focusedPartIndex_ = std::clamp(partIndex, 0, kNumParts - 1);
}

void McxEngine::setMachinePersona(McxMachinePersona persona) noexcept
{
    persona_ = persona;
    personaSpec_ = getMachinePersonaSpec(persona);
    maxPolyphony_ = std::clamp<int>(personaSpec_.defaultVoiceLimit, 1, kMaxVoices);
    partialBudget_ = std::clamp<int>(personaSpec_.defaultPartialBudget, 1, kMaxVoices * 4);
    engineRegistry_.romplerPool().setMaxPolyphony(maxPolyphony_);
    engineRegistry_.romplerPool().setPartialBudget(partialBudget_);
    setOutputCharacter(personaSpec_.defaultDac);

    for (int i = 0; i < kNumParts; ++i)
    {
        auto& rompler = engineRegistry_.rompler(i);
        rompler.patch().forcePartFilterModel = personaSpec_.locksLimits;
        rompler.patch().maxPartialsAllowed = personaSpec_.locksLimits ? static_cast<int>(personaSpec_.maxPartialsPerTone) : 4;
        if (personaSpec_.locksLimits)
        {
            rompler.patch().filterModel = personaSpec_.defaultFilter;
            rompler.drumKit().drumMapMode = personaSpec_.defaultDrumMapMode;
        }
    }
}

void McxEngine::setMaxPolyphony(int maxVoices) noexcept
{
    maxPolyphony_ = std::clamp(maxVoices, 1, kMaxVoices);
    engineRegistry_.romplerPool().setMaxPolyphony(maxPolyphony_);
}

void McxEngine::setPartialBudget(int maxPartials) noexcept
{
    partialBudget_ = std::clamp(maxPartials, 1, kMaxVoices * 4);
    engineRegistry_.romplerPool().setPartialBudget(partialBudget_);
}

void McxEngine::setAccentAmount(float accent01) noexcept { accentAmount_ = std::clamp(accent01, 0.0f, 1.0f); }
void McxEngine::setMasterVolume(float gain) noexcept { masterGain_ = std::clamp(gain, 0.0f, 2.0f); }
void McxEngine::setFxMix(float chorusMix, float delayMix, float reverbMix) noexcept { outputAndFx_.setSendReturns(chorusMix, delayMix, reverbMix); }

void McxEngine::setOutputCharacter(McxOutputCharacter character) noexcept
{
    outputCharacter_ = character;
    outputAndFx_.setOutputCharacter(character);
}

void McxEngine::setMasterTempoBpm(float bpm) noexcept
{
    masterTempoBpm_ = std::clamp(bpm, 20.0f, 300.0f);
    for (auto& p : parts_)
        p.arp.setTempoBPM(masterTempoBpm_);
    outputAndFx_.setDelayTempoSyncBpm(masterTempoBpm_);
    if (scConfig_.releaseSyncDiv > 0)
        outputAndFx_.getChassis().setSidechainProfile(scConfig_.depthDb, scConfig_.attackMs, resolveSidechainReleaseSec(scConfig_, masterTempoBpm_) * 1000.0f);
}

void McxEngine::setSidechainConfig(const McxSidechainConfig& cfg) noexcept
{
    scConfig_.sourcePart = (cfg.sourcePart < 0) ? -1 : std::clamp(cfg.sourcePart, 0, kNumParts - 1);
    scConfig_.hpfEnabled = cfg.hpfEnabled;
    scConfig_.hpfHz = std::clamp(cfg.hpfHz, 40.0f, 300.0f);
    scConfig_.depthDb = std::clamp(cfg.depthDb, -48.0f, -3.0f);
    scConfig_.attackMs = std::clamp(cfg.attackMs, 1.0f, 100.0f);
    scConfig_.releaseMs = std::clamp(cfg.releaseMs, 20.0f, 1000.0f);
    scConfig_.releaseSyncDiv = std::clamp(cfg.releaseSyncDiv, 0, 3);
    if (!scConfig_.hpfEnabled) scHpfState_.reset();
    outputAndFx_.getChassis().setSidechainProfile(scConfig_.depthDb, scConfig_.attackMs, resolveSidechainReleaseSec(scConfig_, masterTempoBpm_) * 1000.0f);
}

void McxEngine::setPartPadLayerConfig(int partIdx, int padIdx, const McxPadLayerConfig& cfg) noexcept
{
    if (partIdx < 0 || partIdx >= kNumParts || padIdx < 0 || padIdx >= 16) return;
    parts_[static_cast<std::size_t>(partIdx)].padLayers[static_cast<std::size_t>(padIdx)] = cfg;
}

const McxPadLayerConfig& McxEngine::getPartPadLayerConfig(int partIdx, int padIdx) const noexcept
{
    static const McxPadLayerConfig kEmpty {};
    if (partIdx < 0 || partIdx >= kNumParts || padIdx < 0 || padIdx >= 16) return kEmpty;
    return parts_[static_cast<std::size_t>(partIdx)].padLayers[static_cast<std::size_t>(padIdx)];
}

float McxEngine::quantizeOutputSample(float x, McxOutputCharacter character) noexcept
{
    return McxOutputAndFx::quantizeSample(x, character);
}

void McxEngine::setPartInsertSlot(int partIndex, int slotIndex) noexcept
{
    const int idx = std::clamp(partIndex, 0, kNumParts - 1);
    parts_[static_cast<std::size_t>(idx)].insertSlot = std::clamp(slotIndex, -1, McxRackChassis::kMaxSlots - 1);
}

int McxEngine::getPartInsertSlot(int partIndex) const noexcept
{
    const int idx = std::clamp(partIndex, 0, kNumParts - 1);
    return parts_[static_cast<std::size_t>(idx)].insertSlot;
}

void McxEngine::moveRackSlot(int fromIdx, int toIdx) noexcept
{
    if (fromIdx < 0 || fromIdx >= McxRackChassis::kMaxSlots || toIdx < 0 || toIdx >= McxRackChassis::kMaxSlots || fromIdx == toIdx)
        return;
    outputAndFx_.moveRackSlot(fromIdx, toIdx);
    for (auto& p : parts_)
    {
        if (p.insertSlot == fromIdx) p.insertSlot = toIdx;
        else if (p.insertSlot == toIdx) p.insertSlot = fromIdx;
    }
}

void McxEngine::removeRackSlot(int slotIdx) noexcept
{
    if (slotIdx < 0 || slotIdx >= McxRackChassis::kMaxSlots)
        return;
    outputAndFx_.removeRackSlot(slotIdx);
    for (auto& p : parts_)
        if (p.insertSlot == slotIdx) p.insertSlot = -1;
}

void McxEngine::advanceFocusedLfoTelemetry(int numSamples) noexcept
{
    if (numSamples <= 0 || sampleRate_ <= 100.0) return;
    static constexpr float kSyncBeats[18] = {
        128.0f, 64.0f, 32.0f, 16.0f, 8.0f, 4.0f, 3.0f, 2.0f, 1.5f,
        1.0f, 0.75f, 0.5f, 1.0f / 3.0f, 0.375f, 0.25f, 1.0f / 6.0f, 0.125f, 0.0625f
    };
    const auto& fp = parts_[static_cast<std::size_t>(std::clamp(focusedPartIndex_, 0, kNumParts - 1))];
    const float dt = static_cast<float>(numSamples) / static_cast<float>(sampleRate_);
    const float bps = masterTempoBpm_ / 60.0f;

    auto stepLfo = [&](int i, bool sync, std::uint8_t shape, float rate) {
        const std::size_t u = static_cast<std::size_t>(i);
        const float freqHz = sync
            ? (bps / kSyncBeats[std::clamp(static_cast<int>(std::lround(rate)), 0, 17)])
            : std::clamp(rate, 0.005f, 1280.0f);
        float ph = lfoPhase01_[u] + freqHz * dt;
        const bool wrapped = (ph >= 1.0f);
        ph -= std::floor(ph);
        lfoPhase01_[u] = ph;
        if (shape == 0) lfoValueBipolar_[u] = std::sin(ph * 6.2831853f);
        else if (shape == 1) lfoValueBipolar_[u] = 1.0f - 4.0f * std::abs(ph - 0.5f);
        else if (shape == 2) lfoValueBipolar_[u] = (ph < 0.5f) ? 1.0f : -1.0f;
        else if (shape == 3) lfoValueBipolar_[u] = ph * 2.0f - 1.0f;
        else if (shape == 4) lfoValueBipolar_[u] = 1.0f - ph * 2.0f;
        else if (shape == 7) lfoValueBipolar_[u] = (ph < 0.25f) ? 1.0f : -1.0f;
        else if (wrapped || lfoValueBipolar_[u] == 0.0f) {
            lfoRng_ = lfoRng_ * 1664525u + 1013904223u;
            lfoValueBipolar_[u] = (static_cast<float>(lfoRng_ >> 16) / 32768.0f) - 1.0f;
        }
    };
    stepLfo(0, fp.lfo1Sync, fp.lfo1Shape, fp.lfo1Rate);
    stepLfo(1, fp.lfo2Sync, fp.lfo2Shape, fp.lfo2Rate);
}

bool McxEngine::selectPartEngineTypeRt(int partIndex, int engineTypeIndex) noexcept
{
    const int idx = std::clamp(partIndex, 0, kNumParts - 1);
    const auto uIdx = static_cast<std::size_t>(idx);
    if (partEngineTypeIdx_[uIdx] == engineTypeIndex && engineSlots_[uIdx] != nullptr)
    {
        pendingEngineTypeIdx_[uIdx].store(-1, std::memory_order_relaxed);
        return true;
    }
    IMcxSoundEngine* nextEng = engineRegistry_.peekInstanceForPart(engineTypeIndex, idx);
    if (nextEng == nullptr)
    {
        pendingEngineTypeIdx_[uIdx].store(engineTypeIndex, std::memory_order_release);
        return false;
    }
    pendingEngineTypeIdx_[uIdx].store(-1, std::memory_order_relaxed);
    switchToResolvedEngine(idx, engineTypeIndex, nextEng, false);
    (void)loadPartFactoryPreset(idx, 0);
    return true;
}

int McxEngine::flushPendingEngineSwitches() noexcept
{
    int flushed = 0;
    for (int i = 0; i < kNumParts; ++i)
    {
        const int req = pendingEngineTypeIdx_[static_cast<std::size_t>(i)].exchange(-1, std::memory_order_acq_rel);
        if (req >= 0 && selectPartEngineType(i, req))
            ++flushed;
    }
    return flushed;
}

int McxEngine::prewarmReferencedPatternEngines() noexcept
{
    if (!sequencer_) return 0;
    auto pat = std::make_unique<McxPatternSequencer::PartPattern>();
    int warmed = 0;
    for (int p = 0; p < kNumParts; ++p)
    {
        if (!sequencer_->copyPartPattern(p, *pat)) continue;
        for (const auto& lane : pat->motionLanes)
        {
            if (lane.paramId != 95 || lane.count <= 0) continue;
            const int cnt = std::min(lane.count, McxPatternSequencer::kMaxMotionPoints);
            for (int k = 0; k < cnt; ++k)
            {
                if (prewarmPartEngine(p, static_cast<int>(lane.points[static_cast<std::size_t>(k)].value)))
                    ++warmed;
            }
        }
    }
    return warmed;
}

} // namespace abdmcx
