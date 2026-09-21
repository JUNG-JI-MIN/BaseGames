#include "stdafx.h"
#include "Scene_graph.h"
#include <algorithm>
#include <stdexcept>
#include <vector>

void Scene_graph::RequireMutable() const
{
    if (m_Drawing)
    {
        throw std::logic_error("Scene mutation must happen before or after traversal.");
    }
}

Actor& Scene_graph::Ensure(const std::string& name)
{
    RequireMutable();
    auto found = m_Actors.find(name);
    if (found == m_Actors.end())
    {
        found = m_Actors.emplace(name, std::make_unique<Actor>(name)).first;
    }
    found->second->m_Seen = m_Revision;
    return *found->second;
}

Actor* Scene_graph::Find(const std::string& name)
{
    const auto found = m_Actors.find(name);
    return found == m_Actors.end() ? nullptr : found->second.get();
}

bool Scene_graph::Attach(const std::string& childName, const std::string& parentName)
{
    RequireMutable();
    Actor* child = Find(childName);
    Actor* parent = parentName.empty() ? nullptr : Find(parentName);
    if (!child || (!parentName.empty() && !parent))
    {
        return false;
    }
    for (Actor* node = parent; node; node = node->m_Parent)
    {
        if (node == child)
        {
            return false;
        }
    }
    child->m_Parent = parent;
    return true;
}

void Scene_graph::Remove(const std::string& name)
{
    RequireMutable();
    const Actor* root = Find(name);
    if (!root)
    {
        return;
    }
    std::vector<std::string> removed;
    for (const auto& entry : m_Actors)
    {
        for (const Actor* node = entry.second.get(); node; node = node->m_Parent)
        {
            if (node == root)
            {
                removed.push_back(entry.first);
                break;
            }
        }
    }
    // Determine the entire subtree before deleting any parent pointers.
    for (const auto& key : removed)
    {
        m_Actors.erase(key);
    }
}

void Scene_graph::Clear()
{
    RequireMutable();
    m_Actors.clear();
}

void Scene_graph::BeginSync()
{
    RequireMutable();
    ++m_Revision;
}

void Scene_graph::EndSync()
{
    RequireMutable();
    std::vector<std::string> stale;
    for (const auto& entry : m_Actors)
    {
        bool keep = true;
        for (const Actor* node = entry.second.get(); node; node = node->m_Parent)
        {
            if (node->m_Seen != m_Revision)
            {
                keep = false;
                break;
            }
        }
        if (!keep)
        {
            stale.push_back(entry.first);
        }
    }
    for (const auto& name : stale)
    {
        m_Actors.erase(name);
    }
}

ActorTransform Scene_graph::WorldTransform(const Actor& actor) const
{
    ActorTransform result = actor.m_Local;
    for (const Actor* parent = actor.m_Parent; parent; parent = parent->m_Parent)
    {
        result.x = parent->m_Local.x + result.x * parent->m_Local.scale;
        result.y = parent->m_Local.y + result.y * parent->m_Local.scale;
        result.height = parent->m_Local.height + result.height * parent->m_Local.scale;
        result.scale *= parent->m_Local.scale;
    }
    return result;
}

bool Scene_graph::VisibleInHierarchy(const Actor& actor) const
{
    for (const Actor* node = &actor; node; node = node->m_Parent)
    {
        if (!node->Visible())
        {
            return false;
        }
    }
    return true;
}

void Scene_graph::Draw(Renderer& renderer, float time) const
{
    struct Entry
    {
        const Actor* actor;
        ActorTransform transform;
    };

    std::vector<Entry> queue;
    for (const auto& entry : m_Actors)
    {
        if (VisibleInHierarchy(*entry.second))
        {
            queue.push_back({entry.second.get(), WorldTransform(*entry.second)});
        }
    }
    std::sort(queue.begin(),
              queue.end(),
              [](const Entry& a, const Entry& b)
              {
                  if (a.actor->Layer() != b.actor->Layer())
                  {
                      return a.actor->Layer() < b.actor->Layer();
                  }
                  const double aDepth = a.transform.x + a.transform.y;
                  const double bDepth = b.transform.x + b.transform.y;
                  if (a.actor->Layer() == ActorLayer::Object && aDepth != bDepth)
                  {
                      return aDepth < bDepth;
                  }
                  if (a.actor->Layer() == ActorLayer::Object && a.transform.x != b.transform.x)
                  {
                      return a.transform.x < b.transform.x;
                  }
                  return a.actor->Id() < b.actor->Id();
              });

    m_Drawing = true;
    try
    {
        for (const auto& entry : queue)
        {
            if (entry.actor->Layer() >= ActorLayer::UI)
            {
                renderer.BeginOverlay();
            }
            entry.actor->Draw(renderer, entry.transform, time);
        }
    }
    catch (...)
    {
        m_Drawing = false;
        throw;
    }
    m_Drawing = false;
}
