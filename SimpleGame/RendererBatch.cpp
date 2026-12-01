#include "stdafx.h"
#include "Renderer.h"
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <iostream>
#include <stdexcept>

namespace
{
constexpr size_t InstanceLimit = 65536;
constexpr size_t AtlasVertexBytes = 8 * sizeof(float);
using Clock = std::chrono::steady_clock;
}

void Renderer::InitializeBatch()
{
    GLint texels = 0;
    glGetIntegerv(GL_MAX_TEXTURE_BUFFER_SIZE, &texels);
    m_AtlasCapacity = (std::min)(texels / 2, 32 * 1024 * 1024 / static_cast<int>(AtlasVertexBytes));
    m_AtlasCapacity -= m_AtlasCapacity % 3;
    if (m_AtlasCapacity < 3)
    {
        return;
    }
    glGenBuffers(1, &m_AtlasBuffer);
    glGenTextures(1, &m_AtlasTexture);
    glBindBuffer(GL_TEXTURE_BUFFER, m_AtlasBuffer);
    glBufferData(GL_TEXTURE_BUFFER, m_AtlasCapacity * AtlasVertexBytes, nullptr, GL_DYNAMIC_DRAW);
    GLint bytes = 0;
    glGetBufferParameteriv(GL_TEXTURE_BUFFER, GL_BUFFER_SIZE, &bytes);
    if (!m_AtlasBuffer || !m_AtlasTexture || bytes != m_AtlasCapacity * AtlasVertexBytes)
    {
        std::cerr << "Geometry atlas allocation failed.\n";
        return;
    }
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_BUFFER, m_AtlasTexture);
    glTexBuffer(GL_TEXTURE_BUFFER, GL_RGBA32F, m_AtlasBuffer);
    glUseProgram(m_Program);
    glUniform1i(glGetUniformLocation(m_Program, "u_Geometry"), 2);
    glUseProgram(0);
    glActiveTexture(GL_TEXTURE0);
    glGenVertexArrays(1, &m_VAO);
    glGenBuffers(1, &m_VBO);
    glBindVertexArray(m_VAO);
    glBindBuffer(GL_ARRAY_BUFFER, m_VBO);
    glBufferData(GL_ARRAY_BUFFER, InstanceLimit * sizeof(TriangleInstance), nullptr, GL_STREAM_DRAW);
    glGetBufferParameteriv(GL_ARRAY_BUFFER, GL_BUFFER_SIZE, &bytes);
    if (bytes != InstanceLimit * sizeof(TriangleInstance))
    {
        glBindVertexArray(0);
        return;
    }
    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, sizeof(TriangleInstance), nullptr);
    glVertexAttribPointer(1,
                          2,
                          GL_FLOAT,
                          GL_FALSE,
                          sizeof(TriangleInstance),
                          reinterpret_cast<void*>(offsetof(TriangleInstance, x)));
    glVertexAttribPointer(2,
                          4,
                          GL_FLOAT,
                          GL_FALSE,
                          sizeof(TriangleInstance),
                          reinterpret_cast<void*>(offsetof(TriangleInstance, tint)));
    glVertexAttribIPointer(3,
                           1,
                           GL_INT,
                           sizeof(TriangleInstance),
                           reinterpret_cast<void*>(offsetof(TriangleInstance, firstVertex)));
    glVertexAttribPointer(4,
                          1,
                          GL_FLOAT,
                          GL_FALSE,
                          sizeof(TriangleInstance),
                          reinterpret_cast<void*>(offsetof(TriangleInstance, receiveEnvironment)));
    for (GLuint attribute = 0; attribute < 5; ++attribute)
    {
        glEnableVertexAttribArray(attribute);
        glVertexAttribDivisor(attribute, 1);
    }
    glBindVertexArray(0);
    m_FreeRanges.push_back({0, m_AtlasCapacity});
    m_Instances.reserve(InstanceLimit);
    m_AtlasReady = true;
    PerformanceLog::Get().Event("batch_config",
                                "atlas_bytes=" + std::to_string(m_AtlasCapacity * AtlasVertexBytes) +
                                    " instance_limit=" + std::to_string(InstanceLimit) +
                                    " instance_bytes=" + std::to_string(sizeof(TriangleInstance)));
}

void Renderer::CountDraw()
{
    ++m_FrameDrawCalls;
    if (m_InPost)
    {
        ++m_Stats.postDraws;
    }
    else if (m_Overlay)
    {
        ++m_Stats.uiDraws;
    }
    else
    {
        ++m_Stats.worldDraws;
    }
}

void Renderer::Flush(const char* reason)
{
    if (m_Instances.empty() || !IsInitialized())
    {
        return;
    }
    const auto start = Clock::now();
    glUseProgram(m_Program);
    glUniform1i(m_Linearize, PostProcessingActive() && !m_Overlay ? 1 : 0);
    glUniform2f(m_Viewport, static_cast<float>(m_Width), static_cast<float>(m_Height));
    glUniform1i(m_WorldPass, m_Overlay ? 0 : 1);
    glUniform3f(m_WorldLightUniform, m_WorldLight.r, m_WorldLight.g, m_WorldLight.b);
    glUniform3f(m_FogColorUniform, m_FogColor.r, m_FogColor.g, m_FogColor.b);
    glUniform1f(m_FogDensityUniform, m_FogDensity);
    glUniform4fv(m_FogTransformUniform, 1, m_FogTransform.data());
    glUniform1i(m_LightCountUniform, static_cast<GLint>(m_WorldLights.size()));
    if (!m_WorldLights.empty())
    {
        glUniform4fv(m_LightsUniform, static_cast<GLsizei>(m_WorldLights.size()), m_WorldLights[0].data());
    }
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_BUFFER, m_AtlasTexture);
    glBindVertexArray(m_VAO);
    glBindBuffer(GL_ARRAY_BUFFER, m_VBO);
    // Orphan the stream so in-flight instances are not overwritten.
    glBufferData(GL_ARRAY_BUFFER, InstanceLimit * sizeof(TriangleInstance), nullptr, GL_STREAM_DRAW);
    const size_t bytes = m_Instances.size() * sizeof(TriangleInstance);
    glBufferSubData(GL_ARRAY_BUFFER, 0, bytes, m_Instances.data());
    glDrawArraysInstanced(GL_TRIANGLES, 0, 3, static_cast<GLsizei>(m_Instances.size()));
    CountDraw();
    m_Stats.instances += m_Instances.size();
    m_Stats.instanceUploadBytes += bytes;
    glBindVertexArray(0);
    glUseProgram(0);
    glActiveTexture(GL_TEXTURE0);
    m_Instances.clear();
    m_Stats.submitMs += std::chrono::duration<double, std::milli>(Clock::now() - start).count();
    if (std::string(reason) == "atlas_capacity")
    {
        ++m_Stats.capacityFlushes;
    }
    else if (std::string(reason) == "instance_limit")
    {
        ++m_Stats.limitFlushes;
    }
}

void Renderer::QueueMesh(
    const CachedMesh& mesh, Point2 origin, Point2 axisX, Point2 axisY, Color tint, bool receiveEnvironment)
{
    for (GLsizei vertex = 0; vertex < mesh.count; vertex += 3)
    {
        if (m_Instances.size() == InstanceLimit)
        {
            Flush("instance_limit");
        }
        m_Instances.push_back({axisX.x,
                               axisX.y,
                               axisY.x,
                               axisY.y,
                               origin.x,
                               origin.y,
                               tint,
                               mesh.first + vertex,
                               receiveEnvironment ? 1.f : 0.f});
    }
}

void Renderer::FreeMesh(const CachedMesh& mesh)
{
    if (mesh.count == 0)
    {
        return;
    }
    m_FreeRanges.push_back({mesh.first, mesh.count});
    std::sort(m_FreeRanges.begin(),
              m_FreeRanges.end(),
              [](const AtlasRange& a, const AtlasRange& b)
              {
                  return a.first < b.first;
              });
    for (size_t i = 1; i < m_FreeRanges.size();)
    {
        auto& previous = m_FreeRanges[i - 1];
        if (previous.first + previous.count == m_FreeRanges[i].first)
        {
            previous.count += m_FreeRanges[i].count;
            m_FreeRanges.erase(m_FreeRanges.begin() + i);
        }
        else
        {
            ++i;
        }
    }
}

GLint Renderer::AllocateMesh(GLsizei count)
{
    if (count > m_AtlasCapacity)
    {
        throw std::runtime_error("Mesh exceeds geometry atlas capacity.");
    }
    for (;;)
    {
        for (auto& range : m_FreeRanges)
        {
            if (range.count >= count && m_MeshCache.size() < 4096)
            {
                const GLint first = range.first;
                range.first += count;
                range.count -= count;
                return first;
            }
        }
        // Submit every reference before reusing its storage, including references from this frame.
        Flush("atlas_capacity");
        auto oldest = std::min_element(m_MeshCache.begin(),
                                       m_MeshCache.end(),
                                       [](const auto& a, const auto& b)
                                       {
                                           return a.second.lastUsed < b.second.lastUsed;
                                       });
        if (oldest == m_MeshCache.end())
        {
            throw std::runtime_error("Geometry atlas has no reclaimable range.");
        }
        PerformanceLog::Get().Event("mesh_evict",
                                    "frame=" + std::to_string(m_Frame) + " key=" + oldest->first);
        FreeMesh(oldest->second);
        m_MeshBytes -= oldest->second.bytes;
        m_MeshCache.erase(oldest);
        ++m_Stats.evictions;
    }
}

Renderer::CachedMesh& Renderer::GetMesh(const std::string& key, const std::function<void()>& builder)
{
    auto found = m_MeshCache.find(key);
    if (found != m_MeshCache.end())
    {
        ++m_Stats.cacheHits;
        found->second.lastUsed = m_Frame;
        return found->second;
    }
    ++m_Stats.cacheMisses;
    std::vector<Vertex> geometry;
    if (!LoadMesh(key, geometry))
    {
        const auto start = Clock::now();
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
        ++m_Stats.meshBuilds;
        m_Stats.builtVertices += geometry.size();
        const double milliseconds = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
        m_Stats.buildMs += milliseconds;
        PerformanceLog::Get().Event("mesh_build",
                                    "frame=" + std::to_string(m_Frame) + " key=" + key +
                                        " vertices=" + std::to_string(geometry.size()) +
                                        " ms=" + std::to_string(milliseconds));
        SaveMesh(key, geometry);
    }
    if (geometry.size() % 3 != 0 || geometry.size() > static_cast<size_t>(m_AtlasCapacity))
    {
        throw std::runtime_error("Invalid or oversized cached triangle mesh: " + key);
    }
    CachedMesh mesh;
    mesh.count = static_cast<GLsizei>(geometry.size());
    mesh.bytes = geometry.size() * AtlasVertexBytes;
    mesh.first = AllocateMesh(mesh.count);
    mesh.lastUsed = m_Frame;
    if (!geometry.empty())
    {
        std::vector<float> packed;
        packed.reserve(geometry.size() * 8);
        for (const Vertex& vertex : geometry)
        {
            packed.insert(packed.end(), {vertex.x, vertex.y, 0, 0, vertex.r, vertex.g, vertex.b, vertex.a});
        }
        glBindBuffer(GL_TEXTURE_BUFFER, m_AtlasBuffer);
        glBufferSubData(GL_TEXTURE_BUFFER, mesh.first * AtlasVertexBytes, mesh.bytes, packed.data());
        m_Stats.atlasUploadBytes += mesh.bytes;
    }
    m_MeshBytes += mesh.bytes;
    return m_MeshCache.emplace(key, mesh).first->second;
}

void Renderer::DrawCachedMesh(const std::string& key,
                              Point2 origin,
                              float scale,
                              const std::function<void()>& builder,
                              Color tint,
                              bool receiveEnvironment)
{
    if (m_Capture)
    {
        throw std::logic_error("Nested cached mesh builders are not supported.");
    }
    if (!IsInitialized())
    {
        return;
    }
    const auto& mesh = GetMesh(key, builder);
    ++m_Stats.meshSubmissions;
    QueueMesh(mesh, origin, {scale, 0}, {0, scale}, tint, receiveEnvironment);
}
