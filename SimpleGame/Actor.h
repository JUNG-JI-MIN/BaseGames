#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include "Renderer.h"

struct ActorTransform
{
    double x = 0;
    double y = 0;
    float height = 0;
    float scale = 1;
};

enum class ActorLayer
{
    Terrain = 0,
    GroundEffect = 10,
    Drop = 20,
    Shadow = 30,
    Object = 40,
    Projectile = 50,
    Marker = 60,
    Frame = 70,
    UI = 100
};

// One placed object. Meshes remain shared resources owned by Renderer.
class Actor
{
public:
    using DrawFunction = std::function<void(Renderer&, const ActorTransform&, float)>;

    explicit Actor(std::string name);
    virtual ~Actor() = default;
    Actor(const Actor&) = delete;
    Actor& operator=(const Actor&) = delete;

    static std::uint64_t NextId();

    const std::string& Name() const
    {
        return m_Name;
    }

    std::uint64_t Id() const
    {
        return m_Id;
    }

    void SetTransform(ActorTransform transform)
    {
        m_Local = transform;
    }

    const ActorTransform& LocalTransform() const
    {
        return m_Local;
    }

    void SetVisible(bool visible)
    {
        m_Visible = visible;
    }

    bool Visible() const
    {
        return m_Visible;
    }

    void SetLayer(ActorLayer layer)
    {
        m_Layer = layer;
    }

    ActorLayer Layer() const
    {
        return m_Layer;
    }

    void SetDrawFunction(DrawFunction draw)
    {
        m_Draw = std::move(draw);
    }

    virtual void Draw(Renderer& renderer, const ActorTransform& world, float time) const;

private:
    friend class Scene_graph;
    std::string m_Name;
    std::uint64_t m_Id;
    ActorTransform m_Local;
    ActorLayer m_Layer = ActorLayer::Object;
    bool m_Visible = true;
    Actor* m_Parent = nullptr;
    DrawFunction m_Draw;
    std::uint64_t m_Seen = 0;
};
