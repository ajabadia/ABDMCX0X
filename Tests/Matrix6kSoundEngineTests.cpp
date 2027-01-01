#include "DSP/Core/McxEngineRegistry.h"

#include <cassert>
#include <cmath>
#include <vector>

int main()
{
    abdmcx::McxEngineRegistry reg;
    reg.prepare(48000.0, 256);

    static_assert(abdmcx::McxEngineRegistry::kMatrix6kTypeIndex == 18);
    assert(reg.findEngineTypeIndex("matrix6k_synth") == 18);
    auto& m6k = reg.matrix6k(0);
    assert(reg.getInstanceForPart(18, 0) == &m6k);
    assert(reg.findTypeIndexForInstance(&m6k) == 18);
    assert(std::string(m6k.getEngineTypeId()) == "matrix6k_synth");
    assert(m6k.getFactoryPresetCount() == 32);
    assert(m6k.loadFactoryPreset(0));

    m6k.noteOn(60, 0.85f);
    std::vector<float> outL(256, 0.0f), outR(256, 0.0f);
    m6k.renderBlock(outL.data(), outR.data(), 256);
    double energy = 0.0;
    for (int i = 0; i < 256; ++i)
    {
        assert(std::isfinite(outL[i]) && std::isfinite(outR[i]));
        energy += static_cast<double>(outL[i] * outL[i] + outR[i] * outR[i]);
    }
    assert(energy > 0.001);
    return 0;
}
