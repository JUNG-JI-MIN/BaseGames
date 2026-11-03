#include "stdafx.h"
#include "PerformanceLog.h"
#include <chrono>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <windows.h>

namespace
{
double Seconds()
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
}

std::filesystem::path PerformanceLog::ExecutableDirectory()
{
    wchar_t filename[32768] = {};
    const DWORD length = GetModuleFileNameW(nullptr, filename, 32768);
    if (!length || length >= 32768)
    {
        return {};
    }
    return std::filesystem::path(std::wstring(filename, length)).parent_path();
}

PerformanceLog& PerformanceLog::Get()
{
    static PerformanceLog log;
    return log;
}

PerformanceLog::PerformanceLog()
{
    m_Start = Seconds();
    SYSTEMTIME time;
    GetLocalTime(&time);
    std::ostringstream session;
    session << std::setfill('0') << time.wYear << std::setw(2) << time.wMonth << std::setw(2) << time.wDay
            << '-' << std::setw(2) << time.wHour << std::setw(2) << time.wMinute << std::setw(2)
            << time.wSecond << '-' << GetCurrentProcessId() << '-' << GetTickCount64();
    const auto root = ExecutableDirectory();
    if (root.empty())
    {
        return;
    }
    m_Directory = root / "Diagnostics" / session.str();
    std::error_code error;
    std::filesystem::create_directories(m_Directory, error);
    if (!error)
    {
        m_Events.open(m_Directory / "events-0.log");
        OpenFrames();
        m_Enabled = m_Events.good() && m_Frames.good();
    }
    if (!m_Enabled)
    {
        std::cerr << "[Performance] File logging unavailable; console logging remains active.\n";
        return;
    }
    std::wcout << L"[Performance] Session logs: " << m_Directory.wstring() << L'\n';
    Event("session", "schema=4 renderer=ordered_triangle_atlas_v1 cpu_and_interval_ms_are_not_gpu_time");
#ifdef _DEBUG
    Event("build", "configuration=Debug");
#else
    Event("build", "configuration=Release");
#endif
}

void PerformanceLog::OpenFrames()
{
    m_Frames.close();
    m_Frames.clear();
    m_Frames.open(m_Directory / ("frames-" + std::to_string(m_FramePart % 4) + ".csv"));
    m_Frames
        << "seconds,frame,interval_ms,cpu_render_ms,cpu_update_ms,swap_ms,pacing_wait_ms,width,height,hdr,"
           "world_draws,ui_"
           "draws,post_draws,"
           "triangle_instances,mesh_submissions,primitive_submissions,cache_hits,cache_misses,mesh_builds,"
           "built_vertices,disk_loads,disk_saves,disk_rejects,evictions,atlas_upload_bytes,instance_upload_"
           "bytes,"
           "capacity_flushes,limit_flushes,resident_meshes,resident_bytes,build_ms,cache_io_ms,submit_ms,"
           "scene_sync_ms,scene_traversal_ms,asset_submissions,animated_asset_submissions,asset_triangles,"
           "asset_draw_ms\n";
}

void PerformanceLog::Event(const std::string& category, const std::string& message)
{
    if (!m_Enabled)
    {
        return;
    }
    if (m_Events.tellp() >= std::streampos(4 * 1024 * 1024))
    {
        m_Events.close();
        m_Events.clear();
        ++m_EventPart;
        m_Events.open(m_Directory / ("events-" + std::to_string(m_EventPart % 2) + ".log"));
    }
    m_Events << std::fixed << std::setprecision(6) << Seconds() - m_Start << " [" << category << "] "
             << message << '\n';
}

void PerformanceLog::Frame(const RenderFrameStats& s,
                           double intervalMs,
                           double cpuMs,
                           double updateMs,
                           double swapMs,
                           double pacingWaitMs,
                           int width,
                           int height,
                           bool hdr)
{
    if (!m_Enabled)
    {
        return;
    }
    if (m_Frames.tellp() >= std::streampos(16 * 1024 * 1024))
    {
        ++m_FramePart;
        OpenFrames();
        Event("log_rotation", "frame_part=" + std::to_string(m_FramePart));
    }
    m_Frames << std::fixed << std::setprecision(4) << Seconds() - m_Start << ',' << s.frame << ','
             << intervalMs << ',' << cpuMs << ',' << updateMs << ',' << swapMs << ',' << pacingWaitMs << ','
             << width << ',' << height << ',' << hdr << ',' << s.worldDraws << ',' << s.uiDraws << ','
             << s.postDraws << ',' << s.instances << ',' << s.meshSubmissions << ',' << s.primitiveSubmissions
             << ',' << s.cacheHits << ',' << s.cacheMisses << ',' << s.meshBuilds << ',' << s.builtVertices
             << ',' << s.diskLoads << ',' << s.diskSaves << ',' << s.diskRejects << ',' << s.evictions << ','
             << s.atlasUploadBytes << ',' << s.instanceUploadBytes << ',' << s.capacityFlushes << ','
             << s.limitFlushes << ',' << s.residentMeshes << ',' << s.residentBytes << ',' << s.buildMs << ','
             << s.cacheIoMs << ',' << s.submitMs << ',' << s.sceneSyncMs << ',' << s.sceneTraversalMs << ','
             << s.assetSubmissions << ',' << s.animatedAssetSubmissions << ',' << s.assetTriangles << ','
             << s.assetDrawMs << '\n';
    if (++m_FrameRows % 120 == 0)
    {
        Flush();
    }
    if (!m_Frames || !m_Events)
    {
        std::cerr << "[Performance] File logging stopped after an I/O failure.\n";
        m_Enabled = false;
    }
}

void PerformanceLog::Flush()
{
    m_Frames.flush();
    m_Events.flush();
}
