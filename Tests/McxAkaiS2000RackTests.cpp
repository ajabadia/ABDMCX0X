/*
   Integracion del retardo derivado L7A1045 (S2000) en el rack del host.
   Comprueba contrato, mapeo de mandos, audio finito, cola y persistencia.
   No compara con hardware: la tolerancia declarada es "sin medir".
*/
#include "../Source/DSP/FX/McxRackChassis.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string_view>
#include <vector>

namespace
{
int gChecks = 0;
int gFails = 0;

void check(bool ok, const char* what) noexcept
{
    ++gChecks;
    if (!ok) { std::printf("[FAIL] %s\n", what); ++gFails; }
}
} // namespace

int main()
{
    using abdmcx::McxRackChassis;
    using abdmcx::McxRackEngineType;

    check(abdmcx::normalizeRackEngineType(93) == McxRackEngineType::AkaiS2000Delay,
          "el id 93 resuelve al motor S2000 derivado");
    check(abdmcx::normalizeRackEngineType(92) == McxRackEngineType::AkaiDerivedDelay,
          "el id 92 sigue siendo el retardo EB16");
    check(std::strcmp(abdmcx::getRackEngineDefaultAlgoId(McxRackEngineType::AkaiS2000Delay),
                      "akai_s2000_delay") == 0,
          "el motor S2000 usa su propio id de catalogo");
    check(abdmcx::getRackEngineName(McxRackEngineType::AkaiS2000Delay).find("L7A1045") !=
          std::string_view::npos,
          "el nombre publico declara la familia L7A1045");

    McxRackChassis chassis;
    chassis.prepare(44100.0);
    chassis.setSlotEngine(2, static_cast<McxRackEngineType>(93));
    const auto& initial = chassis.getSlotState(2);
    check(initial.engineType == McxRackEngineType::AkaiS2000Delay,
          "el slot queda asignado al motor S2000");
    check(std::fabs(initial.p1 - 0.18f) < 1.0e-5f &&
          std::fabs(initial.p2 - 1.0f / 3.0f) < 1.0e-5f &&
          std::fabs(initial.p3 - 0.35f) < 1.0e-5f &&
          std::fabs(initial.p4 - 0.30f) < 1.0e-5f,
          "el preset inicial cubre tiempo, escala, realimentacion y amortiguamiento");
    check(std::fabs(initial.p5 - 0.16f) < 1.0e-5f &&
          std::fabs(initial.p6 - 0.16f) < 1.0e-5f && initial.mode == 0,
          "el preset inicial cubre LFO y enrutado estereo");

    chassis.setSlotParamByKey(2, "time", 0.50f);
    chassis.setSlotParamByKey(2, "scale", 0.667f);
    chassis.setSlotParamByKey(2, "feedback", 0.70f);
    chassis.setSlotParamByKey(2, "damping", 0.40f);
    chassis.setSlotParamByKey(2, "rate", 0.50f);
    chassis.setSlotParamByKey(2, "depth", 0.75f);
    chassis.setSlotParamByKey(2, "mode", 1.0f);
    chassis.setSlotParamByKey(2, "mix", 0.80f);
    const auto& mapped = chassis.getSlotState(2);
    check(std::fabs(mapped.p1 - 0.50f) < 1.0e-5f && std::fabs(mapped.p2 - 0.667f) < 1.0e-5f,
          "time y scale llegan a p1/p2");
    check(std::fabs(mapped.p3 - 0.70f) < 1.0e-5f && std::fabs(mapped.p4 - 0.40f) < 1.0e-5f,
          "feedback y damping llegan a p3/p4");
    check(std::fabs(mapped.p5 - 0.50f) < 1.0e-5f && std::fabs(mapped.p6 - 0.75f) < 1.0e-5f,
          "rate y depth no colisionan con time ni scale");
    check(mapped.mode == 1 && std::fabs(mapped.dryWetMix - 0.80f) < 1.0e-5f,
          "mode y mix se aplican al estado del slot");

    chassis.setSlotPreset(2, 2);
    const auto& pingPong = chassis.getSlotState(2);
    check(pingPong.mode == 1 && std::fabs(pingPong.p1 - 0.45f) < 1.0e-5f,
          "el preset Ping-Pong usa el enrutado derivado propio");

    // Cola a 100 ms con parametros interiores: la ley propia no usa tablas del chip.
    chassis.setSlotParamByKey(2, "time", (0.10f - 0.01f) / 0.89f);
    chassis.setSlotParamByKey(2, "scale", 1.0f / 3.0f);
    chassis.setSlotParamByKey(2, "feedback", 0.0f);
    chassis.setSlotParamByKey(2, "damping", 0.0f);
    chassis.setSlotParamByKey(2, "rate", 0.0f);
    chassis.setSlotParamByKey(2, "depth", 0.0f);
    chassis.setSlotParamByKey(2, "mode", 0.0f);
    chassis.setSlotParamByKey(2, "mix", 1.0f);
    chassis.reset();
    const int n = 12000;
    std::vector<float> inL(static_cast<std::size_t>(n), 0.0f), inR(inL);
    std::vector<float> outL(static_cast<std::size_t>(n), 0.0f), outR(outL);
    inL[0] = 1.0f;
    // El chassis procesa como maximo kMaxChunk muestras por llamada.
    for (int off = 0; off < n; off += 256)
        chassis.processSlot(2, inL.data() + off, inR.data() + off,
                            outL.data() + off, outR.data() + off,
                            std::min(256, n - off));
    int first = -1;
    bool finite = true, bounded = true;
    for (int i = 0; i < n; ++i)
    {
        finite = finite && std::isfinite(outL[i]) && std::isfinite(outR[i]);
        bounded = bounded && std::fabs(outL[i]) <= 1.01f && std::fabs(outR[i]) <= 1.01f;
        if (first < 0 && std::fabs(outL[i]) > 1.0e-4f) first = i;
    }
    check(finite && bounded, "el retardo integrado produce muestras finitas y acotadas");
    check(first > 4350 && first < 4500, "la cola aparece cerca de 100 ms +/- 75 muestras");
    check(chassis.hasSlotActivity(2), "el slot permanece activo mientras queda cola");

    char json[2048] {};
    const int written = chassis.serializeJson(json, sizeof(json));
    check(written > 0 && std::strstr(json, "\"engine\":93") != nullptr,
          "la serializacion conserva el id 93");
    McxRackChassis restored;
    restored.prepare(44100.0);
    check(restored.deserializeJson(json), "la restauracion del rack es valida");
    const auto& r = restored.getSlotState(2);
    check(r.engineType == McxRackEngineType::AkaiS2000Delay &&
          std::strcmp(r.algoId, "akai_s2000_delay") == 0,
          "el motor S2000 sobrevive al roundtrip JSON");
    check(std::fabs(r.p6 - mapped.p6) < 1.0e-3f,
          "los mandos del LFO sobreviven al roundtrip JSON");

    std::printf("Mcx S2000 rack integration: %d checks, %d failures\n", gChecks, gFails);
    return gFails == 0 ? 0 : 1;
}
