#include "McxMultiBankManager.h"
#include "SynthEngines/AkaiS56/AkaiS56BankLoader.h"
#include "SynthEngines/AkaiS950/AkaiS950BankLoader.h"
#include "SynthEngines/AkaiS3K/AkaiS3KBankLoader.h"
#include "SynthEngines/AkaiZ48/AkaiZ48BankLoader.h"
#include "SynthEngines/Eos/EmuEosBankLoader.h"
#include "SynthEngines/Emulator1/Emulator1BankLoader.h"

#include <algorithm>
#include <utility>

namespace abdmcx
{

int McxMultiBankManager::findBankSlotById(std::string_view bankId) const noexcept
{
    if (bankId.empty())
        return -1;
    for (std::size_t i = 0; i < slots_.size(); ++i)
    {
        if (slots_[i].bankId == bankId)
            return static_cast<int>(i);
    }
    return -1;
}

int McxMultiBankManager::findBankSlotByPath(std::string_view filePath) const noexcept
{
    if (filePath.empty())
        return -1;
    for (std::size_t i = 0; i < slots_.size(); ++i)
    {
        if (slots_[i].filePath == filePath)
            return static_cast<int>(i);
    }
    return -1;
}

const abd::rompler::RomplerBankIndex* McxMultiBankManager::getBank(int slot) const noexcept
{
    if (slot < 0 || slot >= static_cast<int>(slots_.size()))
        return nullptr;
    return slots_[static_cast<std::size_t>(slot)].index.get();
}

bool McxMultiBankManager::isLaSharedPcmBankId(std::string_view bankId) noexcept
{
    return bankId == "roland_d50" || bankId == "roland_mt32_v107"
        || bankId == "roland_cm32l_v102" || bankId == "roland_d110_v110"
        || bankId == "roland_u110_u220" || bankId == "roland_d70_v110" || bankId == "roland_jv880" || bankId.starts_with("roland_sr_jv80_");
}

bool McxMultiBankManager::preloadBankWaves(int bankSlot, abd::rompler::RomplerWavePool& pool) const
{
    const auto* bank = getBank(bankSlot);
    return bank != nullptr && bank->preloadAllWaves(pool) > 0;
}

int McxMultiBankManager::registerMountedIndex(std::unique_ptr<abd::rompler::RomplerBankIndex> idx,
                                              const std::string& filePath,
                                              bool replaceMatchingId,
                                              abd::rompler::RomplerWavePool* preloadWavePool)
{
    if (!idx || !idx->isValid())
        return -1;

    int targetSlot = findBankSlotById(idx->getBankId());
    if (targetSlot >= 0)
    {
        if (replaceMatchingId)
        {
            auto& existing = slots_[static_cast<std::size_t>(targetSlot)];
            existing.bankId = idx->getBankId();
            existing.filePath = filePath;
            existing.index = std::move(idx);
        }
    }
    else
    {
        MountedBankSlot slot {};
        slot.bankId = idx->getBankId();
        slot.filePath = filePath;
        slot.index = std::move(idx);
        slots_.push_back(std::move(slot));
        targetSlot = static_cast<int>(slots_.size()) - 1;
    }
    const auto* mounted = getBank(targetSlot);
    if (preloadWavePool != nullptr && mounted != nullptr && isLaSharedPcmBankId(mounted->getBankId()))
        (void)mounted->preloadAllWaves(*preloadWavePool);
    return targetSlot;
}

int McxMultiBankManager::mountBankFromFile(const std::string& filePath,
                                           const std::string& bankIdOverride,
                                           abd::rompler::RomplerWavePool* preloadWavePool)
{
    if (filePath.empty())
        return -1;

    if (bankIdOverride.empty())
    {
        if (const int existing = findBankSlotByPath(filePath); existing >= 0)
        {
            const auto* mounted = getBank(existing);
            if (preloadWavePool != nullptr && mounted != nullptr && isLaSharedPcmBankId(mounted->getBankId()))
                (void)mounted->preloadAllWaves(*preloadWavePool);
            return existing;
        }
    }

    auto idx = std::make_unique<abd::rompler::RomplerBankIndex>();
    if (!idx->indexFromFilePath(filePath, bankIdOverride))
        return -1;

    return registerMountedIndex(std::move(idx), filePath, !bankIdOverride.empty(), preloadWavePool);
}

int McxMultiBankManager::mountBankFromMemory(const void* data,
                                             std::size_t sizeBytes,
                                             const std::string& bankIdOverride,
                                             bool copyBuffer,
                                             abd::rompler::RomplerWavePool* preloadWavePool)
{
    if (data == nullptr || sizeBytes == 0)
        return -1;

    auto idx = std::make_unique<abd::rompler::RomplerBankIndex>();
    if (!idx->indexFromMemory(data, sizeBytes, bankIdOverride, copyBuffer))
        return -1;

    return registerMountedIndex(std::move(idx), {}, true, preloadWavePool);
}

bool McxMultiBankManager::loadToneToPart(int bankSlot, int toneIndex, McxEngine& engine, int partIdx) const
{
    const auto* bank = getBank(bankSlot);
    if (bank == nullptr)
        return false;

    const int clampedPart = std::clamp(partIdx, 0, McxEngine::kNumParts - 1);
    auto& part = engine.part(clampedPart);
    if (engine.getPartEngineTypeIndex(clampedPart) == McxEngineRegistry::kEmaxTypeIndex)
    {
        const auto* tone = bank->getTone(toneIndex);
        if (tone == nullptr)
            return false;
        const auto h0 = !tone->partialWaveIds[0].empty()
            ? bank->acquireWaveOnDemand(tone->partialWaveIds[0], engine.wavePool()) : abd::rompler::kInvalidWaveHandle;
        const auto h1 = !tone->partialWaveIds[1].empty()
            ? bank->acquireWaveOnDemand(tone->partialWaveIds[1], engine.wavePool()) : abd::rompler::kInvalidWaveHandle;
        const auto primary = (h0 != abd::rompler::kInvalidWaveHandle) ? h0 : h1;
        if (primary == abd::rompler::kInvalidWaveHandle)
            return false;
        auto& emax = engine.engineRegistry().emax(clampedPart);
        emax.setDefaultZone(primary, h1);
        if (const auto* w = engine.wavePool().get(primary))
            emax.setZoneRange(0, 0, 127, w->rootKey);
        emax.setParamByKey("voice", h1 != abd::rompler::kInvalidWaveHandle ? 2.0f : 0.0f);
        emax.setCurrentPresetName(tone->name);
        // --- Propagación de parámetros físicos canónicos desde .abdbank ---
        // Los valores en tone->partials[0] están en unidades físicas (Hz, ms, 0-1).
        // EmaxSoundEngine::setParamByKey ya maneja "cutoffHz", "p1.amp.t1Ms", etc.
        // mediante msToEnvNorm() y hzToCutoffNorm() — no se hace traducción aquí.
        {
            const auto& pc = tone->partials[0];
            if (pc.cutoffHz > 20.0f && pc.cutoffHz < 20000.0f)
                emax.setParamByKey("cutoffHz", pc.cutoffHz);
            if (pc.resonance > 0.0f && pc.resonance <= 1.0f)
                emax.setParamByKey("p1.resonance", pc.resonance);
            if (pc.ampEnv.t1Ms > 0.0f)
                emax.setParamByKey("p1.amp.t1Ms", pc.ampEnv.t1Ms);
            if (pc.ampEnv.t2Ms > 0.0f)
                emax.setParamByKey("p1.amp.t2Ms", pc.ampEnv.t2Ms);
            emax.setParamByKey("p1.amp.l2", pc.ampEnv.l2);
            if (pc.ampEnv.t4Ms > 0.0f)
                emax.setParamByKey("p1.amp.t4Ms", pc.ampEnv.t4Ms);
        }
        part.isDrumKit = false; part.kind = McxPartKind::Chromatic; part.followGlobalTranspose = true;
        part.bankSource.set(bankSlot, toneIndex, McxBankSourceBinding::Tone, bank->getBankId(), tone->id);
        (void)engine.collectUnusedWaves();
        return true;
    }
    if (engine.getPartEngineTypeIndex(clampedPart) == McxEngineRegistry::kEosTypeIndex)
    {
        if (abd::eos::EmuEosBankLoader::hasBlock(*bank))
            return loadEosProgramToPart(bankSlot, engine, clampedPart);

        const auto* tone = bank->getTone(toneIndex);
        if (tone == nullptr || tone->partialWaveIds[0].empty())
            return false;
        const auto handle = bank->acquireWaveOnDemand(tone->partialWaveIds[0], engine.wavePool());
        if (handle == abd::rompler::kInvalidWaveHandle)
            return false;

        auto& eos = engine.engineRegistry().eos(clampedPart);
        eos.releaseActiveWaves();
        abd::eos::EmuEosSoundEngine::E5P1ZoneFields fields {};
        fields.sampleIndex = 0;
        if (const auto* wave = engine.wavePool().get(handle))
        {
            fields.rootKey = wave->rootKey;
            fields.loop = wave->isLooping;
            fields.loopStart = wave->loopStart;
            fields.loopEnd = wave->loopEnd;
        }
        if (!eos.setSampleHandle(0, handle) || !eos.applyE5P1Zone(0, fields))
            return false;
        eos.adoptWaveHandles({ handle });
        eos.setCurrentPresetName(tone->name);
        part.isDrumKit = false; part.kind = McxPartKind::Chromatic; part.followGlobalTranspose = true;
        part.bankSource.set(bankSlot, toneIndex, McxBankSourceBinding::Tone, bank->getBankId(), tone->id);
        (void)engine.collectUnusedWaves();
        return true;
    }

    if (engine.getPartEngineTypeIndex(clampedPart) == McxEngineRegistry::kEmulator1TypeIndex)
    {
        if (abd::emulator1::Emulator1BankLoader::hasBlock(*bank))
            return loadEmulator1ProgramToPart(bankSlot, engine, clampedPart);

        const auto* tone = bank->getTone(toneIndex);
        if (tone == nullptr || tone->partialWaveIds[0].empty())
            return false;
        const auto handle = bank->acquireWaveOnDemand(tone->partialWaveIds[0], engine.wavePool());
        if (handle == abd::rompler::kInvalidWaveHandle)
            return false;

        auto& emu1 = engine.engineRegistry().emulator1(clampedPart);
        emu1.releaseActiveWaves();
        abd::emulator1::Emulator1SoundEngine::ZoneFields fields {};
        if (const auto* wave = engine.wavePool().get(handle))
        {
            fields.rootKey = wave->rootKey;
            fields.loop = wave->isLooping;
            fields.loopStart = wave->loopStart;
            fields.loopEnd = wave->loopEnd;
        }
        if (!emu1.applyZone(0, fields, handle))
            return false;
        emu1.adoptWaveHandles({ handle });
        emu1.setCurrentPresetName(tone->name);
        part.isDrumKit = false; part.kind = McxPartKind::Chromatic; part.followGlobalTranspose = true;
        part.bankSource.set(bankSlot, toneIndex, McxBankSourceBinding::Tone, bank->getBankId(), tone->id);
        (void)engine.collectUnusedWaves();
        return true;
    }

    if (engine.getPartEngineTypeIndex(clampedPart) == McxEngineRegistry::kRolandS7xxTypeIndex)
    {
        const auto* tone = bank->getTone(toneIndex);
        if (tone == nullptr)
            return false;
        const auto h0 = !tone->partialWaveIds[0].empty()
            ? bank->acquireWaveOnDemand(tone->partialWaveIds[0], engine.wavePool()) : abd::rompler::kInvalidWaveHandle;
        if (h0 == abd::rompler::kInvalidWaveHandle)
            return false;
        auto& roland = engine.engineRegistry().rolandS7xx(clampedPart);
        roland.releaseActiveWaves();
        roland.setZoneRange(0, 0, 127, 60);
        abd::synth::roland_s7xx::SmtLayer smt;
        smt.wave = h0;
        roland.setZoneSmtLayer(0, 0, smt);
        roland.adoptWaveHandles({ h0 });
        roland.setCurrentPresetName(tone->name);
        const auto& pc = tone->partials[0];
        if (pc.cutoffHz > 20.0f && pc.cutoffHz < 20000.0f) roland.setParamByKey("cutoffHz", pc.cutoffHz);
        if (pc.resonance >= 0.0f && pc.resonance <= 1.0f) roland.setParamByKey("resonance", pc.resonance);
        if (pc.ampEnv.t1Ms > 0.0f) roland.setParamByKey("p1.amp.t1Ms", pc.ampEnv.t1Ms);
        if (pc.ampEnv.t2Ms > 0.0f) roland.setParamByKey("p1.amp.t2Ms", pc.ampEnv.t2Ms);
        roland.setParamByKey("p1.amp.l3", pc.ampEnv.l3);
        if (pc.ampEnv.t4Ms > 0.0f) roland.setParamByKey("p1.amp.t4Ms", pc.ampEnv.t4Ms);
        part.isDrumKit = false; part.kind = McxPartKind::Chromatic; part.followGlobalTranspose = true;
        part.bankSource.set(bankSlot, toneIndex, McxBankSourceBinding::Tone, bank->getBankId(), tone->id);
        (void)engine.collectUnusedWaves();
        return true;
    }

    (void)engine.selectPartEngineType(clampedPart, McxEngineRegistry::kRomplerTypeIndex);

    auto& rompler = part.romplerEngine();
    if (!bank->loadToneOnDemand(toneIndex, rompler, &engine.wavePool()))
        return false;

    part.isDrumKit = false;
    part.kind = McxPartKind::Chromatic;
    part.followGlobalTranspose = true;
    const auto* loadedTone = bank->getTone(toneIndex);
    part.bankSource.set(bankSlot, toneIndex, McxBankSourceBinding::Tone,
                        bank->getBankId(), loadedTone != nullptr ? loadedTone->id : "");
    rompler.patch().level = 1.0f;
    rompler.patch().pan = 0.0f;
    (void)engine.collectUnusedWaves();
    return true;
}

bool McxMultiBankManager::loadDrumKitToPart(int bankSlot, int kitIndex, McxEngine& engine, int partIdx) const
{
    const auto* bank = getBank(bankSlot);
    if (bank == nullptr)
        return false;

    const int clampedPart = std::clamp(partIdx, 0, McxEngine::kNumParts - 1);
    (void)engine.selectPartEngineType(clampedPart, McxEngineRegistry::kRomplerTypeIndex);

    auto& part = engine.part(clampedPart);
    auto& rompler = part.romplerEngine();
    if (!bank->loadDrumKitOnDemand(kitIndex, rompler, &engine.wavePool()))
        return false;

    part.isDrumKit = true;
    part.kind = McxPartKind::DrumMap;
    part.followGlobalTranspose = false;
    const auto* loadedKit = bank->getDrumKit(kitIndex);
    part.bankSource.set(bankSlot, kitIndex, McxBankSourceBinding::DrumKit,
                        bank->getBankId(), loadedKit != nullptr ? loadedKit->id : "");
    rompler.patch().level = 1.0f;
    rompler.patch().pan = 0.0f;
    (void)engine.collectUnusedWaves();
    return true;
}

bool McxMultiBankManager::assignWaveToPart(int bankSlot,
                                           int waveIndex,
                                           bool isDrumSlot,
                                           int targetIndex,
                                           McxEngine& engine,
                                           int partIdx) const
{
    const auto* bank = getBank(bankSlot);
    if (bank == nullptr)
        return false;

    const int clampedPart = std::clamp(partIdx, 0, McxEngine::kNumParts - 1);
    auto& part = engine.part(clampedPart);
    const int activeType = engine.getPartEngineTypeIndex(clampedPart);
    if (activeType == McxEngineRegistry::kEmaxTypeIndex && !isDrumSlot)
    {
        const auto* desc = bank->getWaveDescriptor(waveIndex);
        if (desc == nullptr)
            return false;
        const auto handle = bank->acquireWaveOnDemand(desc->id, engine.wavePool());
        if (handle == abd::rompler::kInvalidWaveHandle)
            return false;
        auto& emax = engine.engineRegistry().emax(clampedPart);
        const bool sec = (targetIndex > 0);
        for (int z = 0; z < abd::emax::EmaxSoundEngine::kZoneCount; ++z)
            (void)emax.setZoneWaveHandle(z, sec, handle);
        if (!sec)
            emax.setZoneRange(0, 0, 127, desc->rootKey);
        part.isDrumKit = false; part.kind = McxPartKind::Chromatic; part.followGlobalTranspose = true;
        part.bankSource.set(bankSlot, waveIndex, McxBankSourceBinding::Wave, bank->getBankId(), desc->id);
        (void)engine.collectUnusedWaves();
        return true;
    }

    const bool keepJv = (activeType == McxEngineRegistry::kJv880TypeIndex && !isDrumSlot);
    const bool keepU220 = (activeType == McxEngineRegistry::kU220TypeIndex);
    const bool keepD70 = (activeType == McxEngineRegistry::kD70TypeIndex);
    if (!keepJv && !keepU220 && !keepD70)
        (void)engine.selectPartEngineType(clampedPart, McxEngineRegistry::kRomplerTypeIndex);

    auto& rompler = keepJv ? engine.engineRegistry().jv880(clampedPart)
        : (keepU220 ? engine.engineRegistry().u220(clampedPart)
        : (keepD70 ? engine.engineRegistry().d70(clampedPart) : part.romplerEngine()));
    const bool ok = isDrumSlot
        ? bank->assignWaveToDrumSlotOnDemand(waveIndex, targetIndex, rompler, &engine.wavePool())
        : bank->assignWaveToPartialOnDemand(waveIndex, targetIndex, rompler, &engine.wavePool());
    if (!ok)
        return false;

    part.isDrumKit = isDrumSlot;
    part.kind = isDrumSlot ? McxPartKind::DrumMap : McxPartKind::Chromatic;
    part.followGlobalTranspose = !isDrumSlot;
    if (const auto* desc = bank->getWaveDescriptor(waveIndex))
        part.bankSource.set(bankSlot, waveIndex, McxBankSourceBinding::Wave, bank->getBankId(), desc->id);
    rompler.patch().level = 1.0f;
    rompler.patch().pan = 0.0f;
    (void)engine.collectUnusedWaves();
    return true;
}

bool McxMultiBankManager::loadEosProgramToPart(int bankSlot, McxEngine& engine, int partIdx) const
{
    const auto* bank = getBank(bankSlot);
    if (bank == nullptr || !bank->isValid())
        return false;

    const int clampedPart = std::clamp(partIdx, 0, McxEngine::kNumParts - 1);
    auto& eos = engine.engineRegistry().eos(clampedPart);
    eos.releaseActiveWaves();

    abd::eos::EmuEosLoadReport report {};
    const bool ok = abd::eos::EmuEosBankLoader::load(*bank, engine.wavePool(), eos, &report);
    if (!ok)
        return false;

    const auto* tone = bank->getTone(0);
    if (tone != nullptr)
        eos.setCurrentPresetName(tone->name);
    auto& part = engine.part(clampedPart);
    part.isDrumKit = false; part.kind = McxPartKind::Chromatic; part.followGlobalTranspose = true;
    part.bankSource.set(bankSlot, 0, McxBankSourceBinding::Tone,
                        bank->getBankId(), tone != nullptr ? tone->id : "");
    (void)engine.collectUnusedWaves();
    return true;
}

bool McxMultiBankManager::loadEmulator1ProgramToPart(int bankSlot, McxEngine& engine, int partIdx) const
{
    const auto* bank = getBank(bankSlot);
    if (bank == nullptr || !bank->isValid())
        return false;

    const int clampedPart = std::clamp(partIdx, 0, McxEngine::kNumParts - 1);
    auto& emu1 = engine.engineRegistry().emulator1(clampedPart);
    emu1.releaseActiveWaves();

    abd::emulator1::Emulator1LoadReport report {};
    const bool ok = abd::emulator1::Emulator1BankLoader::load(*bank, engine.wavePool(), emu1, &report);
    if (!ok)
        return false;

    const auto* tone = bank->getTone(0);
    if (tone != nullptr && std::string_view(emu1.getCurrentPresetName()).empty())
        emu1.setCurrentPresetName(tone->name);
    auto& part = engine.part(clampedPart);
    part.isDrumKit = false; part.kind = McxPartKind::Chromatic; part.followGlobalTranspose = true;
    part.bankSource.set(bankSlot, 0, McxBankSourceBinding::Tone,
                        bank->getBankId(), tone != nullptr ? tone->id : "");
    (void)engine.collectUnusedWaves();
    return true;
}

bool McxMultiBankManager::loadAkaiProgramToPart(int bankSlot, McxEngine& engine, int partIdx) const
{
    const auto* bank = getBank(bankSlot);
    if (bank == nullptr || !bank->isValid())
        return false;

    abd::synth::akai_s56::AkaiS56LoadReport report {};
    const bool ok = abd::synth::akai_s56::AkaiS56BankLoader::load(
        *bank, engine.wavePool(), engine.engineRegistry().akaiS56(partIdx), &report);
    if (ok)
        (void)engine.collectUnusedWaves();
    return ok;
}

bool McxMultiBankManager::loadAkaiS950ProgramToPart(int bankSlot, McxEngine& engine, int partIdx) const
{
    const auto* bank = getBank(bankSlot);
    if (bank == nullptr || !bank->isValid())
        return false;

    abd::synth::akai_s950::AkaiS950LoadReport report {};
    const bool ok = abd::synth::akai_s950::AkaiS950BankLoader::load(
        *bank, engine.wavePool(), engine.engineRegistry().akaiS950(partIdx), &report);
    if (ok)
        (void)engine.collectUnusedWaves();
    return ok;
}

bool McxMultiBankManager::loadAkaiS3KProgramToPart(int bankSlot, McxEngine& engine, int partIdx) const
{
    const auto* bank = getBank(bankSlot);
    if (bank == nullptr || !bank->isValid())
        return false;

    abd::synth::akai_s3k::AkaiS3KLoadReport report {};
    const bool ok = abd::synth::akai_s3k::AkaiS3KBankLoader::load(
        *bank, engine.wavePool(), engine.engineRegistry().akaiS3k(partIdx), &report);
    if (ok)
        (void)engine.collectUnusedWaves();
    return ok;
}

bool McxMultiBankManager::loadAkaiZ48ProgramToPart(int bankSlot, McxEngine& engine, int partIdx) const
{
    const auto* bank = getBank(bankSlot);
    if (bank == nullptr || !bank->isValid())
        return false;

    abd::synth::akai_z48::AkaiZ48LoadReport report {};
    const bool ok = abd::synth::akai_z48::AkaiZ48BankLoader::load(
        *bank, engine.wavePool(), engine.engineRegistry().akaiZ48(partIdx), &report);
    if (ok)
        (void)engine.collectUnusedWaves();
    return ok;
}

void McxMultiBankManager::clear() noexcept
{
    slots_.clear();
}

} // namespace abdmcx
