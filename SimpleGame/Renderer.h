#pragma once

#include <vector>
#include <map>
#include <string>
#include <functional>
#include <cstdint>
#include "Dependencies/glew.h"

struct Point2
{
    float x, y;
};

struct Color
{
    float r, g, b, a;
};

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
        return m_Program != 0 && m_VBO != 0 && m_VAO != 0;
    }

    void Resize(int width, int height);
    void BeginFrame();
    void BeginOverlay();
    void EndFrame();

    // Actual draw submissions since BeginFrame, including postprocessing and UI.
    std::uint64_t FrameDrawCalls() const
    {
        return m_FrameDrawCalls;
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
    void Quad(Point2 a, Point2 b, Point2 c, Point2 d, Color color);
    void Rect(float x, float y, float width, float height, Color color);
    void Ellipse(Point2 center, float rx, float ry, Color color);
    // Builder emits local-space geometry only on a cache miss. Keys include visual variants.
    void
    DrawCachedMesh(const std::string& key, Point2 origin, float scale, const std::function<void()>& builder);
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
    struct Vertex
    {
        float x, y, r, g, b, a;
    };

    void Add(Point2 p, Color c);
    void SubmitDrawArrays(GLenum mode, GLint first, GLsizei count);
    std::uint64_t m_FrameDrawCalls = 0;
    GLuint m_Program = 0, m_VBO = 0, m_VAO = 0;
    GLint m_Viewport = -1;
    int m_Width = 1, m_Height = 1;
    std::vector<Vertex> m_Vertices;

    struct CachedMesh
    {
        GLuint vao = 0;
        GLuint vbo = 0;
        GLsizei count = 0;
        size_t bytes = 0;
        std::uint64_t lastUsed = 0;
    };

    void ReleaseMesh(CachedMesh& mesh);
    void TrimMeshCache(size_t incomingBytes);
    std::map<std::string, CachedMesh> m_MeshCache;
    std::vector<Vertex>* m_Capture = nullptr;
    size_t m_MeshBytes = 0;
    std::uint64_t m_Frame = 0;
    GLint m_Transform = -1;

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
    void Flush();
    void CreatePostTargets();
    void DeletePostTargets();
    void Composite();
    GLuint m_BloomProgram = 0, m_CompositeProgram = 0;
    GLuint m_SceneFBO = 0, m_SceneTexture = 0;
    GLuint m_BloomFBO[2] = {}, m_BloomTexture[2] = {};
    GLint m_Linearize = -1;
    int m_BloomWidth = 1, m_BloomHeight = 1;
    bool m_PostEnabled = true, m_PostReady = false, m_Overlay = false;
    float m_Exposure = 1.1f;
};
