#version 300 es
precision highp float;
precision highp int;

struct Camera {
    vec3 pos;
    vec3 forward;
    vec3 right;
    vec3 up;
};

struct Plane {
    vec3 point;
    vec3 normal;
    vec3 color;
};

struct Sphere {
    vec3 center;
    float radius;
    vec3 color;
    int type; // 0: opaque, 1: reflective, 2: refractive
};

struct Light {
    vec3 position;
    vec3 direction;
    vec3 color;
    float shininess;
    float cutoff; // if > 0.0 then spotlight else directional light
};

struct HitInfo {
    vec3 rayOrigin;
    vec3 rayDir;
    float t;
    vec3 baseColor;
    int inside; // 1 if inside the sphere, 0 otherwise
    vec3 hitPoint;
    vec3 normal;
    int type; // 0: diffuse, 1: reflective
};

const int TYPE_DIFFUSE = 0;
const int TYPE_REFLECTIVE = 1;
const int TYPE_REFRACTIVE = 2;

const int MAX_SPHERES = 16;
const int MAX_LIGHTS = 4;
const int MAX_DEPTH = 5;

in vec2 vUV;
out vec4 FragColor;

uniform float uTime;
uniform ivec2 uResolution; // width and height of canvas


uniform Camera cam;
uniform Sphere uSpheres[MAX_SPHERES];
uniform int uNumSpheres;

uniform Light uLights[MAX_LIGHTS];
uniform int uNumLights;

uniform Plane uPlane;

vec3 checkerboardColor(vec3 rgbColor, vec3 hitPoint) {
    // Checkerboard pattern
    float scaleParameter = 2.0;
    float checkerboard = 0.0;
    if (hitPoint.x < 0.0) {
    checkerboard += floor((0.5 - hitPoint.x) / scaleParameter);
    }
    else {
    checkerboard += floor(hitPoint.x / scaleParameter);
    }
    if (hitPoint.z < 0.0) {
    checkerboard += floor((0.5 - hitPoint.z) / scaleParameter);
    }
    else {
    checkerboard += floor(hitPoint.z / scaleParameter);
    }
    checkerboard = (checkerboard * 0.5) - float(int(checkerboard * 0.5));
    checkerboard *= 2.0;
    if (checkerboard > 0.5) {
    return 0.5 * rgbColor;
    }
    return rgbColor;
}

const float EPS = 1e-3;   // moves secondary rays off the surface they start from
const float INF = 1e30;

/* ---------- Ray / primitive intersections ---------- */

/* nearest t > EPS where the ray (unit direction) hits the sphere, or -1.0 */
float intersectSphere(Sphere s, vec3 ro, vec3 rd) {
    // |ro + t rd - c|^2 = r^2  with |rd| = 1  ->  t^2 + 2 (oc.rd) t + (|oc|^2 - r^2) = 0
    vec3 oc = ro - s.center;
    float b = dot(oc, rd);
    float c = dot(oc, oc) - s.radius * s.radius;
    float disc = b * b - c;
    if (disc < 0.0) return -1.0;
    float sq = sqrt(disc);
    float t0 = -b - sq;
    if (t0 > EPS) return t0;
    float t1 = -b + sq;       // ray starts inside the sphere
    if (t1 > EPS) return t1;
    return -1.0;
}

/* t > EPS where the ray hits the infinite plane, or -1.0 */
float intersectPlane(Plane p, vec3 ro, vec3 rd) {
    float denom = dot(p.normal, rd);
    if (abs(denom) < 1e-6) return -1.0;   // parallel to the plane
    float t = dot(p.point - ro, p.normal) / denom;
    return t > EPS ? t : -1.0;
}

/* intersects scene. gets ray origin and direction, returns hit data of the closest hit (t < 0.0 means no hit) */
HitInfo intersectScene(vec3 rayOrigin, vec3 rayDir) {
    HitInfo hit;
    hit.rayOrigin = rayOrigin;
    hit.rayDir = rayDir;
    hit.t = -1.0;
    hit.baseColor = vec3(0.0);
    hit.inside = 0;
    hit.hitPoint = vec3(0.0);
    hit.normal = vec3(0.0);
    hit.type = TYPE_DIFFUSE;

    float bestT = INF;
    int sphereIdx = -1;
    bool planeHit = false;

    for (int i = 0; i < MAX_SPHERES; i++) {
        if (i >= uNumSpheres) break;
        float t = intersectSphere(uSpheres[i], rayOrigin, rayDir);
        if (t > 0.0 && t < bestT) {
            bestT = t;
            sphereIdx = i;
        }
    }
    float tp = intersectPlane(uPlane, rayOrigin, rayDir);
    if (tp > 0.0 && tp < bestT) {
        bestT = tp;
        sphereIdx = -1;
        planeHit = true;
    }

    if (sphereIdx < 0 && !planeHit) return hit;   // background

    hit.t = bestT;
    hit.hitPoint = rayOrigin + bestT * rayDir;
    if (planeHit) {
        hit.normal = uPlane.normal;
        hit.baseColor = checkerboardColor(uPlane.color, hit.hitPoint);
        hit.type = TYPE_DIFFUSE;
    } else {
        Sphere s = uSpheres[sphereIdx];
        hit.normal = (hit.hitPoint - s.center) / s.radius;
        hit.baseColor = s.color;
        hit.type = s.type;
    }
    // The normal always faces the incoming ray; "inside" marks rays that hit a sphere from within
    if (dot(hit.normal, rayDir) > 0.0) {
        hit.normal = -hit.normal;
        hit.inside = planeHit ? 0 : 1;
    }
    return hit;
}

/* unit vector from the surface point towards the light */
vec3 directionToLight(Light light, vec3 p) {
    if (light.cutoff > 0.0) return normalize(light.position - p);   // spotlight
    return -light.direction;                                         // directional light
}

/* shadow term S_i: false if any object lies between the point and the light */
bool lightVisible(Light light, vec3 p, vec3 normal) {
    vec3 L = directionToLight(light, p);
    vec3 so = p + normal * EPS * 2.0;            // start slightly off the surface (no self shadowing)
    // spotlights have a position: objects behind the light must not block it
    float maxT = (light.cutoff > 0.0) ? length(light.position - so) : INF;
    for (int i = 0; i < MAX_SPHERES; i++) {
        if (i >= uNumSpheres) break;
        float t = intersectSphere(uSpheres[i], so, L);
        if (t > 0.0 && t < maxT) return false;
    }
    float tp = intersectPlane(uPlane, so, L);
    if (tp > 0.0 && tp < maxT) return false;
    return true;
}

const vec3 AMBIENT = vec3(0.15);      // global ambient light I_A
const float SPECULAR = 0.7;            // K_S, same for every surface (as in Part 1)

/* is the point inside the spotlight cone? always true for directional lights */
bool insideCone(Light light, vec3 p) {
    if (light.cutoff <= 0.0) return true;
    vec3 fromLight = normalize(p - light.position);
    return dot(fromLight, light.direction) > light.cutoff;   // compare cosines
}

/* Phong: I = Ka*IA + sum_i ( Kd (N.L_i) + Ks (R_i.V)^n ) * l_i */
vec3 phong(HitInfo hit) {
    vec3 color = hit.baseColor * AMBIENT;
    vec3 V = -hit.rayDir;
    for (int i = 0; i < MAX_LIGHTS; i++) {
        if (i >= uNumLights) break;
        Light light = uLights[i];
        if (!insideCone(light, hit.hitPoint)) continue;
        vec3 L = directionToLight(light, hit.hitPoint);
        float nl = dot(hit.normal, L);
        if (nl <= 0.0) continue;                       // light is behind the surface
        if (!lightVisible(light, hit.hitPoint, hit.normal)) continue;   // S_i = 0
        vec3 R = reflect(-L, hit.normal);
        float rv = max(dot(R, V), 0.0);
        vec3 diffuse = hit.baseColor * nl;
        vec3 specular = vec3(SPECULAR * pow(rv, light.shininess));
        color += (diffuse + specular) * light.color;
    }
    return color;
}

/* calculates color based on hit data and uv coordinates (only used for non reflective/refractive hits) */
vec3 calcColor(HitInfo hit) {
    if (hit.t < 0.0) return vec3(0.0);   // black background
    return phong(hit);
}

const float GLASS_INDEX = 1.5;   // refractive index of the transparent spheres (air = 1)
const int MAX_STEPS = 12;        // hard loop limit (a glass ball needs 2 iterations: in and out)

/* GLSL has no recursion, so the recursive tracer of Part 1 becomes a loop.
 * Every iteration follows one ray:
 *   - opaque hit      -> add its Phong color (weighted by 'weight') and stop
 *   - reflective hit  -> continue with the mirrored ray
 *   - refractive hit  -> continue with the refracted ray (entering or leaving the sphere)
 * 'bounces' counts the recursive steps (max MAX_DEPTH); a refraction only counts once the ray leaves the sphere. */
vec3 traceScene(vec3 rayOrigin, vec3 rayDir) {
    vec3 result = vec3(0.0);
    vec3 weight = vec3(1.0);   // how much of the next color reaches the pixel (reflect/refract use 1, no tint)
    int bounces = 0;

    for (int step = 0; step < MAX_STEPS; step++) {
        if (bounces >= MAX_DEPTH) break;            // recursion limit reached -> black

        HitInfo hit = intersectScene(rayOrigin, rayDir);
        if (hit.t < 0.0) break;                     // background is black

        if (hit.type == TYPE_REFLECTIVE) {
            rayDir = reflect(rayDir, hit.normal);
            rayOrigin = hit.hitPoint + hit.normal * EPS * 2.0;
            bounces++;
        } else if (hit.type == TYPE_REFRACTIVE) {
            // entering the glass: air -> glass (1 / 1.5); leaving: glass -> air (1.5)
            float eta = (hit.inside == 1) ? GLASS_INDEX : 1.0 / GLASS_INDEX;
            vec3 refracted = refract(rayDir, hit.normal, eta);
            if (dot(refracted, refracted) < 1e-6) {
                // total internal reflection: the ray stays inside the sphere
                rayDir = reflect(rayDir, hit.normal);
                rayOrigin = hit.hitPoint + hit.normal * EPS * 2.0;
                bounces++;
            } else {
                rayDir = normalize(refracted);
                rayOrigin = hit.hitPoint - hit.normal * EPS * 2.0;   // continue on the other side of the surface
                if (hit.inside == 1) bounces++;                      // the ray got out of the sphere
            }
        } else {
            result += weight * calcColor(hit);
            break;
        }
    }
    return result;
}

/* scales UV coordinates based on resolution
 * uv given uv are [0, 1] range
 * returns new coordinates where y range [-1, 1] and x scales according to window resolution
 */
vec2 scaleUV(vec2 uv) {
    vec2 p = uv * 2.0 - 1.0;
    p.x *= float(uResolution.x) / float(uResolution.y);
    return p;
}

void main() {
    vec2 uv = scaleUV(vUV);
    // Primary ray: from the camera through the point (uv.x, uv.y) of a screen 1 unit in front of it
    vec3 rayDir = normalize(cam.forward + uv.x * cam.right + uv.y * cam.up);

    vec3 color = traceScene(cam.pos, rayDir);

    FragColor = vec4(clamp(color, 0.0, 1.0), 1.0);
}
