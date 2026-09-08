#include "stdafx.h"
#include "Renderer.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <windows.h>

namespace
{
    std::wstring ShaderDirectory()
    {
        wchar_t executable[32768] = {};
        const DWORD length = GetModuleFileNameW(nullptr, executable, 32768);
        if (length == 0 || length >= 32768) return L"";
        std::wstring path(executable, length);
        return path.substr(0, path.find_last_of(L"\\/")) + L"\\Shaders\\";
    }

    GLuint LoadShader(GLenum type, const wchar_t* filename)
    {
        const std::wstring path = ShaderDirectory() + filename;
        std::ifstream file(path.c_str(), std::ios::binary);
        if (!file)
        {
            std::wcerr << L"Cannot open shader: " << path << L"\nBuild the project to copy shader assets.\n";
            return 0;
        }
        std::string source((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        const GLuint shader = glCreateShader(type);
        if (!shader) return 0;
        const char* text = source.c_str();
        glShaderSource(shader, 1, &text, nullptr);
        glCompileShader(shader);
        GLint success = GL_FALSE;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
        if (!success)
        {
            char log[4096] = {};
            glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
            std::cerr << "Shader compilation failed: " << log << '\n';
            glDeleteShader(shader);
            return 0;
        }
        return shader;
    }
}

Renderer::Renderer(int width, int height)
{
    Resize(width, height);
    GLuint vs = LoadShader(GL_VERTEX_SHADER, L"SolidRect.vs");
    GLuint fs = LoadShader(GL_FRAGMENT_SHADER, L"SolidRect.fs");
    if (!vs || !fs)
    {
        if (vs) glDeleteShader(vs);
        if (fs) glDeleteShader(fs);
        return;
    }
    m_Program = glCreateProgram();
    if (m_Program)
    {
        glAttachShader(m_Program, vs);
        glAttachShader(m_Program, fs);
        glLinkProgram(m_Program);
    }
    glDeleteShader(vs);
    glDeleteShader(fs);
    if (!m_Program) return;
    GLint linked = GL_FALSE;
    glGetProgramiv(m_Program, GL_LINK_STATUS, &linked);
    if (!linked)
    {
        char log[4096] = {};
        glGetProgramInfoLog(m_Program, sizeof(log), nullptr, log);
        std::cerr << "Shader link failed: " << log << '\n';
        glDeleteProgram(m_Program);
        m_Program = 0;
        return;
    }
    m_Viewport = glGetUniformLocation(m_Program, "u_Viewport");
    glGenVertexArrays(1, &m_VAO);
    glGenBuffers(1, &m_VBO);
    glBindVertexArray(m_VAO);
    glBindBuffer(GL_ARRAY_BUFFER, m_VBO);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, r)));
    glBindVertexArray(0);
    m_Vertices.reserve(150000);
}

Renderer::~Renderer()
{
    if (m_VBO) glDeleteBuffers(1, &m_VBO);
    if (m_VAO) glDeleteVertexArrays(1, &m_VAO);
    if (m_Program) glDeleteProgram(m_Program);
}

void Renderer::Resize(int width, int height)
{
    m_Width = (std::max)(1, width);
    m_Height = (std::max)(1, height);
    glViewport(0, 0, m_Width, m_Height);
}

void Renderer::BeginFrame()
{
    m_Vertices.clear();
    glClearColor(0.035f, 0.05f, 0.065f, 1.f);
    glClear(GL_COLOR_BUFFER_BIT);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

void Renderer::EndFrame()
{
    if (!IsInitialized() || m_Vertices.empty()) return;
    glUseProgram(m_Program);
    glUniform2f(m_Viewport, static_cast<float>(m_Width), static_cast<float>(m_Height));
    glBindVertexArray(m_VAO);
    glBindBuffer(GL_ARRAY_BUFFER, m_VBO);
    glBufferData(GL_ARRAY_BUFFER, m_Vertices.size() * sizeof(Vertex), m_Vertices.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(m_Vertices.size()));
    glBindVertexArray(0);
    glUseProgram(0);
}

void Renderer::Add(Point2 p, Color c) { m_Vertices.push_back({p.x, p.y, c.r, c.g, c.b, c.a}); }
void Renderer::Triangle(Point2 a, Point2 b, Point2 c, Color color) { Add(a, color); Add(b, color); Add(c, color); }
void Renderer::Quad(Point2 a, Point2 b, Point2 c, Point2 d, Color color)
{
    Triangle(a, b, c, color); Triangle(a, c, d, color);
}
void Renderer::Rect(float x, float y, float w, float h, Color c)
{
    Quad({x,y}, {x+w,y}, {x+w,y+h}, {x,y+h}, c);
}
void Renderer::Ellipse(Point2 center, float rx, float ry, Color color)
{
    for (int i = 0; i < 24; ++i)
    {
        const float a = i * 6.2831853f / 24.f, b = (i+1) * 6.2831853f / 24.f;
        Triangle(center, {center.x+std::cos(a)*rx, center.y+std::sin(a)*ry},
            {center.x+std::cos(b)*rx, center.y+std::sin(b)*ry}, color);
    }
}
void Renderer::Glow(Point2 center, float rx, float ry, Color color)
{
    Color edge = color; edge.a = 0;
    for (int i = 0; i < 32; ++i)
    {
        const float a = i * 6.2831853f / 32.f, b = (i+1) * 6.2831853f / 32.f;
        Add(center, color);
        Add({center.x+std::cos(a)*rx, center.y+std::sin(a)*ry}, edge);
        Add({center.x+std::cos(b)*rx, center.y+std::sin(b)*ry}, edge);
    }
}
void Renderer::DrawSolidRect(float x, float y, float z, float size, float r, float g, float b, float a)
{
    // Legacy helper; height is represented by a vertical screen offset.
    Rect(m_Width * .5f + x - size*.5f, m_Height*.5f - y - z - size*.5f, size, size, {r,g,b,a});
}

const Renderer::Glyph& Renderer::GetGlyph(wchar_t character)
{
    const auto found = m_Glyphs.find(character);
    if (found != m_Glyphs.end()) return found->second;
    Glyph glyph; glyph.advance = 16;
    HDC dc = CreateCompatibleDC(nullptr);
    if (!dc) return m_Glyphs.emplace(character, glyph).first->second;
    BITMAPINFO info = {};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = 64;
    info.bmiHeader.biHeight = -40;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    void* pixels = nullptr;
    HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &pixels, nullptr, 0);
    HFONT font = CreateFontW(-24, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
        DEFAULT_PITCH, L"Malgun Gothic");
    if (bitmap && font && pixels)
    {
        HGDIOBJ oldBitmap = SelectObject(dc, bitmap);
        HGDIOBJ oldFont = SelectObject(dc, font);
        std::fill_n(static_cast<unsigned int*>(pixels), 64*40, 0u);
        SetTextColor(dc, RGB(255,255,255));
        SetBkColor(dc, RGB(0,0,0));
        SetBkMode(dc, OPAQUE);
        SIZE extent = {};
        GetTextExtentPoint32W(dc, &character, 1, &extent);
        glyph.advance = static_cast<float>((std::max)(1L, extent.cx));
        TextOutW(dc, 0, 0, &character, 1);
        GdiFlush();
        const unsigned int* image = static_cast<unsigned int*>(pixels);
        // Cache coverage runs, so Korean text uses the existing core-profile batch.
        for (int y = 0; y < 40; ++y)
            for (int x = 0; x < 64;)
            {
                const int coverage = static_cast<int>((image[y*64+x] & 255u) + 31u) / 64;
                int end = x+1;
                while (end < 64 && static_cast<int>((image[y*64+end] & 255u)+31u)/64 == coverage) ++end;
                if (coverage > 0) glyph.runs.push_back({static_cast<float>(x),static_cast<float>(y),
                    static_cast<float>(end-x),coverage/4.f});
                x = end;
            }
        SelectObject(dc, oldFont);
        SelectObject(dc, oldBitmap);
    }
    if (font) DeleteObject(font);
    if (bitmap) DeleteObject(bitmap);
    DeleteDC(dc);
    return m_Glyphs.emplace(character, glyph).first->second;
}

float Renderer::Text(float x, float y, const std::wstring& text, Color color, float size, float maxWidth)
{
    const float scale = size/24.f, lineHeight = size*1.5f;
    const float start = x;
    for (wchar_t character : text)
    {
        if (character == L'\n') { x=start; y+=lineHeight; continue; }
        const Glyph& glyph = GetGlyph(character);
        if (x > start && x+glyph.advance*scale > start+maxWidth) { x=start; y+=lineHeight; }
        for (const GlyphRun& run : glyph.runs)
        {
            Color ink = color; ink.a *= run.alpha;
            Rect(x+run.x*scale,y+run.y*scale,run.width*scale,scale,ink);
        }
        x += glyph.advance*scale;
    }
    return y+lineHeight;
}
