#pragma once

#include <vector>
#include <map>
#include <string>
#include <functional>
#include <cstdint>
#include <filesystem>
#include <deque>
#include <memory>
#include <array>
#include "PerformanceLog.h"
#include "Dependencies/GLEW/include/GL/glew.h"

struct Point2
{
    float x, y;
};

struct Color
{
    float r, g, b, a;
};

class AssetLibrary;

// Pixel-space triangle batch. Coordinates use a top-left origin.
class Renderer
{
public:
    Renderer(int width, int height);
    ~Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    bool IsInitialized() const
    {
        return m_Program != 0 && m_VBO != 0 && m_VAO != 0 && m_AtlasReady;
    }

    void Resize(int width, int height);
    void BeginFrame();
    void BeginOverlay();
    void EndFrame();
    void SetEnvironment(double seconds, double cameraX, double cameraY, float zoom);
    void AddWorldLight(Point2 center, float radius, float strength = 1.f);

    float WorldHour() const
    {
        return m_WorldHour;
    }

    // Actual draw submissions since BeginFrame, including postprocessing and UI.
    std::uint64_t FrameDrawCalls() const
    {
        return m_FrameDrawCalls;
    }

    const RenderFrameStats& FrameStats() const
    {
        return m_Stats;
    }

    void RecordSceneTimings(double syncMs, double traversalMs)
    {
        m_Stats.sceneSyncMs = syncMs;
        m_Stats.sceneTraversalMs = traversalMs;
    }

    void TogglePostProcessing()
    {
        m_PostEnabled = !m_PostEnabled;
    }

    void AdjustExposure(float delta);

    bool PostProcessingActive() const
    {
        return m_PostEnabled && m_PostReady;
    }

    float Exposure() const
    {
        return m_Exposure;
    }

    void Triangle(Point2 a, Point2 b, Point2 c, Color color);
    AssetLibrary& Assets();

    void RecordAssetDraw(bool animated, size_t triangles, double cpuMs)
    {
        ++m_Stats.assetSubmissions;
        m_Stats.animatedAssetSubmissions += animated ? 1 : 0;
        m_Stats.assetTriangles += triangles;
        m_Stats.assetDrawMs += cpuMs;
    }

    void Quad(Point2 a, Point2 b, Point2 c, Point2 d, Color color);
    void Rect(float x, float y, float width, float height, Color color);
    void Ellipse(Point2 center, float rx, float ry, Color color);
    // Builder emits local-space geometry only on a cache miss. Keys include visual variants.
    void DrawCachedMesh(const std::string& key,
                        Point2 origin,
                        float scale,
                        const std::function<void()>& builder,
                        Color tint = {1, 1, 1, 1},
                        bool receiveEnvironment = true);
    float Text(
        float x, float y, const std::wstring& text, Color color, float size = 18.f, float maxWidth = 10000.f);
    void DrawSolidRect(float x, float y, float z, float size, float r, float g, float b, float a);

    int Width() const
    {
        return m_Width;
    }

    int Height() const
    {
        return m_Height;
    }

private:
    std::unique_ptr<AssetLibrary> m_Assets;

    struct Vertex
    {
        float x, y, r, g, b, a;
    };

    void Add(Point2 p, Color c);
    void SubmitDrawArrays(GLenum mode, GLint first, GLsizei count);
    void InitializeBatch();
    void InitializeDiskCache();
    void CountDraw();
    std::uint64_t m_FrameDrawCalls = 0;
    RenderFrameStats m_Stats;
    GLuint m_Program = 0, m_VBO = 0, m_VAO = 0;
    GLint m_Viewport = -1;
    GLint m_WorldPass = -1, m_WorldLightUniform = -1, m_FogColorUniform = -1;
    GLint m_FogDensityUniform = -1, m_FogTransformUniform = -1;
    GLint m_LightCountUniform = -1, m_LightsUniform = -1;
    Color m_WorldLight{1, 1, 1, 1}, m_FogColor{.46f, .46f, .38f, 1};
    float m_WorldHour = 8.f, m_FogDensity = 0;
    std::array<float, 4> m_FogTransform{0, 0, 1, 0};
    std::vector<std::array<float, 4>> m_WorldLights;
    int m_Width = 1, m_Height = 1;

    // One GPU instance per triangle. Different meshes retain exact painter order in one batch.
    struct TriangleInstance
    {
        float xx, xy, yx, yy, x, y;
        Color tint;
        GLint firstVertex;
        float receiveEnvironment;
    };

    std::vector<TriangleInstance> m_Instances;
    GLuint m_AtlasBuffer = 0, m_AtlasTexture = 0;
    bool m_AtlasReady = false;
    GLint m_AtlasCapacity = 0;

    struct AtlasRange
    {
        GLint first;
        GLsizei count;
    };

    std::vector<AtlasRange> m_FreeRanges;

    struct CachedMesh
    {
        GLint first = 0;
        GLsizei count = 0;
        size_t bytes = 0;
        std::uint64_t lastUsed = 0;
    };

    GLint AllocateMesh(GLsizei count);
    void FreeMesh(const CachedMesh& mesh);
    CachedMesh& GetMesh(const std::string& key, const std::function<void()>& builder);
    void QueueMesh(const CachedMesh& mesh,
                   Point2 origin,
                   Point2 axisX,
                   Point2 axisY,
                   Color tint,
                   bool receiveEnvironment = true);
    bool LoadMesh(const std::string& key, std::vector<Vertex>& geometry);
    void SaveMesh(const std::string& key, const std::vector<Vertex>& geometry);
    std::filesystem::path MeshPath(const std::string& key) const;
    bool MakeDiskRoom(std::uintmax_t bytes);
    std::filesystem::path m_CacheDirectory;

    struct DiskEntry
    {
        std::filesystem::path path;
        std::uintmax_t bytes;
    };

    std::deque<DiskEntry> m_DiskEntries;
    std::uintmax_t m_DiskBytes = 0;
    bool m_DiskEnabled = false;
    std::map<std::string, CachedMesh> m_MeshCache;
    std::vector<Vertex>* m_Capture = nullptr;
    size_t m_MeshBytes = 0;
    std::uint64_t m_Frame = 0;

    struct GlyphRun
    {
        float x, y, width, alpha;
    };

    struct Glyph
    {
        float advance;
        std::vector<GlyphRun> runs;
    };

    std::map<wchar_t, Glyph> m_Glyphs;
    const Glyph& GetGlyph(wchar_t character);
    void Flush(const char* reason = "pass_boundary");
    void CreatePostTargets();
    void DeletePostTargets();
    void Composite();
    GLuint m_BloomProgram = 0, m_CompositeProgram = 0;
    GLuint m_SceneFBO = 0, m_SceneTexture = 0;
    GLuint m_BloomFBO[2] = {}, m_BloomTexture[2] = {};
    GLint m_Linearize = -1;
    int m_BloomWidth = 1, m_BloomHeight = 1;
    bool m_PostEnabled = true, m_PostReady = false, m_Overlay = false;
    bool m_InPost = false;
    float m_Exposure = 1.1f;
};
