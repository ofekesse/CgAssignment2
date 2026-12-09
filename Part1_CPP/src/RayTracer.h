#pragma once

#include <Scene.h>
#include <cstdint>
#include <vector>

class RayTracer
{
public:
    explicit RayTracer(const Scene& scene) : m_Scene(scene) {}

    /* Renders the scene to an RGB buffer (3 bytes per pixel, top row first) */
    void Render(int width, int height, std::vector<uint8_t>& rgb) const;

    /* Closest intersection of a ray with every object in the scene */
    HitInfo Intersect(const Ray& ray) const;

    /* Color seen along a ray */
    glm::vec3 Trace(const Ray& ray, int depth) const;

private:
    /* Ray through the center of pixel (px, py) */
    Ray PrimaryRay(int px, int py, int width, int height) const;

    const Scene& m_Scene;
};
