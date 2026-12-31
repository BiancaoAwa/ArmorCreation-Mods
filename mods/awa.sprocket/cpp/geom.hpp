// Geometry and ArmorCreation mesh helpers shared by the C++ converter.
#pragma once
#include "json.hpp"
#include <array>
#include <cmath>
#include <limits>
#include <map>
#include <set>
#include <tuple>
#include <unordered_map>
#include <unordered_set>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

struct Vec3 {
    double x = 0, y = 0, z = 0;
    Vec3() = default;
    Vec3(double x_, double y_, double z_) : x(x_), y(y_), z(z_) {}
    Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    Vec3 operator*(double s) const { return {x * s, y * s, z * s}; }
    Vec3 operator/(double s) const { return {x / s, y / s, z / s}; }
    Vec3& operator+=(const Vec3& o) { x += o.x; y += o.y; z += o.z; return *this; }
    Vec3& operator-=(const Vec3& o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
    double& operator[](int i) { return i == 0 ? x : (i == 1 ? y : z); }
    double operator[](int i) const { return i == 0 ? x : (i == 1 ? y : z); }
};
inline double dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross(const Vec3& a, const Vec3& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline double length(const Vec3& a) { return std::sqrt(dot(a, a)); }
inline Vec3 normalized(const Vec3& a, double eps = 1e-12) {
    double l = length(a);
    return l > eps ? a / l : Vec3(0, 0, 0);
}
inline double round_to(double v, int decimals) {
    double k = std::pow(10.0, decimals);
    double r = std::round(v * k) / k;
    if (r == 0.0) r = 0.0; // eliminate negative zero
    return r;
}
inline Vec3 round_vec(const Vec3& v, int decimals = 4) {
    return {round_to(v.x, decimals), round_to(v.y, decimals), round_to(v.z, decimals)};
}

using Mat3 = std::array<std::array<double, 3>, 3>;
inline Mat3 mat_identity() { return {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}}; }
inline Mat3 mat_mul(const Mat3& a, const Mat3& b) {
    Mat3 r{};
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            r[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j];
    return r;
}
inline Vec3 mat_vec(const Mat3& a, const Vec3& v) {
    return {a[0][0] * v.x + a[0][1] * v.y + a[0][2] * v.z,
            a[1][0] * v.x + a[1][1] * v.y + a[1][2] * v.z,
            a[2][0] * v.x + a[2][1] * v.y + a[2][2] * v.z};
}
inline Mat3 rot_mat_deg(const Json& rot) {
    auto c = [&](int idx) { return (rot.is_array() && idx < (int)rot.a.size()) ? rot.a[idx].number(0.0) : 0.0; };
    double rx = c(0) * M_PI / 180.0, ry = c(1) * M_PI / 180.0, rz = c(2) * M_PI / 180.0;
    double cx = std::cos(rx), sx = std::sin(rx), cy = std::cos(ry), sy = std::sin(ry), cz = std::cos(rz), sz = std::sin(rz);
    return {{
        {cy * cz + sy * sx * sz, sy * sx * cz - cy * sz, sy * cx},
        {cx * sz, cx * cz, -sx},
        {cy * sx * sz - sy * cz, cy * sx * cz + sy * sz, cy * cx}
    }};
}

inline std::vector<double> vec_from_json(const Json* j, std::vector<double> def) {
    if (!j || !j->is_array()) return def;
    std::vector<double> out;
    for (const auto& v : j->a) out.push_back(v.number(0.0));
    return out;
}
inline Vec3 vec3_from_json(const Json* j, Vec3 def = {0, 0, 0}) {
    auto v = vec_from_json(j, {def.x, def.y, def.z});
    if (v.size() < 3) v.resize(3, 0.0);
    return {v[0], v[1], v[2]};
}
inline Json jarray3(double x, double y, double z) {
    Json a = Json::array(); a.push(x); a.push(y); a.push(z); return a;
}
inline Json jarray3(const Vec3& v, int decimals = -1) {
    if (decimals >= 0) return jarray3(round_to(v.x, decimals), round_to(v.y, decimals), round_to(v.z, decimals));
    return jarray3(v.x, v.y, v.z);
}

// ---- ArmorCreation mesh utilities ----
inline Vec3 face_normal(const std::vector<Vec3>& pts) {
    Vec3 n(0, 0, 0);
    int m = (int)pts.size();
    for (int i = 0; i < m; ++i) {
        const Vec3& a = pts[i];
        const Vec3& b = pts[(i + 1) % m];
        n.x += (a.y - b.y) * (a.z + b.z);
        n.y += (a.z - b.z) * (a.x + b.x);
        n.z += (a.x - b.x) * (a.y + b.y);
    }
    return normalized(n);
}
inline int zone_of_normal(const Vec3& n) {
    double ax = std::abs(n.x), ay = std::abs(n.y), az = std::abs(n.z);
    if (ay >= ax && ay >= az) return n.y > 0 ? 0 : 1;
    if (ax >= ay && ax >= az) return n.x > 0 ? 3 : 2;
    return n.z > 0 ? 6 : 4;
}
inline Json euler_from_normal(const Vec3& n) {
    double ny = std::max(-1.0, std::min(1.0, n.y));
    double theta = std::atan2(n.x, n.z);
    double ct = std::cos(theta);
    double phi = std::asin(std::max(-1.0, std::min(1.0, std::abs(ct) > 1e-9 ? -ny / std::max(1e-9, ct) : 0.0)));
    Json a = Json::array();
    a.push(round_to(phi, 6)); a.push(round_to(theta, 6)); a.push(0.0);
    return a;
}
inline double planarity_error(const std::vector<Vec3>& pts) {
    Vec3 n = face_normal(pts);
    Vec3 c(0, 0, 0);
    for (const auto& p : pts) c += p;
    c = c / (double)pts.size();
    double worst = 0;
    for (const auto& p : pts) worst = std::max(worst, std::abs(dot(p - c, n)));
    return worst;
}
inline double convexity_error(const std::vector<Vec3>& pts) {
    Vec3 n = face_normal(pts);
    int m = (int)pts.size();
    double worst = 0;
    for (int i = 0; i < m; ++i) {
        const Vec3& a = pts[i];
        const Vec3& b = pts[(i + 1) % m];
        const Vec3& c = pts[(i + 2) % m];
        Vec3 cr = cross(b - a, c - b);
        double cl = length(cr);
        if (cl < 1e-12) continue;
        if (dot(cr, n) < 0) worst = std::max(worst, cl / std::max(1e-9, length(b - a)));
    }
    return worst;
}
inline Vec3 closest_point_on_face(const Vec3& p, const std::vector<Vec3>& pts) {
    Vec3 n = face_normal(pts);
    if (length(n) < 1e-12) return pts.empty() ? Vec3() : pts[0];
    double d = dot(p - pts[0], n);
    Vec3 proj = p - n * d;
    int m = (int)pts.size();
    bool inside = true;
    for (int i = 0; i < m; ++i) {
        const Vec3& a = pts[i];
        const Vec3& b = pts[(i + 1) % m];
        if (dot(cross(b - a, proj - a), n) < -1e-9) { inside = false; break; }
    }
    if (inside) return proj;
    Vec3 best;
    double bd = 1e30;
    for (int i = 0; i < m; ++i) {
        const Vec3& a = pts[i];
        const Vec3& b = pts[(i + 1) % m];
        Vec3 ab = b - a;
        double t = dot(p - a, ab) / std::max(1e-15, dot(ab, ab));
        t = std::max(0.0, std::min(1.0, t));
        Vec3 q = a + ab * t;
        double dd = dot(p - q, p - q);
        if (dd < bd) { bd = dd; best = q; }
    }
    return best;
}
inline Vec3 v_normalize2(const Vec3& a, const Vec3& n) {
    return normalized(a - n * dot(a, n));
}
inline Json mount_of_face(const std::string& host, int turret_id, const Json& mesh, int face_index, const Vec3& p,
                          double gap = 0.0, int profile = -1, double patch = 0.0, int segment = 0) {
    static const std::vector<std::string> MATERIALS = {"rolled", "cast", "ceramic", "composite", "fiber", "aluminum", "elastic", "air", "space", "shell"};
    const Json& V = mesh.o.at("vertices");
    const Json& f = mesh.o.at("faces").a.at(face_index);
    std::vector<Vec3> pts;
    for (const auto& idx : f.o.at("indices").a) {
        const auto& pv = V.a.at((size_t)idx.integer());
        pts.push_back({pv.a[0].number(), pv.a[1].number(), pv.a[2].number()});
    }
    Vec3 n = face_normal(pts);
    Vec3 q = closest_point_on_face(p, pts);
    Vec3 e1 = v_normalize2(pts[1] - pts[0], n);
    Vec3 e2 = cross(n, e1);
    double umin = 1e30, umax = -1e30, vmin = 1e30, vmax = -1e30;
    for (const auto& x : pts) {
        double u = dot(x - pts[0], e1);
        double v = dot(x - pts[0], e2);
        umin = std::min(umin, u); umax = std::max(umax, u);
        vmin = std::min(vmin, v); vmax = std::max(vmax, v);
    }
    double du = (umax - umin) != 0.0 ? (umax - umin) : 1.0;
    double dv = (vmax - vmin) != 0.0 ? (vmax - vmin) : 1.0;
    double u = (dot(q - pts[0], e1) - umin) / du;
    double v = (dot(q - pts[0], e2) - vmin) / dv;
    Json out = Json::object();
    int zone = f.has("zone") ? (int)f.get("zone")->integer() : zone_of_normal(n);
    out.set("face", (double)zone);
    out.set("gap", gap);
    out.set("host", host);
    out.set("local_normal", jarray3(round_to(n.x, 6), round_to(n.y, 6), round_to(n.z, 6)));
    out.set("panel_id", f.get("id") ? f.get("id")->integer() : 0);
    out.set("patch", patch);
    out.set("plane_index", face_index);
    out.set("profile", profile < 0 ? 1001 : profile);
    out.set("rotation", euler_from_normal(n));
    out.set("segment", segment);
    out.set("turret_id", turret_id);
    out.set("u", round_to(std::max(0.0, std::min(1.0, u)), 6));
    out.set("v", round_to(std::max(0.0, std::min(1.0, v)), 6));
    return out;
}
inline std::tuple<int, Vec3, double> nearest_face(const Json& mesh, const Vec3& p, int prefer_zone = -999) {
    const Json& V = mesh.o.at("vertices");
    const auto& faces = mesh.o.at("faces").a;
    int bi = -1;
    Vec3 best;
    double bd = 1e30;
    for (size_t i = 0; i < faces.size(); ++i) {
        std::vector<Vec3> pts;
        for (const auto& idx : faces[i].o.at("indices").a) {
            const auto& pv = V.a.at((size_t)idx.integer());
            pts.push_back({pv.a[0].number(), pv.a[1].number(), pv.a[2].number()});
        }
        Vec3 q = closest_point_on_face(p, pts);
        double d = length(p - q);
        if (prefer_zone != -999 && faces[i].has("zone") && (int)faces[i].get("zone")->integer() != prefer_zone) d += 0.05;
        if (d < bd) { bd = d; bi = (int)i; best = q; }
    }
    return {bi, best, bd};
}

struct EngMesh {
    std::vector<Vec3> vertices;
    struct Face {
        long long id = 0;
        std::vector<int> indices;
        int legacy = -1;
        bool mirrored_surface = true;
        bool open = false;
        int zone = 0;
    };
    std::vector<Face> faces;
    long long next_id = 100000;
    std::map<std::string, Json> properties;

    int vertex(double x, double y, double z) { vertices.push_back({x, y, z}); return (int)vertices.size() - 1; }
    long long id_alloc() { return next_id++; }
    Face& add_face(const std::vector<int>& indices, int zone, double armor_mm, int material, double joint,
                   int legacy, bool mirrored = true, bool open = false, long long forced_id = -1) {
        std::vector<Vec3> pts;
        for (int i : indices) pts.push_back(vertices[i]);
        Vec3 n = face_normal(pts);
        long long fid = forced_id >= 0 ? forced_id : id_alloc();
        Face f;
        f.id = fid; f.indices = indices; f.legacy = legacy; f.mirrored_surface = mirrored; f.open = open; f.zone = zone;
        faces.push_back(f);
        Json prop = Json::array();
        prop.push(armor_mm); prop.push(material);
        double jt = std::floor(joint) == joint ? (double)(int)joint : joint;
        prop.push(jt);
        properties[std::to_string(fid)] = prop;
        (void)n;
        return faces.back();
    }
    Json mesh_json() const {
        Json m = Json::object();
        Json vs = Json::array();
        for (const auto& v : vertices) {
            Json a = Json::array(); a.push(v.x); a.push(v.y); a.push(v.z); vs.push(a);
        }
        Json fs = Json::array();
        for (const auto& f : faces) {
            Json o = Json::object();
            o.set("id", f.id);
            Json idx = Json::array(); for (int i : f.indices) idx.push(i);
            o.set("indices", idx);
            o.set("legacy", f.legacy);
            o.set("mirrored_surface", f.mirrored_surface);
            o.set("open", f.open);
            o.set("zone", f.zone);
            fs.push(o);
        }
        m.set("vertices", vs); m.set("faces", fs); m.set("next", next_id);
        return m;
    }
    Json engineering_json() const {
        Json eng = Json::object();
        eng.set("mesh", mesh_json());
        Json props = Json::object();
        for (const auto& kv : properties) props.set(kv.first, kv.second);
        eng.set("properties", props);
        return eng;
    }
};