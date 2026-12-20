#pragma once
#include <DspEffects/PolymorphicFxSlot.h>
namespace abdmcx
{
using McxRackEngineType = abd::dsp::PolymorphicFxEngine;
using McxRackSlotTelemetry = abd::dsp::PolymorphicFxSlotTelemetry;
using McxRackSlotState = abd::dsp::PolymorphicFxSlotState;
[[nodiscard]] inline constexpr std::string_view getRackEngineName(McxRackEngineType t) noexcept { return abd::dsp::getPolymorphicEngineName(t); }
[[nodiscard]] inline constexpr const char* getRackEngineDefaultAlgoId(McxRackEngineType t) noexcept { return abd::dsp::getPolymorphicEngineDefaultAlgoId(t); }
[[nodiscard]] inline constexpr McxRackEngineType normalizeRackEngineType(int rawId) noexcept { return abd::dsp::normalizePolymorphicEngineType(rawId); }
} // namespace abdmcx
