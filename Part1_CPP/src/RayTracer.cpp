#include <RayTracer.h>

#include <algorithm>
#include <cmath>
#include <limits>

Ray RayTracer::PrimaryRay(int px, int py, int width, int height) const
{
    const RayCamera& c = m_Scene.camera;
    // Orthonormal camera basis: "up" is made orthogonal to "forward"
    glm::vec3 right = glm::normalize(glm::cross(c.forward, c.up));
    glm::vec3 up = glm::cross(right, c.forward);

    // Pixel center in screen coordinates (screen is centered at eye + distance * forward)
    float sx = ((px + 0.5f) / width - 0.5f) * c.screenWidth;
    float sy = (0.5f - (py + 0.5f) / height) * c.screenHeight;
    glm::vec3 target = c.position + c.screenDistance * c.forward + sx * right + sy * up;
    return Ray(c.position, target - c.position);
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

/* I = Ka*IA + sum_i S_i * ( Kd (N.L_i) + Ks (R_i.V)^n ) * l_i      (I_E = 0) */
glm::vec3 RayTracer::Shade(const HitInfo& hit, const Ray& ray) const
{
    const Material& m = hit.object->material;
    glm::vec3 color = m.ambient * m_Scene.ambient;
    glm::vec3 kd = hit.object->ColorAt(hit.point);
    glm::vec3 V = -ray.direction;

    for (const Light& light : m_Scene.lights)
    {
        if (!InsideCone(light, hit.point)) continue;
        glm::vec3 L = DirectionToLight(light, hit.point);

        float nl = glm::dot(hit.normal, L);
        if (nl <= 0.0f) continue;  // light is behind the surface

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
    return Shade(hit, ray);
}

void RayTracer::Render(int width, int height, std::vector<uint8_t>& rgb) const
{
    rgb.assign(size_t(width) * height * 3, 0);
    for (int y = 0; y < height; ++y)
    {
        for (int x = 0; x < width; ++x)
        {
            glm::vec3 col = Trace(PrimaryRay(x, y, width, height), 0);
            col = glm::clamp(col, 0.0f, 1.0f);
            size_t idx = (size_t(y) * width + x) * 3;
            for (int k = 0; k < 3; ++k) rgb[idx + k] = uint8_t(col[k] * 255.0f + 0.5f);
        }
    }
}
