#include "SceneRenderer.h"
#include "GameLogic/game.h"

#include <algorithm>
#include <cstdio>
#include <limits>

namespace {

constexpr int frontRayCount = 100;
constexpr int backRayCount = 60;
constexpr size_t noSurface = std::numeric_limits<size_t>::max();

float cross(Vector2 a, Vector2 b) {
    return a.x * b.y - a.y * b.x;
}

Rectangle boundsOf(const Poly& body) {
    const float left = std::min({body.p1.x, body.p2.x, body.p3.x, body.p4.x});
    const float right = std::max({body.p1.x, body.p2.x, body.p3.x, body.p4.x});
    const float top = std::min({body.p1.y, body.p2.y, body.p3.y, body.p4.y});
    const float bottom = std::max({body.p1.y, body.p2.y, body.p3.y, body.p4.y});
    return {left, top, right - left, bottom - top};
}

float rayBodyDistance(const Poly& body, Point start, Vector2 direction, float nearest) {
    const Point vertices[] = {body.p1, body.p2, body.p4, body.p3};
    for (size_t i = 0; i < 4; ++i) {
        const auto edge = vertices[(i + 1) % 4] - vertices[i];
        const float divisor = cross(direction, edge);
        if (fabsf(divisor) < 0.00001f) continue;
        const auto offset = vertices[i] - start;
        const float alongEdge = cross(offset, direction) / divisor;
        const float alongRay = cross(offset, edge) / divisor;
        if (alongEdge >= 0 && alongEdge <= 1 && alongRay >= 0 && alongRay < nearest) {
            nearest = alongRay;
        }
    }
    return nearest;
}

float mapExitDistance(Point start, Vector2 direction, Vector2 size, float limit) {
    if (direction.x > 0) limit = std::min(limit, (size.x - start.x) / direction.x);
    if (direction.x < 0) limit = std::min(limit, -start.x / direction.x);
    if (direction.y > 0) limit = std::min(limit, (size.y - start.y) / direction.y);
    if (direction.y < 0) limit = std::min(limit, -start.y / direction.y);
    return std::max(0.0f, limit);
}

void triangle(Point a, Point b, Point c, Color color, Point camera) {
    if (cross(b - a, c - a) > 0) std::swap(b, c);
    DrawTriangle(a - camera, b - camera, c - camera, color);
}

void quad(const Poly& body, Color color, Point camera) {
    triangle(body.p1, body.p2, body.p3, color, camera);
    triangle(body.p3, body.p2, body.p4, color, camera);
}

void drawPunch(const Poly& body, Point position, Color color, Point camera) {
    const auto offset = body.p1 - body.p3;
    const auto middle = (body.p1 + body.p3) / 2;
    quad({middle, middle + offset, position, position + offset}, color, camera);
}

unsigned char hitAlpha(int hits, int base, float rate, int rays) {
    return static_cast<unsigned char>(std::min(255.0f, base + rate * hits * (255 - base) / rays));
}

void drawHud(const SceneSnapshot& scene) {
    char text[64];
    if (scene.ammo) {
        const auto& ammo = *scene.ammo;
        snprintf(text, sizeof(text), "%d/%d", ammo.rounds, ammo.spare);
        DrawText(text, scene.width - 125, scene.height - 40, 30, GREEN);
        const float cooldown = std::clamp(ammo.cooldown, 0.0f, 1.0f);
        DrawLine(scene.width - 160, scene.height - 60, scene.width - 40 - 120 * cooldown, scene.height - 60, GREEN);
        if (ammo.reloading) DrawText("RELOADING", scene.width - 180, scene.height - 100, 30, GREEN);
    }
    if (scene.player && !scene.player->alive) {
        DrawText("RESTART - R", scene.width / 2 - 300, scene.height / 2 - 20, 80, GREEN);
    } else if (scene.complete) {
        DrawText("LEVEL COMPLETED", scene.width / 2 - 350, scene.height / 2 - 40, 80, GREEN);
        DrawText("NEXT LEVEL - N", scene.width / 2 - 300, scene.height / 2 + 20, 80, GREEN);
    }
    if (scene.paused) DrawText("PAUSED", scene.width - 125, 0, 30, GREEN);
    DrawText(scene.layout->name.c_str(), 10, scene.height - 30, 20, RED);
}

} // namespace

void SceneRenderer::cast(Ray& ray, Vector2 mapSize, Point start, float angle, float limit, int reflections) {
    ray.points.clear();
    ray.surfaces.clear();
    const float radians = angle * PI / 180;
    Vector2 direction = {cosf(radians), sinf(radians)};
    size_t ignore = noSurface;
    for (;;) {
        float nearest = mapExitDistance(start, direction, mapSize, limit);
        const auto end = start + direction * nearest;
        const float left = std::min(start.x, end.x), right = std::max(start.x, end.x);
        const float top = std::min(start.y, end.y), bottom = std::max(start.y, end.y);
        const Blocker* hit = nullptr;
        for (const auto& blocker : blockers) {
            const auto& b = blocker.bounds;
            if (blocker.index == ignore || left > b.x + b.width || right < b.x ||
                top > b.y + b.height || bottom < b.y) continue;
            const float distance = rayBodyDistance(*blocker.body, start, direction, nearest);
            if (distance < nearest) {
                nearest = distance;
                hit = &blocker;
            }
        }

        start = start + direction * nearest;
        ray.points.push_back(start);
        ray.surfaces.push_back(hit ? hit->index : noSurface);
        if (!hit) break;
        ++hits[hit->index];
        if (!hit->mirror || reflections == 0) break;

        constexpr float surfaceOffset = 0.01f;
        limit -= nearest + surfaceOffset;
        if (limit <= 0) break;
        direction = reflect(direction, hit->normal);
        start = start + direction * surfaceOffset;
        ignore = hit->index;
        --reflections;
    }
}

void SceneRenderer::drawPlayer(const SceneSnapshot& scene, const ScenePlayer& player) {
    const auto camera = scene.camera;
    const auto mapSize = scene.layout->mapSize;
    frontRays.resize(frontRayCount);
    const float frontStep = 2 * player.halfView / (frontRayCount - 1);
    const float frontStart = player.angle + player.halfView;
    for (size_t i = 0; i < frontRays.size(); ++i) {
        cast(frontRays[i], mapSize, player.position, frontStart - i * frontStep,
             player.viewLength, scene.maxReflections);
    }

    const float backStep = (360 - 2 * player.halfView) / (backRayCount + 1);
    const float backStart = player.angle - player.halfView;
    const auto nearEndpoint = [&](const Ray& ray) {
        const auto offset = ray.points.front() - player.position;
        const auto length = sqrtf(offset.x * offset.x + offset.y * offset.y);
        return length > player.viewAround ? player.position + offset * (player.viewAround / length) : ray.points.front();
    };
    Point last = nearEndpoint(frontRays.back());
    for (int i = 1; i <= backRayCount; ++i) {
        cast(backRay, mapSize, player.position, backStart - i * backStep, player.viewAround, 0);
        triangle(player.position, last, backRay.points.front(), player.aroundColor, camera);
        last = backRay.points.front();
    }
    triangle(player.position, last, nearEndpoint(frontRays.front()), player.aroundColor, camera);

    for (size_t i = 1; i < frontRays.size(); ++i) {
        const auto& a = frontRays[i - 1];
        const auto& b = frontRays[i];
        triangle(player.position, a.points.front(), b.points.front(), player.viewColor, camera);
        const auto count = std::min(a.points.size(), b.points.size());
        for (size_t bounce = 1; bounce < count; ++bounce) {
            // Rays diverging at a mirror edge have no shared reflected strip.
            if (a.surfaces[bounce - 1] != b.surfaces[bounce - 1]) break;
            auto color = player.viewColor;
            color.a = static_cast<unsigned char>(std::max(0.0f, color.a - 80.0f * bounce));
            if (!color.a) break;
            triangle(a.points[bounce - 1], a.points[bounce], b.points[bounce - 1], color, camera);
            triangle(b.points[bounce - 1], a.points[bounce], b.points[bounce], color, camera);
        }
    }

    if (player.texture.id) {
        const float w = static_cast<float>(player.texture.width);
        const float h = static_cast<float>(player.texture.height);
        const auto p = player.position - (player.body.p2 - player.position) * 0.75f - camera;
        DrawTexturePro(player.texture, {0, 0, w, h}, {p.x, p.y, w * 3, h * 3},
                       {w / 2, h / 2}, player.angle, RAYWHITE);
    } else {
        quad(player.body, player.color, camera);
        if (player.punching) drawPunch(player.body, player.position, player.color, camera);
    }
}

void SceneRenderer::drawActor(const SceneSnapshot& scene, const SceneActor& actor, int hitCount) {
    if (!actor.flags.visible) return;
    const auto camera = scene.camera;
    switch (actor.type) {
    case ENEMY: {
        Color color = actor.color;
        if (actor.alive) {
            color.a = hitAlpha(hitCount, 5, 12, frontRayCount);
            Color cone = actor.viewColor;
            cone.a = color.a / 3;
            for (size_t i = 1; i < actor.rayCount; ++i) {
                const auto a = scene.enemyRays[actor.firstRay + i - 1];
                const auto b = scene.enemyRays[actor.firstRay + i];
                if (!a.pointCount || !b.pointCount) continue;
                triangle(actor.viewOrigin, scene.rayPoints[a.firstPoint], scene.rayPoints[b.firstPoint], cone, camera);
                const auto count = std::min(a.pointCount, b.pointCount);
                for (size_t bounce = 1; bounce < count; ++bounce) {
                    const float alpha = cone.a - 20.0f * bounce;
                    if (alpha <= 0) break;
                    const Color reflected = {cone.r, cone.g, cone.b, static_cast<unsigned char>(alpha)};
                    const auto* left = &scene.rayPoints[a.firstPoint];
                    const auto* right = &scene.rayPoints[b.firstPoint];
                    triangle(left[bounce - 1], left[bounce], right[bounce - 1], reflected, camera);
                    triangle(right[bounce - 1], left[bounce], right[bounce], reflected, camera);
                }
            }
        }
        quad(actor.body, color, camera);
        const auto position = actor.position - camera;
        DrawLineV(position, position + actor.radius * actor.direction, color);
        if (scene.showNav) DrawCircleV(actor.target - camera, 10, RED);
        if (actor.punching) drawPunch(actor.body, actor.position, color, camera);
        break;
    }
    case DOOR:
        quad(actor.drawBody, {240, 20, 50, hitAlpha(hitCount, 20, 4, frontRayCount + backRayCount / 2)}, camera);
        break;
    case PISTOL:
    case RIFLE:
    case SHOTGUN:
        if (actor.texture.id) {
            const auto& body = actor.body;
            const auto p = body.p2 - camera;
            DrawTexturePro(actor.texture, {0, 0, static_cast<float>(actor.texture.width), static_cast<float>(actor.texture.height)},
                           {p.x, p.y, body.p1.x - body.p2.x, body.p4.y - body.p2.y}, {}, 0, RAYWHITE);
        } else {
            quad(actor.body, {actor.color.r, actor.color.g, actor.color.b, 200}, camera);
        }
        break;
    default:
        break;
    }
}

void SceneRenderer::draw(const SceneSnapshot& scene) {
    const auto& layout = *scene.layout;
    const auto camera = scene.camera;
    const auto visibilityStart = std::chrono::steady_clock::now();
    ClearBackground(BLACK);
    DrawRectangleV(Point{} - camera, layout.mapSize, {25, 25, 25, 255});

    hits.assign(layout.obstacles.size() + scene.actors.size(), 0);
    blockers.clear();
    for (size_t i = 0; i < layout.obstacles.size(); ++i) {
        const auto& obstacle = layout.obstacles[i];
        if (scene.obstacleFlags[i].blocksView) {
            blockers.push_back({&obstacle.body, obstacle.normal, boundsOf(obstacle.body), i, obstacle.type == MIRROR});
        }
    }
    for (size_t i = 0; i < scene.actors.size(); ++i) {
        const auto& actor = scene.actors[i];
        if (actor.flags.blocksView) {
            blockers.push_back({&actor.body, {}, boundsOf(actor.body), i + layout.obstacles.size(), false});
        }
    }
    if (scene.player) drawPlayer(scene, *scene.player);
    blockers.clear();
    const double visibilityMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - visibilityStart).count();

    for (const auto& p : scene.projectiles) {
        const auto position = p.position - camera;
        DrawCircleV(position, p.radius, p.color);
        if (p.bullet) DrawLineEx(position - p.direction * 0.2f, position + p.direction * 0.2f, p.radius, p.color);
    }
    for (size_t i = 0; i < layout.obstacles.size(); ++i) {
        if (!scene.obstacleFlags[i].visible) continue;
        const auto& obstacle = layout.obstacles[i];
        const bool mirror = obstacle.type == MIRROR;
        const auto alpha = hitAlpha(hits[i], mirror ? 20 : 10, 2, frontRayCount + backRayCount / 2);
        quad(obstacle.body, mirror ? Color{213, 245, 242, alpha} : Color{181, 67, 22, alpha}, camera);
        if (!obstacle.text.empty()) {
            const auto position = obstacle.body.p2 + obstacle.textOffset - camera;
            auto color = obstacle.textColor;
            color.a = alpha;
            DrawText(obstacle.text.c_str(), position.x, position.y, obstacle.fontSize, color);
        }
    }
    for (size_t i = 0; i < scene.actors.size(); ++i) {
        drawActor(scene, scene.actors[i], hits[i + layout.obstacles.size()]);
    }
    for (const auto& shard : scene.shards) DrawRectangleV(shard.position - camera, {2, 2}, shard.color);
    if (scene.showNav) {
        for (size_t i = 0; i < layout.navPoints.size(); ++i) {
            const auto& node = layout.navPoints[i];
            const auto position = node - camera;
            DrawCircleV(position, 4, GREEN);
            for (const int next : node.connections) {
                if (next >= 0 && static_cast<size_t>(next) < layout.navPoints.size()) {
                    DrawLineV(position, layout.navPoints[next] - camera, {0, 200, 100, 250});
                }
            }
            DrawText(TextFormat("%zu", i), position.x + 5, position.y + 5, 25, {0, 150, 200, 250});
        }
    }
    drawHud(scene);
    DrawFPS(0, 0);
    DrawText(TextFormat("Update %.2f ms  Snapshot %.2f ms  View %.2f ms",
                        scene.updateMs, scene.captureMs, visibilityMs), 0, 30, 20, RED);
}
