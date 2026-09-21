#include "stdafx.h"
#include "Renderer.h"
#include <algorithm>
#include <array>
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
    if (length == 0 || length >= 32768)
    {
        return L"";
    }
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
    if (!shader)
    {
        return 0;
    }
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

GLuint PostProgram(const wchar_t* fragment)
{
    const GLuint vs = LoadShader(GL_VERTEX_SHADER, L"Post.vs");
    const GLuint fs = LoadShader(GL_FRAGMENT_SHADER, fragment);
    if (!vs || !fs)
    {
        if (vs)
        {
            glDeleteShader(vs);
        }
        if (fs)
        {
            glDeleteShader(fs);
        }
        return 0;
    }
    GLuint program = glCreateProgram();
    if (program)
    {
        glAttachShader(program, vs);
        glAttachShader(program, fs);
        glLinkProgram(program);
        GLint linked = GL_FALSE;
        glGetProgramiv(program, GL_LINK_STATUS, &linked);
        if (!linked)
        {
            char log[4096] = {};
            glGetProgramInfoLog(program, sizeof(log), nullptr, log);
            std::cerr << "Postprocess link failed: " << log << '\n';
            glDeleteProgram(program);
            program = 0;
        }
    }
    glDeleteShader(vs);
    glDeleteShader(fs);
    return program;
}
}

Renderer::Renderer(int width, int height)
{
    Resize(width, height);
    GLuint vs = LoadShader(GL_VERTEX_SHADER, L"SolidRect.vs");
    GLuint fs = LoadShader(GL_FRAGMENT_SHADER, L"SolidRect.fs");
    if (!vs || !fs)
    {
        if (vs)
        {
            glDeleteShader(vs);
        }
        if (fs)
        {
            glDeleteShader(fs);
        }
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
    if (!m_Program)
    {
        return;
    }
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
    m_Transform = glGetUniformLocation(m_Program, "u_Transform");
    m_Linearize = glGetUniformLocation(m_Program, "u_Linearize");
    glGenVertexArrays(1, &m_VAO);
    glGenBuffers(1, &m_VBO);
    glBindVertexArray(m_VAO);
    glBindBuffer(GL_ARRAY_BUFFER, m_VBO);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(
        1, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, r)));
    glBindVertexArray(0);
    m_Vertices.reserve(150000);
    m_BloomProgram = PostProgram(L"Bloom.fs");
    m_CompositeProgram = PostProgram(L"Composite.fs");
    CreatePostTargets();
    if (!m_PostReady)
    {
        std::cerr << "HDR unavailable; using direct rendering.\n";
    }
}

Renderer::~Renderer()
{
    for (auto& entry : m_MeshCache)
    {
        ReleaseMesh(entry.second);
    }
    DeletePostTargets();
    if (m_BloomProgram)
    {
        glDeleteProgram(m_BloomProgram);
    }
    if (m_CompositeProgram)
    {
        glDeleteProgram(m_CompositeProgram);
    }
    if (m_VBO)
    {
        glDeleteBuffers(1, &m_VBO);
    }
    if (m_VAO)
    {
        glDeleteVertexArrays(1, &m_VAO);
    }
    if (m_Program)
    {
        glDeleteProgram(m_Program);
    }
}

void Renderer::Resize(int width, int height)
{
    const bool changed = m_Width != (std::max)(1, width) || m_Height != (std::max)(1, height);
    m_Width = (std::max)(1, width);
    m_Height = (std::max)(1, height);
    glViewport(0, 0, m_Width, m_Height);
    if (changed && m_CompositeProgram)
    {
        CreatePostTargets();
    }
}

void Renderer::BeginFrame()
{
    m_FrameDrawCalls = 0;
    ++m_Frame;
    TrimMeshCache(0);
    m_Vertices.clear();
    m_Overlay = false;
    glBindFramebuffer(GL_FRAMEBUFFER, PostProcessingActive() ? m_SceneFBO : 0);
    glViewport(0, 0, m_Width, m_Height);
    // The composite shader encodes to sRGB; avoid encoding the output twice.
    glDisable(GL_FRAMEBUFFER_SRGB);
    if (PostProcessingActive())
    {
        glClearColor(.0027f, .0039f, .0054f, 1);
    }
    else
    {
        glClearColor(0.035f, 0.05f, 0.065f, 1.f);
    }
    glClear(GL_COLOR_BUFFER_BIT);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

void Renderer::EndFrame()
{
    if (!m_Overlay)
    {
        BeginOverlay();
    }
    Flush();
}

void Renderer::BeginOverlay()
{
    if (m_Overlay)
    {
        return;
    }
    Flush();
    if (PostProcessingActive())
    {
        Composite();
    }
    m_Overlay = true;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, m_Width, m_Height);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

void Renderer::SubmitDrawArrays(GLenum mode, GLint first, GLsizei count)
{
    glDrawArrays(mode, first, count);
    ++m_FrameDrawCalls;
}

void Renderer::Flush()
{
    if (!IsInitialized() || m_Vertices.empty())
    {
        return;
    }
    glUseProgram(m_Program);
    glUniform1i(m_Linearize, PostProcessingActive() && !m_Overlay ? 1 : 0);
    glUniform2f(m_Viewport, static_cast<float>(m_Width), static_cast<float>(m_Height));
    glUniform3f(m_Transform, 0, 0, 1);
    glBindVertexArray(m_VAO);
    glBindBuffer(GL_ARRAY_BUFFER, m_VBO);
    glBufferData(GL_ARRAY_BUFFER, m_Vertices.size() * sizeof(Vertex), m_Vertices.data(), GL_STREAM_DRAW);
    SubmitDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(m_Vertices.size()));
    glBindVertexArray(0);
    glUseProgram(0);
    m_Vertices.clear();
}

void Renderer::Add(Point2 p, Color c)
{
    auto& vertices = m_Capture ? *m_Capture : m_Vertices;
    vertices.push_back({p.x, p.y, c.r, c.g, c.b, c.a});
}

void Renderer::Triangle(Point2 a, Point2 b, Point2 c, Color color)
{
    Add(a, color);
    Add(b, color);
    Add(c, color);
}

void Renderer::Quad(Point2 a, Point2 b, Point2 c, Point2 d, Color color)
{
    Triangle(a, b, c, color);
    Triangle(a, c, d, color);
}

void Renderer::Rect(float x, float y, float w, float h, Color c)
{
    Quad({x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}, c);
}

void Renderer::Ellipse(Point2 center, float rx, float ry, Color color)
{
    static const std::array<Point2, 25> circle = []()
    {
        std::array<Point2, 25> points;
        for (int i = 0; i < 24; ++i)
        {
            const float angle = i * 6.2831853f / 24.f;
            points[i] = {std::cos(angle), std::sin(angle)};
        }

        points[24] = points[0];
        return points;
    }();

    for (int i = 0; i < 24; ++i)
    {
        Triangle(center,
                 {center.x + circle[i].x * rx, center.y + circle[i].y * ry},
                 {center.x + circle[i + 1].x * rx, center.y + circle[i + 1].y * ry},
                 color);
    }
}

void Renderer::DrawSolidRect(float x, float y, float z, float size, float r, float g, float b, float a)
{
    // Legacy helper; height is represented by a vertical screen offset.
    Rect(m_Width * .5f + x - size * .5f, m_Height * .5f - y - z - size * .5f, size, size, {r, g, b, a});
}

const Renderer::Glyph& Renderer::GetGlyph(wchar_t character)
{
    const auto found = m_Glyphs.find(character);
    if (found != m_Glyphs.end())
    {
        return found->second;
    }
    Glyph glyph;
    glyph.advance = 16;
    HDC dc = CreateCompatibleDC(nullptr);
    if (!dc)
    {
        return m_Glyphs.emplace(character, glyph).first->second;
    }
    BITMAPINFO info = {};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = 64;
    info.bmiHeader.biHeight = -40;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    void* pixels = nullptr;
    HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &pixels, nullptr, 0);
    HFONT font = CreateFontW(-24,
                             0,
                             0,
                             0,
                             FW_NORMAL,
                             FALSE,
                             FALSE,
                             FALSE,
                             DEFAULT_CHARSET,
                             OUT_DEFAULT_PRECIS,
                             CLIP_DEFAULT_PRECIS,
                             ANTIALIASED_QUALITY,
                             DEFAULT_PITCH,
                             L"Malgun Gothic");
    if (bitmap && font && pixels)
    {
        HGDIOBJ oldBitmap = SelectObject(dc, bitmap);
        HGDIOBJ oldFont = SelectObject(dc, font);
        std::fill_n(static_cast<unsigned int*>(pixels), 64 * 40, 0u);
        SetTextColor(dc, RGB(255, 255, 255));
        SetBkColor(dc, RGB(0, 0, 0));
        SetBkMode(dc, OPAQUE);
        SIZE extent = {};
        GetTextExtentPoint32W(dc, &character, 1, &extent);
        glyph.advance = static_cast<float>((std::max)(1L, extent.cx));
        TextOutW(dc, 0, 0, &character, 1);
        GdiFlush();
        const unsigned int* image = static_cast<unsigned int*>(pixels);
        // Cache coverage runs, so Korean text uses the existing core-profile batch.
        for (int y = 0; y < 40; ++y)
        {
            for (int x = 0; x < 64;)
            {
                const int coverage = static_cast<int>((image[y * 64 + x] & 255u) + 31u) / 64;
                int end = x + 1;
                while (end < 64 && static_cast<int>((image[y * 64 + end] & 255u) + 31u) / 64 == coverage)
                {
                    ++end;
                }
                if (coverage > 0)
                {
                    glyph.runs.push_back({static_cast<float>(x),
                                          static_cast<float>(y),
                                          static_cast<float>(end - x),
                                          coverage / 4.f});
                }
                x = end;
            }
        }
        SelectObject(dc, oldFont);
        SelectObject(dc, oldBitmap);
    }
    if (font)
    {
        DeleteObject(font);
    }
    if (bitmap)
    {
        DeleteObject(bitmap);
    }
    DeleteDC(dc);
    return m_Glyphs.emplace(character, glyph).first->second;
}

float Renderer::Text(float x, float y, const std::wstring& text, Color color, float size, float maxWidth)
{
    const float scale = size / 24.f, lineHeight = size * 1.5f;
    const float start = x;
    for (wchar_t character : text)
    {
        if (character == L'\n')
        {
            x = start;
            y += lineHeight;
            continue;
        }
        const Glyph& glyph = GetGlyph(character);
        if (x > start && x + glyph.advance * scale > start + maxWidth)
        {
            x = start;
            y += lineHeight;
        }
        for (const GlyphRun& run : glyph.runs)
        {
            Color ink = color;
            ink.a *= run.alpha;
            Rect(x + run.x * scale, y + run.y * scale, run.width * scale, scale, ink);
        }
        x += glyph.advance * scale;
    }
    return y + lineHeight;
}

void Renderer::AdjustExposure(float delta)
{
    m_Exposure = (std::max)(.4f, (std::min)(2.5f, m_Exposure + delta));
}

void Renderer::DeletePostTargets()
{
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    if (m_SceneFBO)
    {
        glDeleteFramebuffers(1, &m_SceneFBO);
    }
    if (m_SceneTexture)
    {
        glDeleteTextures(1, &m_SceneTexture);
    }
    glDeleteFramebuffers(2, m_BloomFBO);
    glDeleteTextures(2, m_BloomTexture);
    m_SceneFBO = m_SceneTexture = 0;
    m_BloomFBO[0] = m_BloomFBO[1] = 0;
    m_BloomTexture[0] = m_BloomTexture[1] = 0;
    m_PostReady = false;
}

void Renderer::CreatePostTargets()
{
    DeletePostTargets();
    if (!m_BloomProgram || !m_CompositeProgram)
    {
        return;
    }
    GLint limit = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &limit);
    if (m_Width > limit || m_Height > limit)
    {
        std::cerr << "HDR viewport exceeds texture size limit; direct rendering enabled.\n";
        return;
    }
    m_BloomWidth = (std::max)(1, (m_Width + 1) / 2);
    m_BloomHeight = (std::max)(1, (m_Height + 1) / 2);
    auto target = [](GLuint& fbo, GLuint& texture, int width, int height) -> bool
    {
        glGenTextures(1, &texture);
        glGenFramebuffers(1, &fbo);
        if (!texture || !fbo)
        {
            return false;
        }
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, width, height, 0, GL_RGBA, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
        glDrawBuffer(GL_COLOR_ATTACHMENT0);
        return glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    };
    glActiveTexture(GL_TEXTURE0);
    const bool complete = target(m_SceneFBO, m_SceneTexture, m_Width, m_Height) &&
                          target(m_BloomFBO[0], m_BloomTexture[0], m_BloomWidth, m_BloomHeight) &&
                          target(m_BloomFBO[1], m_BloomTexture[1], m_BloomWidth, m_BloomHeight);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    if (!complete)
    {
        std::cerr << "HDR framebuffer allocation failed; direct rendering enabled.\n";
        DeletePostTargets();
        return;
    }
    m_PostReady = true;
}

void Renderer::Composite()
{
    glDisable(GL_BLEND);
    glBindVertexArray(m_VAO);
    glActiveTexture(GL_TEXTURE0);
    glUseProgram(m_BloomProgram);
    glUniform1i(glGetUniformLocation(m_BloomProgram, "u_Source"), 0);
    const GLint mode = glGetUniformLocation(m_BloomProgram, "u_Mode");
    const GLint direction = glGetUniformLocation(m_BloomProgram, "u_Direction");
    glViewport(0, 0, m_BloomWidth, m_BloomHeight);
    glBindFramebuffer(GL_FRAMEBUFFER, m_BloomFBO[0]);
    glBindTexture(GL_TEXTURE_2D, m_SceneTexture);
    glUniform1i(mode, 0);
    SubmitDrawArrays(GL_TRIANGLES, 0, 3);
    glUniform1i(mode, 1);
    // Ping-pong between different textures; never sample the active render target.
    for (int pass = 0; pass < 6; ++pass)
    {
        const int source = pass % 2, destination = 1 - source;
        glBindFramebuffer(GL_FRAMEBUFFER, m_BloomFBO[destination]);
        glBindTexture(GL_TEXTURE_2D, m_BloomTexture[source]);
        // Widen successive blur pairs for a soft falloff without a drawn halo boundary.
        const float radius = 1.f + static_cast<float>(pass / 2) * .8f;
        glUniform2f(direction, pass % 2 == 0 ? radius : 0.f, pass % 2 == 0 ? 0.f : radius);
        SubmitDrawArrays(GL_TRIANGLES, 0, 3);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, m_Width, m_Height);
    glUseProgram(m_CompositeProgram);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, m_SceneTexture);
    glUniform1i(glGetUniformLocation(m_CompositeProgram, "u_Scene"), 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, m_BloomTexture[0]);
    glUniform1i(glGetUniformLocation(m_CompositeProgram, "u_Bloom"), 1);
    glUniform1f(glGetUniformLocation(m_CompositeProgram, "u_Exposure"), m_Exposure);
    SubmitDrawArrays(GL_TRIANGLES, 0, 3);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glBindVertexArray(0);
    glUseProgram(0);
}

void Renderer::ReleaseMesh(CachedMesh& mesh)
{
    if (mesh.vbo)
    {
        glDeleteBuffers(1, &mesh.vbo);
    }

    if (mesh.vao)
    {
        glDeleteVertexArrays(1, &mesh.vao);
    }

    mesh = CachedMesh{};
}

void Renderer::TrimMeshCache(size_t incomingBytes)
{
    const size_t budget = 32 * 1024 * 1024;
    const size_t entryLimit = 512;

    while (!m_MeshCache.empty())
    {
        auto oldest = std::min_element(m_MeshCache.begin(),
                                       m_MeshCache.end(),
                                       [](const std::pair<const std::string, CachedMesh>& a,
                                          const std::pair<const std::string, CachedMesh>& b)
                                       {
                                           return a.second.lastUsed < b.second.lastUsed;
                                       });

        const bool overBudget = m_MeshBytes + incomingBytes > budget ||
                                m_MeshCache.size() + (incomingBytes > 0 ? 1 : 0) > entryLimit;
        const bool stale = m_Frame - oldest->second.lastUsed > 180;

        if (!overBudget && !stale)
        {
            break;
        }

        m_MeshBytes -= oldest->second.bytes;
        ReleaseMesh(oldest->second);
        m_MeshCache.erase(oldest);
    }
}

void Renderer::DrawCachedMesh(const std::string& key,
                              Point2 origin,
                              float scale,
                              const std::function<void()>& builder)
{
    // Cache builders must be flat; object builders emit Triangle/Quad/Ellipse directly.
    if (m_Capture || !IsInitialized())
    {
        return;
    }

    auto found = m_MeshCache.find(key);
    if (found == m_MeshCache.end())
    {
        std::vector<Vertex> geometry;
        m_Capture = &geometry;

        try
        {
            builder();
        }
        catch (...)
        {
            m_Capture = nullptr;
            throw;
        }

        m_Capture = nullptr;
        if (geometry.empty())
        {
            return;
        }

        CachedMesh mesh;
        mesh.bytes = geometry.size() * sizeof(Vertex);
        mesh.count = static_cast<GLsizei>(geometry.size());
        mesh.lastUsed = m_Frame;
        TrimMeshCache(mesh.bytes);
        glGenVertexArrays(1, &mesh.vao);
        glGenBuffers(1, &mesh.vbo);

        if (mesh.vao && mesh.vbo && mesh.bytes <= 32 * 1024 * 1024)
        {
            glBindVertexArray(mesh.vao);
            glBindBuffer(GL_ARRAY_BUFFER, mesh.vbo);
            glBufferData(GL_ARRAY_BUFFER, mesh.bytes, geometry.data(), GL_STATIC_DRAW);
            glEnableVertexAttribArray(0);
            glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), nullptr);
            glEnableVertexAttribArray(1);
            glVertexAttribPointer(
                1, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, r)));
            GLint allocated = 0;
            glGetBufferParameteriv(GL_ARRAY_BUFFER, GL_BUFFER_SIZE, &allocated);
            glBindVertexArray(0);

            if (allocated != static_cast<GLint>(mesh.bytes))
            {
                ReleaseMesh(mesh);
            }
        }
        else
        {
            ReleaseMesh(mesh);
        }

        if (!mesh.vao || !mesh.vbo)
        {
            // Preserve visibility and painter order when a static allocation is unavailable.
            for (const Vertex& vertex : geometry)
            {
                Add({origin.x + vertex.x * scale, origin.y + vertex.y * scale},
                    {vertex.r, vertex.g, vertex.b, vertex.a});
            }

            return;
        }

        found = m_MeshCache.emplace(key, mesh).first;
        m_MeshBytes += mesh.bytes;
    }

    // Render cached and transient batches in submission order (including transparent layers).
    Flush();
    CachedMesh& mesh = found->second;
    mesh.lastUsed = m_Frame;
    glUseProgram(m_Program);
    glUniform1i(m_Linearize, PostProcessingActive() && !m_Overlay ? 1 : 0);
    glUniform2f(m_Viewport, static_cast<float>(m_Width), static_cast<float>(m_Height));
    glUniform3f(m_Transform, origin.x, origin.y, scale);
    glBindVertexArray(mesh.vao);
    SubmitDrawArrays(GL_TRIANGLES, 0, mesh.count);
    glBindVertexArray(0);
    glUseProgram(0);
}
