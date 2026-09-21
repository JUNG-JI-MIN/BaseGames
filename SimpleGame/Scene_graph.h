#pragma once

#include <map>
#include <memory>
#include "Actor.h"

// Owns actors; relationships use stable pointers into unique_ptr-owned objects.
class Scene_graph
{
public:
    Scene_graph() = default;
    Scene_graph(const Scene_graph&) = delete;
    Scene_graph& operator=(const Scene_graph&) = delete;
    Actor& Ensure(const std::string& name);
    Actor* Find(const std::string& name);
    bool Attach(const std::string& child, const std::string& parent);
    void Remove(const std::string& name);
    void Clear();
    ActorTransform WorldTransform(const Actor& actor) const;
    void Draw(Renderer& renderer, float time) const;

    // World reconciliation preserves existing actors and removes objects no longer placed.
    void BeginSync();
    void EndSync();

private:
    bool VisibleInHierarchy(const Actor& actor) const;
    void RequireMutable() const;
    std::map<std::string, std::unique_ptr<Actor>> m_Actors;
    std::uint64_t m_Revision = 0;
    mutable bool m_Drawing = false;
};
