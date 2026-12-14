#pragma once

#include <Scene.h>
#include <cstdint>
#include <vector>

class RayTracer
{
public:
    explicit RayTracer(const Scene& scene) : m_Scene(scene) {}

    /* Renders the scene to an RGB buffer (3 bytes per pixel, top row first).
       samples = k shoots k x k rays per pixel (uniform grid inside the pixel) and averages their colors;
       the default (1) shoots one ray through the pixel center */
    void Render(int width, int height, std::vector<uint8_t>& rgb, int samples = 1) const;

    /* Closest intersection of a ray with every object in the scene */
    HitInfo Intersect(const Ray& ray) const;

    /* Color seen along a ray */
    glm::vec3 Trace(const Ray& ray, int depth) const;

private:
    /* Ray through the image position (x, y) in pixel units (pixel (px, py) has its center at px + 0.5, py + 0.5) */
    Ray PrimaryRay(float x, float y, int width, int height) const;

    /* Phong illumination of an opaque surface point */
    glm::vec3 Shade(const HitInfo& hit, const Ray& ray) const;

    /* Shadow term S_i: false when an object lies between the point and the light */
    bool Visible(const Light& light, const glm::vec3& point, const glm::vec3& normal) const;

    /* Color of a ray refracted into a transparent sphere, through it and out the other side */
    glm::vec3 TraceRefraction(const Ray& ray, const HitInfo& hit, int depth) const;

    /* Unit vector from a surface point towards the light */
    static glm::vec3 DirectionToLight(const Light& light, const glm::vec3& point);

    /* Is the point inside the spotlight cone? (always true for directional lights) */
    static bool InsideCone(const Light& light, const glm::vec3& point);

    const Scene& m_Scene;
};
