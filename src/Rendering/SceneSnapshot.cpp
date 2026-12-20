#include "SceneSnapshot.h"
#include "GameLogic/effects.h"

#include <algorithm>

namespace {

Vector2 along(float angle, float length) {
    return {cosf(angle) * length, sinf(angle) * length};
}

std::shared_ptr<const SceneLayout> captureLayout(const Level& level) {
    auto layout = std::make_shared<SceneLayout>();
    layout->name = level.name;
    layout->mapSize = {level.MapXf, level.MapYf};
    layout->navPoints = level.MapPoints;
    for (size_t i = 0; i < level.objects.size(); ++i) {
        const auto& object = *level.objects[i];
        SceneObstacle obstacle;
        obstacle.type = object.type;
        switch (object.type) {
        case MIRROR: {
            const auto& mirror = static_cast<const Mirror&>(object);
            obstacle.body = mirror.body;
            obstacle.normal = mirror.normal;
            break;
        }
        case TEXTSEGMENT: {
            const auto& text = static_cast<const TextSegment&>(object);
            obstacle.text = text.text;
            obstacle.textOffset = text.offset;
            obstacle.fontSize = text.fontsize;
            obstacle.textColor = text.textColor;
            [[fallthrough]];
        }
        case WALL:
            obstacle.body = static_cast<const Wall&>(object).body;
            break;
        case PLAYER:
            continue;
        default:
            layout->actorIndices.push_back(i);
            continue;
        }

        layout->obstacleIndices.push_back(i);
        layout->obstacles.push_back(std::move(obstacle));
    }
    return layout;
}

SceneObjectFlags flagsFor(const Object& object) {
    return {object.active && !object.opaque, object.visible};
}

void captureActor(SceneSnapshot& scene, SceneActor& actor, const Object& object) {
    actor = {};
    actor.type = object.type;
    actor.flags = flagsFor(object);
    switch (object.type) {
    case ENEMY: {
        const auto& enemy = static_cast<const Enemy&>(object);
        actor.body = {enemy.p1, enemy.p2, enemy.p3, enemy.p4};
        actor.position = enemy.position;
        actor.direction = enemy.direction;
        actor.radius = enemy.size;
        actor.punching = enemy.punching;
        actor.alive = enemy.alive;
        actor.color = enemy.selfColor;
        actor.viewColor = enemy.viewColor;
        actor.viewOrigin = enemy.viewOrigin;
        if (scene.showNav) actor.target = enemy.target;
        if (enemy.alive && enemy.intersUpdated) {
            actor.firstRay = scene.enemyRays.size();
            actor.rayCount = enemy.inters.size();
            for (const auto& ray : enemy.inters) {
                scene.enemyRays.push_back({scene.rayPoints.size(), ray.points.size()});
                scene.rayPoints.insert(scene.rayPoints.end(), ray.points.begin(), ray.points.end());
            }
        }
        break;
    }
    case DOOR: {
        const auto& door = static_cast<const Door&>(object);
        actor.body = door.body;
        const auto a = along(door.anglerad - door.dirSizeAngle, door.drawsize);
        const auto b = along(door.anglerad + door.dirSizeAngle, door.drawsize);
        actor.drawBody = {door.position + a, door.position + b, door.position - b, door.position - a};
        break;
    }
    case PISTOL:
    case RIFLE:
    case SHOTGUN: {
        const auto& firearm = static_cast<const Firearm&>(object);
        actor.flags.visible = actor.flags.visible && firearm.onFloor;
        if (!actor.flags.visible) break;
        const auto& p = firearm.position;
        const auto& b = firearm.body;
        actor.body = {p + b.p1, p + b.p2, p + b.p3, p + b.p4};
        actor.color = firearm.selfcolor;
        if (firearm.selftexture) actor.texture = *firearm.selftexture;
        break;
    }
    default:
        actor.flags = {};
        break;
    }
}

void captureFrame(SceneSnapshot& scene, const GameState& state) {
    const auto& level = state.currentLevel;
    scene.camera = state.camera;
    scene.width = state.WinX;
    scene.height = state.WinY;
    scene.maxReflections = std::max(0, state.MAX_REFLECTIONS);
    scene.paused = state.pause;
    scene.complete = state.levelComplete;
    scene.showNav = level.cheats.see_MP;
    scene.player.reset();
    scene.ammo.reset();
    if (const auto* player = level.player) {
        const auto* texture = TM::GetT(TM::TPlayer);
        scene.player = ScenePlayer{
            {player->p1, player->p2, player->p3, player->p4}, player->position,
            texture ? *texture : Texture{}, player->selfcolor, player->viewColor,
            player->viewAroundColor, player->angle, player->hview, player->viewLength,
            player->viewAround, player->alive, player->punching
        };
        if (player->selfitem >= 0 && static_cast<size_t>(player->selfitem) < level.objects.size()) {
            const auto* item = static_cast<const Item*>(level.objects[player->selfitem]);
            if (item->subgentype == FIREARM) {
                const auto* gun = static_cast<const Firearm*>(item);
                const float cooldown = gun->delay > 0 ? gun->delay_tick / (TICK * gun->delay) : 0;
                scene.ammo = SceneAmmo{gun->rounds, gun->extrarounds, cooldown, gun->reloading};
            }
        }
    }

    scene.obstacleFlags.clear();
    for (const auto i : scene.layout->obstacleIndices) {
        scene.obstacleFlags.push_back(flagsFor(*level.objects[i]));
    }
    scene.actors.resize(scene.layout->actorIndices.size());
    scene.enemyRays.clear();
    scene.rayPoints.clear();
    for (size_t i = 0; i < scene.actors.size(); ++i) {
        captureActor(scene, scene.actors[i], *level.objects[scene.layout->actorIndices[i]]);
    }

    scene.projectiles.clear();
    for (const auto* projectile : level.projects) {
        if (projectile->finished || !projectile->visible) continue;
        if (projectile->type == BULLET) {
            const auto* bullet = static_cast<const Bullet*>(projectile);
            Color color = bullet->selfcolor;
            color.a = 255;
            scene.projectiles.push_back({bullet->position, bullet->direction, bullet->hitCircleSize, color, true});
        } else {
            const auto* punch = static_cast<const Punch*>(projectile);
            const float remaining = 1 - static_cast<float>(punch->tick) / punch->tickdurancy;
            const auto alpha = static_cast<unsigned char>(50 * std::clamp(remaining, 0.0f, 1.0f));
            scene.projectiles.push_back({punch->position, {}, punch->hitCircleSize, {5, 5, 40, alpha}, false});
        }
    }

    scene.shards.clear();
    for (const auto* effect : level.effects) {
        const auto* glass = static_cast<const Effect_Glassbreak*>(effect);
        const float traveled = glass->tick * glass->speed / (TICK * glass->length);
        Color color = glass->selfcolor;
        color.a = 255;
        for (const auto& direction : glass->debris) {
            scene.shards.push_back({glass->start + direction * traveled, color});
        }
    }
}

} // namespace

void SceneFrames::resetLayout() {
    layout.reset();
}

void SceneFrames::publish(const GameState& state, double updateMs) {
    const auto start = std::chrono::steady_clock::now();
    int write = 0;
    {
        const std::lock_guard<std::mutex> lock(indices);
        while (write == published || write == reading) ++write;
    }

    if (!layout) layout = captureLayout(state.currentLevel);
    auto& frame = buffers[write];
    frame.layout = layout;
    captureFrame(frame, state);
    frame.updateMs = updateMs;
    frame.captureMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();

    const std::lock_guard<std::mutex> lock(indices);
    published = write;
}

const SceneSnapshot& SceneFrames::acquireLatest() {
    const std::lock_guard<std::mutex> lock(indices);
    reading = published;
    return buffers[reading];
}
