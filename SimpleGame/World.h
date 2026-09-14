#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <utility>
#include "Renderer.h"
#include "PlayerState.h"

// Generated terrain is deterministic. Persistence and NPC simulation come later.
class World
{
public:
    void Update(float seconds, float screenX, float screenY, int width, int height);
    void Draw(Renderer& renderer, float time) const;
    void ChangeZoom(float factor);
    void ResetView();
    void ToggleGrid() { m_Grid = !m_Grid; }
    void Interact();
    void Choose(int choice);
    void ToggleJournal();
    bool ClosePanel();
    double PlayerX() const { return m_PlayerX; }
    double PlayerY() const { return m_PlayerY; }
    float Zoom() const { return m_Zoom; }
    size_t LoadedChunks() const { return m_Chunks.size(); }
private:
    static const int ChunkSize = 8;
    enum class Prop { None, Tree, Rock, House, Fire, Villager };
    struct Tile { bool road; float variation; Prop prop; };
    using Coord = std::int64_t;
    using Key = std::pair<Coord, Coord>;
    using Chunk = std::array<Tile, ChunkSize * ChunkSize>;
    static Coord ChunkAt(double position);
    static Tile Generate(Coord x, Coord y);
    static std::uint64_t Hash(Coord x, Coord y);
    bool CanStand(double x, double y) const;
    Point2 Project(double x, double y, float height, const Renderer& r) const;
    void DrawProp(Renderer& r, Point2 p, Prop prop, float variation, float time, bool player, float emission) const;
    double m_PlayerX = 4.5, m_PlayerY = 3.5;
    double m_CameraX = 4.5, m_CameraY = 3.5;
    float m_Zoom = 1.f;
    bool m_Grid = false;
    std::map<Key, Chunk> m_Chunks;
    struct ObjectState
    {
        bool gathered = false, studied = false, listened = false;
        bool helped = false, robbed = false, rested = false, repaired = false;
        int trust = 0;
    };
    struct Target { Key key = Key(0,0); Prop prop = Prop::None; };
    Target FindTarget() const;
    bool Reachable(const Key& key) const;
    const ObjectState& StateAt(const Key& key) const;
    void Record(const Key& key, const std::wstring& message);
    void DrawUI(Renderer& renderer) const;
    PlayerState m_Player;
    std::map<Key, ObjectState> m_ObjectStates;
    Target m_Interaction;
    bool m_PanelOpen = false, m_JournalOpen = false;
    std::wstring m_Notice = L"이곳에서의 선택과 감정은 당신의 삶에 흔적으로 남습니다.";
    float m_NoticeSeconds = 8;
    float m_ActionCooldown = 0;
};
