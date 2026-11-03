#pragma once

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>

struct RenderFrameStats
{
    std::uint64_t frame = 0;
    std::uint64_t worldDraws = 0, uiDraws = 0, postDraws = 0;
    std::uint64_t instances = 0, meshSubmissions = 0, primitiveSubmissions = 0;
    std::uint64_t cacheHits = 0, cacheMisses = 0, meshBuilds = 0, builtVertices = 0;
    std::uint64_t diskLoads = 0, diskSaves = 0, diskRejects = 0, evictions = 0;
    std::uint64_t atlasUploadBytes = 0, instanceUploadBytes = 0;
    std::uint64_t capacityFlushes = 0, limitFlushes = 0;
    std::uint64_t residentMeshes = 0, residentBytes = 0;
    double buildMs = 0, cacheIoMs = 0, submitMs = 0;
    double sceneSyncMs = 0, sceneTraversalMs = 0;
    std::uint64_t assetSubmissions = 0, animatedAssetSubmissions = 0, assetTriangles = 0;
    double assetDrawMs = 0;
};

// Runtime data is stored beside the executable, separately for each launch.
class PerformanceLog
{
public:
    static PerformanceLog& Get();
    static std::filesystem::path ExecutableDirectory();
    void Event(const std::string& category, const std::string& message);
    void Frame(const RenderFrameStats& stats,
               double intervalMs,
               double cpuMs,
               double updateMs,
               double swapMs,
               double pacingWaitMs,
               int width,
               int height,
               bool hdr);
    void Flush();

private:
    PerformanceLog();
    void OpenFrames();
    std::filesystem::path m_Directory;
    std::ofstream m_Frames, m_Events;
    unsigned int m_FramePart = 0, m_EventPart = 0;
    std::uint64_t m_FrameRows = 0;
    bool m_Enabled = false;
    double m_Start = 0;
};
