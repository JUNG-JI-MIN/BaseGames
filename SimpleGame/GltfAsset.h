#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

struct AssetVector
{
    float x = 0, y = 0, z = 0;
};

struct AssetMaterial
{
    std::string name;
    std::array<float, 4> base = {1, 1, 1, 1};
    std::array<float, 3> emission = {};
    float metallic = 0, roughness = 1;
    bool unlit = false;
};

struct AssetTriangle
{
    std::array<AssetVector, 3> points;
    size_t material = 0;
};

struct AssetClip
{
    std::string name;
    float duration = 0;
};

// Immutable, shared CPU geometry. GLB Y-up coordinates remain unchanged until projection.
class GltfAsset
{
public:
    static std::shared_ptr<const GltfAsset> Load(const std::filesystem::path& file);
    ~GltfAsset();
    const std::vector<AssetMaterial>& Materials() const;
    const std::vector<AssetClip>& Clips() const;
    const std::string& Signature() const;
    bool Skinned() const;
    size_t TriangleCount() const;
    AssetVector Size() const;
    bool CanAnimateFrom(const GltfAsset& source) const;

    // Empty/unknown clip means bind pose. Evaluates TRS channels and up to 8 skin influences.
    void Pose(const std::string& clip,
              double seconds,
              bool loop,
              std::vector<AssetTriangle>& triangles,
              const GltfAsset* animationSource = nullptr) const;

private:
    GltfAsset();
    struct Data;
    std::unique_ptr<Data> m_Data;
};
