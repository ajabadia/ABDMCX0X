#!/usr/bin/env python3
"""Offline extractor of DSP assets from the Access Virus C (6v6) flash ROM into ABDShared.

Extracts:
  1. 64 spectral wavetables (DSP56362 Y:0x20000 table + X/Y packed 12-bit waveform bank)
     -> ABDShared/Code/SynthCore/VirusSpectralWavetables.{h,cpp}
  2. 64 arpeggiator patterns (X:0x02EBED pointer table + variable-length step tuples)
     -> ABDShared/Code/SynthCore/VirusArpPatterns.{h,cpp}
  3. 4 asymmetric 513-point saturation/waveshaper transfer LUTs (X:0x0253C0) + full 12 modes
     -> ABDShared/Code/DspEffects/DspVirusSaturation.h
"""

from pathlib import Path
import math

ROM_PATH = Path(
    r"D:\desarrollos\ABDSynths\_RESOURCES\roms\Access Virus C (am29f040b_6v6)\Access Virus C (am29f040b_6v6)\Access Virus C (am29f040b_6v6).BIN"
)
SYNTH_CORE_DIR = Path(r"D:\desarrollos\ABDSynths\ABDShared\Code\SynthCore")
DSP_EFFECTS_DIR = Path(r"D:\desarrollos\ABDSynths\ABDShared\Code\DspEffects")


def s24(w: int) -> float:
    return (w - 0x1000000) / 8388608.0 if w >= 0x800000 else w / 8388608.0


def s12(v: int) -> float:
    return (v - 4096) / 2048.0 if v >= 2048 else v / 2048.0


def parse_dsp_segments(rom_bytes: bytes):
    stream = bytearray()
    for off in (0x18000, 0x20000, 0x28000, 0x30000):
        stream.extend(rom_bytes[off + 3 : off + 0x7FFE])
    stream.extend(rom_bytes[0x38003 : 0x38003 + 0x0F30 * 3])
    words = [int.from_bytes(stream[i : i + 3], "big") for i in range(0, len(stream) - 2, 3)]

    idx = 83  # skip 2-word boot header + 81-word DSP56362 bootstrap
    segs = []
    while idx + 3 <= len(words):
        cmd = words[idx]
        if cmd == 4:
            break
        addr, cnt = words[idx + 1], words[idx + 2]
        segs.append((cmd, addr, words[idx + 3 : idx + 3 + cnt]))
        idx += 3 + cnt
    return segs


def extract_wavetables(y_ptr_words: list[int], wave_bank_words: list[int]) -> list[list[int]]:
    samps: list[float] = []
    for w in wave_bank_words:
        samps.append(s12((w >> 12) & 0xFFF))
        samps.append(s12(w & 0xFFF))

    out_waves: list[list[int]] = []
    n_out = 256
    for k in range(1, 65):
        a = y_ptr_words[2 * k]
        b = y_ptr_words[2 * k + 1]
        s0 = max(0, int(round((a - b) / 16.0)) - 130)
        s1 = min(len(samps), int(round((a + b) / 16.0)) - 130)
        seg = samps[s0:s1]
        length = len(seg)
        if length < 4:
            raise RuntimeError(f"Wave {k} slice too small: len={length} [{s0}..{s1}]")

        max_harm = min(64, length // 2)
        recon = [0.0] * n_out
        inv_len = 1.0 / float(length)
        two_pi_len = 2.0 * math.pi * inv_len
        two_pi_out = 2.0 * math.pi / float(n_out)

        for h in range(1, max_harm + 1):
            ah = 0.0
            bh = 0.0
            step = two_pi_len * float(h)
            for n, x in enumerate(seg):
                ang = step * float(n)
                ah += x * math.cos(ang)
                bh += x * math.sin(ang)
            ah *= 2.0 * inv_len
            bh *= 2.0 * inv_len

            ostep = two_pi_out * float(h)
            for m in range(n_out):
                oang = ostep * float(m)
                recon[m] += ah * math.cos(oang) + bh * math.sin(oang)

        peak = max(abs(x) for x in recon)
        if peak < 1e-6:
            raise RuntimeError(f"Wave {k} reconstructed silent waveform (peak={peak})")
        scale = 0.999 / peak
        q = [max(-32767, min(32767, int(round(x * scale * 32767.0)))) for x in recon]
        out_waves.append(q)

    return out_waves


def extract_arp_patterns(seg13_addr: int, seg13_words: list[int]) -> list[list[tuple[int, int, int]]]:
    ptrs = seg13_words[8781 : 8781 + 64]
    patterns: list[list[tuple[int, int, int]]] = []
    for k in range(64):
        off = ptrs[k] - seg13_addr
        end = (ptrs[k + 1] - seg13_addr) if k < 63 else 8781
        pat_words = seg13_words[off:end]
        steps: list[tuple[int, int, int]] = []
        i = 0
        while i < len(pat_words):
            w0 = pat_words[i]
            if w0 == 0xFF0000:
                break
            if i + 2 >= len(pat_words):
                break
            w1 = pat_words[i + 1]
            w2 = pat_words[i + 2]
            gate_16ths = float(w0) / 65536.0
            gate_q4 = max(1, min(255, int(round(gate_16ths * 16.0))))
            dur16 = max(1, min(64, int(w1 >> 16)))
            vel = max(1, min(127, int(w2 >> 16)))
            steps.append((gate_q4, dur16, vel))
            i += 3
        if not steps:
            raise RuntimeError(f"Arp pattern {k} empty!")
        patterns.append(steps)
    return patterns


def extract_saturation_curves(seg2_words: list[int]) -> tuple[list[list[float]], list[float]]:
    curves: list[list[float]] = []
    gains: list[float] = []
    for c in range(4):
        base = 123 + c * 514
        pts = [s24(w) for w in seg2_words[base : base + 513]]
        if len(pts) != 513:
            raise RuntimeError(f"Curve {c} length {len(pts)} != 513")
        pts[256] = 0.0
        slope = (pts[260] - pts[252]) / (8.0 / 256.0)
        gain_norm = max(0.5, min(8.0, (1.0 / slope) if slope > 1e-4 else 1.0))
        curves.append(pts)
        gains.append(gain_norm)
    return curves, gains


def write_wavetable_files(waves: list[list[int]]) -> None:
    hdr_path = SYNTH_CORE_DIR / "VirusSpectralWavetables.h"
    cpp_path = SYNTH_CORE_DIR / "VirusSpectralWavetables.cpp"

    hdr = """#pragma once

#include <array>
#include <cmath>
#include <cstdint>

namespace abd::synth
{

/**
 * @brief Authentic 64 band-limited spectral wavetables extracted from the
 * Access Virus C (OS 6.6) DSP56362 ROM image (Y:0x20000 table, DFT-normalized
 * to 256-sample int16 frames). Index 0 is sine, 1 is triangle, 2..63 are spectral waves.
 */
struct VirusSpectralWavetables
{
    static constexpr int kWaveCount = 64;
    static constexpr int kSamples = 256;

    static const std::array<std::array<std::int16_t, kSamples>, kWaveCount>& allWaves() noexcept;

    [[nodiscard]] static const std::int16_t* rawWave(int waveIndex) noexcept
    {
        const int idx = (waveIndex < 0) ? 0 : ((waveIndex >= kWaveCount) ? (kWaveCount - 1) : waveIndex);
        return allWaves()[static_cast<std::size_t>(idx)].data();
    }

    [[nodiscard]] static float sampleLinear(int waveIndex, float phase01) noexcept
    {
        const std::int16_t* tbl = rawWave(waveIndex);
        float p = phase01 - std::floor(phase01);
        if (p < 0.0f)
            p += 1.0f;
        const float pos = p * static_cast<float>(kSamples);
        const int i0 = static_cast<int>(pos) & (kSamples - 1);
        const int i1 = (i0 + 1) & (kSamples - 1);
        const float frac = pos - static_cast<float>(static_cast<int>(pos));
        constexpr float kInv = 1.0f / 32767.0f;
        const float y0 = static_cast<float>(tbl[i0]) * kInv;
        const float y1 = static_cast<float>(tbl[i1]) * kInv;
        return y0 + frac * (y1 - y0);
    }
};

} // namespace abd::synth
"""

    lines = [
        '#include "SynthCore/VirusSpectralWavetables.h"',
        "",
        "namespace abd::synth",
        "{",
        "",
        "namespace",
        "{",
        "",
        "constexpr std::array<std::array<std::int16_t, VirusSpectralWavetables::kSamples>, VirusSpectralWavetables::kWaveCount> kVirusWaves = {{",
    ]
    for wi, wave in enumerate(waves):
        lines.append(f"    // Wave {wi}")
        lines.append("    {{")
        for row in range(0, 256, 16):
            vals = ", ".join(f"{v:6d}" for v in wave[row : row + 16])
            comma = "," if row + 16 < 256 else ""
            lines.append(f"        {vals}{comma}")
        comma_w = "," if wi + 1 < len(waves) else ""
        lines.append("    }}" + comma_w)
    lines.extend([
        "}};",
        "",
        "} // namespace",
        "",
        "const std::array<std::array<std::int16_t, VirusSpectralWavetables::kSamples>, VirusSpectralWavetables::kWaveCount>& VirusSpectralWavetables::allWaves() noexcept",
        "{",
        "    return kVirusWaves;",
        "}",
        "",
        "} // namespace abd::synth",
        "",
    ])

    hdr_path.write_text(hdr, encoding="utf-8")
    cpp_path.write_text("\n".join(lines), encoding="utf-8")
    print(f"Wrote {hdr_path} & {cpp_path} ({len(waves)} waves x 256 samples)")


def write_arp_pattern_files(patterns: list[list[tuple[int, int, int]]]) -> None:
    hdr_path = SYNTH_CORE_DIR / "VirusArpPatterns.h"
    cpp_path = SYNTH_CORE_DIR / "VirusArpPatterns.cpp"

    hdr = """#pragma once

#include <cstdint>

namespace abd::synth
{

struct VirusArpStep
{
    std::uint8_t gateQ4 { 16 };       // Gate length in 1/16th-note * 16 units (16 = 1 full 16th)
    std::uint8_t duration16ths { 1 }; // Step length in 16th notes (1..64)
    std::uint8_t velocity { 100 };    // MIDI velocity scale (1..127)
};

struct VirusArpPatternView
{
    const VirusArpStep* steps { nullptr };
    int stepCount { 0 };
    int totalSixteenths { 0 };
};

/**
 * @brief Authentic 64 rhythmic arpeggiator patterns extracted from the
 * Access Virus C (OS 6.6) DSP56362 ROM (X:0x02EBED pointer table).
 */
struct VirusArpPatterns
{
    static constexpr int kPatternCount = 64;

    [[nodiscard]] static VirusArpPatternView getPattern(int index0to63) noexcept;
};

} // namespace abd::synth
"""

    lines = [
        '#include "SynthCore/VirusArpPatterns.h"',
        "",
        "#include <algorithm>",
        "#include <array>",
        "",
        "namespace abd::synth",
        "{",
        "",
        "namespace",
        "{",
        "",
    ]
    meta = []
    for pi, steps in enumerate(patterns):
        tot = sum(d for _, d, _ in steps)
        lines.append(f"constexpr std::array<VirusArpStep, {len(steps)}> kPat{pi} = {{{{")
        for si, (gq4, dur, vel) in enumerate(steps):
            comma = "," if si + 1 < len(steps) else ""
            lines.append(f"    {{ {gq4:3d}, {dur:2d}, {vel:3d} }}{comma}")
        lines.append("}};")
        meta.append((pi, len(steps), tot))

    lines.append("")
    lines.append("constexpr std::array<VirusArpPatternView, VirusArpPatterns::kPatternCount> kViews = {{")
    for pi, cnt, tot in meta:
        comma = "," if pi + 1 < len(meta) else ""
        lines.append(f"    {{ kPat{pi}.data(), {cnt}, {tot} }}{comma}")
    lines.extend([
        "}};",
        "",
        "} // namespace",
        "",
        "VirusArpPatternView VirusArpPatterns::getPattern(int index0to63) noexcept",
        "{",
        "    const int idx = std::clamp(index0to63, 0, kPatternCount - 1);",
        "    return kViews[static_cast<std::size_t>(idx)];",
        "}",
        "",
        "} // namespace abd::synth",
        "",
    ])

    hdr_path.write_text(hdr, encoding="utf-8")
    cpp_path.write_text("\n".join(lines), encoding="utf-8")
    print(f"Wrote {hdr_path} & {cpp_path} ({len(patterns)} patterns)")


def write_saturation_header(curves: list[list[float]], gains: list[float]) -> None:
    hdr_path = DSP_EFFECTS_DIR / "DspVirusSaturation.h"
    names = ["Soft", "Hard", "Light", "Warm"]

    lines = [
        "#pragma once",
        "",
        "#include <algorithm>",
        "#include <array>",
        "#include <cmath>",
        "#include <cstddef>",
        "",
        "namespace abd::dsp",
        "{",
        "",
        "/**",
        " * @brief Authentic 4 asymmetric 513-point saturation transfer curves extracted",
        " * from the Access Virus C (OS 6.6) DSP56362 ROM (X:0x0253C0..0x025C43),",
        " * paired with all 12 Access Virus saturation modes (Off through HighPass).",
        " * Zero dynamic allocations, zero JUCE dependencies, real-time safe.",
        " */",
        "class DspVirusSaturation",
        "{",
        "public:",
        "    enum class Curve : int",
        "    {",
        "        Soft = 0,",
        "        Hard = 1,",
        "        Light = 2,",
        "        Warm = 3",
        "    };",
        "",
        "    enum class Mode : int",
        "    {",
        "        Off = 0,",
        "        Light = 1,",
        "        Soft = 2,",
        "        Middle = 3,",
        "        Hard = 4,",
        "        Digital = 5,",
        "        Shaper = 6,",
        "        Rectifier = 7,",
        "        BitReduce = 8,",
        "        RateReduce = 9,",
        "        LowPass = 10,",
        "        HighPass = 11",
        "    };",
        "",
        "    struct State",
        "    {",
        "        float holdL { 0.0f };",
        "        float holdR { 0.0f };",
        "        float count { 0.0f };",
        "        float lpL { 0.0f };",
        "        float lpR { 0.0f };",
        "        float dcL { 0.0f };",
        "        float dcR { 0.0f };",
        "",
        "        void reset() noexcept { *this = State{}; }",
        "    };",
        "",
        "    static constexpr int kTableSize = 513;",
        "",
        "    static constexpr std::array<float, 4> kGainNorm = {",
        f"        {gains[0]:.6f}f, {gains[1]:.6f}f, {gains[2]:.6f}f, {gains[3]:.6f}f",
        "    };",
        "",
        "    static constexpr std::array<std::array<float, kTableSize>, 4> kCurves = {{",
    ]

    for ci, curve in enumerate(curves):
        lines.append(f"        // Curve {ci}: {names[ci]}")
        lines.append("        {{")
        for row in range(0, 513, 8):
            chunk = curve[row : row + 8]
            vals = ", ".join(f"{v:.7f}f" for v in chunk)
            comma = "," if row + 8 < 513 else ""
            lines.append(f"            {vals}{comma}")
        comma_c = "," if ci + 1 < len(curves) else ""
        lines.append("        }}" + comma_c)

    lines.extend([
        "    }};",
        "",
        "    [[nodiscard]] static float processSample(float x, Curve curve,",
        "                                           float drive = 1.0f, bool normalizeGain = true) noexcept",
        "    {",
        "        const int c = std::clamp(static_cast<int>(curve), 0, 3);",
        "        const float driven = std::clamp(x * drive, -1.0f, 1.0f);",
        "        const float pos = (driven + 1.0f) * 256.0f;",
        "        const int i0 = std::clamp(static_cast<int>(pos), 0, kTableSize - 2);",
        "        const float frac = pos - static_cast<float>(i0);",
        "        const auto& tbl = kCurves[static_cast<std::size_t>(c)];",
        "        const float y = tbl[static_cast<std::size_t>(i0)]",
        "                      + frac * (tbl[static_cast<std::size_t>(i0 + 1)] - tbl[static_cast<std::size_t>(i0)]);",
        "        return normalizeGain ? (y * kGainNorm[static_cast<std::size_t>(c)]) : y;",
        "    }",
        "",
        "    [[nodiscard]] static float processModeSample(float x, Mode mode, float shaperGain,",
        "                                               State& st, bool rightChannel = false) noexcept",
        "    {",
        "        switch (mode)",
        "        {",
        "        case Mode::Off:        return x;",
        "        case Mode::Light:      return processSample(x, Curve::Light, 1.2f);",
        "        case Mode::Soft:       return processSample(x, Curve::Soft, 1.6f);",
        "        case Mode::Middle:     return processSample(x, Curve::Warm, 2.0f);",
        "        case Mode::Hard:       return processSample(x, Curve::Hard, 2.4f);",
        "        case Mode::Digital:    return std::clamp(x * 2.5f, -1.0f, 1.0f);",
        "        case Mode::Shaper:     return std::sin(std::clamp(x * shaperGain, -1.5707963f, 1.5707963f));",
        "        case Mode::Rectifier:",
        "        {",
        "            const float r = std::fabs(x) * 1.15f;",
        "            float& dc = rightChannel ? st.dcR : st.dcL;",
        "            dc += 0.005f * (r - dc);",
        "            return std::clamp(r - dc, -1.0f, 1.0f);",
        "        }",
        "        case Mode::BitReduce:",
        "        {",
        "            constexpr float q = 16.0f;",
        "            return std::round(std::clamp(x, -1.0f, 1.0f) * q) / q;",
        "        }",
        "        case Mode::RateReduce:",
        "        {",
        "            if (!rightChannel)",
        "            {",
        "                st.count += 1.0f;",
        "                if (st.count >= 4.0f)",
        "                {",
        "                    st.count = 0.0f;",
        "                    st.holdL = x;",
        "                }",
        "                return st.holdL;",
        "            }",
        "            if (st.count == 0.0f)",
        "                st.holdR = x;",
        "            return st.holdR;",
        "        }",
        "        case Mode::LowPass:",
        "        {",
        "            float& lp = rightChannel ? st.lpR : st.lpL;",
        "            lp += 0.25f * (x - lp);",
        "            return processSample(lp, Curve::Soft, 1.35f);",
        "        }",
        "        case Mode::HighPass:",
        "        {",
        "            float& lp = rightChannel ? st.lpR : st.lpL;",
        "            lp += 0.25f * (x - lp);",
        "            return processSample(x - lp, Curve::Soft, 1.35f);",
        "        }",
        "        default:               return x;",
        "        }",
        "    }",
        "",
        "    static void processBlock(float* l, float* r, int numSamples, Curve curve,",
        "                             float drive = 1.0f, float mix = 1.0f, bool normalizeGain = true) noexcept",
        "    {",
        "        if (l == nullptr || r == nullptr || numSamples <= 0)",
        "            return;",
        "        const float wet = std::clamp(mix, 0.0f, 1.0f);",
        "        const float dry = 1.0f - wet;",
        "        for (int i = 0; i < numSamples; ++i)",
        "        {",
        "            const float yl = processSample(l[i], curve, drive, normalizeGain);",
        "            const float yr = processSample(r[i], curve, drive, normalizeGain);",
        "            l[i] = l[i] * dry + yl * wet;",
        "            r[i] = r[i] * dry + yr * wet;",
        "        }",
        "    }",
        "",
        "private:",
        "    DspVirusSaturation() = delete;",
        "};",
        "",
        "} // namespace abd::dsp",
        "",
    ])

    hdr_path.write_text("\n".join(lines), encoding="utf-8")
    print(f"Wrote {hdr_path} (4 x 513 curves, gainNorm={[round(g, 4) for g in gains]})")


def main() -> None:
    if not ROM_PATH.exists():
        raise FileNotFoundError(f"Missing Virus C ROM: {ROM_PATH}")
    segs = parse_dsp_segments(ROM_PATH.read_bytes())
    waves = extract_wavetables(segs[0][2], segs[1][2])
    patterns = extract_arp_patterns(segs[13][1], segs[13][2])
    curves, gains = extract_saturation_curves(segs[2][2])
    write_wavetable_files(waves)
    write_arp_pattern_files(patterns)
    write_saturation_header(curves, gains)


if __name__ == "__main__":
    main()
