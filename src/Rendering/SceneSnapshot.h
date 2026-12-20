#pragma once

#include "definitions.h"

#include <mutex>
#include <optional>

struct SceneObstacle {
    Poly body{};
    Vector2 normal{};
    ObjType type = UNKNOWN;
    std::string text;
    Vector2 textOffset{};
    int fontSize = 0;
    Color textColor{};
};

struct SceneLayout {
    std::vector<SceneObstacle> obstacles;
    std::vector<size_t> obstacleIndices;
    std::vector<size_t> actorIndices;
    std::vector<ConnectedPoint> navPoints;
    std::string name;
    Vector2 mapSize{};
};

struct SceneObjectFlags {
    bool blocksView = false;
    bool visible = false;
};

struct SceneRay {
    size_t firstPoint = 0;
    size_t pointCount = 0;
};

struct SceneActor {
    ObjType type = UNKNOWN;
    SceneObjectFlags flags;
    Poly body{}, drawBody{};
    Point position{}, target{}, viewOrigin{};
    Vector2 direction{};
    float radius = 0;
    Color color{}, viewColor{};
    Texture texture{};
    bool alive = false;
    bool punching = false;
    size_t firstRay = 0;
    size_t rayCount = 0;
};

struct ScenePlayer {
    Poly body{};
    Point position{};
    Texture texture{};
    Color color{}, viewColor{}, aroundColor{};
    float angle = 0;
    float halfView = 0;
    float viewLength = 0;
    float viewAround = 0;
    bool alive = false;
    bool punching = false;
};

struct SceneAmmo {
    int rounds;
    int spare;
    float cooldown;
    bool reloading;
};

struct SceneProjectile {
    Point position;
    Vector2 direction;
    float radius;
    Color color;
    bool bullet;
};

struct SceneShard {
    Point position;
    Color color;
};

struct SceneSnapshot {
    std::shared_ptr<const SceneLayout> layout;
    Point camera{};
    int width = 0, height = 0, maxReflections = 0;
    bool paused = false, complete = false, showNav = false;
    double updateMs = 0, captureMs = 0;
    std::optional<ScenePlayer> player;
    std::optional<SceneAmmo> ammo;
    std::vector<SceneObjectFlags> obstacleFlags;
    std::vector<SceneActor> actors;
    std::vector<SceneRay> enemyRays;
    std::vector<Point> rayPoints;
    std::vector<SceneProjectile> projectiles;
    std::vector<SceneShard> shards;
};

// One producer and one consumer. The consumer keeps its snapshot until its next acquire.
class SceneFrames {
public:
    void resetLayout();
    void publish(const GameState& state, double updateMs);
    const SceneSnapshot& acquireLatest();

private:
    std::array<SceneSnapshot, 3> buffers;
    std::shared_ptr<const SceneLayout> layout;
    std::mutex indices;
    int published = 0;
    int reading = -1;
};
