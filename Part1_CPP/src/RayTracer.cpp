#include <RayTracer.h>

#include <algorithm>
#include <cmath>
#include <limits>

Ray RayTracer::PrimaryRay(float x, float y, int width, int height) const
{
    const Camera& c = m_Scene.camera;
    return Ray(c.GetPosition(), c.GetRayDirection(x, y, width, height));
}

HitInfo RayTracer::Intersect(const Ray& ray) const
{
    HitInfo best;
    float bestT = std::numeric_limits<float>::max();
    for (const Object* obj : m_Scene.objects)
    {
        float t = obj->Intersect(ray);
        if (t > 0.0f && t < bestT)
        {
            bestT = t;
            best.object = obj;
        }
    }
    if (!best.object) return best;

    best.hit = true;
    best.t = bestT;
    best.point = ray.At(bestT);
    best.normal = best.object->NormalAt(best.point);
    if (best.object->IsSphere())
    {
        // Snap the hit point exactly onto the surface so rays started from it never begin inside the sphere
        const Sphere* sp = static_cast<const Sphere*>(best.object);
        best.point = sp->center + best.normal * sp->radius;
    }
    if (glm::dot(best.normal, ray.direction) > 0.0f)
    {
        best.normal = -best.normal;  // normal always faces the incoming ray
        best.inside = best.object->IsSphere();
    }
    return best;
}

glm::vec3 RayTracer::DirectionToLight(const Light& light, const glm::vec3& point)
{
    if (light.spot) return glm::normalize(light.position - point);
    return -light.direction;  // directional light: direction points from the light into the scene
}

bool RayTracer::InsideCone(const Light& light, const glm::vec3& point)
{
    if (!light.spot) return true;
    // Angle between the spotlight axis and the vector from the light to the point
    glm::vec3 fromLight = glm::normalize(point - light.position);
    return glm::dot(fromLight, light.direction) > light.cutoff;
}

static const float OFFSET = 1e-3f;  // moves secondary ray origins off the surface
static const float GLASS_INDEX = 1.5f;
static const int MAX_DEPTH = 4;  // a ray is traced at most 5 times in total: the primary ray + 4 recursive (reflect/refract) steps

bool RayTracer::Visible(const Light& light, const glm::vec3& point, const glm::vec3& normal) const
{
    glm::vec3 L = DirectionToLight(light, point);
    Ray shadowRay(point + normal * OFFSET, L);
    // Spotlights have a position: only objects between the point and the light block it
    float maxT = light.spot ? glm::length(light.position - shadowRay.origin)
                            : std::numeric_limits<float>::max();
    for (const Object* obj : m_Scene.objects)
    {
        float t = obj->Intersect(shadowRay);
        if (t > 0.0f && t < maxT) return false;
    }
    return true;
}

/* I = Ka*IA + sum_i S_i * ( Kd (N.L_i) + Ks (R_i.V)^n ) * l_i   Phong lighting   (I_E = 0) */
glm::vec3 RayTracer::Shade(const HitInfo& hit, const Ray& ray) const
{
    const Material& m = hit.object->material;
    // Planes are a checkerboard: the dark squares darken the ambient term as well as the diffuse one
    glm::vec3 kd = hit.object->ColorAt(hit.point);
    glm::vec3 color = kd * m_Scene.ambient;
    glm::vec3 V = -ray.direction;

    for (const Light& light : m_Scene.lights)
    {
        if (!InsideCone(light, hit.point)) continue;  // point is outside the spotlight cone
        glm::vec3 L = DirectionToLight(light, hit.point);

        float nl = glm::dot(hit.normal, L);
        if (nl <= 0.0f) continue;  // light is behind the surface
        if (!Visible(light, hit.point, hit.normal)) continue;  // S_i = 0

        glm::vec3 R = glm::normalize(2.0f * nl * hit.normal - L);
        float rv = std::max(glm::dot(R, V), 0.0f);
        glm::vec3 diffuse = kd * nl;
        glm::vec3 specular = m.specular * std::pow(rv, m.shininess);
        color += (diffuse + specular) * light.intensity;
    }
    return color;
}

glm::vec3 RayTracer::Trace(const Ray& ray, int depth) const
{
    HitInfo hit = Intersect(ray);
    if (!hit.hit) return glm::vec3(0.0f);  // black background

    switch (hit.object->material.type)
    {
    case MaterialType::Reflective:
    {
        // I_R = (1,1,1), material colors are ignored: use the color of the mirrored ray
        if (depth >= MAX_DEPTH) return glm::vec3(0.0f);
        glm::vec3 dir = glm::reflect(ray.direction, hit.normal);
        return Trace(Ray(hit.point + hit.normal * OFFSET, dir), depth + 1);
    }
    case MaterialType::Transparent:
        // Transparency is defined for spheres only; a transparent plane is shaded as a normal object
        if (hit.object->IsSphere())
        {
            if (depth >= MAX_DEPTH) return glm::vec3(0.0f);
            return TraceRefraction(ray, hit, depth);
        }
        return Shade(hit, ray);
    default:
        return Shade(hit, ray);
    }
}

glm::vec3 RayTracer::TraceRefraction(const Ray& ray, const HitInfo& hit, int depth) const
{
    const Sphere* sphere = static_cast<const Sphere*>(hit.object);

    // Entering the glass (air -> glass): eta = 1 / 1.5. hit.normal faces the ray.
    // If the ray starts inside the sphere, it is leaving it (glass -> air).
    float eta = hit.inside ? GLASS_INDEX : 1.0f / GLASS_INDEX;
    glm::vec3 dir = glm::refract(ray.direction, hit.normal, eta);
    if (glm::dot(dir, dir) < 1e-12f)  // total internal reflection
        return Trace(Ray(hit.point + hit.normal * OFFSET, glm::reflect(ray.direction, hit.normal)), depth + 1);
    if (hit.inside)
        return Trace(Ray(hit.point - hit.normal * OFFSET, dir), depth + 1);

    // Follow the refracted ray inside the sphere until it gets out (take the far intersection)
    Ray inner(hit.point - hit.normal * OFFSET, dir);
    for (int bounce = 0; bounce < 8; ++bounce)
    {
        float t = sphere->IntersectFar(inner);
        if (t < 0.0f) break;
        glm::vec3 p = inner.At(t);
        glm::vec3 inwardN = -sphere->NormalAt(p);  // faces the ray inside the sphere
        glm::vec3 out = glm::refract(inner.direction, inwardN, GLASS_INDEX);  // glass -> air
        if (glm::dot(out, out) > 1e-12f)
        {
            // The recursion counter is raised only once the ray has left the sphere
            return Trace(Ray(p - inwardN * OFFSET, out), depth + 1);
        }
        // Total internal reflection: keep bouncing inside
        inner = Ray(p + inwardN * OFFSET, glm::reflect(inner.direction, inwardN));
    }
    return glm::vec3(0.0f);
}

void RayTracer::Render(int width, int height, std::vector<uint8_t>& rgb, int samples) const
{
    if (samples < 1) samples = 1;
    rgb.assign(size_t(width) * height * 3, 0);
    for (int y = 0; y < height; ++y)
    {
        for (int x = 0; x < width; ++x)
        {
            // samples x samples rays on a uniform grid inside the pixel; their colors are averaged
            glm::vec3 sum(0.0f);
            for (int sy = 0; sy < samples; ++sy)
                for (int sx = 0; sx < samples; ++sx)
                    sum += Trace(PrimaryRay(x + (sx + 0.5f) / samples, y + (sy + 0.5f) / samples, width, height), 0);
            glm::vec3 col = glm::clamp(sum / float(samples * samples), 0.0f, 1.0f);
            size_t idx = (size_t(y) * width + x) * 3;
            for (int k = 0; k < 3; ++k) rgb[idx + k] = uint8_t(col[k] * 255.0f + 0.5f);
        }
    }
}
