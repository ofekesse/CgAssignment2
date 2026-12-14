#pragma once

#include "Camera.h"
#include <glm/glm.hpp>
#include <string>
#include <vector>

/* A ray: origin + t (how many steps does the ray travel till it hits something) * direction (direction is kept normalized) */
struct Ray
{
    glm::vec3 origin;
    glm::vec3 direction;

    Ray(const glm::vec3& o, const glm::vec3& d) : origin(o), direction(glm::normalize(d)) {}
    glm::vec3 At(float t) const { return origin + t * direction; }
};

/* Phong material. Type decides how the surface is shaded */
enum class MaterialType { Opaque, Reflective, Transparent };

struct Material
{
    glm::vec3 ambient = glm::vec3(0.0f);   // Ka
    glm::vec3 diffuse = glm::vec3(0.0f);   // Kd
    glm::vec3 specular = glm::vec3(0.7f);  // Ks (0.7 for all objects)
    float shininess = 1.0f;                // Phong exponent n
    MaterialType type = MaterialType::Opaque;
};

class Object;

/* Information about the closest intersection of a ray with the scene */
struct HitInfo
{
    bool hit = false;
    float t = 0.0f;
    glm::vec3 point = glm::vec3(0.0f);
    glm::vec3 normal = glm::vec3(0.0f);  // unit normal, always facing against the ray
    bool inside = false;                 // true when the ray started inside a sphere
    const Object* object = nullptr;
};

/* Base class of all scene geometry */
class Object
{
public:
    Material material;
    virtual ~Object() = default;
    /* Returns the smallest t > eps along the ray, or a negative value for no hit */
    virtual float Intersect(const Ray& ray) const = 0;
    /* Outward unit normal at a point on the surface */
    virtual glm::vec3 NormalAt(const glm::vec3& p) const = 0;
    /* Surface diffuse/ambient base color at a point (planes use a checkerboard) */
    virtual glm::vec3 ColorAt(const glm::vec3& p) const { return material.diffuse; }
    virtual bool IsSphere() const { return false; }
};

class Sphere : public Object
{
public:
    glm::vec3 center;
    float radius;
    Sphere(const glm::vec3& c, float r) : center(c), radius(r) {}
    float Intersect(const Ray& ray) const override;
    /* Far intersection (used when a refracted ray travels inside the sphere) */
    float IntersectFar(const Ray& ray) const;
    glm::vec3 NormalAt(const glm::vec3& p) const override { return glm::normalize(p - center); }
    bool IsSphere() const override { return true; }
};

class Plane : public Object
{
public:
    float checkerScale = 0.5f;  // side of one checkerboard square (scaleParameter of the assignment code)
    glm::vec3 n;  // normalized (a, b, c)
    float d;      // plane: n.p + d = 0 (d is scaled by the normalization)
    Plane(const glm::vec3& abc, float dd);
    float Intersect(const Ray& ray) const override;
    glm::vec3 NormalAt(const glm::vec3&) const override { return n; }
    glm::vec3 ColorAt(const glm::vec3& p) const override;
};

/* Light source: directional (spot == false) or spotlight */
struct Light
{
    bool spot = false;
    glm::vec3 direction = glm::vec3(0.0f, 0.0f, -1.0f);  // normalized
    glm::vec3 position = glm::vec3(0.0f);                // spotlights only
    float cutoff = 0.0f;                                 // cosine of cutoff angle
    glm::vec3 intensity = glm::vec3(1.0f);
};

class Scene
{
public:
    Camera camera{800, 800};  // window size is irrelevant for ray tracing
    glm::vec3 ambient = glm::vec3(0.0f);
    std::vector<Object*> objects;
    std::vector<Light> lights;

    Scene() = default;
    Scene(const Scene&) = delete;
    Scene& operator=(const Scene&) = delete;
    ~Scene();

    /* Sets the checkerboard square size of every plane (default 0.5) */
    void SetCheckerScale(float scale);

    /* Parses a scene definition file. Returns false (and prints why) on failure */
    bool Load(const std::string& path);
};
