#include <Scene.h>

#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>

/* ---------- Geometry (intersections are filled in the next commit) ---------- */

float Sphere::Intersect(const Ray&) const { return -1.0f; }
float Sphere::IntersectFar(const Ray&) const { return -1.0f; }

Plane::Plane(const glm::vec3& abc, float dd)
{
    float len = glm::length(abc);
    n = abc / len;
    d = dd / len;
}

float Plane::Intersect(const Ray&) const { return -1.0f; }
glm::vec3 Plane::ColorAt(const glm::vec3&) const { return material.diffuse; }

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
            camera.position = v;
            camera.screenDistance = w;
        }
        else if (tag == "u")
        {
            camera.up = v;
            camera.screenHeight = w;
        }
        else if (tag == "f")
        {
            camera.forward = v;
            camera.screenWidth = w;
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

    camera.forward = glm::normalize(camera.forward);
    camera.up = glm::normalize(camera.up);
    return true;
}
