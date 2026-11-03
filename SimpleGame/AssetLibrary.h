#pragma once

#include "GltfAsset.h"
#include <array>
#include <map>
#include <string>
#include <vector>

class Renderer;
struct Point2;

struct AssetAppearance
{
    // body, head, hair, upper, lower, feet, accessory, skin, hair_color, cloth_color.
    std::array<int, 10> indices = {};
    std::string pack, key;
};

struct AssetDrawOptions
{
    AssetVector scale = {1, 1, 1};
    // Optional world-space ground width/depth. Fit is available for quarter-turn yaw values.
    std::array<float, 2> footprint = {};
    float yaw = 0;
    std::array<float, 4> tint = {1, 1, 1, 1};
    std::string clip;
    double seconds = 0;
    bool loop = true;
};

// Catalogs and decoded GLBs are loaded once. Changes on disk are picked up on the next launch.
class AssetLibrary
{
public:
    AssetLibrary();
    std::shared_ptr<const GltfAsset> Find(const std::string& meshName);
    std::shared_ptr<const GltfAsset> FindRole(const std::string& role, unsigned int variant = 0);
    AssetAppearance
    Appearance(const std::wstring& name, int originalTown, int profession, unsigned int seed) const;
    bool Draw(Renderer& renderer,
              const std::string& meshName,
              Point2 origin,
              float zoom,
              const AssetDrawOptions& options = {});
    bool DrawCharacter(Renderer& renderer,
                       const AssetAppearance& appearance,
                       Point2 origin,
                       float zoom,
                       const AssetDrawOptions& options = {});
    bool DrawRole(Renderer& renderer,
                  const std::string& role,
                  Point2 origin,
                  float zoom,
                  const AssetDrawOptions& options = {},
                  unsigned int variant = 0);
    const std::filesystem::path& Root() const;

private:
    struct Entry
    {
        std::filesystem::path file;
        std::string pack;
        std::shared_ptr<const GltfAsset> asset;
        bool attempted = false;
    };

    struct Pack
    {
        std::string signature;
        std::map<std::string, std::map<int, std::string>> slots;
        std::map<std::string, std::vector<std::string>> palettes;
        std::map<std::string, std::string> remap;
        std::map<std::string, AssetMaterial> materials;
        std::map<std::pair<int, std::string>, AssetAppearance> presets;
        std::string animationMesh, clipPrefix;
        std::map<std::string, bool> compatibleAnimations;
    };

    struct Part
    {
        std::shared_ptr<const GltfAsset> asset;
        const Pack* pack = nullptr;
        const AssetAppearance* appearance = nullptr;
        std::shared_ptr<const GltfAsset> animation;
        std::string clip;
    };

    bool DrawParts(Renderer& renderer,
                   const std::vector<Part>& parts,
                   const std::string& key,
                   Point2 origin,
                   float zoom,
                   const AssetDrawOptions& options);
    void LoadPack(const std::filesystem::path& catalog,
                  const std::string& packOverride = {},
                  const std::string& animationFile = {},
                  const std::string& clipPrefix = {});
    std::filesystem::path m_Root;
    std::map<std::string, Entry> m_Entries;
    std::map<std::filesystem::path, std::shared_ptr<const GltfAsset>> m_Files;
    std::map<std::string, std::string> m_Aliases;
    std::map<std::string, Pack> m_Packs;
    std::map<std::string, std::vector<std::string>> m_Bindings;
    std::string m_CharacterPack;
};
