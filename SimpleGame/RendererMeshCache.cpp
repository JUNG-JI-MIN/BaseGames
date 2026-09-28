#include "stdafx.h"
#include "Renderer.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <windows.h>

namespace
{
// Change both the version and directory whenever procedural geometry or font rules change.
constexpr std::uint32_t CacheVersion = 2;
constexpr std::uint32_t Magic = 0x42474d43;
constexpr std::uintmax_t DiskBudget = 256 * 1024 * 1024;
constexpr size_t FileLimit = 4096;
constexpr size_t MeshByteLimit = 8 * 1024 * 1024;

std::uint64_t HashBytes(const void* data, size_t count, std::uint64_t hash = 14695981039346656037ull)
{
    const auto* bytes = static_cast<const unsigned char*>(data);
    for (size_t i = 0; i < count; ++i)
    {
        hash = (hash ^ bytes[i]) * 1099511628211ull;
    }
    return hash;
}

struct IoTimer
{
    double& total;
    std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();

    ~IoTimer()
    {
        total += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    }
};
}

std::filesystem::path Renderer::MeshPath(const std::string& key) const
{
    std::ostringstream name;
    name << std::hex << std::setfill('0') << std::setw(16) << HashBytes(key.data(), key.size()) << ".bgmesh";
    return m_CacheDirectory / name.str();
}

void Renderer::InitializeDiskCache()
{
    const auto root = PerformanceLog::ExecutableDirectory();
    if (root.empty())
    {
        return;
    }
    m_CacheDirectory = root / "Cache" / "Meshes" / ("v" + std::to_string(CacheVersion));
    std::error_code error;
    std::filesystem::create_directories(m_CacheDirectory, error);
    if (error)
    {
        PerformanceLog::Get().Event("cache_disabled", error.message());
        return;
    }
    std::vector<std::pair<std::filesystem::file_time_type, DiskEntry>> entries;
    std::filesystem::directory_iterator it(m_CacheDirectory, error), end;
    while (!error && it != end)
    {
        const auto& entry = *it;
        if (entry.path().extension() == ".bgmesh" && entry.is_regular_file(error) && !entry.is_symlink(error))
        {
            const auto bytes = entry.file_size(error);
            const auto time = entry.last_write_time(error);
            if (!error)
            {
                entries.push_back({time, {entry.path(), bytes}});
                m_DiskBytes += bytes;
            }
        }
        it.increment(error);
    }
    if (error)
    {
        PerformanceLog::Get().Event("cache_disabled", error.message());
        return;
    }
    std::sort(entries.begin(),
              entries.end(),
              [](const auto& a, const auto& b)
              {
                  return a.first < b.first;
              });
    for (const auto& entry : entries)
    {
        m_DiskEntries.push_back(entry.second);
    }
    m_DiskEnabled = true;
    MakeDiskRoom(0);
    PerformanceLog::Get().Event("disk_cache",
                                "version=" + std::to_string(CacheVersion) +
                                    " budget_bytes=" + std::to_string(DiskBudget) +
                                    " files=" + std::to_string(m_DiskEntries.size()));
}

bool Renderer::MakeDiskRoom(std::uintmax_t bytes)
{
    while (m_DiskBytes + bytes > DiskBudget || m_DiskEntries.size() >= FileLimit)
    {
        if (m_DiskEntries.empty())
        {
            return false;
        }
        const auto entry = m_DiskEntries.front();
        std::error_code error;
        std::filesystem::remove(entry.path, error);
        if (error)
        {
            PerformanceLog::Get().Event("cache_disabled", "prune_failed=" + error.message());
            m_DiskEnabled = false;
            return false;
        }
        m_DiskEntries.pop_front();
        m_DiskBytes -= entry.bytes;
        PerformanceLog::Get().Event(
            "disk_evict", "file=" + entry.path.filename().string() + " bytes=" + std::to_string(entry.bytes));
    }
    return true;
}

bool Renderer::LoadMesh(const std::string& key, std::vector<Vertex>& geometry)
{
    if (!m_DiskEnabled)
    {
        return false;
    }
    IoTimer timer{m_Stats.cacheIoMs};
    std::ifstream input(MeshPath(key), std::ios::binary | std::ios::ate);
    if (!input)
    {
        return false;
    }
    const auto length = input.tellg();
    input.seekg(0);
    std::array<std::uint32_t, 5> header{};
    std::uint64_t checksum = 0;
    input.read(reinterpret_cast<char*>(header.data()), sizeof(header));
    input.read(reinterpret_cast<char*>(&checksum), sizeof(checksum));
    auto reject = [&]()
    {
        geometry.clear();
        ++m_Stats.diskRejects;
        PerformanceLog::Get().Event("mesh_reject", "frame=" + std::to_string(m_Frame) + " key=" + key);
        return false;
    };
    const size_t vertexBytes = static_cast<size_t>(header[3]) * sizeof(Vertex);
    if (!input || header[0] != Magic || header[1] != CacheVersion || header[2] != key.size() ||
        header[2] > 4096 || header[4] != sizeof(Vertex) || header[3] % 3 != 0 ||
        header[3] > static_cast<std::uint32_t>(m_AtlasCapacity) || vertexBytes > MeshByteLimit ||
        length != static_cast<std::streamoff>(sizeof(header) + sizeof(checksum) + key.size() + vertexBytes))
    {
        return reject();
    }
    std::string storedKey(header[2], '\0');
    input.read(storedKey.data(), storedKey.size());
    if (!input || storedKey != key)
    {
        return reject();
    }
    geometry.resize(header[3]);
    if (vertexBytes)
    {
        input.read(reinterpret_cast<char*>(geometry.data()), vertexBytes);
    }
    if (!input || HashBytes(geometry.data(), vertexBytes, HashBytes(key.data(), key.size())) != checksum)
    {
        return reject();
    }
    for (const Vertex& vertex : geometry)
    {
        if (!std::isfinite(vertex.x) || !std::isfinite(vertex.y) || !std::isfinite(vertex.r) ||
            !std::isfinite(vertex.g) || !std::isfinite(vertex.b) || !std::isfinite(vertex.a))
        {
            return reject();
        }
    }
    ++m_Stats.diskLoads;
    PerformanceLog::Get().Event("mesh_load",
                                "frame=" + std::to_string(m_Frame) + " key=" + key +
                                    " vertices=" + std::to_string(geometry.size()));
    return true;
}

void Renderer::SaveMesh(const std::string& key, const std::vector<Vertex>& geometry)
{
    static_assert(sizeof(Vertex) == 6 * sizeof(float), "Disk vertex layout must be packed floats.");
    if (!m_DiskEnabled || key.size() > 4096 || geometry.size() * sizeof(Vertex) > MeshByteLimit ||
        geometry.size() % 3 != 0)
    {
        return;
    }
    IoTimer timer{m_Stats.cacheIoMs};
    const auto path = MeshPath(key);
    // Drop stale accounting before replacing a rejected file.
    for (auto entry = m_DiskEntries.begin(); entry != m_DiskEntries.end(); ++entry)
    {
        if (entry->path == path)
        {
            m_DiskBytes -= entry->bytes;
            m_DiskEntries.erase(entry);
            break;
        }
    }
    const std::array<std::uint32_t, 5> header = {Magic,
                                                 CacheVersion,
                                                 static_cast<std::uint32_t>(key.size()),
                                                 static_cast<std::uint32_t>(geometry.size()),
                                                 static_cast<std::uint32_t>(sizeof(Vertex))};
    const size_t vertexBytes = geometry.size() * sizeof(Vertex);
    const auto checksum = HashBytes(geometry.data(), vertexBytes, HashBytes(key.data(), key.size()));
    const auto fileBytes = sizeof(header) + sizeof(checksum) + key.size() + vertexBytes;
    if (!MakeDiskRoom(fileBytes))
    {
        return;
    }
    auto temporary = path;
    temporary += L".tmp-" + std::to_wstring(GetCurrentProcessId());
    std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
    output.write(reinterpret_cast<const char*>(header.data()), sizeof(header));
    output.write(reinterpret_cast<const char*>(&checksum), sizeof(checksum));
    output.write(key.data(), key.size());
    if (vertexBytes)
    {
        output.write(reinterpret_cast<const char*>(geometry.data()), vertexBytes);
    }
    output.close();
    if (!output || !MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING))
    {
        std::error_code ignored;
        std::filesystem::remove(temporary, ignored);
        m_DiskEnabled = false;
        PerformanceLog::Get().Event("cache_disabled", "atomic_save_failed key=" + key);
        return;
    }
    m_DiskEntries.push_back({path, fileBytes});
    m_DiskBytes += fileBytes;
    ++m_Stats.diskSaves;
    PerformanceLog::Get().Event("mesh_save",
                                "frame=" + std::to_string(m_Frame) + " key=" + key +
                                    " bytes=" + std::to_string(fileBytes));
}
