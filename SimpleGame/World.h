#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <utility>
#include "Renderer.h"
#include "PlayerState.h"
#include "Scene_graph.h"

// Generated terrain is deterministic. Persistence and NPC simulation come later.
class World
{
public:
    World();
    void Update(float seconds, float screenX, float screenY, int width, int height);
    void Draw(Renderer& renderer, float time);
    void ChangeZoom(float factor);
    void ResetView();
    void SetSeed(std::uint64_t seed);

    std::uint64_t Seed() const
    {
        return m_WorldSeed;
    }

    void ToggleGrid()
    {
        m_Grid = !m_Grid;
    }

    void Interact();
    void Choose(int choice);
    void ToggleJournal();
    bool ClosePanel();

    double PlayerX() const
    {
        return m_PlayerX;
    }

    double PlayerY() const
    {
        return m_PlayerY;
    }

    float Zoom() const
    {
        return m_Zoom;
    }

    size_t LoadedChunks() const
    {
        return m_Chunks.size();
    }

private:
    static const int ChunkSize = 8;
    enum class Prop
    {
        None,
        Tree,
        Rock,
        House,
        Fire,
        Villager
    };

    struct Tile
    {
        bool road;
        float variation;
        Prop prop;
    };

    using Coord = std::int64_t;
    using Key = std::pair<Coord, Coord>;
    using Chunk = std::array<Tile, ChunkSize * ChunkSize>;
    static Coord ChunkAt(double position);
    Tile Generate(Coord x, Coord y) const;
    std::uint64_t Hash(Coord x, Coord y) const;
    bool CanStand(double x, double y) const;
    Point2 Project(double x, double y, float height, const Renderer& r) const;
    void DrawProp(Renderer& r,
                  Point2 p,
                  Prop prop,
                  float variation,
                  float time,
                  bool player,
                  float emission,
                  float actorScale = 1) const;
    void BuildProp(Renderer& r,
                   Point2 p,
                   float scale,
                   Prop prop,
                   float variation,
                   float time,
                   bool player,
                   float emission) const;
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

    struct Target
    {
        Key key = Key(0, 0);
        Prop prop = Prop::None;
    };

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

    struct Enemy
    {
        unsigned int id;
        double x, y;
        float health, maximumHealth;
        float speed;
        float attackTimer = 2;
        bool boss = false;
    };

    struct Projectile
    {
        double x, y, dx, dy;
        float remaining, damage;
        std::uint64_t actorId = Actor::NextId();
    };

    enum class DropKind
    {
        Crystal,
        Upgrade,
        Healing
    };

    struct Drop
    {
        double x, y;
        DropKind kind;
        int amount;
        float age = 0;
        bool attracted = false;
        std::uint64_t actorId = Actor::NextId();
    };

    struct DangerZone
    {
        double x, y;
        float radius, remaining, duration;
        std::uint64_t actorId = Actor::NextId();
    };

    void RestartLevel();
    void UpdateCombat(float seconds);
    void RebuildPaths();
    bool ClearShot(double ax, double ay, double bx, double by) const;
    void SpawnEnemy();
    void AddExperience(int amount);
    void HurtPlayer(float damage);
    void DrawRange(Renderer& r, const ActorTransform& transform, float radius, Color color) const;
    void DrawDanger(Renderer& r, const DangerZone& zone, const ActorTransform& transform) const;
    void DrawDrop(Renderer& r, const Drop& drop, const ActorTransform& transform, float time) const;
    void DrawEnemy(Renderer& r, const Enemy& enemy, float actorScale = 1, float height = 0) const;
    void DrawProjectile(Renderer& r, const Projectile& shot, const ActorTransform& transform) const;
    void DrawCombatUI(Renderer& r) const;
    std::uint64_t m_WorldSeed = 0;
    std::uint64_t m_SpawnSequence = 0;
    unsigned int m_NextEnemyId = 1;
    std::vector<Enemy> m_Enemies;
    std::vector<Projectile> m_Projectiles;
    std::vector<Drop> m_Drops;
    std::vector<DangerZone> m_DangerZones;
    std::map<Key, int> m_PathDistances;
    float m_SpawnTimer = 2;
    float m_ShotTimer = 0;
    float m_PathTimer = 0;
    float m_Invulnerability = 0;
    int m_Kills = 0;
    int m_CrystalsCollected = 0;
    bool m_BossSpawned = false;
    bool m_LevelCleared = false;
    bool m_Defeated = false;
    Scene_graph m_Scene;
    Actor& PlaceActor(const std::string& name,
                      const std::string& parent,
                      ActorLayer layer,
                      ActorTransform transform,
                      Actor::DrawFunction draw = {});
    void SyncScene(Renderer& renderer);
    void DrawTerrain(Renderer& renderer,
                     const Chunk& chunk,
                     const Key& key,
                     const ActorTransform& transform) const;
};
