#include "stdafx.h"
#include "AssetLibrary.h"
#include "Renderer.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <sstream>

namespace
{
const std::array<const char*, 10> Slots = {
    "body", "head", "hair", "upper", "lower", "feet", "accessory", "skin", "hair_color", "cloth_color"};

struct ProjectedTriangle
{
    std::array<Point2, 3> points;
    Color color;
    float depth;
};

std::string ResolveClip(const GltfAsset& asset, const std::string& requested)
{
    if (requested.empty())
    {
        return {};
    }
    std::string result;
    const std::string suffix = "__" + requested;
    for (const auto& clip : asset.Clips())
    {
        if (clip.name == requested)
        {
            return requested;
        }
        if (clip.name.size() >= suffix.size() &&
            clip.name.compare(clip.name.size() - suffix.size(), suffix.size(), suffix) == 0)
        {
            if (!result.empty())
            {
                return {};
            }
            result = clip.name;
        }
    }
    return result;
}

float DisplayColor(float linear)
{
    linear = (std::max)(0.f, linear);
    // The existing batch shader decodes sRGB <= 1 and preserves HDR excess above 1.
    return linear > 1.f
               ? linear
               : (linear <= .0031308f ? 12.92f * linear : 1.055f * std::pow(linear, 1.f / 2.4f) - .055f);
}

Color LitColor(const AssetTriangle& triangle, const AssetMaterial& material)
{
    const auto& a = triangle.points[0];
    const auto& b = triangle.points[1];
    const auto& c = triangle.points[2];
    const AssetVector u{b.x - a.x, b.y - a.y, b.z - a.z};
    const AssetVector v{c.x - a.x, c.y - a.y, c.z - a.z};
    AssetVector n{u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x};
    const float length = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
    float light = 1;
    if (!material.unlit && length > 1.e-8f)
    {
        if (n.x + n.y - n.z < 0)
        {
            n = {-n.x, -n.y, -n.z};
        }
        light = .38f + .62f * (std::max)(0.f, (-.35f * n.x + .88f * n.y - .32f * n.z) / length);
    }
    return {DisplayColor(material.base[0] * light + material.emission[0]),
            DisplayColor(material.base[1] * light + material.emission[1]),
            DisplayColor(material.base[2] * light + material.emission[2]),
            1};
}
}

AssetLibrary& Renderer::Assets()
{
    if (!m_Assets)
    {
        m_Assets = std::make_unique<AssetLibrary>();
    }
    return *m_Assets;
}

bool AssetLibrary::Draw(Renderer& renderer,
                        const std::string& meshName,
                        Point2 origin,
                        float zoom,
                        const AssetDrawOptions& options)
{
    const auto asset = Find(meshName);
    if (!asset)
    {
        return false;
    }
    auto fitted = options;
    if (options.footprint[0] > 0 && options.footprint[1] > 0)
    {
        const auto size = asset->Size();
        const bool swap = std::abs(std::sin(options.yaw)) > .5f;
        if (size.x <= 1.e-5f || size.z <= 1.e-5f)
        {
            return false;
        }
        fitted.scale.x = options.footprint[swap ? 1 : 0] / size.x;
        fitted.scale.z = options.footprint[swap ? 0 : 1] / size.z;
    }
    return DrawParts(renderer,
                     {{asset, nullptr, nullptr, {}, ResolveClip(*asset, options.clip)}},
                     meshName,
                     origin,
                     zoom,
                     fitted);
}

std::shared_ptr<const GltfAsset> AssetLibrary::FindRole(const std::string& role, unsigned int variant)
{
    const auto found = m_Bindings.find(role);
    if (found == m_Bindings.end() || found->second.empty())
    {
        return {};
    }
    return Find(found->second[variant % found->second.size()]);
}

bool AssetLibrary::DrawRole(Renderer& renderer,
                            const std::string& role,
                            Point2 origin,
                            float zoom,
                            const AssetDrawOptions& options,
                            unsigned int variant)
{
    const auto found = m_Bindings.find(role);
    if (found == m_Bindings.end() || found->second.empty())
    {
        return false;
    }
    return Draw(renderer, found->second[variant % found->second.size()], origin, zoom, options);
}

bool AssetLibrary::DrawCharacter(Renderer& renderer,
                                 const AssetAppearance& appearance,
                                 Point2 origin,
                                 float zoom,
                                 const AssetDrawOptions& options)
{
    const auto found = m_Packs.find(appearance.pack);
    if (found == m_Packs.end())
    {
        return false;
    }
    auto& pack = found->second;
    const auto animation = pack.animationMesh.empty() ? nullptr : Find(pack.animationMesh);
    std::vector<Part> parts;
    std::string key = appearance.pack + "/character" + pack.signature;
    for (size_t i = 0; i < appearance.indices.size(); ++i)
    {
        key += "/" + std::to_string(appearance.indices[i]);
        if (i >= 7 || (i == 6 && appearance.indices[i] == 0))
        {
            continue;
        }
        const auto slot = pack.slots.find(Slots[i]);
        if (slot == pack.slots.end())
        {
            return false;
        }
        const auto mesh = slot->second.find(appearance.indices[i]);
        if (mesh == slot->second.end())
        {
            return false;
        }
        const auto asset = Find(appearance.pack + "/" + mesh->second);
        if (!asset)
        {
            return false;
        }
        std::shared_ptr<const GltfAsset> source;
        if (animation)
        {
            const std::string binding = asset->Signature() + "/" + animation->Signature();
            auto compatible = pack.compatibleAnimations.find(binding);
            if (compatible == pack.compatibleAnimations.end())
            {
                const bool valid = asset->CanAnimateFrom(*animation);
                compatible = pack.compatibleAnimations.emplace(binding, valid).first;
                PerformanceLog::Get().Event("asset_animation_binding",
                                            mesh->second + " compatible=" + std::to_string(valid));
            }
            if (compatible->second)
            {
                source = animation;
            }
        }
        const std::string requested =
            source && !options.clip.empty() ? pack.clipPrefix + options.clip : options.clip;
        const std::string clip = ResolveClip(source ? *source : *asset, requested);
        parts.push_back({asset, &pack, &appearance, source, clip});
    }
    return DrawParts(renderer, parts, key, origin, zoom, options);
}

bool AssetLibrary::DrawParts(Renderer& renderer,
                             const std::vector<Part>& parts,
                             const std::string& key,
                             Point2 origin,
                             float zoom,
                             const AssetDrawOptions& options)
{
    if (parts.empty() || !renderer.IsInitialized() || !std::isfinite(zoom) || zoom <= 0 ||
        !std::isfinite(options.yaw) || !std::isfinite(options.scale.x) || !std::isfinite(options.scale.y) ||
        !std::isfinite(options.scale.z) || options.scale.x <= 0 || options.scale.y <= 0 ||
        options.scale.z <= 0)
    {
        return false;
    }
    bool animated = false;
    size_t count = 0;
    std::ostringstream signature;
    signature << "asset/iso/v1/" << key << std::hexfloat << '/' << options.yaw << '/' << options.scale.x
              << '/' << options.scale.y << '/' << options.scale.z;
    for (const auto& part : parts)
    {
        count += part.asset->TriangleCount();
        signature << '/' << part.asset->Signature();
        const auto& clips = part.animation ? part.animation->Clips() : part.asset->Clips();
        for (const auto& clip : clips)
        {
            animated = animated || (!part.clip.empty() && clip.name == part.clip);
        }
    }
    if (count == 0 || count > 50000)
    {
        return false;
    }
    const auto start = std::chrono::steady_clock::now();
    const Color tint{options.tint[0], options.tint[1], options.tint[2], options.tint[3]};
    auto build = [&]()
    {
        std::vector<ProjectedTriangle> projected;
        projected.reserve(count);
        std::vector<AssetTriangle> triangles;
        const float cosine = std::cos(options.yaw), sine = std::sin(options.yaw);
        for (const auto& part : parts)
        {
            auto materials = part.asset->Materials();
            if (part.pack && part.appearance)
            {
                for (auto& material : materials)
                {
                    const auto remap = part.pack->remap.find(material.name);
                    if (remap == part.pack->remap.end())
                    {
                        continue;
                    }
                    const auto slot = std::find(Slots.begin(), Slots.end(), remap->second);
                    if (slot == Slots.end())
                    {
                        continue;
                    }
                    const int index = part.appearance->indices[slot - Slots.begin()];
                    const auto& palette = part.pack->palettes.at(remap->second);
                    if (index >= 0 && static_cast<size_t>(index) < palette.size())
                    {
                        material = part.pack->materials.at(palette[index]);
                    }
                }
            }
            part.asset->Pose(part.clip, options.seconds, options.loop, triangles, part.animation.get());
            for (auto& triangle : triangles)
            {
                ProjectedTriangle output = {};
                for (size_t v = 0; v < 3; ++v)
                {
                    auto& p = triangle.points[v];
                    const float x = p.x * options.scale.x, z = p.z * options.scale.z;
                    p = {x * cosine + z * sine, p.y * options.scale.y, -x * sine + z * cosine};
                    // GLB +Y is up; +Z forward becomes world -Y. One metre is one tile.
                    output.points[v] = {(p.x + p.z) * 32, (p.x - p.z) * 16 - p.y * 32};
                    output.depth += p.x + p.y - p.z;
                }
                output.color = LitColor(triangle, materials[triangle.material]);
                projected.push_back(output);
            }
        }
        // Sort all modular parts together, so hair/clothing/accessories occlude the body correctly.
        std::stable_sort(projected.begin(),
                         projected.end(),
                         [](const ProjectedTriangle& a, const ProjectedTriangle& b)
                         {
                             return a.depth < b.depth;
                         });
        for (const auto& triangle : projected)
        {
            auto points = triangle.points;
            Color color = triangle.color;
            if (animated)
            {
                for (auto& p : points)
                {
                    p = {origin.x + p.x * zoom, origin.y + p.y * zoom};
                }
                color = {color.r * tint.r, color.g * tint.g, color.b * tint.b, color.a * tint.a};
            }
            renderer.Triangle(points[0], points[1], points[2], color);
        }
    };
    if (animated)
    {
        // Animated poses use the existing transient instance stream; never write a cache file per frame.
        build();
    }
    else
    {
        renderer.DrawCachedMesh(signature.str(), origin, zoom, build, tint);
    }
    renderer.RecordAssetDraw(
        animated,
        count,
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
    return true;
}
