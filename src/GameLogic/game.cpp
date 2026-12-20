#include "game.h"
#include "effects.h"

#include <algorithm>

bool lineCircleIntersection(Point start, Point end, Point circle, float radius, Point& intersection) {
    float dx = end.x - start.x;
    float dy = end.y - start.y;
    if (dx==0 && dy==0) return false;

    float xdif = start.x - circle.x;
    float ydif = start.y - circle.y;

    float alfa = dx*dx + dy*dy;
    float beta = dx*xdif + dy*ydif;
    float gamma = xdif*xdif + ydif*ydif - radius*radius;
    // alfa t^2 + 2*beta t + gamma = 0 

    float D = beta*beta - alfa*gamma;
    if (D < 0) return false;
    D = sqrtf(D);

    float t = (-beta + D)/alfa;
    if (t>=0 && t<=1) {
        intersection.x = start.x + dx*t;
        intersection.y = start.y + dy*t;
        return true;
    }
    t = (-beta - D)/alfa;
    if (t>=0 && t<=1) {
        intersection.x = start.x + dx*t;
        intersection.y = start.y + dy*t;
        return true;
    }

    return false;
}

std::tuple<Item*, int, float> nearestItem(const Point& p) {
    Item* obj = NULL;
    int minidx = -1;
    float mindist = INFINITY;
    int idx = -1;
    for (auto it=gamestate.currentLevel.objects.begin(); it!=gamestate.currentLevel.objects.end(); it++) {
        idx++;
        if (!(*it)->active || (*it)->gentype!=ITEM) continue;
        Item* cur = (Item*) (*it);
        if (!cur->onFloor) continue;
        float dx = p.x - cur->position.x;
        float dy = p.y - cur->position.y;
        float dist = dx*dx + dy*dy;
        if (dist < mindist) {
            mindist = dist;
            obj = cur;
            minidx = idx;
        }
    }
    return {obj, minidx, sqrtf(mindist)};
}

Object* collide(Entity *obj, const Point& p, const Vector2& direction) {
    for (auto it=gamestate.currentLevel.objects.begin(); it!=gamestate.currentLevel.objects.end(); it++) {
        if (*it == obj || !(*it)->active) continue;
        if ((*it)->collidable && (*it)->intersects(p)) {
            (*it)->collidecallback(obj, p, direction);
            return (*it);
        }
    }
    return NULL;
}

Object* collideCircle(Entity *obj, const Point& circle, float radius, const Vector2& direction) {
    Point p;
    for (auto it=gamestate.currentLevel.objects.begin(); it!=gamestate.currentLevel.objects.end(); it++) {
        if (*it == obj || !(*it)->active) continue;
        if ((*it)->collidable && (*it)->intersectsCircle(circle, radius, p)) {
            (*it)->collidecallback(obj, p, direction);
            return (*it);
        }
    }
    return NULL;
}

Vector2 reflect(const Vector2&  v, const Vector2&  normal) {
    float dot = v.x*normal.x + v.y*normal.y;
    return {v.x - 2*dot*normal.x, v.y - 2*dot*normal.y};
}

static Object* intersect(const Point& p, Object* ignore) {
    for (auto it=gamestate.currentLevel.objects.begin(); it!=gamestate.currentLevel.objects.end(); it++) {
        if (*it == ignore || !(*it)->active) continue;
        if (!(*it)->opaque && (*it)->intersects(p)) return *it;
    }
    return NULL;
}

void raycastLimitedReflections(IntersectInfo& result,Point start, float angle, float initialstep, Object* ignore, float limit) {
    result.distance = 0;
    result.points.clear();
    result.ptr = NULL;
    initialstep = std::max(1.0f, initialstep);
    float step = initialstep;
    int stepcount = 1;
    int stepchangecount = 200;

    float initial_dx = cosf(angle/180 * PI)*step;
    float initial_dy = sinf(angle/180 * PI)*step;

    float dx = initial_dx;
    float dy = initial_dy;

    Object* intobj = NULL;
    int reflections = 0;
    

    while (true) {
        intobj = intersect(start, ignore);
        if (intobj) {
            // if (intobj->opaque) continue;
            if (intobj->reflects && reflections < gamestate.MAX_REFLECTIONS) {
                Vector2 r = reflect({dx, dy}, intobj->normal);
                initial_dx = r.x; initial_dy = r.y;
                ignore = intobj;
                intobj = NULL;
                result.points.push_back(start);
                start.x += 2*dx;
                start.y += 2*dy;
                reflections++;
                dx = initial_dx;
                dy = initial_dy;
                step = initialstep;
                stepcount = 1;
            } else break;
        }
        start.x += dx;
        start.y += dy;
        result.distance += step;
        stepcount++;
        if (result.distance >= limit) {
            result.points.push_back(start);
            break;
        }
        if (stepcount%stepchangecount == 0) {
            step = (1 + (float)stepcount/(float)stepchangecount/2.f)*initialstep;
            dx = (1 + (float)stepcount/(float)stepchangecount/2.f)*initial_dx;
            dy = (1 + (float)stepcount/(float)stepchangecount/2.f)*initial_dy;
        }

        if (start.x >= gamestate.currentLevel.MapXf) {
            result.points.push_back({gamestate.currentLevel.MapXf, start.y});
            break;
        } else if (start.x < 0) {
            result.points.push_back({0, start.y});
            break;
        }
        if (start.y >= gamestate.currentLevel.MapYf) {
            result.points.push_back({start.x, gamestate.currentLevel.MapYf});
            break;
        } else if (start.y < 0) {
            result.points.push_back({start.x, 0});
            break;
        }
    }
    if (intobj) {
        // result.type = intobj->type;
        result.points.push_back(start);
    }
    result.ptr = intobj;
}

Point projectToMap(const Point& p) {
    return {p.x + gamestate.camera.x, p.y + gamestate.camera.y};
}

void update(const GameInput& input) {
    auto& level = gamestate.currentLevel;
    for (auto it = level.projects.begin(); it != level.projects.end();) {
        auto* projectile = *it;
        if (projectile->finished) {
            it = level.projects.erase(it);
            MManager::destroy(projectile);
        } else {
            if (projectile->active) projectile->update();
            ++it;
        }
    }

    if (auto* player = level.player) {
        const float k = 1.2f;
        const Point center = {gamestate.WinXf / 2, gamestate.WinYf / 2};
        gamestate.camera = (k * player->position + gamestate.camera + input.mouse) / (1 + k) - center;
        player->move = input.move;
        if (player->pickCooldown) {
            --player->pickCooldown;
        } else if (input.pick) {
            player->pickItem();
            player->pickCooldown = TICK / 3;
        }
        player->aimTarget = projectToMap(input.mouse);
        player->use_item = input.use;
        player->update();
    } else {
        gamestate.camera = gamestate.camera + input.move;
    }

    int enemies = 0;
    for (auto* object : level.objects) {
        if (!object->active || object == level.player) continue;
        object->update();
        if (object->type == ENEMY && static_cast<Enemy*>(object)->alive) ++enemies;
    }
    if (!enemies) gamestate.levelComplete = true;

    for (auto it = level.effects.begin(); it != level.effects.end();) {
        auto* effect = *it;
        if (effect->finished()) {
            it = level.effects.erase(it);
            MManager::destroy(effect);
        } else {
            effect->update();
            ++it;
        }
    }

    tickcount = (tickcount + 1) % (120 * TICK);
}
