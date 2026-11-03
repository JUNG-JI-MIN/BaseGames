#include "stdafx.h"
#include "AssetLibrary.h"
#include "PerformanceLog.h"
#include "Dependencies/nlohmann/json.hpp"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <windows.h>

namespace
{
using Json = nlohmann::json;
const std::array<const char*, 10> Slots = {
    "body", "head", "hair", "upper", "lower", "feet", "accessory", "skin", "hair_color", "cloth_color"};

std::string Utf8(const std::wstring& value)
{
    if (value.empty())
    {
        return {};
    }
    const int count = WideCharToMultiByte(
        CP_UTF8, 0, value.data(), static_cast<int>(value.size()), nullptr, 0, nullptr, nullptr);
    std::string result(count, '\0');
    WideCharToMultiByte(
        CP_UTF8, 0, value.data(), static_cast<int>(value.size()), result.data(), count, nullptr, nullptr);
    return result;
}

Json ReadJson(const std::filesystem::path& file, std::string& signature, bool schemaRequired = true)
{
    std::ifstream stream(file, std::ios::binary | std::ios::ate);
    if (!stream || stream.tellg() > 8 * 1024 * 1024 || stream.tellg() < 0)
    {
        throw std::runtime_error("Missing/oversized metadata: " + file.u8string());
    }
    std::string bytes(static_cast<size_t>(stream.tellg()), '\0');
    stream.seekg(0);
    if (!stream.read(bytes.data(), static_cast<std::streamsize>(bytes.size())))
    {
        throw std::runtime_error("Cannot read metadata: " + file.u8string());
    }
    std::uint64_t hash = 14695981039346656037ull;
    for (unsigned char byte : bytes)
    {
        hash = (hash ^ byte) * 1099511628211ull;
    }
    signature += "/" + std::to_string(hash);
    auto json = Json::parse(bytes);
    if (json.value("schema_version", schemaRequired ? 0 : 1) != 1)
    {
        throw std::runtime_error("Unsupported metadata schema: " + file.u8string());
    }
    return json;
}

std::filesystem::path FindRoot()
{
    wchar_t overridePath[32768] = {};
    const DWORD length = GetEnvironmentVariableW(L"BASEGAMES_ASSET_ROOT", overridePath, 32768);
    if (length > 0 && length < 32768)
    {
        return std::filesystem::weakly_canonical(overridePath);
    }
    wchar_t executable[32768] = {};
    const DWORD count = GetModuleFileNameW(nullptr, executable, 32768);
    std::vector<std::filesystem::path> starts;
    if (count > 0 && count < 32768)
    {
        starts.push_back(std::filesystem::path(std::wstring(executable, count)).parent_path());
    }
    starts.push_back(std::filesystem::current_path());
    for (auto path : starts)
    {
        for (int depth = 0; depth < 7; ++depth)
        {
            if (std::filesystem::is_directory(path / "assets"))
            {
                return std::filesystem::weakly_canonical(path / "assets");
            }
            if (path == path.parent_path())
            {
                break;
            }
            path = path.parent_path();
        }
    }
    return {};
}

std::filesystem::path PackFile(const std::filesystem::path& root, const std::string& relative)
{
    const auto path = std::filesystem::u8path(relative);
    if (path.is_absolute() || path.has_root_name())
    {
        throw std::runtime_error("Catalog file paths must be relative");
    }
    const auto resolved = std::filesystem::weakly_canonical(root / path);
    const auto inside = resolved.lexically_relative(std::filesystem::weakly_canonical(root));
    if (inside.empty() || *inside.begin() == "..")
    {
        throw std::runtime_error("Catalog file escapes its pack");
    }
    return resolved;
}

void Log(const std::string& type, const std::string& message)
{
    std::cout << "[Assets] " << type << " | " << message << '\n';
    PerformanceLog::Get().Event("asset_" + type, message);
}
}

AssetLibrary::AssetLibrary()
{
    try
    {
        m_Root = FindRoot();
        if (m_Root.empty() || !std::filesystem::is_directory(m_Root))
        {
            Log("missing", "assets root not found; procedural fallback enabled");
            return;
        }
        std::vector<std::filesystem::path> catalogs;
        for (const auto& entry : std::filesystem::recursive_directory_iterator(m_Root))
        {
            if (entry.is_regular_file() && entry.path().filename() == "mesh_catalog.json" &&
                entry.path().parent_path().filename() == "metadata")
            {
                catalogs.push_back(entry.path());
            }
        }
        std::sort(catalogs.begin(), catalogs.end());
        for (const auto& catalog : catalogs)
        {
            try
            {
                LoadPack(catalog);
            }
            catch (const std::exception& error)
            {
                Log("pack_error", catalog.u8string() + " : " + error.what());
            }
        }
        if (std::filesystem::exists(m_Root / "runtime_bindings.json"))
        {
            std::string signature;
            const auto bindings = ReadJson(m_Root / "runtime_bindings.json", signature);
            m_Bindings = bindings.at("roles").get<decltype(m_Bindings)>();
            m_CharacterPack = bindings.value("character_pack", "");
            for (const auto& catalog : bindings.value("additional_catalogs", Json::array()))
            {
                try
                {
                    const auto file = PackFile(m_Root, catalog.at("file").get<std::string>());
                    const std::string id = catalog.at("pack_id").get<std::string>();
                    auto existing = m_Packs.find(id);
                    if (existing != m_Packs.end())
                    {
                        const std::string animationFile = catalog.value("animation_file", "");
                        if (!animationFile.empty())
                        {
                            existing->second.animationMesh = id + "/__animation_source";
                            existing->second.clipPrefix = catalog.value("clip_prefix", "");
                            m_Entries.emplace(existing->second.animationMesh,
                                              Entry{PackFile(file.parent_path().parent_path(), animationFile),
                                                    id,
                                                    {},
                                                    false});
                        }
                    }
                    else
                    {
                        LoadPack(
                            file, id, catalog.value("animation_file", ""), catalog.value("clip_prefix", ""));
                    }
                }
                catch (const std::exception& error)
                {
                    Log("pack_error", error.what());
                }
            }
            for (const auto& role : m_Bindings)
            {
                for (const auto& name : role.second)
                {
                    if (!m_Entries.count(name) && !m_Aliases.count(name))
                    {
                        Log("binding_missing", role.first + " -> " + name);
                    }
                }
            }
        }
        Log("catalog",
            "root=" + m_Root.u8string() + " packs=" + std::to_string(m_Packs.size()) +
                " meshes=" + std::to_string(m_Entries.size()) + " reload=next_launch");
    }
    catch (const std::exception& error)
    {
        Log("error", error.what());
    }
}

void AssetLibrary::LoadPack(const std::filesystem::path& catalog,
                            const std::string& packOverride,
                            const std::string& animationFile,
                            const std::string& clipPrefix)
{
    const auto directory = catalog.parent_path();
    const auto root = directory.parent_path();
    Pack pack;
    const bool adapted = !packOverride.empty();
    const auto meshes = ReadJson(catalog, pack.signature, !adapted);
    const std::string id = adapted ? packOverride : meshes.at("pack_id").get<std::string>();
    if (id.empty() || id.find_first_of("/\\") != std::string::npos || m_Packs.count(id) ||
        meshes.value("units", adapted ? "meters" : "") != "meters" ||
        meshes.value("glb_up", adapted ? "+Y" : "") != "+Y" ||
        meshes.value("glb_forward", adapted ? "+Z" : "") != "+Z")
    {
        throw std::runtime_error("Duplicate pack ID or incompatible units/axes");
    }
    std::map<std::string, Entry> entries;
    const bool speciesCatalog = !meshes.contains("meshes") && meshes.contains("species");
    const auto& catalogEntries = meshes.at(speciesCatalog ? "species" : "meshes");
    for (const auto& mesh : catalogEntries)
    {
        const std::string name = mesh.at("mesh_name").get<std::string>();
        const auto file = PackFile(root, mesh.at(speciesCatalog ? "glb" : "file").get<std::string>());
        if (name.empty() || name.find_first_of("/\\") != std::string::npos || file.extension() != ".glb" ||
            !entries.emplace(id + "/" + name, Entry{file, id, {}, false}).second)
        {
            throw std::runtime_error("Duplicate mesh ID or non-GLB catalog entry");
        }
    }
    if (!animationFile.empty())
    {
        pack.animationMesh = id + "/__animation_source";
        pack.clipPrefix = clipPrefix;
        entries.emplace(pack.animationMesh, Entry{PackFile(root, animationFile), id, {}, false});
    }
    const bool characterParts = std::any_of(entries.begin(),
                                            entries.end(),
                                            [](const auto& entry)
                                            {
                                                return entry.first.find("/NPC_Body_") != std::string::npos;
                                            });
    if (characterParts && std::filesystem::exists(directory / "npc_part_indices.json"))
    {
        const auto parts = ReadJson(directory / "npc_part_indices.json", pack.signature);
        for (auto slot = parts.at("part_slots").begin(); slot != parts.at("part_slots").end(); ++slot)
        {
            for (const auto& entry : slot.value())
            {
                const int index = entry.at("index").get<int>();
                // Accessory 0 is an explicit absence, never an empty GLB.
                if (slot.key() == "accessory" && index == 0)
                {
                    continue;
                }
                const std::string mesh = entry.at("mesh_name").get<std::string>();
                if (index < 0 || !entries.count(id + "/" + mesh) ||
                    !pack.slots[slot.key()].emplace(index, mesh).second)
                {
                    throw std::runtime_error("Invalid/duplicate slot-local mesh index");
                }
            }
        }
        pack.palettes = parts.at("material_palettes").get<decltype(pack.palettes)>();
        pack.remap = parts.at("material_remap").get<decltype(pack.remap)>();
        const auto library = ReadJson(directory / "material_library.json", pack.signature);
        if (library.value("color_space", "") != "linear sRGB")
        {
            throw std::runtime_error("Material library must use linear sRGB");
        }
        for (const auto& source : library.at("materials"))
        {
            AssetMaterial material;
            material.name = source.at("name").get<std::string>();
            material.base = source.at("base_color_rgba").get<std::array<float, 4>>();
            material.emission = source.at("emissive_rgb").get<std::array<float, 3>>();
            for (float& channel : material.emission)
            {
                channel *= source.value("emission_strength", 0.f);
            }
            material.metallic = source.value("metallic", 0.f);
            material.roughness = source.value("roughness", 1.f);
            pack.materials.emplace(material.name, material);
        }
        // Remaps are deliberately limited to the author's three tintable material slots.
        for (const auto& remap : pack.remap)
        {
            if ((remap.first != "MAT_Skin" && remap.first != "MAT_Hair" && remap.first != "MAT_Cloth") ||
                !pack.palettes.count(remap.second))
            {
                throw std::runtime_error("Unsupported material remap");
            }
        }
        for (const auto& palette : pack.palettes)
        {
            for (const auto& name : palette.second)
            {
                if (!pack.materials.count(name))
                {
                    throw std::runtime_error("Palette material missing from library");
                }
            }
        }
        if (std::filesystem::exists(directory / "npc_appearance_presets.json"))
        {
            const auto presets = ReadJson(directory / "npc_appearance_presets.json", pack.signature);
            for (const auto& preset : presets.at("presets"))
            {
                AssetAppearance appearance;
                appearance.pack = id;
                appearance.key = preset.at("appearance_key").get<std::string>();
                for (size_t i = 0; i < Slots.size(); ++i)
                {
                    const int index = preset.at("part_indices").at(Slots[i]).get<int>();
                    const bool none = i == 6 && index == 0;
                    const bool valid =
                        i < 7
                            ? pack.slots[Slots[i]].count(index) > 0
                            : (index >= 0 && static_cast<size_t>(index) < pack.palettes.at(Slots[i]).size());
                    if (!none && !valid)
                    {
                        throw std::runtime_error("Preset part/palette index out of range");
                    }
                    appearance.indices[i] = index;
                }
                const auto key = std::make_pair(preset.at("town_index").get<int>(),
                                                preset.at("npc_name").get<std::string>());
                if (!pack.presets.emplace(key, std::move(appearance)).second)
                {
                    throw std::runtime_error("Duplicate NPC appearance binding");
                }
            }
        }
    }
    // Commit a complete pack atomically after validating its metadata.
    m_Packs.emplace(id, std::move(pack));
    Log("pack",
        "id=" + id + " entries=" + std::to_string(entries.size()) + " animation_source=" + animationFile);
    for (auto& entry : entries)
    {
        const std::string alias = entry.first.substr(id.size() + 1);
        if (!m_Aliases.emplace(alias, entry.first).second)
        {
            Log("alias_shadowed", alias + " (use pack_id/mesh_name to disambiguate)");
        }
        m_Entries.emplace(entry.first, std::move(entry.second));
    }
}

std::shared_ptr<const GltfAsset> AssetLibrary::Find(const std::string& meshName)
{
    const auto alias = m_Aliases.find(meshName);
    const auto found = m_Entries.find(alias == m_Aliases.end() ? meshName : alias->second);
    if (found == m_Entries.end())
    {
        return {};
    }
    auto& entry = found->second;
    if (!entry.attempted)
    {
        entry.attempted = true;
        const auto cached = m_Files.find(entry.file);
        if (cached != m_Files.end())
        {
            entry.asset = cached->second;
            return entry.asset;
        }
        try
        {
            const auto start = std::chrono::steady_clock::now();
            entry.asset = GltfAsset::Load(entry.file);
            Log("loaded",
                found->first + " triangles=" + std::to_string(entry.asset->TriangleCount()) +
                    " skinned=" + std::to_string(entry.asset->Skinned()) +
                    " clips=" + std::to_string(entry.asset->Clips().size()) +
                    " hash=" + entry.asset->Signature() + " decode_ms=" +
                    std::to_string(
                        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start)
                            .count()));
        }
        catch (const std::exception& error)
        {
            Log("load_error", entry.file.u8string() + " : " + error.what() + " fallback=procedural");
        }
        m_Files.emplace(entry.file, entry.asset);
    }
    return entry.asset;
}

AssetAppearance
AssetLibrary::Appearance(const std::wstring& name, int originalTown, int profession, unsigned int seed) const
{
    AssetAppearance appearance;
    const std::string utf8Name = Utf8(name);
    std::vector<const std::pair<const std::string, Pack>*> packs;
    for (const auto& item : m_Packs)
    {
        packs.push_back(&item);
    }
    std::stable_sort(packs.begin(),
                     packs.end(),
                     [&](const auto* a, const auto* b)
                     {
                         return a->first == m_CharacterPack && b->first != m_CharacterPack;
                     });
    for (const auto* itemPointer : packs)
    {
        const auto& item = *itemPointer;
        const auto preset = item.second.presets.find({originalTown, utf8Name});
        if (preset != item.second.presets.end())
        {
            return preset->second;
        }
    }
    for (const auto* itemPointer : packs)
    {
        const auto& item = *itemPointer;
        const auto& pack = item.second;
        if (pack.slots.size() < 7 || pack.palettes.size() < 3)
        {
            continue;
        }
        appearance.pack = item.first;
        appearance.key = "generated/" + std::to_string(seed);
        for (size_t i = 0; i < Slots.size(); ++i)
        {
            seed = seed * 1664525u + 1013904223u;
            if (i < 7)
            {
                const auto slot = pack.slots.find(Slots[i]);
                if (slot == pack.slots.end() || slot->second.empty())
                {
                    appearance.pack.clear();
                    return appearance;
                }
                auto choice = slot->second.begin();
                std::advance(choice, seed % slot->second.size());
                appearance.indices[i] = choice->first;
            }
            else
            {
                const auto palette = pack.palettes.find(Slots[i]);
                if (palette == pack.palettes.end() || palette->second.empty())
                {
                    appearance.pack.clear();
                    return appearance;
                }
                appearance.indices[i] = static_cast<int>(seed % palette->second.size());
            }
        }
        const int upper[] = {1, 0, 2, 0, 3, 0};
        const int accessory[] = {5, 1, 2, 6, 3, 1};
        const int job = (std::clamp)(profession, 0, 5);
        const int desired[] = {upper[job], job == 2 ? 1 : 0, job == 2 ? 1 : 0, accessory[job]};
        for (size_t i = 3; i < 7; ++i)
        {
            if (pack.slots.at(Slots[i]).count(desired[i - 3]))
            {
                appearance.indices[i] = desired[i - 3];
            }
        }
        break;
    }
    return appearance;
}

const std::filesystem::path& AssetLibrary::Root() const
{
    return m_Root;
}
