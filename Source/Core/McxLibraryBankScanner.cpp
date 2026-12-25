#include "McxLibraryService.h"
#include "McxMultiBankManager.h"
#include "SynthEngines/Emulator1/Emulator1BankLoader.h"
#include "SynthEngines/StructuredRompler/RomplerBankIndex.h"

#include <cctype>
#include <fstream>
#include <sstream>

namespace abdmcx
{
namespace
{
std::string cleanBankDisplayName(std::string s)
{
    for (char& ch : s) if (ch == '_') ch = ' ';
    return s;
}

std::string toLowerCopy(std::string s)
{
    for (char& ch : s) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return s;
}

bool startsWithNoCase(const std::string& s, std::initializer_list<const char*> prefixes)
{
    for (const char* p : prefixes)
    {
        const std::string pref(p);
        if (s.size() >= pref.size() && s.compare(0, pref.size(), pref) == 0) return true;
    }
    return false;
}

std::string inferGraduatedAbdbankEngine(const std::string& bankStem,
                                        const std::string& lowerParent,
                                        const abd::rompler::RomplerBankIndex& index,
                                        bool indexed)
{
    const std::string low = toLowerCopy(bankStem);
    if (lowerParent == "emax" || startsWithNoCase(low, { "emu_proteus", "emu_hiphop", "emu_emax" })) return "emax_synth";
    if (lowerParent == "eos" || startsWithNoCase(low, { "emu_eos" })) return "eos_synth";
    if (lowerParent == "emulator1" || lowerParent == "emulator_i" || startsWithNoCase(low, { "e1_", "e1a_", "e1b_" })
        || (indexed && abd::emulator1::Emulator1BankLoader::hasBlock(index)))
        return "emulator1_synth";
    if (low == "roland_d50") return "la50_synth";
    if (low == "roland_d110" || startsWithNoCase(low, { "roland_d110_" })) return "d110_synth";
    if (startsWithNoCase(low, { "roland_cm32", "roland_mt32" })) return "cm32_synth";
    if (startsWithNoCase(low, { "roland_d70", "roland_d_70" })) return "d70_synth";
    if (startsWithNoCase(low, { "roland_jv880", "roland_sr_jv80_" })) return "jv880_synth";
    if (startsWithNoCase(low, { "roland_u110", "roland_u220", "roland_sn_u110" })) return "u220_synth";
    if (low == "roland_tr_drums" || startsWithNoCase(low, { "roland_mc303", "mc303_" })) return "mc303_synth";
    if (startsWithNoCase(low, { "roland_tr808" })) return "tr808_synth";
    if (startsWithNoCase(low, { "roland_tr909" })) return "tr909_synth";
    if (startsWithNoCase(low, { "roland_tr505", "roland_tr626", "roland_tr707", "roland_tr727",
                                "boss_dr550", "boss_dr_660", "casio_rz1", "oberheim_dmx", "oberheim_dx", "emu_sp12" }))
        return "tr_digital_synth";
    if (startsWithNoCase(low, { "roland_s550", "roland_s7", "bestservice_gigapack", "northstar_drumscapes" }))
        return "roland_s7xx_synth";
    if (startsWithNoCase(low, { "access_virus_" })) return "mikrovius_synth";
    if (startsWithNoCase(low, { "akai_s900", "akai_s950" })) return "akai_s950_synth";
    if (startsWithNoCase(low, { "akai_s3000", "akai_s3k" })) return "akai_s3k_synth";
    if (startsWithNoCase(low, { "akai_s5000", "akai_s6000" })) return "akai_s56_synth";
    if (startsWithNoCase(low, { "akai_z4", "akai_z8", "akai_mpc4000" })) return "akai_z48_synth";
    return "structured_rompler";
}

bool containsAny(const std::string& lower, std::initializer_list<const char*> needles)
{
    for (const char* w : needles) if (lower.find(w) != std::string::npos) return true;
    return false;
}

int inferHartmannCategory(const std::string& name, bool isKit)
{
    std::string lower = name;
    for (char& ch : lower) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    if (containsAny(lower, { "orchestra hit", "sound effect", "sfx", "dj fx", "noise sweep", "laser", "applause", "helicopter", "gunshot", "siren", "fx kit" })) return 9;
    if (isKit || containsAny(lower, { "drum", "kit", "snare", "kick", "hihat", "tom", "cymbal", "perc", "rhythm", "loop", "arp", "beat", "groove" })) return 8;
    if (containsAny(lower, { "bell", "marimba", "vibe", "xylophone", "glock", "kalimba", "chime", "mallet", "gong", "tubular", "celesta", "agogo" })) return 2;
    if (containsAny(lower, { "bass", "slap", "fretless", "guitar", "harp", "banjo", "mandolin", "sitar", "koto", "shamisen", "pluck", "pizz" })) return 3;
    if (containsAny(lower, { "piano", "rhodes", "wurli", "clav", "epiano", "organ", "harpsi", "accord", "key" })) return 5;
    if (containsAny(lower, { "flute", "oboe", "clarinet", "bassoon", "sax", "wind", "reed", "brass", "trumpet", "trombone", "tuba", "horn", "fanfare" })) return 6;
    if (containsAny(lower, { "atmos", "morph", "shimmer", "ethereal", "soundscape", "extreme", "evolving", "crystal" })) return 7;
    if (containsAny(lower, { "pad", "choir", "voice", "vocal", "vox", "warm", "halo", "carpet" })) return 4;
    if (containsAny(lower, { "string", "violin", "viola", "cello", "orchestra", "ensemble", "arco" })) return 1;
    if (containsAny(lower, { "drone", "hit", "impact", "glitch" })) return 9;
    return 0;
}
} // namespace

void McxLibraryService::scanBanksFolder(const std::filesystem::path& root)
{
    std::error_code ec;
    if (!std::filesystem::exists(root, ec))
        return;

    const auto opts = std::filesystem::directory_options::skip_permission_denied;
    for (std::filesystem::recursive_directory_iterator it(root, opts, ec), end; it != end; it.increment(ec))
    {
        if (ec) break;
        const auto& entry = *it;
        if (entry.is_directory(ec))
        {
            const std::string dlow = toLowerCopy(entry.path().filename().string());
            if (dlow == "pending" || dlow == "_pending" || dlow == "_meta" || dlow == "_covers" || dlow == "_originals")
                it.disable_recursion_pending();
            continue;
        }
        if (!entry.is_regular_file(ec))
            continue;

        std::string ext = entry.path().extension().string();
        for (char& ch : ext) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));

        const std::string filePath = entry.path().generic_string();
        const std::string bankStem = entry.path().stem().string();
        const std::string parentName = entry.path().parent_path().filename().string();

        if (ext == ".syx" || ext == ".d50" || ext == ".jv8" || ext == ".m32" || ext == ".sysex")
        {
            std::vector<std::uint8_t> hdr(16, 0);
            std::ifstream in(entry.path(), std::ios::binary);
            std::size_t nRead = 0;
            if (in.is_open())
            {
                in.read(reinterpret_cast<char*>(hdr.data()), static_cast<std::streamsize>(hdr.size()));
                nRead = static_cast<std::size_t>(in.gcount());
            }
            hdr.resize(nRead);
            const std::string kind = inferSysexEngineKind(entry.path(), hdr);
            McxCatalogItem syxItem {};
            syxItem.filePath = filePath;
            syxItem.name = cleanBankDisplayName(bankStem);
            syxItem.itemType = McxCatalogItemType::SoundBank;
            syxItem.sublibrary = (entry.path().parent_path() == root) ? "Banks" : cleanBankDisplayName(parentName);
            syxItem.categoryName = "SysEx Bank";
            syxItem.engineKind = kind;
            syxItem.id = sanitizeId("syx_" + parentName + "_" + bankStem);
            syxItem.isFavorite = isFavorite(syxItem.id);
            syxItem.bankId = sanitizeId("syx_" + bankStem);
            syxItem.bankSlotKind = "sysex_bank";
            items_.push_back(std::move(syxItem));
            continue;
        }

        if (ext != ".abdbank")
            continue;

        abd::rompler::RomplerBankIndex index;
        const bool indexed = index.indexFromFilePath(filePath);
        const std::string rawBankLabel = (indexed && !index.getBankName().empty()) ? index.getBankName() : bankStem;
        const std::string bankLabel = cleanBankDisplayName(rawBankLabel);
        const std::string resolvedBankId = (indexed && !index.getBankId().empty()) ? index.getBankId() : sanitizeId("bank_" + bankStem);
        const std::string lowerParent = toLowerCopy(parentName);
        const std::string bankEngineKind = inferGraduatedAbdbankEngine(bankStem, lowerParent, index, indexed);

        McxCatalogItem bankItem {};
        bankItem.filePath = filePath;
        bankItem.name = bankLabel;
        bankItem.itemType = McxCatalogItemType::SoundBank;
        bankItem.sublibrary = (entry.path().parent_path() == root) ? "Banks" : cleanBankDisplayName(parentName);
        bankItem.engineKind = bankEngineKind;
        bankItem.id = sanitizeId("bank_" + bankStem);
        bankItem.isFavorite = isFavorite(bankItem.id);
        bankItem.bankId = resolvedBankId;
        items_.push_back(std::move(bankItem));

        if (!indexed || bankEngineKind != "structured_rompler")
            continue;

        for (int t = 0; t < index.getToneCount(); ++t)
        {
            const auto* tone = index.getTone(t);
            if (tone == nullptr) continue;

            McxCatalogItem toneItem {};
            toneItem.filePath = filePath;
            toneItem.name = tone->name.empty() ? ("Tone " + std::to_string(t + 1)) : tone->name;
            toneItem.itemType = McxCatalogItemType::PartPreset;
            toneItem.sublibrary = bankLabel;
            toneItem.categoryId = (tone->categoryId >= 0 && tone->categoryId <= 9)
                ? tone->categoryId
                : inferHartmannCategory(tone->category.empty() ? toneItem.name : tone->category, false);
            toneItem.categoryName = tone->category.empty() ? "Synthesizer" : tone->category;
            toneItem.engineKind = "structured_rompler";
            toneItem.bankId = resolvedBankId;
            toneItem.bankSlotKind = "tone";
            toneItem.bankItemIndex = t;
            toneItem.id = sanitizeId("bank_" + bankStem + "_tone_" + std::to_string(t));
            toneItem.isFavorite = isFavorite(toneItem.id);
            items_.push_back(std::move(toneItem));
        }

        for (int k = 0; k < index.getDrumKitCount(); ++k)
        {
            const auto* kit = index.getDrumKit(k);
            if (kit == nullptr) continue;

            McxCatalogItem kitItem {};
            kitItem.filePath = filePath;
            kitItem.name = kit->name.empty() ? ("Kit " + std::to_string(k + 1)) : kit->name;
            kitItem.itemType = McxCatalogItemType::PartPreset;
            kitItem.sublibrary = bankLabel;
            kitItem.categoryId = (kit->categoryId >= 0 && kit->categoryId <= 9)
                ? kit->categoryId
                : inferHartmannCategory(kit->category.empty() ? kitItem.name : kit->category, true);
            kitItem.categoryName = kit->category.empty() ? "Drums, Perc & Loops" : kit->category;
            kitItem.engineKind = "structured_rompler_drum";
            kitItem.bankId = resolvedBankId;
            kitItem.bankSlotKind = "drum_kit";
            kitItem.bankItemIndex = k;
            kitItem.id = sanitizeId("bank_" + bankStem + "_kit_" + std::to_string(k));
            kitItem.isFavorite = isFavorite(kitItem.id);
            items_.push_back(std::move(kitItem));
        }
    }
}

bool McxLibraryService::loadCatalogItemOnDemand(const std::string& itemId,
                                                McxMultiBankManager& banks,
                                                McxEngine& engine,
                                                int partIdx) const
{
    const McxCatalogItem* item = findItemById(itemId);
    if (item == nullptr || item->filePath.empty())
        return false;

    int slot = banks.findBankSlotByPath(item->filePath);
    if (slot < 0)
        slot = banks.mountBankFromFile(item->filePath, item->bankId);
    if (slot < 0)
        return false;

    if (item->bankSlotKind == "drum_kit")
        return banks.loadDrumKitToPart(slot, std::max(0, item->bankItemIndex), engine, partIdx);
    if (item->bankSlotKind == "tone")
        return banks.loadToneToPart(slot, std::max(0, item->bankItemIndex), engine, partIdx);
    if (item->itemType == McxCatalogItemType::SoundBank)
        return banks.loadToneToPart(slot, 0, engine, partIdx) || banks.loadDrumKitToPart(slot, 0, engine, partIdx);

    return false;
}

std::string McxLibraryService::serializeCatalogJson() const
{
    std::ostringstream ss;
    ss << "{\n";
    ss << "  \"type\": \"CATALOG_SNAPSHOT\",\n";
    ss << "  \"workingDir\": \"" << escapeJson(currentWorkingDir_.generic_string()) << "\",\n";
    ss << "  \"sublibraries\": [";
    for (std::size_t i = 0; i < sublibraries_.size(); ++i)
        ss << "\"" << escapeJson(sublibraries_[i]) << "\"" << (i + 1 < sublibraries_.size() ? ", " : "");
    ss << "],\n  \"items\": [\n";
    for (std::size_t i = 0; i < items_.size(); ++i)
    {
        const auto& it = items_[i];
        ss << "    {\n";
        ss << "      \"id\": \"" << escapeJson(it.id) << "\",\n";
        ss << "      \"name\": \"" << escapeJson(it.name) << "\",\n";
        ss << "      \"sublibrary\": \"" << escapeJson(it.sublibrary) << "\",\n";
        ss << "      \"categoryName\": \"" << escapeJson(it.categoryName) << "\",\n";
        ss << "      \"categoryId\": " << it.categoryId << ",\n";
        ss << "      \"engineKind\": \"" << escapeJson(it.engineKind) << "\",\n";
        ss << "      \"itemType\": " << static_cast<int>(it.itemType) << ",\n";
        ss << "      \"filePath\": \"" << escapeJson(it.filePath) << "\",\n";
        ss << "      \"isFavorite\": " << (it.isFavorite ? "true" : "false") << ",\n";
        ss << "      \"bankId\": \"" << escapeJson(it.bankId) << "\",\n";
        ss << "      \"bankSlotKind\": \"" << escapeJson(it.bankSlotKind) << "\",\n";
        ss << "      \"bankItemIndex\": " << it.bankItemIndex << "\n";
        ss << "    }" << (i + 1 < items_.size() ? ",\n" : "\n");
    }
    ss << "  ]\n}\n";
    return ss.str();
}

} // namespace abdmcx
