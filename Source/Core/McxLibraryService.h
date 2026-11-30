#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_set>
#include <vector>

namespace abdmcx
{

class McxEngine;
class McxMultiBankManager;

enum class McxCatalogItemType
{
    Model,
    PartPreset,
    MultiPreset,
    SoundBank
};

struct McxCatalogItem
{
    std::string id;
    std::string name;
    std::string sublibrary;
    std::string categoryName { "General" };
    int categoryId { 0 }; // 0..31
    std::string engineKind { "rompler_chromatic" };
    std::string filePath;
    std::string relativePath;
    std::string thumbnailUri;
    McxCatalogItemType itemType { McxCatalogItemType::PartPreset };
    bool isFavorite { false };
    bool isSelfContained { false };
    std::string bankId {};
    std::string bankSlotKind {}; // "", "tone", "drum_kit"
    int bankItemIndex { -1 };
};

/**
 * @brief Thread-safe file library scanner and catalog manager for ABDMCX0X.
 * Indexes models, lazy .abdbank archives via RomplerBankIndex (0 PCM bytes decoded),
 * part presets (.abdpart), and multi presets (.abdmulti).
 */
class McxLibraryService
{
public:
    McxLibraryService() = default;

    bool scanWorkingDir(const std::string& workingDir);
    [[nodiscard]] const std::vector<McxCatalogItem>& getItems() const noexcept { return items_; }
    [[nodiscard]] const std::vector<std::string>& getSublibraries() const noexcept { return sublibraries_; }
    [[nodiscard]] const McxCatalogItem* findItemById(const std::string& id) const noexcept;

    bool toggleFavorite(const std::string& id);
    [[nodiscard]] bool isFavorite(const std::string& id) const noexcept;

    bool loadCatalogItemOnDemand(const std::string& itemId,
                                 McxMultiBankManager& banks,
                                 McxEngine& engine,
                                 int partIdx) const;

    bool savePartPresetJson(const std::string& workingDir,
                            const std::string& sublibrary,
                            const std::string& presetName,
                            int categoryId,
                            const std::string& jsonContent);

    bool saveMultiPresetJson(const std::string& workingDir,
                             const std::string& sublibrary,
                             const std::string& presetName,
                             int categoryId,
                             const std::string& jsonContent);

    bool saveBankFile(const std::string& workingDir,
                      const std::string& engineKind,
                      const std::string& fileName,
                      const std::uint8_t* data,
                      std::size_t size);

    bool readCatalogBankBytes(const std::string& itemId,
                              std::vector<std::uint8_t>& outBytes) const;

    [[nodiscard]] static std::string engineBankSubfolder(const std::string& engineKind);
    [[nodiscard]] static std::string inferSysexEngineKind(const std::filesystem::path& filePath,
                                                          const std::vector<std::uint8_t>& headerBytes);

    [[nodiscard]] std::string serializeCatalogJson() const;

private:
    static std::string sanitizeId(const std::string& str);
    static std::string escapeJson(const std::string& str);

    void loadFavorites(const std::filesystem::path& favPath);
    void saveFavorites(const std::filesystem::path& favPath);
    void scanPresetsFolder(const std::filesystem::path& root, McxCatalogItemType type);
    void scanBanksFolder(const std::filesystem::path& root);
    void scanModelsFolder(const std::filesystem::path& root);

    std::filesystem::path currentWorkingDir_;
    std::vector<McxCatalogItem> items_;
    std::vector<std::string> sublibraries_;
    std::unordered_set<std::string> favorites_;
};

} // namespace abdmcx
