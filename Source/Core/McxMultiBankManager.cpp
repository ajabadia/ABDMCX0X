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
