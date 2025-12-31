#include <iostream>
#include <fstream>
#include <vector>
#include <cmath>
#include <random>
#include <algorithm>

// 3D Vector class
struct Vec3 {
    double x, y, z;

    Vec3(double x = 0, double y = 0, double z = 0) : x(x), y(y), z(z) {}

    Vec3 operator+(const Vec3& v) const { return Vec3(x + v.x, y + v.y, z + v.z); }
    Vec3 operator-(const Vec3& v) const { return Vec3(x - v.x, y - v.y, z - v.z); }
    Vec3 operator*(double t) const { return Vec3(x * t, y * t, z * t); }
    Vec3 operator*(const Vec3& v) const { return Vec3(x * v.x, y * v.y, z * v.z); }

    double length() const { return sqrt(x * x + y * y + z * z); }
    Vec3 normalize() const { double len = length(); return Vec3(x / len, y / len, z / len); }
    double dot(const Vec3& v) const { return x * v.x + y * v.y + z * v.z; }
};

// Random number generator
std::random_device rd;
std::mt19937 gen(rd());
std::uniform_real_distribution<> dis(0.0, 1.0);

double random_double() {
    return dis(gen);
}

// Random point in unit sphere (for diffuse reflection)
Vec3 random_in_unit_sphere() {
    while (true) {
        Vec3 p(random_double() * 2 - 1, random_double() * 2 - 1, random_double() * 2 - 1);
        if (p.length() < 1) return p;
    }
}

// Ray class
struct Ray {
    Vec3 origin, direction;

    Ray(const Vec3& origin, const Vec3& direction)
        : origin(origin), direction(direction.normalize()) {
    }

    Vec3 at(double t) const { return origin + direction * t; }
};

// Material types
enum MaterialType { DIFFUSE, METAL, LIGHT };

struct Material {
    MaterialType type;
    Vec3 color;
    Vec3 emission;
    double roughness;

    Material(MaterialType type, Vec3 color, Vec3 emission = Vec3(0, 0, 0), double roughness = 0)
        : type(type), color(color), emission(emission), roughness(roughness) {
    }
};

// Hit record for ray-object intersection
struct HitRecord {
    double t;
    Vec3 point;
    Vec3 normal;
    Material material;
    bool hit;

    HitRecord() : t(0), hit(false), material(DIFFUSE, Vec3(1, 1, 1)) {}
};

// Sphere class
struct Sphere {
    Vec3 center;
    double radius;
    Material material;

    Sphere(Vec3 center, double radius, Material material)
        : center(center), radius(radius), material(material) {
    }

    HitRecord intersect(const Ray& ray, double t_min, double t_max) const {
        HitRecord rec;
        Vec3 oc = ray.origin - center;
        double a = ray.direction.dot(ray.direction);
        double b = 2.0 * oc.dot(ray.direction);
        double c = oc.dot(oc) - radius * radius;
        double discriminant = b * b - 4 * a * c;

        if (discriminant > 0) {
            double t = (-b - sqrt(discriminant)) / (2.0 * a);
            if (t > t_min && t < t_max) {
                rec.t = t;
                rec.point = ray.at(t);
                rec.normal = (rec.point - center).normalize();
                rec.material = material;
                rec.hit = true;
                return rec;
            }
        }
        return rec;
    }
};

// Scene
struct Scene {
    std::vector<Sphere> spheres;

    HitRecord intersect(const Ray& ray, double t_min, double t_max) const {
        HitRecord closest;
        closest.t = t_max;

        for (const auto& sphere : spheres) {
            HitRecord rec = sphere.intersect(ray, t_min, t_max);
            if (rec.hit && rec.t < closest.t) {
                closest = rec;
            }
        }
        return closest;
    }
};

// Path tracing - trace a ray through the scene
Vec3 trace(const Ray& ray, const Scene& scene, int depth) {
    if (depth <= 0) return Vec3(0, 0, 0);

    HitRecord rec = scene.intersect(ray, 0.001, 1000000);

    if (rec.hit) {
        // If it's a light source, return emission
        if (rec.material.type == LIGHT) {
            return rec.material.emission;
        }

        // Diffuse reflection
        Vec3 target = rec.point + rec.normal + random_in_unit_sphere().normalize();
        Ray scattered(rec.point, target - rec.point);

        Vec3 incoming = trace(scattered, scene, depth - 1);
        return rec.material.emission + rec.material.color * incoming * 0.5;
    }

    // Sky gradient
    Vec3 unit_direction = ray.direction.normalize();
    double t = 0.5 * (unit_direction.y + 1.0);
    return Vec3(1.0, 1.0, 1.0) * (1.0 - t) + Vec3(0.5, 0.7, 1.0) * t;
}

// Clamp and convert to 0-255 range
int to_int(double x) {
    return int(std::pow(std::clamp(x, 0.0, 1.0), 1.0 / 2.2) * 255 + 0.5);
}

int main() {
    // Image settings
    const int width = 400;
    const int height = 300;
    const int samples_per_pixel = 50;
    const int max_depth = 5;

    // Setup scene
    Scene scene;

    // Ground
    scene.spheres.push_back(Sphere(Vec3(0, -1000, 0), 1000,
        Material(DIFFUSE, Vec3(0.5, 0.5, 0.5))));

    // Center sphere (red diffuse)
    scene.spheres.push_back(Sphere(Vec3(0, 1, 0), 1.0,
        Material(DIFFUSE, Vec3(0.8, 0.3, 0.3))));

    // Left sphere (green)
    scene.spheres.push_back(Sphere(Vec3(-2.5, 1, 0), 1.0,
        Material(DIFFUSE, Vec3(0.3, 0.8, 0.3))));

    // Right sphere (blue)
    scene.spheres.push_back(Sphere(Vec3(2.5, 1, 0), 1.0,
        Material(DIFFUSE, Vec3(0.3, 0.3, 0.8))));

    // Light source (small bright sphere above)
    scene.spheres.push_back(Sphere(Vec3(0, 5, 0), 1.5,
        Material(LIGHT, Vec3(1, 1, 1), Vec3(4, 4, 4))));

    // Camera setup
    Vec3 camera_pos(0, 2, 8);
    Vec3 look_at(0, 1, 0);
    Vec3 up(0, 1, 0);

    double viewport_height = 2.0;
    double viewport_width = viewport_height * (double)width / height;
    double focal_length = (camera_pos - look_at).length();

    Vec3 w = (camera_pos - look_at).normalize();
    Vec3 u = Vec3(up.y * w.z - up.z * w.y, up.z * w.x - up.x * w.z, up.x * w.y - up.y * w.x).normalize();
    Vec3 v = Vec3(w.y * u.z - w.z * u.y, w.z * u.x - w.x * u.z, w.x * u.y - w.y * u.x);

    Vec3 horizontal = u * viewport_width;
    Vec3 vertical = v * viewport_height;
    Vec3 lower_left = camera_pos - horizontal * 0.5 - vertical * 0.5 - w * focal_length;

    // Render
    std::vector<Vec3> image(width * height);

    std::cout << "Rendering " << width << "x" << height << " with "
        << samples_per_pixel << " samples per pixel..." << std::endl;

    for (int j = 0; j < height; j++) {
        if (j % 10 == 0) std::cout << "Progress: " << (100 * j / height) << "%" << std::endl;

        for (int i = 0; i < width; i++) {
            Vec3 color(0, 0, 0);

            for (int s = 0; s < samples_per_pixel; s++) {
                double u_coord = (i + random_double()) / (width - 1);
                double v_coord = (j + random_double()) / (height - 1);

                Vec3 direction = lower_left + horizontal * u_coord + vertical * v_coord - camera_pos;
                Ray ray(camera_pos, direction);

                color = color + trace(ray, scene, max_depth);
            }

            color = color * (1.0 / samples_per_pixel);
            image[j * width + i] = color;
        }
    }

    // Write to PPM file
    std::ofstream file("output.ppm");
    file << "P3\n" << width << " " << height << "\n255\n";

    for (int j = height - 1; j >= 0; j--) {
        for (int i = 0; i < width; i++) {
            Vec3 color = image[j * width + i];
            file << to_int(color.x) << " " << to_int(color.y) << " " << to_int(color.z) << "\n";
        }
    }

    file.close();
    std::cout << "Done! Image saved as output.ppm" << std::endl;

    return 0;
}