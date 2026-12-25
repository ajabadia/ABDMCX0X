#include "McxOutputAndFx.h"

#include <algorithm>

namespace abdmcx
{

void McxOutputAndFx::setReverbMacro(int macroId0to7) noexcept
{
    using Profile = abd::dsp::RolandGsMc303FxProfile;
    reverbMacro_ = std::clamp(macroId0to7, 0, Profile::kNumReverbVariants - 1);
    const auto* v = Profile::findReverb(reverbMacro_);
    if (!v) return;

    if (v->engine == Profile::ReverbEngineKind::ZitaReverb)
    {
        rack_.setSlotEngine(0, abd::dsp::DspMultiBusFxRack::SlotEngine::ReverbZita);
        rack_.getReverb().setSizeNorm(v->sizeNorm);
        rack_.getReverb().setDecayNorm(v->decayNorm);
        rack_.getReverb().setDampingNorm(v->dampingNorm);
    }
    else
    {
        rack_.setSlotEngine(0, abd::dsp::DspMultiBusFxRack::SlotEngine::DelayStereo);
        rack_.getDelay().setMode(v->engine == Profile::ReverbEngineKind::PanPingPongDelay
                                    ? abd::dsp::DspStereoDelay::kPingPong
                                    : abd::dsp::DspStereoDelay::kStereo);
        rack_.getDelay().setTimeNorm(v->delayTimeNorm);
        rack_.getDelay().setFeedbackLNorm(v->decayNorm);
        rack_.getDelay().setFeedbackRNorm(v->decayNorm);
    }
}

void McxOutputAndFx::setChorusMacro(int macroId0to7) noexcept
{
    using Profile = abd::dsp::RolandGsMc303FxProfile;
    chorusMacro_ = std::clamp(macroId0to7, 0, Profile::kNumChorusVariants - 1);
    const auto* v = Profile::findChorus(chorusMacro_);
    if (!v) return;

    if (v->engine == Profile::ChorusEngineKind::StereoChorus)
    {
        rack_.setSlotEngine(1, abd::dsp::DspMultiBusFxRack::SlotEngine::ChorusStereo);
        rack_.getChorus().setSpeedNorm(v->rateNorm);
        rack_.getChorus().setWidthLNorm(v->depthNorm);
        rack_.getChorus().setWidthRNorm(v->depthNorm);
    }
    else if (v->engine == Profile::ChorusEngineKind::Flanger)
    {
        rack_.setSlotEngine(1, abd::dsp::DspMultiBusFxRack::SlotEngine::FlangerStereo);
        rack_.getFlanger().setRateNorm(v->rateNorm);
        rack_.getFlanger().setDepthLNorm(v->depthNorm);
        rack_.getFlanger().setDepthRNorm(v->depthNorm);
        rack_.getFlanger().setBaseDelayLNorm(v->baseDelayNorm);
        rack_.getFlanger().setBaseDelayRNorm(v->baseDelayNorm);
        rack_.getFlanger().setFeedbackNorm(v->feedbackNorm);
    }
    else
    {
        rack_.setSlotEngine(1, abd::dsp::DspMultiBusFxRack::SlotEngine::DelayStereo);
        rack_.getDelay().setMode(abd::dsp::DspStereoDelay::kStereo);
        rack_.getDelay().setTimeNorm(v->baseDelayNorm);
        rack_.getDelay().setFeedbackLNorm(v->feedbackNorm);
        rack_.getDelay().setFeedbackRNorm(v->feedbackNorm);
    }
}

void McxOutputAndFx::setReverbTimeNorm(float norm) noexcept
{
    using Profile = abd::dsp::RolandGsMc303FxProfile;
    const float n = std::clamp(norm, 0.0f, 1.0f);
    const auto* v = Profile::findReverb(reverbMacro_);
    if (!v || v->engine == Profile::ReverbEngineKind::ZitaReverb)
        rack_.getReverb().setDecayNorm(n);
    else
        rack_.getDelay().setTimeNorm(n);
}

void McxOutputAndFx::setChorusRateNorm(float norm) noexcept
{
    using Profile = abd::dsp::RolandGsMc303FxProfile;
    const float n = std::clamp(norm, 0.0f, 1.0f);
    const auto* v = Profile::findChorus(chorusMacro_);
    if (!v || v->engine == Profile::ChorusEngineKind::StereoChorus)
        rack_.getChorus().setSpeedNorm(n);
    else if (v->engine == Profile::ChorusEngineKind::Flanger)
        rack_.getFlanger().setRateNorm(n);
    else
        rack_.getDelay().setTimeNorm(std::clamp(n * 0.35f, 0.02f, 0.35f));
}

void McxOutputAndFx::setDelayTempoSyncBpm(float bpm) noexcept
{
    const float safeBpm = std::clamp(bpm, 30.0f, 300.0f);
    const float ms = std::clamp(45000.0f / safeBpm, 20.0f, 513.0f);
    const float norm = std::clamp((ms - 20.0f) / 493.0f, 0.05f, 1.0f);
    rack_.getDelay().setTimeNorm(norm);
}

void McxOutputAndFx::setAkaiReverbUnit(int unit, int variantId, float levelNorm, float panNorm) noexcept
{
    using Profile = abd::dsp::AkaiS56FxProfile;
    const auto* v = Profile::findReverb(variantId);
    if (!v || unit < 0 || unit >= 4) return;

    const int slot = unit;
    chassis_.setSlotEngine(slot, McxRackEngineType::ZitaReverb, v->name);
    chassis_.setSlotParamByKey(slot, "decay", v->decayNorm);
    chassis_.setSlotParamByKey(slot, "damp", v->dampingNorm);
    chassis_.setSlotParamByKey(slot, "size", v->sizeNorm);
    chassis_.setSlotParamByKey(slot, "preDelay", v->preDelayNorm);
    chassis_.setSlotParamByKey(slot, "p5", v->dampingNorm);
    const float level = levelNorm < 0.0f ? v->levelNorm : std::clamp(levelNorm, 0.0f, 1.0f);
    chassis_.setSlotParamByKey(slot, "mix", level);

    akaiReverbVariants_[static_cast<std::size_t>(unit)] = variantId;
    akaiReverbPans_[static_cast<std::size_t>(unit)] = std::clamp(panNorm, -1.0f, 1.0f);
}

void McxOutputAndFx::setAkaiModVariant(int variantId) noexcept
{
    using Profile = abd::dsp::AkaiS56FxProfile;
    const auto* v = Profile::findMod(variantId);
    if (!v) return;

    constexpr int slot = 4;
    if (v->family == Profile::ModFamily::Chorus)
    {
        chassis_.setSlotEngine(slot, McxRackEngineType::BbdChorus, v->name);
        chassis_.setSlotParams(slot, v->rateNorm, v->depthNorm, 1.0f);
        chassis_.setSlotParamByKey(slot, "spread", v->phaseNorm);
    }
    else if (v->family == Profile::ModFamily::Flange)
    {
        chassis_.setSlotEngine(slot, McxRackEngineType::Flanger, v->name);
        chassis_.setSlotParams(slot, v->rateNorm, v->feedbackNorm, 1.0f);
        chassis_.setSlotParamByKey(slot, "depth", v->depthNorm);
        chassis_.setSlotParamByKey(slot, "p4", v->baseDelayNorm);
    }
    else
    {
        chassis_.setSlotEngine(slot, McxRackEngineType::Ms2000Phaser, v->name);
        chassis_.setSlotParams(slot, v->rateNorm, v->depthNorm, 1.0f);
        chassis_.setSlotParamByKey(slot, "fb", v->feedbackNorm);
    }
    akaiModVariant_ = variantId;
}

void McxOutputAndFx::setAkaiDelayVariant(int variantId) noexcept
{
    using Profile = abd::dsp::AkaiS56FxProfile;
    const auto* v = Profile::findDelay(variantId);
    if (!v) return;

    constexpr int slot = 5;
    chassis_.setSlotEngine(slot, v->tape ? McxRackEngineType::SpaceEcho
                                         : McxRackEngineType::StereoDelay, v->name);
    chassis_.setSlotParams(slot, v->timeNorm, v->feedbackNorm, 1.0f);
    chassis_.setSlotParamByKey(slot, "mode", v->mode);
    chassis_.setSlotParamByKey(slot, v->tape ? "p5" : "p3",
                               v->tape ? v->hiCutNorm : 1.0f - v->hiCutNorm);
    const int target = (v->chainReverbUnit >= 0 && v->chainReverbUnit < 4) ? v->chainReverbUnit : -1;
    chassis_.setSlotChainTarget(slot, target);
    akaiDelayVariant_ = variantId;
}

int McxOutputAndFx::getAkaiReverbVariant(int unit) const noexcept
{
    return (unit >= 0 && unit < 4) ? akaiReverbVariants_[static_cast<std::size_t>(unit)] : -1;
}

float McxOutputAndFx::getAkaiReverbPan(int unit) const noexcept
{
    return (unit >= 0 && unit < 4) ? akaiReverbPans_[static_cast<std::size_t>(unit)] : 0.0f;
}

} // namespace abdmcx
