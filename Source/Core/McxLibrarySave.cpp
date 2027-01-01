#include "McxLibraryService.h"

#include <cctype>
#include <fstream>

namespace abdmcx
{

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
    if (engineKind == "sys1m_synth") return "ABDRSYS1M";
    if (engineKind == "matrix6k_synth") return "ABDOMtrx6k";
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
        if (hdr[1] == 0x10 && hdr[2] == 0x06) return "matrix6k_synth";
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
    if (parent == "abdrsys1m" || parent == "system1m" || parent == "sys1m") return "sys1m_synth";
    if (parent == "abdomtrx6k" || parent == "matrix6k" || parent == "matrix1000" || parent == "matrix-1000") return "matrix6k_synth";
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
