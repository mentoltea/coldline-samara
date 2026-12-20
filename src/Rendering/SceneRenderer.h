#pragma once

#include "SceneSnapshot.h"

class SceneRenderer {
public:
    void draw(const SceneSnapshot& scene);

private:
    struct Ray {
        std::vector<Point> points;
        std::vector<size_t> surfaces;
    };

    struct Blocker {
        const Poly* body;
        Vector2 normal;
        Rectangle bounds;
        size_t index;
        bool mirror;
    };

    // These work vectors belong exclusively to the render thread.
    std::vector<Blocker> blockers;
    std::vector<int> hits;
    std::vector<Ray> frontRays;
    Ray backRay;

    void cast(Ray& ray, Vector2 mapSize, Point start, float angle, float limit, int reflections);
    void drawPlayer(const SceneSnapshot& scene, const ScenePlayer& player);
    void drawActor(const SceneSnapshot& scene, const SceneActor& actor, int hitCount);
};
