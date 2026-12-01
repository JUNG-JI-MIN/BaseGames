#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <utility>
#include "Renderer.h"
#include "PlayerState.h"
#include "Scene_graph.h"
#include "Society.h"

// Deterministic terrain and session-local society simulation share one persistent world across lives.
class World
{
public:
    World();
    std::string
    MonitorSnapshot(const std::string& worldId, const std::string& sessionId, std::uint64_t sequence) const;
    void Update(float seconds, float screenX, float screenY, int width, int height);
    void Draw(Renderer& renderer, float time);
    void ChangeZoom(float factor);
    void ResetView();
    void TogglePK();
    void ToggleHunting();
    void AttackNpc();
    void CycleNpc();
    void ToggleSociety();
    void WorkNearby();
    void SendLetter();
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
    bool m_PlayerMoving = false;
    float m_PlayerFacing = 0;
    void InitializeSociety();
    static constexpr int TownCount = 7;
    static constexpr double TownRadius = 16;
    void InitializeSettlements();
    void GenerateVillageLayout(int town);
    void DrawSettlementHouse(Renderer& renderer,
                             const NpcHouse& house,
                             const ActorTransform& transform,
                             bool repaired) const;
    void EnsureHome(SocietyNpc& npc);
    int NearestTown(double x, double y) const;
    int ActivitySite(const SocietyNpc& npc, int kind) const;
    int VacantHouse(int town, int person = 0) const;
    bool OnIntertownRoad(double x, double y) const;
    std::vector<int> TownRoute(int start, int finish) const;
    bool BuildNpcRoute(SocietyNpc& npc);
    void UpdateRegion(float seconds);
    void UpdateRegionalLife(float seconds);
    void OfferExpeditionGoal(SocietyNpc& npc,
                             const std::function<void(NpcGoal, float, double, double, int)>& offer);
    bool ExecuteExpedition(SocietyNpc& npc);
    void UpdateTownPolitics(float seconds);
    float TownAffinity(const SocietyNpc& npc, int town) const;
    void QueueTownMessage(
        int origin, int destination, int kind, int subject = 0, int author = 0, double evidenceTime = 0);
    void OfferRegionalGoals(SocietyNpc& npc,
                            const std::function<void(NpcGoal, float, double, double, int)>& offer);
    bool ExecuteRegionalActivity(SocietyNpc& npc);
    void ReleaseMigration(SocietyNpc& npc);
    void UpdateSociety(float seconds);
    void StepNpc(SocietyNpc& npc, float seconds);
    void MarkNpcWork(SocietyNpc& npc);
    void MarkNpcAttack(SocietyNpc& npc, double x, double y, bool ranged);
    bool StepNpcWildlife(SocietyNpc& npc, float seconds);
    void ApproachWildlife(SocietyNpc& npc, double x, double y, float seconds);
    void DecideNpc(SocietyNpc& npc);
    void EnsureFarm(SocietyNpc& npc);
    void UpdateVillageLife(float seconds);
    void OfferVillageGoals(SocietyNpc& npc,
                           const std::function<void(NpcGoal, float, double, double, int)>& offer);
    std::pair<double, double> Workplace(int town, Profession job) const;
    SocietyNpc* SupplierFor(const SocietyNpc& merchant);
    bool ExecuteVillageActivity(SocietyNpc& npc);
    void WorkFarm(SocietyNpc& npc);
    void TradeAtProducer(SocietyNpc& merchant);
    void SupplyMarket(SocietyNpc& npc);
    void SyncVillageScene(Renderer& renderer);
    static const wchar_t* CropName(CropPhase phase);
    std::pair<double, double> NpcRestPosition(const SocietyNpc& npc) const;
    bool MoveNpc(SocietyNpc& npc, float seconds);
    void Remember(SocietyNpc& npc, NpcMemory memory);
    void Crime(int offender, SocietyNpc& victim);
    void NpcDied(SocietyNpc& npc, int killer);
    void CreateHeir();
    void NewLife();
    void SocietyEvent(const std::string& kind,
                      int actor,
                      int target,
                      const std::wstring& text,
                      double x,
                      double y,
                      bool publicNews = false);
    SocietyNpc* Npc(int id);
    const SocietyNpc* Npc(int id) const;
    int NearestNpc(double range) const;
    int TownAt(double x, double y) const;
    void ChooseNpc(int choice);
    void DrawSocietyUI(Renderer& renderer) const;
    void SyncSocietyScene(Renderer& renderer);
    void DrawNpc(Renderer& renderer, const SocietyNpc& npc, const ActorTransform& transform) const;
    void DrawNpcWork(Renderer& renderer, const SocietyNpc& npc, const ActorTransform& transform) const;
    void DrawNpcAttack(Renderer& renderer, const SocietyNpc& npc, const ActorTransform& transform) const;
    static const wchar_t* JobName(Profession job);
    static const wchar_t* GoalName(NpcGoal goal);
    std::vector<SocietyNpc> m_Npcs;
    std::array<Settlement, TownCount> m_Towns;
    std::vector<ResourceSite> m_Sites;
    std::vector<FarmPlot> m_Farms;
    std::vector<NpcHouse> m_Houses;
    std::vector<std::pair<int, int>> m_Roads;
    std::deque<TownMessage> m_Messages;
    unsigned int m_NextMessageId = 1;
    float m_RegionAccumulator = 0, m_PoliticsIn = 0, m_DispatchIn = 8;
    std::deque<std::wstring> m_SocietyNews;
    std::deque<std::wstring> m_RegionalNews;
    std::map<int, NpcRelationship> m_PlayerRelations;
    double m_SocietyTime = 0;
    float m_SocietyLogIn = 0;
    double m_SocietyCpuMs = 0;
    int m_SocietyFineSteps = 0, m_SocietyCoarseSteps = 0;
    bool m_SocietyReady = false, m_PK = false, m_SocietyPanel = false, m_HeirPending = false;
    int m_SelectedNpc = 0, m_TalkingNpc = 0, m_PlayerPersonId = 1, m_NextPersonId = 100;
    int m_LifeNumber = 1;
    float m_PlayerAttackIn = 0;
    static const int ChunkSize = 20;
    Color TownTint(int town) const;
    int TownTechnology(int town) const;
    bool RiverAt(double x, double y) const;
    double RiverCenter(int axis, double position) const;
    int BoundaryTown(std::int64_t x, std::int64_t y) const;
    void DrawBoundary(Renderer& renderer, int town, bool alongX, const ActorTransform& at) const;
    enum class Prop
    {
        None,
        Tree,
        Rock,
        House,
        Fire,
        Villager,
        Wall
    };

    struct Tile
    {
        bool road;
        float variation;
        Prop prop;
        bool water = false, bridge = false;
        float offsetX = 0, offsetY = 0, scale = 1;
    };

    using Coord = std::int64_t;
    using Key = std::pair<Coord, Coord>;
    using Chunk = std::array<Tile, ChunkSize * ChunkSize>;
    std::map<Key, int> m_HouseTiles;
    std::multimap<Key, int> m_FarmChunks;
    std::map<Key, int> m_VillagePaths;
    std::string FarmTerrainKey(const Key& chunk) const;
    static Coord ChunkAt(double position);
    Tile Generate(Coord x, Coord y, bool visual = true) const;
    std::uint64_t Hash(Coord x, Coord y) const;
    float TerrainNoise(double x, double y, int salt) const;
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

    // Keep these IDs aligned with the append-only species_index in mob_catalog.json.
    enum class AnimalSpecies
    {
        Wolf = 0,
        Bear = 1,
        Boar = 2,
        Fox = 3,
        Deer = 4,
        Rabbit = 5,
        Goat = 6
    };

    enum class AnimalBehavior
    {
        Idle,
        Wander,
        Chase,
        Flee
    };

    struct AnimalDefinition
    {
        const char* id;
        const char* role;
        const wchar_t* name;
        float health, walkSpeed, runSpeed, radius, damage, awareness;
        bool dangerous;
    };

    struct Enemy
    {
        unsigned int id;
        double x, y;
        float health, maximumHealth;
        float speed;
        float attackTimer = 2;
        bool boss = false;
        AnimalSpecies species = AnimalSpecies::Wolf;
        AnimalBehavior behavior = AnimalBehavior::Idle;
        double homeX = 0, homeY = 0, destinationX = 0, destinationY = 0;
        double animationSeconds = 0;
        float thinkIn = 0, provoked = 0, facing = 0;
        bool moving = false, running = false;
        unsigned int decisions = 0;
        int wildlifeTown = -1, personTarget = 0, provoker = 0;
        unsigned int animalTarget = 0;
        float perceiveIn = 0, hitFlash = 0, updateTime = 0, preyHuntIn = 0;
        bool returningHome = false;
    };

    static const AnimalDefinition& Animal(AnimalSpecies species);
    static const char* AnimalBehaviorId(AnimalBehavior behavior);
    bool AnimalHostile(const Enemy& enemy) const;
    Enemy* FindAnimal(unsigned int id);
    void UpdateWildlife(float seconds);
    void SpawnHuntingGroundAnimals(int town);
    void ChooseAnimalTarget(Enemy& enemy);
    void DamageAnimal(Enemy& enemy, float damage, int attacker);
    void UpdateAnimal(Enemy& enemy, float seconds);
    void MoveAnimal(Enemy& enemy, double targetX, double targetY, float speed, float seconds);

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
        Healing,
        GameLoot
    };

    struct Drop
    {
        double x, y;
        DropKind kind;
        int amount;
        float age = 0;
        bool attracted = false;
        std::uint64_t actorId = Actor::NextId();
        int owner = 0, meat = 0;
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
    std::uint64_t m_AnimalSpawnSequence = 0;
    bool m_Hunting = false;
    unsigned int m_NextEnemyId = 1;
    std::vector<Enemy> m_Enemies;
    std::vector<Projectile> m_Projectiles;
    std::vector<Drop> m_Drops;
    std::vector<DangerZone> m_DangerZones;
    std::map<Key, int> m_PathDistances;
    std::array<float, TownCount> m_HuntingGroundSpawnIn{};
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
