#pragma once

#include <juce_core/juce_core.h>
#include <juce_data_structures/juce_data_structures.h>

#include "../Core/McxMultiBankManager.h"
#include "../DSP/Core/McxEngine.h"
#include "../Sequencer/McxChordEngine.h"
#include "SynthEngines/StructuredRompler/RomplerBankPacker.h"

#include <algorithm>
#include <cstddef>
#include <vector>

namespace abdmcx
{

struct McxDawStateBankPayload
{
    juce::String mode { "reference" };
    juce::String refsJson { "[]" };
    juce::String bindingsJson { "[]" };
    juce::String portableBase64;
    juce::String portableBindingsJson { "[]" };
};

inline juce::String buildBankRefsJson(const McxMultiBankManager& banks)
{
    juce::Array<juce::var> entries;
    for (const auto& ref : banks.getMountedBankReferences())
    {
        if (ref.path.empty()) continue;
        juce::DynamicObject::Ptr obj = new juce::DynamicObject();
        obj->setProperty("id", juce::String(ref.id));
        obj->setProperty("path", juce::String(ref.path));
        entries.add(juce::var(obj.get()));
    }
    return juce::JSON::toString(juce::var(entries), true);
}

inline juce::String buildPartBindingsJson(const McxEngine& engine)
{
    juce::Array<juce::var> entries;
    for (int p = 0; p < McxEngine::kNumParts; ++p)
    {
        const auto& b = engine.part(p).bankSource;
        if (b.kind == McxBankSourceBinding::None) continue;
        juce::DynamicObject::Ptr obj = new juce::DynamicObject();
        obj->setProperty("part", p);
        obj->setProperty("kind", b.kind);
        obj->setProperty("itemIndex", b.itemIndex);
        obj->setProperty("bankId", juce::String(b.bankId));
        obj->setProperty("itemId", juce::String(b.itemId));
        entries.add(juce::var(obj.get()));
    }
    return juce::JSON::toString(juce::var(entries), true);
}

inline juce::Array<juce::var> jsonEntries(const juce::String& text)
{
    const auto parsed = juce::JSON::parse(text);
    if (auto* arr = parsed.getArray()) return *arr;
    return {};
}

inline void mountBankRefsJson(McxMultiBankManager& banks, const juce::String& json)
{
    for (const auto& entry : jsonEntries(json))
    {
        if (auto* obj = entry.getDynamicObject())
        {
            const auto path = obj->getProperty("path").toString();
            if (path.isEmpty() || banks.findBankSlotByPath(path.toStdString()) >= 0) continue;
            const auto id = obj->getProperty("id").toString();
            (void)banks.mountBankFromFile(path.toStdString(), id.toStdString(), nullptr);
        }
    }
}

[[nodiscard]] inline int mountPortableBundle(McxMultiBankManager& banks, const juce::String& base64)
{
    if (base64.isEmpty()) return -1;
    juce::MemoryOutputStream decoded;
    if (!juce::Base64::convertFromBase64(decoded, base64)) return -1;
    if (decoded.getDataSize() == 0) return -1;
    return banks.mountBankFromMemory(decoded.getData(), decoded.getDataSize(),
                                     "mcx_portable_bundle", true, nullptr);
}

[[nodiscard]] inline int findBankItemIndex(const abd::rompler::RomplerBankIndex& bank,
                                           int kind, const juce::String& itemId, int fallbackIndex)
{
    if (kind == McxBankSourceBinding::Tone)
    {
        for (int i = 0; i < bank.getToneCount(); ++i)
        {
            const auto* tone = bank.getTone(i);
            if (tone != nullptr && itemId.isNotEmpty() && tone->id == itemId.toStdString()) return i;
        }
    }
    else if (kind == McxBankSourceBinding::DrumKit)
    {
        for (int i = 0; i < bank.getDrumKitCount(); ++i)
        {
            const auto* kit = bank.getDrumKit(i);
            if (kit != nullptr && itemId.isNotEmpty() && kit->id == itemId.toStdString()) return i;
        }
    }
    else if (kind == McxBankSourceBinding::Wave)
    {
        for (int i = 0; i < bank.getWaveDescriptorCount(); ++i)
        {
            const auto* wave = bank.getWaveDescriptor(i);
            if (wave != nullptr && itemId.isNotEmpty() && wave->id == itemId.toStdString()) return i;
        }
    }
    return fallbackIndex;
}

inline void applyPartBindingsJson(McxMultiBankManager& banks, McxEngine& engine,
                                  const juce::String& json, int portableSlot = -1)
{
    for (const auto& entry : jsonEntries(json))
    {
        auto* obj = entry.getDynamicObject();
        if (obj == nullptr) continue;
        const int part = static_cast<int>(obj->getProperty("part"));
        const int kind = static_cast<int>(obj->getProperty("kind"));
        const auto bankId = obj->getProperty("bankId").toString();
        const auto itemId = obj->getProperty("itemId").toString();
        const int fallback = static_cast<int>(obj->getProperty("itemIndex"));
        int slot = banks.findBankSlotById(bankId.toStdString());
        if (slot < 0 && portableSlot >= 0 && bankId == "mcx_portable_bundle") slot = portableSlot;
        if (slot < 0) continue;
        const auto* bank = banks.getBank(slot);
        if (bank == nullptr) continue;
        const int item = findBankItemIndex(*bank, kind, itemId, fallback);
        if (item < 0) continue;
        if (kind == McxBankSourceBinding::Tone)
            (void)banks.loadToneToPart(slot, item, engine, part);
        else if (kind == McxBankSourceBinding::DrumKit)
            (void)banks.loadDrumKitToPart(slot, item, engine, part);
        else if (kind == McxBankSourceBinding::Wave)
            (void)banks.assignWaveToPart(slot, item, false, 0, engine, part);
    }
}

inline juce::String packPortableBundleBase64(const McxEngine& engine, juce::String& bindingsJson)
{
    const abd::rompler::StructuredRomplerEngine* engines[McxEngine::kNumParts] {};
    juce::Array<juce::var> bindings;
    int count = 0, tones = 0, kits = 0;
    for (int p = 0; p < McxEngine::kNumParts && count < McxEngine::kNumParts; ++p)
    {
        const auto& part = engine.part(p);
        if (!part.enabled || part.routeMode == McxPartRouteMode::ExternalMidi) continue;
        const auto* rompler = dynamic_cast<const abd::rompler::StructuredRomplerEngine*>(engine.getPartSoundEngine(p));
        if (rompler == nullptr) continue;
        engines[count++] = rompler;
        juce::DynamicObject::Ptr obj = new juce::DynamicObject();
        obj->setProperty("part", p);
        obj->setProperty("kind", rompler->isDrumMode() ? McxBankSourceBinding::DrumKit : McxBankSourceBinding::Tone);
        obj->setProperty("itemIndex", rompler->isDrumMode() ? kits : tones);
        obj->setProperty("bankId", "mcx_portable_bundle");
        obj->setProperty("itemId", rompler->isDrumMode()
            ? ("kit_" + juce::String(++kits)) : ("tone_" + juce::String(++tones)));
        bindings.add(juce::var(obj.get()));
    }
    if (count == 0) return {};
    abd::rompler::BankPackOptions opts;
    opts.bankName = "ABDMCX0X Portable Session";
    opts.sampleRateHz = 48000;
    std::vector<std::uint8_t> bytes;
    abd::rompler::BankPackStats stats {};
    if (!abd::rompler::RomplerBankPacker::packToMemory(engines, static_cast<std::size_t>(count), opts, bytes, &stats)
        || stats.wavesPacked == 0)
        return {};
    juce::MemoryOutputStream encoded;
    if (!juce::Base64::convertToBase64(encoded, bytes.data(), bytes.size())) return {};
    bindingsJson = juce::JSON::toString(juce::var(bindings), true);
    return encoded.toUTF8();
}

inline McxDawStateBankPayload readDawStateBankPayload(const juce::ValueTree& tree)
{
    McxDawStateBankPayload out;
    const auto storedMode = tree.getProperty("mcxBankStorageMode", "").toString();
    out.portableBase64 = tree.getProperty("mcxPortableBankBase64").toString();
    out.mode = storedMode.isNotEmpty() ? storedMode
        : (out.portableBase64.isNotEmpty() ? "portable" : "reference");
    out.refsJson = tree.getProperty("mcxBankRefsJson", "[]").toString();
    out.bindingsJson = tree.getProperty("mcxBankBindingsJson", "[]").toString();
    out.portableBindingsJson = tree.getProperty("mcxPortableBindingsJson", "[]").toString();
    return out;
}

inline void restoreDawStateBankPayload(McxMultiBankManager& banks, McxEngine& engine,
                                       const McxDawStateBankPayload& payload)
{
    if (payload.mode == "portable" && payload.portableBase64.isNotEmpty())
    {
        const int slot = mountPortableBundle(banks, payload.portableBase64);
        applyPartBindingsJson(banks, engine, payload.portableBindingsJson, slot);
        return;
    }
    mountBankRefsJson(banks, payload.refsJson);
    applyPartBindingsJson(banks, engine, payload.bindingsJson);
}

/** @brief Appends <TRANSPORT hostSyncEnabled> and <CHORD_MEMORY> with 16 <SLOT> nodes. */
inline void appendMcxDawChordClockState(juce::ValueTree& root, const McxChordMemory& memory,
                                        bool hostSyncEnabled)
{
    McxDawChordClockState state {};
    exportMcxDawChordClockState(memory, hostSyncEnabled, state);

    juce::ValueTree transport("TRANSPORT");
    transport.setProperty("hostSyncEnabled", hostSyncEnabled, nullptr);
    root.addChild(transport, -1, nullptr);

    juce::ValueTree chords("CHORD_MEMORY");
    chords.setProperty("version", 1, nullptr);
    chords.setProperty("slotCount", static_cast<int>(kMcxChordMemorySlots), nullptr);
    for (std::size_t pad = 0; pad < kMcxChordMemorySlots; ++pad)
    {
        const auto& src = state.pads[pad];
        juce::ValueTree slot("SLOT");
        slot.setProperty("index", static_cast<int>(pad), nullptr);
        slot.setProperty("rootNote", static_cast<int>(src.rootNote), nullptr);
        slot.setProperty("quality", static_cast<int>(src.quality), nullptr);
        slot.setProperty("voicing", static_cast<int>(src.voicing), nullptr);
        slot.setProperty("inversion", static_cast<int>(src.inversion), nullptr);
        slot.setProperty("name", juce::String(src.label.data()), nullptr);
        juce::String notes;
        for (uint8_t i = 0; i < src.noteCount; ++i)
            notes += juce::String(static_cast<int>(src.notes[i]))
                   + (i + 1u < src.noteCount ? "," : "");
        slot.setProperty("notes", notes, nullptr);
        chords.addChild(slot, -1, nullptr);
    }
    root.addChild(chords, -1, nullptr);
}

/** @brief Missing nodes intentionally yield the documented C-major defaults. */
[[nodiscard]] inline McxDawChordClockState readMcxDawChordClockState(const juce::ValueTree& root)
{
    McxDawChordClockState state = defaultMcxDawChordClockState();
    const auto transport = root.getChildWithName("TRANSPORT");
    if (transport.isValid() && transport.hasProperty("hostSyncEnabled"))
        state.hostSyncEnabled = static_cast<bool>(transport.getProperty("hostSyncEnabled", true));

    const auto chords = root.getChildWithName("CHORD_MEMORY");
    if (!chords.isValid()) return state;

    for (int childIdx = 0; childIdx < chords.getNumChildren(); ++childIdx)
    {
        const auto slot = chords.getChild(childIdx);
        const int pad = static_cast<int>(slot.getProperty("index", -1));
        if (pad < 0 || pad >= static_cast<int>(kMcxChordMemorySlots)) continue;
        auto& dst = state.pads[static_cast<std::size_t>(pad)];
        dst.valid = true;
        dst.rootNote = static_cast<uint8_t>(std::clamp(
            static_cast<int>(slot.getProperty("rootNote", 60)), 0, 127));
        dst.quality = static_cast<uint8_t>(std::clamp(
            static_cast<int>(slot.getProperty("quality", 0)), 0,
            static_cast<int>(McxChordQuality::Count) - 1));
        dst.voicing = static_cast<uint8_t>(std::clamp(
            static_cast<int>(slot.getProperty("voicing", 0)), 0,
            static_cast<int>(McxChordVoicing::Count) - 1));
        dst.inversion = static_cast<uint8_t>(std::clamp(
            static_cast<int>(slot.getProperty("inversion", 0)), 0, 2));
        copyMcxDawChordLabel(dst.label, slot.getProperty("name", "").toString().toRawUTF8());

        dst.noteCount = 0;
        const auto tokens = juce::StringArray::fromTokens(
            slot.getProperty("notes", "").toString(), ",", "");
        for (int i = 0; i < tokens.size() && dst.noteCount < kMcxChordMaxNotes; ++i)
            dst.notes[dst.noteCount++] = static_cast<uint8_t>(
                std::clamp(tokens[i].getIntValue(), 0, 127));
    }
    return state;
}

inline void restoreMcxDawChordClockState(const juce::ValueTree& root, McxChordMemory& memory,
                                         McxEngine& engine, double standaloneBpm)
{
    const auto state = readMcxDawChordClockState(root);
    bool hostSync = state.hostSyncEnabled;
    importMcxDawChordClockState(memory, state, hostSync);
    engine.setHostSyncEnabled(hostSync);
    if (!hostSync)
        engine.setMasterTempoBpm(static_cast<float>(std::clamp(standaloneBpm, 40.0, 240.0)));
}

} // namespace abdmcx
