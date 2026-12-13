#include <Scene.h>

#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>

/* ---------- Geometry ---------- */

namespace { const float EPS = 1e-4f; }

float Sphere::Intersect(const Ray& ray) const
{
    // |o + t d - c|^2 = r^2  with |d| = 1  ->  t^2 + 2 (oc.d) t + (|oc|^2 - r^2) = 0
    glm::vec3 oc = ray.origin - center;
    float b = glm::dot(oc, ray.direction);
    float c = glm::dot(oc, oc) - radius * radius;
    float disc = b * b - c;
    if (disc < 0.0f) return -1.0f;
    float s = std::sqrt(disc);
    float t0 = -b - s;
    float t1 = -b + s;
    if (t0 > EPS) return t0;
    if (t1 > EPS) return t1;
    return -1.0f;
}

float Sphere::IntersectFar(const Ray& ray) const
{
    glm::vec3 oc = ray.origin - center;
    float b = glm::dot(oc, ray.direction);
    float c = glm::dot(oc, oc) - radius * radius;
    float disc = b * b - c;
    if (disc < 0.0f) return -1.0f;
    float t1 = -b + std::sqrt(disc);
    return t1 > EPS ? t1 : -1.0f;
}

Plane::Plane(const glm::vec3& abc, float dd)
{
    // Normalize (a, b, c) and scale d by the same factor so the plane stays the same
    float len = glm::length(abc);
    n = abc / len;
    d = dd / len;
}

float Plane::Intersect(const Ray& ray) const
{
    float denom = glm::dot(n, ray.direction);
    if (std::fabs(denom) < 1e-8f) return -1.0f;  // parallel
    float t = -(glm::dot(n, ray.origin) + d) / denom;
    return t > EPS ? t : -1.0f;
}

/* Checkerboard pattern from the assignment (scale 0.5, over the x and y coordinates) */
glm::vec3 Plane::ColorAt(const glm::vec3& p) const
{
    const float scale = 0.5f;
    float checker = 0.0f;
    if (p.x < 0.0f) checker += std::floor((0.5f - p.x) / scale);
    else            checker += std::floor(p.x / scale);
    if (p.y < 0.0f) checker += std::floor((0.5f - p.y) / scale);
    else            checker += std::floor(p.y / scale);
    checker = (checker * 0.5f) - float(int(checker * 0.5f));
    checker *= 2.0f;
    if (checker > 0.5f) return 0.5f * material.diffuse;  // dark square: diffuse * 0.5
    return material.diffuse;
}

/* ---------- Scene ---------- */

Scene::~Scene()
{
    for (Object* o : objects) delete o;
}

bool Scene::Load(const std::string& path)
{
    std::ifstream file(path);
    if (!file)
    {
        std::cerr << "Error: cannot open scene file '" << path << "'" << std::endl;
        return false;
    }

    // Spotlight positions ("p") and cutoffs are listed in the order of the spotlight "d" lines
    std::vector<glm::vec4> spotPositions;
    std::vector<glm::vec3> intensities;
    std::vector<glm::vec4> colors;

    // Camera parameters (the 4th values of e/u/f are the screen distance, height and width)
    glm::vec3 eye(0.0f, 0.0f, 4.0f), up(0.0f, 1.0f, 0.0f), forward(0.0f, 0.0f, -1.0f);
    float distance = 4.0f, screenHeight = 2.0f, screenWidth = 2.0f;

    std::string line;
    int lineNo = 0;
    while (std::getline(file, line))
    {
        ++lineNo;
        std::istringstream ss(line);
        std::string tag;
        if (!(ss >> tag)) continue;  // blank line

        float x, y, z, w;
        if (!(ss >> x >> y >> z >> w))
        {
            std::cerr << "Warning: " << path << ":" << lineNo << ": malformed line ignored" << std::endl;
            continue;
        }
        glm::vec3 v(x, y, z);

        if (tag == "e")
        {
            eye = v;
            distance = w;
        }
        else if (tag == "u")
        {
            up = v;
            screenHeight = w;
        }
        else if (tag == "f")
        {
            forward = v;
            screenWidth = w;
        }
        else if (tag == "a")
        {
            ambient = v;
        }
        else if (tag == "d")
        {
            Light l;
            l.direction = glm::normalize(v);
            l.spot = (w > 0.5f);
            lights.push_back(l);
        }
        else if (tag == "p")
        {
            spotPositions.push_back(glm::vec4(x, y, z, w));
        }
        else if (tag == "i")
        {
            intensities.push_back(v);
        }
        else if (tag == "c")
        {
            colors.push_back(glm::vec4(x, y, z, w));
        }
        else if (tag == "o" || tag == "r" || tag == "t")
        {
            Object* obj;
            if (w > 0.0f) obj = new Sphere(v, w);  // r > 0  -> sphere
            else obj = new Plane(v, w);            // d <= 0 -> plane
            obj->material.type = tag == "o" ? MaterialType::Opaque
                               : tag == "r" ? MaterialType::Reflective
                                            : MaterialType::Transparent;
            objects.push_back(obj);
        }
        else
        {
            std::cerr << "Warning: " << path << ":" << lineNo << ": unknown tag '" << tag << "'" << std::endl;
        }
    }

    // Attach "c" lines to objects (same order as the "o"/"r"/"t" lines)
    for (size_t k = 0; k < objects.size(); ++k)
    {
        if (k >= colors.size())
        {
            std::cerr << "Warning: object " << k << " has no 'c' line" << std::endl;
            break;
        }
        objects[k]->material.ambient = glm::vec3(colors[k]);
        objects[k]->material.diffuse = glm::vec3(colors[k]);
        objects[k]->material.shininess = colors[k].w;
    }

    // Attach positions to spotlights and intensities to every light
    size_t spotIdx = 0;
    for (size_t k = 0; k < lights.size(); ++k)
    {
        if (lights[k].spot)
        {
            if (spotIdx < spotPositions.size())
            {
                lights[k].position = glm::vec3(spotPositions[spotIdx]);
                lights[k].cutoff = spotPositions[spotIdx].w;
                ++spotIdx;
            }
            else
            {
                std::cerr << "Warning: spotlight " << k << " has no 'p' line" << std::endl;
            }
        }
        if (k < intensities.size()) lights[k].intensity = intensities[k];
    }

    camera.SetRayTracingView(eye, forward, up, distance, screenWidth, screenHeight);
    return true;
}
