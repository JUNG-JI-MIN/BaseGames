#pragma once

#include <vector>
#include <map>
#include <string>
#include "Dependencies/glew.h"

struct Point2 { float x, y; };
struct Color { float r, g, b, a; };

// Pixel-space triangle batch. Coordinates use a top-left origin.
class Renderer
{
public:
    Renderer(int width, int height);
    ~Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;
    bool IsInitialized() const { return m_Program != 0 && m_VBO != 0 && m_VAO != 0; }
    void Resize(int width, int height);
    void BeginFrame();
    void EndFrame();
    void Triangle(Point2 a, Point2 b, Point2 c, Color color);
    void Quad(Point2 a, Point2 b, Point2 c, Point2 d, Color color);
    void Rect(float x, float y, float width, float height, Color color);
    void Ellipse(Point2 center, float rx, float ry, Color color);
    void Glow(Point2 center, float rx, float ry, Color color);
    float Text(float x, float y, const std::wstring& text, Color color, float size = 18.f, float maxWidth = 10000.f);
    void DrawSolidRect(float x, float y, float z, float size, float r, float g, float b, float a);
    int Width() const { return m_Width; }
    int Height() const { return m_Height; }
private:
    struct Vertex { float x, y, r, g, b, a; };
    void Add(Point2 p, Color c);
    GLuint m_Program = 0, m_VBO = 0, m_VAO = 0;
    GLint m_Viewport = -1;
    int m_Width = 1, m_Height = 1;
    std::vector<Vertex> m_Vertices;
    struct GlyphRun { float x, y, width, alpha; };
    struct Glyph { float advance; std::vector<GlyphRun> runs; };
    std::map<wchar_t, Glyph> m_Glyphs;
    const Glyph& GetGlyph(wchar_t character);
};
