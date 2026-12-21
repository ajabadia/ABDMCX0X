// LÍMITE < 300 superado (2026-12-01). DEUDA: extraer la escritura/persistencia (savePartPresetJson,
// saveMultiPresetJson, saveBankFile, engineBankSubfolder) a McxLibrarySave.cpp; +1 línea en DspSources.cmake.
// Ver DOCS/AUDITORIA_LIMITES_LINEAS.md
#include "McxLibraryService.h"

#include <algorithm>
#include <fstream>

namespace abdmcx
{

std::string McxLibraryService::sanitizeId(const std::string& str)
{
    std::string out;
    for (char c : str)
    {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_')
            out += c;
        else if (c == ' ' || c == '.' || c == '/' || c == '\\')
            out += '_';
    }
    return out;
}

std::string McxLibraryService::escapeJson(const std::string& str)
{
    std::string out;
    out.reserve(str.size() + 8);
    for (char c : str)
    {
        if (c == '\\') out += "\\\\";
        else if (c == '"') out += "\\\"";
        else if (c == '\n') out += "\\n";
        else if (c == '\r') out += "\\r";
        else out += c;
    }
    return out;
}

bool McxLibraryService::scanWorkingDir(const std::string& workingDir)
{
    items_.clear();
    sublibraries_.clear();
    if (workingDir.empty()) return false;

    currentWorkingDir_ = std::filesystem::path(workingDir);
    std::error_code ec;
    if (!std::filesystem::exists(currentWorkingDir_, ec) || !std::filesystem::is_directory(currentWorkingDir_, ec))
        return false;

    loadFavorites(currentWorkingDir_ / "favorites.json");

    scanPresetsFolder(currentWorkingDir_ / "Presets" / "Parts", McxCatalogItemType::PartPreset);
    scanPresetsFolder(currentWorkingDir_ / "Presets" / "Multis", McxCatalogItemType::MultiPreset);
    scanBanksFolder(currentWorkingDir_ / "Banks");
    scanModelsFolder(currentWorkingDir_ / "Models");

    std::unordered_set<std::string> subs;
    for (const auto& item : items_)
    {
        if (!item.sublibrary.empty()) subs.insert(item.sublibrary);
    }
    sublibraries_.assign(subs.begin(), subs.end());
    std::sort(sublibraries_.begin(), sublibraries_.end());

    return true;
}

const McxCatalogItem* McxLibraryService::findItemById(const std::string& id) const noexcept
{
    for (const auto& item : items_)
    {
        if (item.id == id)
            return &item;
    }
    return nullptr;
}

void McxLibraryService::scanPresetsFolder(const std::filesystem::path& root, McxCatalogItemType type)
{
    std::error_code ec;
    if (!std::filesystem::exists(root, ec)) return;

    const std::string ext = (type == McxCatalogItemType::PartPreset) ? ".abdpart" : ".abdmulti";

    for (const auto& entry : std::filesystem::recursive_directory_iterator(root, ec))
    {
        if (entry.is_regular_file(ec) && entry.path().extension() == ext)
        {
            McxCatalogItem item{};
            item.filePath = entry.path().generic_string();
            item.name = entry.path().stem().string();
            item.itemType = type;

            auto rel = std::filesystem::relative(entry.path(), root, ec);
            item.sublibrary = rel.has_parent_path() ? rel.parent_path().string() : "Default";
            item.relativePath = rel.generic_string();
            item.id = sanitizeId(item.sublibrary + "_" + item.name);
            item.isFavorite = isFavorite(item.id);
            items_.push_back(std::move(item));
        }
    }
}

void McxLibraryService::scanModelsFolder(const std::filesystem::path& root)
{
    std::error_code ec;
    if (!std::filesystem::exists(root, ec)) return;

    for (const auto& entry : std::filesystem::recursive_directory_iterator(root, ec))
    {
        if (entry.is_directory(ec))
        {
            auto scriptPath = entry.path() / "sound.script";
            auto mnamePath = entry.path() / "model.mname";
            if (std::filesystem::exists(scriptPath, ec) || std::filesystem::exists(mnamePath, ec))
            {
                McxCatalogItem item{};
                item.filePath = entry.path().generic_string();
                item.name = entry.path().filename().string();
                item.itemType = McxCatalogItemType::Model;
                auto rel = std::filesystem::relative(entry.path(), root, ec);
                item.sublibrary = rel.has_parent_path() ? rel.parent_path().string() : "Models";
                item.engineKind = "spectral_ddsp";
                item.id = sanitizeId("model_" + item.sublibrary + "_" + item.name);
                item.isFavorite = isFavorite(item.id);
                items_.push_back(std::move(item));
            }
        }
    }
}

bool McxLibraryService::toggleFavorite(const std::string& id)
{
    if (favorites_.find(id) != favorites_.end())
        favorites_.erase(id);
    else
        favorites_.insert(id);

    if (!currentWorkingDir_.empty())
        saveFavorites(currentWorkingDir_ / "favorites.json");

    for (auto& item : items_)
    {
        if (item.id == id)
        {
            item.isFavorite = isFavorite(id);
            return item.isFavorite;
        }
    }
    return false;
}

bool McxLibraryService::isFavorite(const std::string& id) const noexcept
{
    return favorites_.find(id) != favorites_.end();
}

void McxLibraryService::loadFavorites(const std::filesystem::path& favPath)
{
    favorites_.clear();
    std::ifstream file(favPath);
    if (!file.is_open()) return;

    std::string line;
    while (std::getline(file, line))
    {
        auto p1 = line.find('"');
        if (p1 != std::string::npos)
        {
            auto p2 = line.find('"', p1 + 1);
            if (p2 != std::string::npos)
                favorites_.insert(line.substr(p1 + 1, p2 - p1 - 1));
        }
    }
}

void McxLibraryService::saveFavorites(const std::filesystem::path& favPath)
{
    std::ofstream file(favPath, std::ios::trunc);
    if (!file.is_open()) return;

    file << "[\n";
    std::size_t i = 0;
    for (const auto& fav : favorites_)
    {
        file << "  \"" << escapeJson(fav) << "\"" << (++i < favorites_.size() ? ",\n" : "\n");
    }
    file << "]\n";
}

bool McxLibraryService::savePartPresetJson(const std::string& workingDir,
                                          const std::string& sublibrary,
                                          const std::string& presetName,
                                          int /*categoryId*/,
                                          const std::string& jsonContent)
{
    if (workingDir.empty() || presetName.empty()) return false;
    std::filesystem::path sub = sublibrary.empty() ? "User" : sublibrary;
    std::filesystem::path targetDir = std::filesystem::path(workingDir) / "Presets" / "Parts" / sub;

    std::error_code ec;
    std::filesystem::create_directories(targetDir, ec);
    if (ec) return false;

    std::ofstream file(targetDir / (presetName + ".abdpart"), std::ios::trunc);
    if (!file.is_open()) return false;

    file << jsonContent;
    file.close();

    scanWorkingDir(workingDir);
    return true;
}

bool McxLibraryService::saveMultiPresetJson(const std::string& workingDir,
                                           const std::string& sublibrary,
                                           const std::string& presetName,
                                           int /*categoryId*/,
                                           const std::string& jsonContent)
{
    if (workingDir.empty() || presetName.empty()) return false;
    std::filesystem::path sub = sublibrary.empty() ? "User" : sublibrary;
    std::filesystem::path targetDir = std::filesystem::path(workingDir) / "Presets" / "Multis" / sub;

    std::error_code ec;
    std::filesystem::create_directories(targetDir, ec);
    if (ec) return false;

    std::ofstream file(targetDir / (presetName + ".abdmulti"), std::ios::trunc);
    if (!file.is_open()) return false;

    file << jsonContent;
    file.close();

    scanWorkingDir(workingDir);
    return true;
}

std::string McxLibraryService::engineBankSubfolder(const std::string& engineKind)
{
    if (engineKind == "abyssmind_synth") return "AbyssMind";
    if (engineKind == "la50_synth") return "LA50";
    if (engineKind == "cm32_synth") return "CM32";
    if (engineKind == "d110_synth") return "D110";
    if (engineKind == "jv880_synth") return "JV880";
    if (engineKind == "u220_synth") return "U220";
    if (engineKind == "d70_synth") return "D70";
    if (engineKind == "mc303_synth") return "MC303";
    if (engineKind == "ms2000_synth") return "MS2000";
    if (engineKind == "emax_synth") return "Emax";
    if (engineKind == "eos_synth") return "Eos";
    if (engineKind == "emulator1_synth") return "Emulator1";
    if (engineKind == "tb303_synth") return "TB303";
    if (engineKind == "mcs48_synth") return "MCS48";
    if (engineKind == "minmg_synth") return "MinMg";
    if (engineKind == "mikrovius_synth") return "MikroVius";
    if (engineKind == "pro800_synth") return "Pro008";
    return {};
}

std::string McxLibraryService::inferSysexEngineKind(const std::filesystem::path& filePath,
                                                     const std::vector<std::uint8_t>& hdr)
{
    if (hdr.size() >= 6 && hdr[0] == 0xF0)
    {
        if (hdr[1] == 0x00 && hdr[2] == 0x20 && hdr[3] == 0x32 && hdr[4] == 0x20) return "abyssmind_synth";
        if (hdr.size() >= 8 && hdr[1] == 0x00 && hdr[2] == 0x20 && hdr[3] == 0x32 && hdr[4] == 0x00 && hdr[5] == 0x01 && hdr[6] == 0x24) return "pro800_synth";
        if (hdr[1] == 0x00 && hdr[2] == 0x20 && hdr[3] == 0x33 && hdr[4] == 0x01) return "mikrovius_synth";
        if (hdr[1] == 0x41)
        {
            if (hdr[3] == 0x14) return "la50_synth";
            if (hdr[3] == 0x16) return "cm32_synth";
            if (hdr[3] == 0x2B) return "u220_synth";
            if (hdr[3] == 0x37) return "d70_synth";
            if (hdr[3] == 0x46) return "jv880_synth";
        }
        if (hdr[1] == 0x42 && hdr[3] == 0x58) return "ms2000_synth";
    }
    std::string ext = filePath.extension().string();
    std::string parent = filePath.parent_path().filename().string();
    for (char& ch : ext) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    for (char& ch : parent) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    if (ext == ".d50" || parent == "la50" || parent == "d50") return "la50_synth";
    if (ext == ".m32" || parent == "cm32" || parent == "mt32") return "cm32_synth";
    if (parent == "d110" || parent == "d10" || parent == "d20") return "d110_synth";
    if (ext == ".jv8" || parent == "jv880") return "jv880_synth";
    if (parent == "u220" || parent == "u110" || parent == "cm32p") return "u220_synth";
    if (parent == "d70" || parent == "d-70") return "d70_synth";
    if (parent == "mc303") return "mc303_synth";
    if (parent == "abyssmind" || parent == "deepmind" || parent == "dm12") return "abyssmind_synth";
    if (parent == "ms2000") return "ms2000_synth";
    if (parent == "tb303") return "tb303_synth";
    if (parent == "mcs48") return "mcs48_synth";
    if (parent == "minmg") return "minmg_synth";
    if (parent == "mikrovius" || parent == "virus") return "mikrovius_synth";
    if (parent == "pro008" || parent == "pro800" || parent == "pro-800") return "pro800_synth";
    return "sysex_generic";
}

bool McxLibraryService::saveBankFile(const std::string& workingDir,
                                     const std::string& engineKind,
                                     const std::string& fileName,
                                     const std::uint8_t* data,
                                     std::size_t size)
{
    if (workingDir.empty() || fileName.empty() || data == nullptr || size == 0) return false;
    const std::string cleanLeaf = std::filesystem::path(fileName).filename().string();
    if (cleanLeaf.empty() || cleanLeaf == "." || cleanLeaf == ".." || cleanLeaf.find("..") != std::string::npos)
        return false;

    std::filesystem::path targetDir = std::filesystem::path(workingDir) / "Banks";
    const std::string sub = engineBankSubfolder(engineKind);
    if (!sub.empty()) targetDir /= sub;

    std::error_code ec;
    std::filesystem::create_directories(targetDir, ec);
    if (ec) return false;

    std::ofstream out(targetDir / cleanLeaf, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) return false;
    out.write(reinterpret_cast<const char*>(data), static_cast<std::streamsize>(size));
    out.close();

    scanWorkingDir(workingDir);
    return true;
}

bool McxLibraryService::readCatalogBankBytes(const std::string& itemId,
                                             std::vector<std::uint8_t>& outBytes) const
{
    outBytes.clear();
    const McxCatalogItem* item = findItemById(itemId);
    if (item == nullptr || item->filePath.empty()) return false;

    std::ifstream in(std::filesystem::path(item->filePath), std::ios::binary | std::ios::ate);
    if (!in.is_open()) return false;
    const auto sz = in.tellg();
    if (sz <= 0) return false;
    in.seekg(0, std::ios::beg);
    outBytes.resize(static_cast<std::size_t>(sz));
    return static_cast<bool>(in.read(reinterpret_cast<char*>(outBytes.data()), sz));
}

} // namespace abdmcx
