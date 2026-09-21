#include "stdafx.h"
#include "Actor.h"
#include <atomic>
#include <utility>

Actor::Actor(std::string name) : m_Name(std::move(name)), m_Id(NextId())
{
}

std::uint64_t Actor::NextId()
{
    static std::atomic<std::uint64_t> next{1};
    return next.fetch_add(1, std::memory_order_relaxed);
}

void Actor::Draw(Renderer& renderer, const ActorTransform& world, float time) const
{
    if (m_Draw)
    {
        m_Draw(renderer, world, time);
    }
}
