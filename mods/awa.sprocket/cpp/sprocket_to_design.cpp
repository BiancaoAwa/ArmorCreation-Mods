#include "json.hpp"
#include "geom.hpp"
#include "clean.hpp"

#include <algorithm>
#include <chrono>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

namespace fs = std::filesystem;

static const double GROUND_Y = -0.74;
static const double MOUNT_HEIGHT = 0.52;
static const double RING_HEIGHT = 0.05;
static const int DESIGN_VERSION = 34;
static const int ARMOR_PANELS = 11;

static const std::vector<std::string> MATERIALS = {"rolled", "cast", "ceramic", "composite", "fiber", "aluminum", "elastic", "air", "space", "shell"};

// ---------------------------------------------------------------- JSON shortcuts
static const Json& jget(const Json& j, const std::string& k) {
    static const Json null_json;
    const Json* p = j.get(k);
    return p ? *p : null_json;
}
static double jnum(const Json& j, const std::string& k, double def = 0.0) {
    const Json* p = j.get(k);
    return p ? p->number(def) : def;
}
static long long jint(const Json& j, const std::string& k, long long def = 0) {
    const Json* p = j.get(k);
    return p ? p->integer(def) : def;
}
static std::string jstr(const Json& j, const std::string& k, const std::string& def = "") {
    const Json* p = j.get(k);
    return p && p->is_string() ? p->s : def;
}
static bool jbool(const Json& j, const std::string& k, bool def = false) {
    const Json* p = j.get(k);
    return p ? p->boolean(def) : def;
}
static Json jnum_or_null(const Json& j, const std::string& k) {
    const Json* p = j.get(k);
    return p ? *p : Json(nullptr);
}
static Json jarr_double(std::initializer_list<double> vals) {
    Json a = Json::array();
    for (double v : vals) a.push(v);
    return a;
}
static Json jarr_int(std::initializer_list<int> vals) {
    Json a = Json::array();
    for (int v : vals) a.push(v);
    return a;
}

// ---------------------------------------------------------------- design defaults (v34)
static Json armor_initial(double mm) {
    Json arr = Json::array();
    for (int i = 0; i < ARMOR_PANELS; ++i) {
        Json row = Json::array();
        row.push(mm); row.push(0.0); row.push(0.0); row.push(0.0);
        arr.push(row);
    }
    return arr;
}

static Json blank_design() {
    Json hull = Json::object();
    hull.set("length", 5.65); hull.set("width", 2.62); hull.set("height", 1.48);
    hull.set("nose", 0.09); hull.set("tail", 0.06); hull.set("roof", 0.06); hull.set("armor", 28.0);
    hull.set("front_upper", 0.0); hull.set("front_lower", 0.0); hull.set("rear_upper", 0.0);
    hull.set("rear_lower", 0.0); hull.set("rear_shift", 0.0); hull.set("lower_delta", 0.0); hull.set("upper_delta", 0.0);
    hull.set("recess", 0.37); hull.set("shoulder", 0.43);
    hull.set("front_upper", 12.0); hull.set("front_lower", 16.0);
    hull.set("plating", armor_initial(28.0));
    hull.set("growth", 0.0);

    Json running = Json::object();
    running.set("width", 0.46); running.set("offset", 1.39); running.set("rest", 0.38); running.set("travel", 0.28);
    running.set("spring", 175.0); running.set("damper", 13.0); running.set("grip", 1.08); running.set("speed", 10.8); running.set("gear", 9.0);
    running.set("drive_radius", 0.43); running.set("idler_radius", 0.4); running.set("drive_lift", 0.3); running.set("idler_lift", 0.24);
    running.set("end_gap", 0.6); running.set("return_rollers", 2.0); running.set("layout_count", 8.0); running.set("layout_radius", 0.36);
    running.set("layout_spacing", 0.8); running.set("layout_type", 0.0); running.set("belt_thickness", 0.045); running.set("wheel_style", 0.0);
    running.set("mount_y", 0.0); running.set("track_style", 0.0); running.set("drive_trim", 0.0); running.set("idler_trim", 0.0);
    running.set("roller_trim", 0.0); running.set("shoe_length", 0.0);

    Json d = Json::object();
    d.set("version", DESIGN_VERSION);
    d.set("hull", hull);
    d.set("armor", Json::array());
    d.set("skirt_groups", Json::array());
    Json wheels = Json::array(); wheels.push(Json::array()); wheels.push(Json::array());
    d.set("wheels", wheels);
    Json tracks = Json::array(); tracks.push(false); tracks.push(false);
    d.set("tracks", tracks);
    Json susp = Json::array(); susp.push(false); susp.push(false);
    d.set("suspension", susp);
    d.set("running", running);
    d.set("turrets", Json::array());
    d.set("guns", Json::array());
    d.set("next_station_id", 1);
    d.set("modules", Json::array());
    d.set("accessories", Json::array());
    d.set("optics", Json::array());
    d.set("hatches", Json::array());
    d.set("smoke_profiles", Json::object());
    return d;
}

static Json new_turret() {
    Json t = Json::object();
    t.set("id", 0);
    Json p = Json::array(); p.push(0.0); p.push(0.0); p.push(-0.26); t.set("p", p);
    t.set("width", 1.98); t.set("length", 1.86); t.set("height", 0.77);
    t.set("speed", 44.0); t.set("armor", 33.0); t.set("plating", armor_initial(33.0)); t.set("growth", 0.0);
    return t;
}

static Json new_gun(int host) {
    Json g = Json::object();
    g.set("id", 0); g.set("turret_id", host);
    Json p = Json::array(); p.push(0.0); p.push(0.0); p.push(0.0); g.set("p", p);
    g.set("mount_height", 0.52); g.set("size", 75.0); g.set("calibers", 38.0);
    g.set("speed", 160.0); g.set("reload", 1.65);
    g.set("depression", -10.0); g.set("elevation", 24.0); g.set("group", 1); g.set("primary", false); g.set("elevation_link", 0);
    g.set("profile", 0.0); g.set("shape", 0.0); g.set("wall", 26.0);
    return g;
}

static Json make_optic(double px, double py, double pz, int kind) {
    Json o = Json::object();
    o.set("type", kind);
    Json p = Json::array(); p.push(px); p.push(py); p.push(pz); o.set("p", p);
    o.set("thickness", 0.0); o.set("bearing", 0.0);
    Json axes = Json::array(); axes.push(1.0); axes.push(1.0); axes.push(1.0); o.set("size_axes", axes);
    Json m = Json::object();
    m.set("host", "hull"); m.set("turret_id", 0); m.set("face", 0); m.set("patch", 0); m.set("u", 0.0); m.set("v", 0.0);
    Json rot = Json::array(); rot.push(0.0); rot.push(0.0); rot.push(0.0); m.set("rotation", rot);
    o.set("mount", m);
    return o;
}

// ---------------------------------------------------------------- Blueprint helpers
struct BP {
    Json root;
    std::vector<const Json*> objects;
    std::unordered_map<long long, const Json*> by_vuid;
    std::map<long long, const Json*> blueprints;

    explicit BP(Json data) : root(std::move(data)) {
        if (const Json* objs = root.get("objects"); objs && objs->is_array()) {
            for (const auto& o : objs->a) {
                if (!o.is_object()) continue;
                const Json* ptr = &o;
                objects.push_back(ptr);
                if (auto v = o.get("vuid"); v && v->is_int()) by_vuid[v->i] = ptr;
            }
        }
        if (const Json* bps = root.get("blueprints"); bps && bps->is_array()) {
            for (const auto& b : bps->a) {
                if (!b.is_object()) continue;
                if (auto id = b.get("id"); id && id->is_int()) blueprints[id->i] = &b;
            }
        }
    }
    const Json* bpdef_of(const Json& o, const std::string& key) const {
        const Json* id = o.get(key);
        if (!id || !id->is_number()) return nullptr;
        auto it = blueprints.find(id->integer(-999999));
        if (it == blueprints.end()) return nullptr;
        return it->second->get("blueprint");
    }
    const Json* bp_of_type(const std::string& type) const {
        const Json* bps = root.get("blueprints");
        if (!bps || !bps->is_array()) return nullptr;
        for (const auto& b : bps->a) {
            if (jstr(b, "type") == type) return b.get("blueprint");
        }
        return nullptr;
    }
};

struct WorldTRS {
    Vec3 pos;
    Mat3 R = mat_identity();
    Vec3 scale{1, 1, 1};
};

static std::vector<const Json*> obj_chain(const Json& o, const BP& bp) {
    std::vector<const Json*> out;
    const Json* cur = &o;
    int guard = 0;
    while (cur && guard < 64) {
        guard++;
        out.push_back(cur);
        auto pv = cur->get("pvuid");
        long long pvuid = pv ? pv->integer(-1) : -1;
        if (pvuid == -1) break;
        auto it = bp.by_vuid.find(pvuid);
        cur = it == bp.by_vuid.end() ? nullptr : it->second;
    }
    return out;
}

static WorldTRS world_trs(const Json& o, const BP& bp) {
    WorldTRS res;
    auto chain = obj_chain(o, bp);
    for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
        const Json& t = jget(**it, "transform");
        Vec3 p = vec3_from_json(t.get("pos"), Vec3(0, 0, 0));
        Vec3 s = vec3_from_json(t.get("scale"), Vec3(1, 1, 1));
        const Json* rot = t.get("rot");
        Vec3 sp{res.scale.x * p.x, res.scale.y * p.y, res.scale.z * p.z};
        res.pos += mat_vec(res.R, sp);
        res.R = mat_mul(res.R, rot_mat_deg(rot ? *rot : Json::array()));
        res.scale = {res.scale.x * s.x, res.scale.y * s.y, res.scale.z * s.z};
    }
    return res;
}

static double world_yaw_deg(const Json& o, const BP& bp) {
    WorldTRS w = world_trs(o, bp);
    double yaw = std::atan2(w.R[0][2], w.R[2][2]) * 180.0 / M_PI;
    yaw = std::fmod(-yaw + 180.0, 360.0);
    if (yaw < 0) yaw += 360.0;
    yaw -= 180.0;
    if (std::abs(yaw + 180.0) < 1e-4) yaw = 180.0;
    return round_to(yaw, 2);
}

static Vec3 world_up(const Json& o, const BP& bp) {
    WorldTRS w = world_trs(o, bp);
    return {w.R[0][1], w.R[1][1], -w.R[2][1]};
}

// ---------------------------------------------------------------- engine size model
struct EngineSpec { double sx, sy, sz; int cyl; };
static EngineSpec ac_engine_spec(const std::string& fam) {
    static const std::map<std::string, EngineSpec> M = {
        {"v_gas", {1.16, 0.69, 0.99, 8}}, {"v_diesel", {1.19, 0.72, 1.07, 8}},
        {"radial_gas", {1.16, 1.03, 0.73, 9}}, {"inline", {0.78, 0.64, 1.01, 6}},
        {"inline_diesel", {0.79, 0.69, 1.06, 6}}, {"turbine_compact", {1.11, 0.75, 1.15, 0}},
        {"turbine_heavy", {1.42, 0.92, 1.44, 0}},
    };
    auto it = M.find(fam);
    return it == M.end() ? M.at("v_gas") : it->second;
}
static Vec3 ac_engine_size(const std::string& family, int size_idx, int rating_idx, int disp_idx, int cylinders) {
    static const double SZ[3] = {0.84, 1.0, 1.19};
    static const double PW[3] = {0.78, 1.0, 1.27};
    static const double DS[3] = {0.84, 1.0, 1.19};
    EngineSpec sp = ac_engine_spec(family);
    double k = SZ[std::max(0, std::min(2, size_idx))] *
               std::pow(PW[std::max(0, std::min(2, rating_idx))], 0.24) *
               std::pow(DS[std::max(0, std::min(2, disp_idx))], 0.26);
    double ex = sp.sx * k, ey = sp.sy * k, ez = sp.sz * k;
    if (family == "radial_gas" && sp.cyl) {
        double rel = std::pow(std::max(0.2, cylinders / (double)sp.cyl), 0.35);
        ex *= rel; ey *= rel;
    } else if (sp.cyl && cylinders > 0) {
        ez *= 0.34 + 0.66 * std::min(1.0, cylinders / (double)sp.cyl);
    }
    return {ex, ey, ez};
}
static double module_local_height(const Json& m) {
    std::string t = jstr(m, "type");
    if (t == "engine") {
        double pr = jnum(m, "power_rating", 1.0);
        int ridx = pr > 1.1 ? 2 : (pr > 0.9 ? 1 : 0);
        int sz = (int)std::llround(jnum(m, "engine_size", 1.0));
        int disp = (int)std::llround(jnum(m, "displacement", 1.0));
        int cyl = (int)jnum(m, "cylinders", 8);
        return ac_engine_size(jstr(m, "engine_family", "v_gas"), sz, ridx, disp, cyl).y;
    }
    if (t == "fuel") {
        const Json* ts = m.get("tank_size");
        return ts && ts->is_array() && ts->a.size() > 1 ? ts->a[1].number() : 0.6;
    }
    if (t == "ammo") {
        const Json* rs = m.get("rack_size");
        return rs && rs->is_array() && rs->a.size() > 1 ? rs->a[1].number() : 0.52;
    }
    if (t == "gearbox") return 0.37;
    if (t == "driver" || t == "gunner" || t == "loader" || t == "commander") return 0.70;
    if (t == "electric_elevation_unit") return 0.18;
    if (t == "electric_traverse_unit") return 0.19;
    return 0.0;
}

// ---------------------------------------------------------------- structure classification / mesh decoding
static bool contains_ci(const std::string& s, const std::string& pat) {
    std::string a = s, b = pat;
    std::transform(a.begin(), a.end(), a.begin(), [](unsigned char c) { return (char)std::tolower(c); });
    std::transform(b.begin(), b.end(), b.begin(), [](unsigned char c) { return (char)std::tolower(c); });
    return a.find(b) != std::string::npos;
}
static bool decor_structure_name(const BP& bp, const Json& obj, std::string* out = nullptr) {
    const Json* bpdef = nullptr;
    auto it = obj.get("structureBlueprintVuid");
    if (it && it->is_number()) {
        auto bit = bp.blueprints.find(it->integer());
        if (bit != bp.blueprints.end()) bpdef = bit->second->get("blueprint");
    }
    long long mv = -1;
    if (bpdef) {
        auto mj = bpdef->get("bodyMeshVuid");
        if (mj && mj->is_number()) mv = mj->integer();
    }
    if (mv == -1) return false;
    const Json* meshes = bp.root.get("meshes");
    std::string nm;
    if (meshes && meshes->is_array()) {
        for (const auto& m : meshes->a) {
            if (jint(m, "vuid", -1) == mv) {
                const Json* md = m.get("meshData");
                if (md) nm = jstr(*md, "name");
                break;
            }
        }
    }
    bool hit = contains_ci(nm, "50 cal") || contains_ci(nm, "50cal") || contains_ci(nm, "m2hb");
    if (hit && out) *out = nm;
    return hit;
}

struct ChainItem { const Json* obj; std::vector<const Json*> chain; };

static void classify_structures(const BP& bp, ChainItem& hull, ChainItem& turret,
                                std::vector<ChainItem>& hull_ex, std::vector<ChainItem>& turret_ex,
                                bool& has_hull, bool& has_turret) {
    has_hull = has_turret = false;
    static const char* GUN_KEYS[] = {"mantlet", "cannon", "cannonBarrelSegment", "trunnions"};
    for (const Json* o : bp.objects) {
        if (!o->has("structureBlueprintVuid")) continue;
        auto chain = obj_chain(*o, bp);
        bool under_ring = false;
        for (const Json* c : chain) if (c->has("turretRing")) { under_ring = true; break; }
        bool gun = false;
        for (const Json* c : chain) {
            for (const char* k : GUN_KEYS) if (c->has(k)) { gun = true; break; }
            if (gun) break;
        }
        long long pv = jint(*o, "pvuid", -1);
        if (!under_ring && pv == -1 && !has_hull) { hull = {o, chain}; has_hull = true; }
        else if (under_ring && !gun) {
            if (!has_turret) { turret = {o, chain}; has_turret = true; }
            else turret_ex.push_back({o, chain});
        } else if (under_ring && gun) turret_ex.push_back({o, chain});
        else hull_ex.push_back({o, chain});
    }
    if (!has_turret) {
        for (auto& c : turret_ex) hull_ex.push_back(c);
        turret_ex.clear();
    }
}

static std::vector<double> tri_axis_hits(const std::vector<Vec3>& verts, const std::vector<std::vector<int>>& faces,
                                         double o1, double o2, int axis) {
    std::vector<double> out;
    for (const auto& f : faces) {
        if (f.size() < 3) continue;
        for (size_t ti = 1; ti + 1 < f.size(); ++ti) {
            const Vec3& a = verts[f[0]];
            const Vec3& b = verts[f[ti]];
            const Vec3& c = verts[f[ti + 1]];
            double p = a[axis], q = b[axis], r = c[axis];
            int uaix = (axis + 1) % 3, vaix = (axis + 2) % 3;
            double ua = a[uaix] - o1, ub = b[uaix] - o1, uc = c[uaix] - o1;
            double va = a[vaix] - o2, vb = b[vaix] - o2, vc = c[vaix] - o2;
            double den = (vb - vc) * (ua - uc) + (uc - ub) * (va - vc);
            if (std::abs(den) < 1e-12) continue;
            double w1 = ((vb - vc) * (-uc) + (uc - ub) * (-vc)) / den;
            double w2 = ((vc - va) * (-uc) + (ua - uc) * (-vc)) / den;
            double w3 = 1.0 - w1 - w2;
            if (w1 < -1e-6 || w2 < -1e-6 || w3 < -1e-6) continue;
            out.push_back(w1 * p + w2 * q + w3 * r);
        }
    }
    return out;
}
static std::optional<double> front_z(const std::vector<Vec3>& verts, const std::vector<std::vector<int>>& faces, double x, double y) {
    auto hits = tri_axis_hits(verts, faces, x, y, 2);
    if (hits.empty()) return std::nullopt;
    return *std::min_element(hits.begin(), hits.end());
}

static std::optional<Vec3> poly_normal(const std::vector<Vec3>& pts) {
    int n = (int)pts.size();
    if (!n) return std::nullopt;
    Vec3 c(0, 0, 0); for (auto& p : pts) c += p; c = c / (double)n;
    Vec3 s(0, 0, 0);
    for (int i = 0; i < n; ++i) {
        Vec3 a = pts[i] - c;
        Vec3 b = pts[(i + 1) % n] - c;
        s.x += a.y * b.z - a.z * b.y;
        s.y += a.z * b.x - a.x * b.z;
        s.z += a.x * b.y - a.y * b.x;
    }
    double L = length(s);
    if (L <= 1e-12) return std::nullopt;
    return s / L;
}
static bool on_piece(const std::vector<Vec3>& pts, const Vec3& n, const Vec3& p, double tol = 0.002) {
    int m = (int)pts.size();
    for (int i = 0; i < m; ++i) {
        Vec3 e = pts[(i + 1) % m] - pts[i];
        Vec3 d = p - pts[i];
        Vec3 cr = cross(e, d);
        if (dot(cr, n) < -tol * length(e)) return false;
    }
    return true;
}
static std::optional<double> game_surface_y(const Json& eng, double x, double z, bool up) {
    const Json* mesh = eng.get("mesh");
    if (!mesh) return std::nullopt;
    const Json& V = jget(*mesh, "vertices");
    const Json& F = jget(*mesh, "faces");
    if (!V.is_array() || V.a.empty()) return std::nullopt;
    double miny = 1e30, maxy = -1e30;
    for (const auto& v : V.a) { miny = std::min(miny, v.a[1].number()); maxy = std::max(maxy, v.a[1].number()); }
    double start = up ? miny - 1.0 : maxy + 1.0;
    double ray = up ? 1.0 : -1.0;
    std::optional<double> best;
    if (!F.is_array()) return best;
    for (const auto& f : F.a) {
        if (jbool(f, "open")) continue;
        std::vector<Vec3> pts;
        for (const auto& idx : jget(f, "indices").a) {
            const auto& pv = V.a.at((size_t)idx.integer());
            pts.push_back({pv.a[0].number(), pv.a[1].number(), pv.a[2].number()});
        }
        if (pts.size() < 3) continue;
        auto nopt = poly_normal(pts);
        if (!nopt) continue;
        Vec3 n = *nopt;
        double facing = ray * n.y;
        if (facing >= -0.001) continue;
        double t = (pts[0].y - start) / ray;
        if (t < 0.0 || (best && t >= *best)) continue;
        Vec3 pt{x, start + ray * t, z};
        if (!on_piece(pts, n, pt)) continue;
        best = t;
    }
    if (!best) return std::nullopt;
    return round_to(start + ray * *best, 6);
}

struct RawMesh {
    bool ok = false;
    std::vector<Vec3> verts;
    std::vector<std::vector<int>> faces;
    std::vector<std::optional<double>> thick;
    int dropped = 0;
    std::string fmt, type;
    Json shape;
};

static RawMesh gen_three_split_turret(const BP& bp, const Json& md) {
    RawMesh out;
    long long gen = jint(md, "generationBlueprintVuid", -1);
    const Json* gblue = nullptr;
    auto it = bp.blueprints.find(gen);
    if (it != bp.blueprints.end()) gblue = it->second;
    const Json* gd = nullptr;
    if (gblue) { auto b = gblue->get("blueprint"); if (b) gd = b->get("generationData"); }
    if (!gd) return out;
    const Json* shp = gd->get("shape");
    if (!shp || !shp->is_array() || shp->a.size() < 5) return out;
    const auto& sh = shp->a;
    auto sv = [&](size_t i, double def) { return i < sh.size() ? sh[i].number(def) : def; };
    double fl = sv(0, 0), ml = sv(1, 0), rl = sv(2, 0), width = sv(3, 0), height = sv(4, 0);
    double fa = sv(5, 26.0) * M_PI / 180.0;
    double fdrop = sv(6, 0.2);
    double fch = sv(7, 25.0) * M_PI / 180.0;
    double rdrop = sv(8, 0.18);
    double ra = sv(9, 18.0) * M_PI / 180.0;
    double rch = sv(10, 12.0) * M_PI / 180.0;
    double ma = sv(11, 16.0) * M_PI / 180.0;
    double total = fl + ml + rl;
    double kz = total > 0 ? std::min(1.0, 3.90 / total) : 1.0;
    double hw = width * 0.5;
    double y_front = std::max(0.35 * height, height - fdrop);
    double y_rear = std::max(0.35 * height, height - rdrop);
    double top_hw_mid = hw - std::tan(ma) * height;
    double z_mf = ml * 0.5 * kz, z_mr = -ml * 0.5 * kz;
    double z_fb = z_mf + fl * kz, z_rb = z_mr - rl * kz;
    double f_hw_b = hw - std::tan(fch) * fl * kz;
    double f_hw_t = f_hw_b - std::tan(fch) * y_front;
    double r_hw_b = hw - std::tan(rch) * rl * kz;
    double r_hw_t = r_hw_b - std::tan(rch) * y_rear;
    double z_ft = z_fb - std::tan(fa) * y_front;
    double z_rt = z_rb + std::tan(ra) * y_rear;
    struct Station { double hwb, hwt, zb, zt, yt; };
    Station st[4] = {
        {std::max(0.30, r_hw_b), std::max(0.25, r_hw_t), z_rb, z_rt, y_rear},
        {hw, std::max(0.40, top_hw_mid), z_mr, z_mr, height},
        {hw, std::max(0.40, top_hw_mid), z_mf, z_mf, height},
        {std::max(0.30, f_hw_b), std::max(0.25, f_hw_t), z_fb, z_ft, y_front},
    };
    for (const auto& s : st) {
        out.verts.push_back({-s.hwb, 0.0, round_to(s.zb, 6)});
        out.verts.push_back({ s.hwb, 0.0, round_to(s.zb, 6)});
        out.verts.push_back({ s.hwt, round_to(s.yt, 6), round_to(s.zt, 6)});
        out.verts.push_back({-s.hwt, round_to(s.yt, 6), round_to(s.zt, 6)});
    }
    const Json* arp = gd->get("armour");
    auto av = [&](size_t i, double def) { return arp && arp->is_array() && i < arp->a.size() ? arp->a[i].number(def) : def; };
    double a_ring = av(0, 100), a_side = av(1, 50), a_roof = av(2, 30), a_front = av(3, 70), a_fcheek = av(4, 50);
    double a_froof = av(5, 30), a_rear = av(6, 30), a_rcheek = av(7, 25), a_rroof = av(8, 15);
    for (int s = 0; s < 3; ++s) {
        int a = s * 4, b = (s + 1) * 4;
        out.faces.push_back({a + 0, a + 1, b + 1, b + 0}); out.thick.push_back(a_ring);
        double roof_mm = s == 0 ? a_rroof : (s == 1 ? a_roof : a_froof);
        out.faces.push_back({a + 3, b + 3, b + 2, a + 2}); out.thick.push_back(roof_mm);
        double side_mm = s == 0 ? a_rcheek : (s == 1 ? a_side : a_fcheek);
        out.faces.push_back({a + 0, b + 0, b + 3, a + 3}); out.thick.push_back(side_mm);
        out.faces.push_back({a + 1, a + 2, b + 2, b + 1}); out.thick.push_back(side_mm);
    }
    out.faces.push_back({12, 13, 14, 15}); out.thick.push_back(a_front);
    out.faces.push_back({1, 0, 3, 2}); out.thick.push_back(a_rear);
    out.fmt = "TST"; out.type = "plateStructureMesh";
    out.shape = *shp;
    out.ok = true;
    return out;
}

static RawMesh decode_mesh(const BP& bp, long long mesh_vuid) {
    RawMesh out;
    const Json* meshes = bp.root.get("meshes");
    if (!meshes || !meshes->is_array()) return out;
    const Json* me = nullptr;
    for (const auto& m : meshes->a) if (jint(m, "vuid", -999999) == mesh_vuid) { me = &m; break; }
    if (!me) return out;
    const Json* mdp = me->get("meshData");
    if (!mdp) return out;
    const Json& md = *mdp;
    std::string fmt = jstr(md, "format");
    std::string fmt_up = fmt;
    std::transform(fmt_up.begin(), fmt_up.end(), fmt_up.begin(), [](unsigned char c) { return (char)std::toupper(c); });
    if (fmt_up == "TST" || md.has("generationBlueprintVuid")) {
        RawMesh tst = gen_three_split_turret(bp, md);
        if (tst.ok) return tst;
    }
    const Json* m = md.get("mesh");
    if (!m) return out;
    const Json* V = m->get("vertices");
    if (!V || !V->is_array() || V->a.size() < 9) return out;
    for (const auto& v : V->a) if (!v.is_number()) return out;
    for (size_t i = 0; i + 2 < V->a.size(); i += 3)
        out.verts.push_back({V->a[i].number(), V->a[i + 1].number(), V->a[i + 2].number()});
    out.dropped = 0;
    if (const Json* fs = m->get("faces"); fs && fs->is_array()) {
        for (const auto& f : fs->a) {
            std::vector<int> idx;
            for (const auto& iv : jget(f, "v").a) idx.push_back((int)iv.integer());
            std::set<int> uniq(idx.begin(), idx.end());
            bool bad = idx.size() < 3 || uniq.size() != idx.size();
            if (!bad) for (int i : idx) if (i < 0 || i >= (int)out.verts.size()) { bad = true; break; }
            if (bad) { out.dropped++; continue; }
            std::reverse(idx.begin(), idx.end());
            out.faces.push_back(idx);
            double sum = 0; int cnt = 0;
            if (const Json* tp = f.get("t"); tp && tp->is_array()) {
                for (const auto& tv : tp->a) if (tv.is_number()) { sum += tv.number(); cnt++; }
            }
            out.thick.push_back(cnt ? std::optional<double>(sum / cnt) : std::nullopt);
        }
    }
    out.fmt = fmt; out.type = jstr(*me, "type"); out.ok = true;
    return out;
}

// ---------------------------------------------------------------- cleanup / mesh assembly
static void split_and_orient(std::vector<Vec3>& verts, std::vector<std::vector<int>>& faces,
                             std::vector<std::optional<double>>& thick, double planar_tol, Json& stats) {
    std::vector<std::vector<int>> out_f;
    std::vector<std::optional<double>> out_t;
    int kept = 0, fans = 0, dropped = 0;
    for (size_t fi = 0; fi < faces.size(); ++fi) {
        const auto& f = faces[fi];
        std::vector<Vec3> pts;
        for (int i : f) pts.push_back(verts[i]);
        Vec3 n = face_normal(pts);
        if (length(n) * 0.5 < 1e-10) { dropped++; continue; }
        bool need = false;
        if (f.size() > 3) {
            double pe = planarity_error(pts);
            double ce = convexity_error(pts);
            if (pe > planar_tol || ce > 0.02) need = true;
        }
        if (need) {
            fans++;
            for (size_t k = 1; k + 1 < f.size(); ++k) {
                out_f.push_back({f[0], f[k], f[k + 1]});
                out_t.push_back(thick[fi]);
            }
        } else {
            kept++;
            out_f.push_back(f);
            out_t.push_back(thick[fi]);
        }
    }
    OrientStats os;
    orient_outward(verts, out_f, false, os);
    faces = std::move(out_f);
    thick = std::move(out_t);
    stats = Json::object();
    stats.set("kept_polys", kept); stats.set("tri_fans", fans); stats.set("dropped_degenerate", dropped);
    stats.set("components", os.components); stats.set("closed", os.closed); stats.set("open", os.open); stats.set("flipped", os.flipped);
}

static int dedupe_faces(std::vector<std::vector<int>>& faces, std::vector<std::optional<double>>& thick) {
    std::set<std::vector<int>> seen;
    std::vector<std::vector<int>> of;
    std::vector<std::optional<double>> ot;
    int dropped = 0;
    for (size_t i = 0; i < faces.size(); ++i) {
        auto key = faces[i];
        std::sort(key.begin(), key.end());
        if (!seen.insert(key).second) { dropped++; continue; }
        of.push_back(faces[i]);
        ot.push_back(thick[i]);
    }
    faces = std::move(of);
    thick = std::move(ot);
    return dropped;
}

static int cap_top_openings(std::vector<Vec3>& verts, std::vector<std::vector<int>>& faces, std::vector<std::optional<double>>& thick) {
    if (faces.empty()) return 0;
    double ymax = -1e30;
    for (const auto& v : verts) ymax = std::max(ymax, v.y);
    struct EdgeUse { int a, b, fi; };
    std::map<std::pair<int, int>, std::vector<EdgeUse>> edges;
    for (size_t fi = 0; fi < faces.size(); ++fi) {
        auto& f = faces[fi];
        for (size_t k = 0; k < f.size(); ++k) {
            int a = f[k], b = f[(k + 1) % f.size()];
            if (a == b) continue;
            auto key = a < b ? std::make_pair(a, b) : std::make_pair(b, a);
            edges[key].push_back({a, b, (int)fi});
        }
    }
    std::map<int, std::vector<std::pair<int, int>>> nxt;
    std::vector<EdgeUse> boundary;
    for (const auto& kv : edges) if (kv.second.size() == 1) {
        auto e = kv.second[0];
        nxt[e.a].push_back({e.b, e.fi});
        boundary.push_back(e);
    }
    std::set<std::pair<int, int>> used;
    int added = 0;
    for (const auto& e0 : boundary) {
        if (used.count({e0.a, e0.b})) continue;
        std::vector<int> loop;
        std::pair<int, int> cur{e0.a, e0.b};
        bool closed = false;
        while (!used.count(cur)) {
            used.insert(cur);
            loop.push_back(cur.first);
            if (cur.second == e0.a) { closed = true; break; }
            std::optional<std::pair<int, int>> cand;
            auto it = nxt.find(cur.second);
            if (it != nxt.end()) for (auto [c, fi] : it->second) if (!used.count({cur.second, c})) { cand = {cur.second, c}; break; }
            if (!cand) break;
            cur = *cand;
        }
        if (loop.size() < 3 || !closed) continue;
        double ymin = 1e30, ymax2 = -1e30;
        for (int i : loop) { ymin = std::min(ymin, verts[i].y); ymax2 = std::max(ymax2, verts[i].y); }
        if (ymax2 - ymin > 1e-3 || std::abs(verts[loop[0]].y - ymax) > 0.01) continue;
        double nx = 0, ny = 0, nz = 0;
        for (size_t k = 0; k < loop.size(); ++k) {
            const Vec3& p = verts[loop[k]];
            const Vec3& q = verts[loop[(k + 1) % loop.size()]];
            nx += (p.y - q.y) * (p.z + q.z);
            ny += (p.z - q.z) * (p.x + q.x);
            nz += (p.x - q.x) * (p.y + q.y);
        }
        if (std::abs(ny) < 1e-6 || std::abs(ny) < std::hypot(nx, nz) * 0.9) continue;
        if (std::abs(ny) * 0.5 < 0.01) continue;
        if (ny < 0) std::reverse(loop.begin(), loop.end());
        faces.push_back(loop);
        thick.push_back(e0.fi < (int)thick.size() ? thick[e0.fi] : std::nullopt);
        added++;
    }
    return added;
}

struct MeshPartResult {
    Json engineering;
    std::map<int, int> zone_count;
    std::vector<double> armor_vals;
};

static MeshPartResult build_mesh_part(std::vector<Vec3>& verts, std::vector<std::vector<int>>& faces,
                                      std::vector<std::optional<double>>& thick, double default_armor,
                                      int material_idx, double joint, const std::map<int, int>* legacy_map_override) {
    // legacy_map_override nullptr means hull: cap top openings and use ZONE_LEGACY.
    if (!legacy_map_override) cap_top_openings(verts, faces, thick);
    EngMesh mb;
    for (const auto& v : verts) mb.vertices.push_back({round_to(v.x, 6), round_to(v.y, 6), round_to(v.z, 6)});
    std::vector<int> normz(faces.size());
    for (size_t i = 0; i < faces.size(); ++i) {
        std::vector<Vec3> pts;
        for (int k : faces[i]) pts.push_back(mb.vertices[k]);
        normz[i] = zone_of_normal(face_normal(pts));
    }
    std::vector<size_t> order(faces.size());
    for (size_t i = 0; i < order.size(); ++i) order[i] = i;
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) {
        if (normz[a] != normz[b]) return normz[a] < normz[b];
        return a < b;
    });
    MeshPartResult res;
    static const std::map<int, int> ZONE_LEGACY = {{0, 0}, {1, 1}, {2, 2}, {3, 3}, {4, 4}, {6, 6}};
    for (size_t oi : order) {
        const auto& idx = faces[oi];
        std::vector<Vec3> pts;
        for (int k : idx) pts.push_back(mb.vertices[k]);
        Vec3 n = face_normal(pts);
        if (length(n) < 1e-9) continue;
        int zone = normz[oi];
        res.zone_count[zone]++;
        double mm = thick[oi] ? *thick[oi] : default_armor;
        mm = round_to(mm, 2);
        res.armor_vals.push_back(mm);
        int legacy = -1;
        if (legacy_map_override) {
            auto it = legacy_map_override->find(zone);
            if (it != legacy_map_override->end()) legacy = it->second;
        } else {
            auto it = ZONE_LEGACY.find(zone);
            if (it != ZONE_LEGACY.end()) legacy = it->second;
        }
        mb.add_face(idx, zone, mm, material_idx, joint, legacy, true, false);
    }
    res.engineering = mb.engineering_json();
    return res;
}

struct MeshRays {
    std::vector<Vec3> verts;
    std::vector<std::vector<int>> faces;
};
static MeshRays mesh_rays(const Json& part) {
    MeshRays r;
    const Json* eng = part.get("engineering");
    if (!eng) return r;
    const Json* mesh = eng->get("mesh");
    if (!mesh) return r;
    const Json* V = mesh->get("vertices");
    if (V && V->is_array()) for (const auto& v : V->a) r.verts.push_back({v.a[0].number(), v.a[1].number(), v.a[2].number()});
    const Json* F = mesh->get("faces");
    if (F && F->is_array()) for (const auto& f : F->a) {
        std::vector<int> idx;
        for (const auto& iv : jget(f, "indices").a) idx.push_back((int)iv.integer());
        r.faces.push_back(idx);
    }
    return r;
}

struct MeshStats {
    Vec3 lo, hi;
    double area = 0.0, mean = 0.0;
    std::map<int, std::pair<double, double>> zones;
    std::map<double, double> mm_area;
};
static double tri_area(const Vec3& a, const Vec3& b, const Vec3& c) {
    return 0.5 * length(cross(b - a, c - a));
}
static MeshStats mesh_stats(const Json& part) {
    MeshStats st;
    st.lo = {1e30, 1e30, 1e30}; st.hi = {-1e30, -1e30, -1e30};
    const Json* engp = part.get("engineering");
    if (!engp) return st;
    const Json& eng = *engp;
    const Json& m = jget(eng, "mesh");
    const Json& V = jget(m, "vertices");
    for (const auto& v : V.a) {
        Vec3 p{v.a[0].number(), v.a[1].number(), v.a[2].number()};
        st.lo.x = std::min(st.lo.x, p.x); st.lo.y = std::min(st.lo.y, p.y); st.lo.z = std::min(st.lo.z, p.z);
        st.hi.x = std::max(st.hi.x, p.x); st.hi.y = std::max(st.hi.y, p.y); st.hi.z = std::max(st.hi.z, p.z);
    }
    const Json& props = jget(eng, "properties");
    double total_a = 0, total_am = 0;
    for (const auto& f : jget(m, "faces").a) {
        const auto& idx = jget(f, "indices").a;
        if (idx.empty()) continue;
        auto getv = [&](const Json& iv) { const auto& pv = V.a.at((size_t)iv.integer()); return Vec3{pv.a[0].number(), pv.a[1].number(), pv.a[2].number()}; };
        Vec3 a = getv(idx[0]);
        double area = 0;
        for (size_t i = 1; i + 1 < idx.size(); ++i) area += tri_area(a, getv(idx[i]), getv(idx[i + 1]));
        long long fid = jint(f, "id", 0);
        double mm = 0.0;
        const Json* pr = props.get(std::to_string(fid));
        if (pr && pr->is_array() && !pr->a.empty()) mm = pr->a[0].number();
        total_a += area; total_am += area * mm;
        int z = (int)jint(f, "zone", 0);
        st.zones[z].first += area; st.zones[z].second += area * mm;
        st.mm_area[mm] += area;
    }
    st.area = total_a;
    st.mean = total_a != 0.0 ? total_am / total_a : 0.0;
    return st;
}
static void apply_mesh_meta(Json& meta) {
    MeshStats st = mesh_stats(meta);
    meta.set("width", round_to(st.hi.x - st.lo.x, 3));
    meta.set("length", round_to(st.hi.z - st.lo.z, 3));
    meta.set("height", round_to(st.hi.y - st.lo.y, 3));
    double mean = round_to(st.mean, 1);
    meta.set("armor", mean);
    meta.set("plating", armor_initial(std::max(8.0, std::min(300.0, mean))));
}

// ---------------------------------------------------------------- mounts / frames
struct Frame {
    std::string host, turret_part;
    int turret_id = 0, face = 0, patch = 0, profile = 1001, plane_index = 0, segment = 0;
    Vec3 bx, by, bz;
    Vec3 local_normal;
    std::vector<std::pair<double, double>> polygon;
    double x0 = 0, y0 = 0, w = 0, h = 0, plane_z = 0;
    double pitch = 0, yaw = 0, roll = 0;
    bool present = true;
};
static const std::pair<double, double> APERTURES[8] = {
    {0.28, 0.055}, {0.42, 0.2}, {0.24, 0.18}, {0.33, 0.25},
    {0.39, 0.39}, {0.41, 0.41}, {0.23, 0.23}, {0.25, 0.26}
};
static bool in_poly(double x, double y, const std::vector<std::pair<double, double>>& poly) {
    bool inside = false;
    int n = (int)poly.size();
    int j = n - 1;
    for (int i = 0; i < n; ++i) {
        double xi = poly[i].first, yi = poly[i].second;
        double xj = poly[j].first, yj = poly[j].second;
        if (((yi > y) != (yj > y)) && x < (xj - xi) * (y - yi) / ((yj - yi) != 0 ? (yj - yi) : 1e-12) + xi)
            inside = !inside;
        j = i;
    }
    return inside;
}
static bool load_game_frames(const std::string& name, const std::string& frames_dir, std::vector<Frame>& frames) {
    if (name.empty()) return false;
    fs::path p = fs::path(frames_dir) / (name + ".json");
    if (!fs::exists(p)) return false;
    Json raw = json_read_file(p.string());
    if (!raw.is_array()) return false;
    frames.clear();
    for (const auto& d : raw.a) {
        Frame f;
        f.host = jstr(d, "host");
        f.turret_id = (int)jint(d, "turret_id", 0);
        f.turret_part = jstr(d, "turret_part", "lower");
        f.face = (int)jint(d, "face", 0);
        f.patch = (int)jint(d, "patch", 0);
        const Json& b = jget(d, "basis");
        auto v3 = [](const Json& a) { return Vec3(a.a[0].number(), a.a[1].number(), a.a[2].number()); };
        if (b.is_array() && b.a.size() >= 3) { f.bx = v3(b.a[0]); f.by = v3(b.a[1]); f.bz = v3(b.a[2]); }
        for (const auto& pt : jget(d, "polygon").a) f.polygon.push_back({pt.a[0].number(), pt.a[1].number()});
        const Json& rect = jget(d, "rect");
        if (rect.is_array() && rect.a.size() >= 4) { f.x0 = rect.a[0].number(); f.y0 = rect.a[1].number(); f.w = rect.a[2].number(); f.h = rect.a[3].number(); }
        f.plane_z = jnum(d, "plane_z", 0);
        f.profile = (int)jint(d, "profile", 1001);
        f.plane_index = (int)jint(d, "plane_index", 0);
        f.segment = (int)jint(d, "segment", 0);
        f.local_normal = vec3_from_json(d.get("local_normal"));
        const Json& rot = jget(d, "rotation");
        if (rot.is_array() && rot.a.size() >= 3) { f.pitch = rot.a[0].number(); f.yaw = rot.a[1].number(); f.roll = rot.a[2].number(); }
        f.present = jbool(d, "present", true);
        frames.push_back(f);
    }
    return true;
}
static Vec3 frame_surface(const Frame& f, double u, double v) {
    double cx = f.x0 + f.w * u, cy = f.y0 + f.h * v;
    return f.bx * cx + f.by * cy + f.bz * f.plane_z;
}
static Json make_frame_mount(const Frame& f, double cx, double cy, double gap) {
    double u = (cx - f.x0) / f.w, v = (cy - f.y0) / f.h;
    Json m = Json::object();
    m.set("host", f.host); m.set("turret_id", f.turret_id);
    m.set("face", (double)f.face); m.set("patch", (double)f.patch);
    m.set("profile", f.profile); m.set("plane_index", f.plane_index); m.set("segment", f.segment);
    m.set("local_normal", jarray3(round_to(f.local_normal.x, 6), round_to(f.local_normal.y, 6), round_to(f.local_normal.z, 6)));
    m.set("u", round_to(u, 6)); m.set("v", round_to(v, 6)); m.set("gap", gap);
    Json rot = Json::array(); rot.push(round_to(f.pitch, 6)); rot.push(round_to(f.yaw, 6)); rot.push(round_to(f.roll, 6));
    m.set("rotation", rot);
    if (f.host == "turret") m.set("turret_part", f.turret_part);
    return m;
}
static bool eligible_obs(int kind, const Frame& f) {
    if (!f.present) return false;
    if (kind >= 2) { if (f.face != 0) return false; }
    else { if (f.face == 0 || std::abs(f.local_normal.y) >= 0.87) return false; }
    return kind >= 4 || f.turret_id == 0;
}
static std::pair<std::optional<Json>, std::optional<Vec3>> place_observation(const std::vector<Frame>& frames, int kind, const Vec3& near_local, int turret_id) {
    std::optional<double> bestd;
    Json bestm = nullptr;
    Vec3 bests;
    auto ap = APERTURES[std::max(0, std::min(7, kind))];
    double mx = ap.first * 0.5 + 0.012, my = ap.second * 0.5 + 0.012;
    double hx = ap.first * 0.5 + 0.002, hy = ap.second * 0.5 + 0.002;
    for (const auto& fr : frames) {
        if (fr.turret_id != turret_id || !eligible_obs(kind, fr)) continue;
        if (fr.w <= mx * 2 || fr.h <= my * 2) continue;
        double pjx = dot(near_local, fr.bx), pjy = dot(near_local, fr.by);
        double cx = std::min(std::max(pjx, fr.x0 + mx), fr.x0 + fr.w - mx);
        double cy = std::min(std::max(pjy, fr.y0 + my), fr.y0 + fr.h - my);
        bool ok = true;
        for (double sx : {-1.0, 1.0}) for (double sy : {-1.0, 1.0}) {
            if (!in_poly(cx + sx * hx, cy + sy * hy, fr.polygon)) { ok = false; break; }
        }
        if (!ok) continue;
        Vec3 surf = frame_surface(fr, (cx - fr.x0) / fr.w, (cy - fr.y0) / fr.h);
        double dist = dot(surf - near_local, surf - near_local);
        if (!bestd || dist < *bestd) {
            bestd = dist;
            bestm = make_frame_mount(fr, cx, cy, 0.0);
            bests = surf;
        }
    }
    if (!bestd) return {std::nullopt, std::nullopt};
    return {bestm, bests};
}
static std::pair<std::optional<Json>, std::optional<Vec3>> place_surface(const std::vector<Frame>& frames, const Vec3& near_local, int turret_id, double gap = 0.002, double margin = 0.06, double normal_min = -0.25) {
    std::optional<double> bestd;
    Json bestm = nullptr;
    Vec3 bests;
    for (const auto& fr : frames) {
        if (fr.turret_id != turret_id || !fr.present) continue;
        if (fr.face == 1 || fr.local_normal.y < normal_min) continue;
        if (fr.w <= margin * 2 || fr.h <= margin * 2) continue;
        double pjx = dot(near_local, fr.bx), pjy = dot(near_local, fr.by);
        std::optional<std::pair<double, double>> cand;
        for (double m : {margin, 0.02}) {
            double cx = std::min(std::max(pjx, fr.x0 + m), fr.x0 + fr.w - m);
            double cy = std::min(std::max(pjy, fr.y0 + m), fr.y0 + fr.h - m);
            if (in_poly(cx, cy, fr.polygon)) { cand = {cx, cy}; break; }
        }
        if (!cand) continue;
        Vec3 surf = frame_surface(fr, (cand->first - fr.x0) / fr.w, (cand->second - fr.y0) / fr.h);
        double dist = dot(surf - near_local, surf - near_local);
        if (!bestd || dist < *bestd) {
            bestd = dist;
            bestm = make_frame_mount(fr, cand->first, cand->second, gap);
            bests = surf;
        }
    }
    if (!bestd) return {std::nullopt, std::nullopt};
    return {bestm, bests};
}

// ---------------------------------------------------------------- strip old attachments
static bool own_by_host(const Json& item, const std::string& host, int tid, const std::string& default_host = "hull") {
    const Json* m = item.get("mount");
    if (!m || !m->is_object()) return false;
    if (jstr(*m, "host", default_host) != host) return false;
    return host == "hull" || (int)jnum(*m, "turret_id", 0) == tid;
}
static void strip_host(Json& design, const std::string& host, int tid) {
    for (const std::string key : {"armor", "accessories", "optics"}) {
        Json keep = Json::array();
        std::set<long long> dead_ids;
        for (const auto& it : jget(design, key).a) {
            if (own_by_host(it, host, tid)) {
                if (it.has("id")) dead_ids.insert(it.get("id")->integer());
            } else keep.push(it);
        }
        if (key == "armor") {
            bool changed = true;
            while (changed) {
                changed = false;
                Json k2 = Json::array();
                for (const auto& it : keep.a) {
                    const Json* m = it.get("mount");
                    bool dead = false;
                    if (m && m->is_object()) {
                        const Json* sid = m->get("support_id");
                        if (sid && sid->is_number() && dead_ids.count(sid->integer())) dead = true;
                    }
                    if (dead) { if (it.has("id")) dead_ids.insert(it.get("id")->integer()); changed = true; }
                    else k2.push(it);
                }
                keep = std::move(k2);
            }
        }
        design.set(key, keep);
    }
    Json hats = Json::array();
    for (const auto& h : jget(design, "hatches").a) {
        int ht = (int)jnum(h, "turret_id", 0);
        bool target = (host == "hull" && ht == 0) || (host == "turret" && ht == tid);
        if (!target) hats.push(h);
    }
    design.set("hatches", hats);
    if (host == "hull") design.set("skirt_groups", Json::array());
}

// ---------------------------------------------------------------- running gear (legacy v34 fields, blueprint driven)
static const std::map<std::string, std::vector<std::tuple<std::string, std::string, double>>>& wheel_catalog() {
    static const std::map<std::string, std::vector<std::tuple<std::string, std::string, double>>> CAT = {
        {"RW", {{"RW01", "WWII", 0.28}, {"RW02", "WWII", 0.36}, {"RW03", "WWII", 0.42}, {"RW04", "WWII", 0.40}, {"RW05", "WWII", 0.43},
                {"RW06", "cold", 0.41}, {"RW07", "cold", 0.37}, {"RW08", "cold", 0.40}, {"RW09", "cold", 0.36},
                {"RW10", "modern", 0.39}, {"RW11", "modern", 0.38}, {"RW12", "modern", 0.36}}},
        {"DS", {{"DS01", "WWII", 0.43}, {"DS02", "WWII", 0.41}, {"DS03", "WWII", 0.39}, {"DS04", "modern", 0.44}, {"DS05", "modern", 0.46}, {"DS06", "modern", 0.45}}},
        {"ID", {{"ID01", "WWII", 0.38}, {"ID02", "WWII", 0.36}, {"ID03", "cold", 0.38}, {"ID04", "modern", 0.41}, {"ID05", "modern", 0.38}}},
        {"RR", {{"RR01", "WWII", 0.16}, {"RR02", "cold", 0.17}, {"RR03", "cold", 0.16}, {"RR04", "modern", 0.18}}},
    };
    return CAT;
}
static std::optional<int> bp_year(const BP& bp) {
    const Json* hdr = bp.root.get("header");
    std::string s = hdr ? jstr(*hdr, "creationDate") : "";
    if (s.size() < 4) return std::nullopt;
    try { return std::stoi(s.substr(0, 4)); } catch (...) { return std::nullopt; }
}
static std::string running_era(const BP& bp) {
    auto y = bp_year(bp);
    if (!y) return "WWII";
    if (*y <= 1945) return "WWII";
    if (*y <= 1991) return "cold";
    return "modern";
}
static std::string pick_wheel(const std::string& role, double radius, const std::string& era) {
    auto it = wheel_catalog().find(role);
    if (it == wheel_catalog().end() || it->second.empty()) return "";
    std::vector<std::string> pref;
    if (era == "WWII") pref = {"WWII"};
    else if (era == "cold") pref = {"cold", "WWII", "modern"};
    else pref = {"modern", "cold", "WWII"};
    std::string best;
    std::pair<int, double> bestscore{999, 1e30};
    for (const auto& row : it->second) {
        std::string tag = std::get<1>(row);
        int pen = 9;
        for (size_t i = 0; i < pref.size(); ++i) if (pref[i] == tag) { pen = (int)i; break; }
        std::pair<int, double> sc{pen, std::abs(std::get<2>(row) - radius)};
        if (sc < bestscore) { bestscore = sc; best = std::get<0>(row); }
    }
    return best;
}
static double track_style_of(const BP& bp) {
    auto y = bp_year(bp);
    if (!y) return 0.0;
    if (*y < 1939) return 0.0;
    if (*y <= 1945) return 1.0;
    if (*y <= 1980) return 2.0;
    return 3.0;
}
static double wheel_style_of(double radius) {
    if (radius <= 0.31) return 1.0;
    if (radius >= 0.42) return 2.0;
    return 0.0;
}
static std::vector<double> wheel_positions_mm(const Json& b) {
    int n = (int)std::floor(jnum(b, "count", 0));
    double x0 = jnum(b, "xOrigin", 0.0), xo = jnum(b, "xOffset", 0.0);
    if (n <= 0) return {};
    double start = x0 + xo;
    if (n == 1) return {start};
    double length = jnum(b, "length", 0.0);
    double end = x0 + length - xo;
    std::vector<double> out;
    if (length > 0.0 && end > start) {
        for (int i = 0; i < n; ++i) out.push_back(start + (end - start) * i / (n - 1));
    } else {
        double step = jnum(b, "spacing", 0.0);
        for (int i = 0; i < n; ++i) out.push_back(start + i * step);
    }
    return out;
}
static Json wheel_model_entry(const std::string& model) {
    Json e = Json::object();
    if (model == "DS05") { e.set("model", "DS05"); e.set("radius", 0.3); e.set("y_trim", 0.18); }
    else if (model == "ID03") { e.set("gap", 0.18); e.set("model", "ID03"); e.set("radius", 0.3); e.set("y_trim", 0.28); }
    else if (model == "RR03") { e.set("model", "RR03"); e.set("radius", 0.16); e.set("width", 0.28); }
    else e.set("model", model);
    return e;
}
static void no_running(Json& design, Json& info, const std::string& reason) {
    design.o.erase("running"); design.o.erase("wheels"); design.o.erase("tracks"); design.o.erase("suspension");
    jget(info, "warnings"); // no-op to keep const warning helper simple
    if (Json* w = info.get_mut("warnings"); w && w->is_array()) w->push("running: blueprint has no tracks/wheels (" + reason + "), running gear not generated");
}
static Json apply_running(Json& design, const BP& bp, Json& info) {
    auto bpdef = [&](const Json* o, const std::string& key) -> const Json* {
        if (!o) return nullptr;
        const Json* id = o->get(key);
        if (!id || !id->is_number()) return nullptr;
        auto it = bp.blueprints.find(id->integer());
        if (it == bp.blueprints.end()) return nullptr;
        return it->second->get("blueprint");
    };
    auto comp_obj = [&](const std::string& key, long long val) -> const Json* {
        for (const Json* o : bp.objects) {
            if (auto j = o->get(key); j && j->is_number() && j->integer() == val) return o;
        }
        return nullptr;
    };
    std::vector<const Json*> tracks;
    for (const Json* o : bp.objects) if (o->has("trackInstanceInfo")) tracks.push_back(o);
    if (tracks.empty()) { no_running(design, info, "blueprint has no track object"); return Json(); }
    const Json& track = *tracks[0];
    const Json* ti = track.get("trackInstanceInfo");
    if (!ti) { no_running(design, info, "missing track instance info"); return Json(); }
    auto info_vuid = [&](const char* k) -> long long {
        const Json* v = ti->get(k);
        return v && v->is_number() ? v->integer(-1) : -1;
    };
    const Json* spr = comp_obj("wheelMount", info_vuid("sprocketMountVuid"));
    const Json* idl = comp_obj("wheelMount", info_vuid("idlerMountVuid"));
    const Json* rarr = comp_obj("wheelMountArray", info_vuid("rollerArrayVuid"));
    const Json* warr = comp_obj("wheelMountArray", info_vuid("roadwheelArrayVuid"));
    if (!spr || !idl || !rarr || !warr) { no_running(design, info, "missing wheel group mount points"); return Json(); }
    const Json* btp = bpdef(&track, "trackBlueprintVuid");
    const Json* bbp = bpdef(&track, "beltBlueprintVuid");
    const Json* bspr = bpdef(spr, "wheelBlueprintVuid");
    const Json* bidl = bpdef(idl, "wheelBlueprintVuid");
    const Json* bwa = bpdef(warr, "wheelMountArrayBlueprintVuid");
    const Json* bww = bpdef(warr, "sharedWheelBlueprintVuid");
    const Json* bra = bpdef(rarr, "wheelMountArrayBlueprintVuid");
    const Json* brw = bpdef(rarr, "sharedWheelBlueprintVuid");
    auto cv = [](const Json* j, const char* k, double def) { return j ? jnum(*j, k, def) : def; };
    double sep = cv(btp, "separation", 1818.0) / 1000.0;
    double belt_w = cv(bbp, "x", 527.0) / 1000.0;
    double belt_t = cv(bbp, "y", 100.0) / 1000.0;
    double shoe_l = cv(bbp, "z", 196.0) / 1000.0;
    double drive_r = cv(bspr, "diameter", 0.76) / 2.0;
    double idler_r = cv(bidl, "diameter", 0.64) / 2.0;
    double road_r = cv(bww, "diameter", 0.87) / 2.0;
    double roller_r = cv(brw, "diameter", 0.15) / 2.0;
    double roller_w = cv(brw, "width", 0.10);
    int n_road = (int)std::floor(cv(bwa, "count", 0));
    int n_roller = (int)std::floor(cv(bra, "count", 0));
    if (n_road <= 0) { no_running(design, info, "blueprint has zero road wheels"); return Json(); }
    auto pos = wheel_positions_mm(bwa ? *bwa : Json::object());
    const Json& h_v = jget(jget(jget(jget(design, "hull"), "engineering"), "mesh"), "vertices");
    double minz = 1e30, maxz = -1e30, ylo = 1e30, yhi = -1e30;
    for (const auto& v : h_v.a) {
        double z = v.a[2].number(), y = v.a[1].number();
        minz = std::min(minz, z); maxz = std::max(maxz, z);
        ylo = std::min(ylo, y); yhi = std::max(yhi, y);
    }
    double hull_len = std::max(1e-6, maxz - minz);
    double span = pos.size() > 1 ? (pos.back() - pos.front()) / 1000.0 : 0.0;
    double spacing = round_to(span / hull_len, 4);
    if (n_road > 1) {
        double min_spacing = std::ceil((2.0 * road_r + 0.02) * (n_road - 1) / hull_len * 100.0) / 100.0;
        spacing = std::max(spacing, min_spacing);
    }
    std::vector<double> norm_z;
    if (n_road > 1) for (int i = 0; i < n_road; ++i) norm_z.push_back(round_to(spacing * (i / (double)(n_road - 1) - 0.5), 5));
    else norm_z.push_back(0.0);
    Vec3 spr_pos = vec3_from_json(jget(*spr, "transform").get("pos"));
    Vec3 idl_pos = vec3_from_json(jget(*idl, "transform").get("pos"));
    double spr_z = spr_pos.z, idl_z = idl_pos.z;
    double drive_lift = std::max(0.05, round_to(spr_pos.y, 3));
    double idler_lift = std::max(0.05, round_to(idl_pos.y, 3));
    bool rear_drive;
    if (btp && btp->has("frontalTransmission")) rear_drive = !jbool(*btp, "frontalTransmission", false);
    else rear_drive = spr_z < idl_z;
    double end_gap = std::max(0.0, round_to(hull_len * 0.5 - std::abs(spr_z), 3));
    double low_cut = ylo + 0.25 * (yhi - ylo);
    double lower_half = 0;
    for (const auto& v : h_v.a) if (v.a[1].number() <= low_cut) lower_half = std::max(lower_half, std::abs(v.a[0].number()));
    double offset = round_to(std::max(sep * 0.5, lower_half + belt_w * 0.5 + 0.10), 2);
    double era = 0; (void)era;
    std::string era_s = running_era(bp);
    std::string road_model = pick_wheel("RW", road_r, era_s);
    std::string drive_model = pick_wheel("DS", drive_r, era_s);
    std::string idler_model = pick_wheel("ID", idler_r, era_s);
    std::string roller_model = pick_wheel("RR", roller_r, era_s);
    bool rollers_enabled = btp ? jbool(*btp, "rollersEnabled", true) : true;
    int n_use = rollers_enabled ? std::min(n_roller, 4) : 0;
    Json wh = Json::array();
    for (double z : norm_z) {
        Json e = Json::object();
        e.set("model", road_model); e.set("radius", round_to(road_r, 3));
        e.set("suspension_model", "S10"); e.set("y", 0.0); e.set("z", z);
        wh.push(e);
    }
    double trans_final = cv(btp, "finalDriveRatio", 0.0);
    for (const Json* o : bp.objects) {
        if (o->has("transmission")) {
            const Json* tt = bpdef(o, "transmissionBlueprintVuid");
            if (tt && tt->has("finalDriveRatio") && tt->get("finalDriveRatio")->is_number()) trans_final = jnum(*tt, "finalDriveRatio", trans_final);
            break;
        }
    }
    Json ew = Json::array();
    Json ds = wheel_model_entry(drive_model); ds.set("model", drive_model); ds.set("radius", round_to(drive_r, 3)); ew.push(ds);
    Json idlee = wheel_model_entry(idler_model); idlee.set("model", idler_model); idlee.set("radius", round_to(idler_r, 3)); ew.push(idlee);
    for (int i = 0; i < n_use; ++i) {
        Json rr = wheel_model_entry(roller_model); rr.set("model", roller_model);
        rr.set("radius", round_to(std::max(roller_r, 0.09), 3)); rr.set("width", round_to(roller_w, 3));
        ew.push(rr);
    }
    while (ew.a.size() < 6) ew.push(Json::object());
    Json end_wheels = Json::array(); end_wheels.push(ew); end_wheels.push(ew);

    Json run = Json::object();
    run.set("belt_thickness", round_to(belt_t, 3)); run.set("damper", 13.0);
    run.set("drive_lift", drive_lift); run.set("drive_radius", round_to(drive_r, 3)); run.set("drive_trim", 0.0);
    run.set("end_gap", end_gap); run.set("end_wheels", end_wheels);
    run.set("gear", round_to(trans_final > 0 ? trans_final : 9.0, 3));
    run.set("grip", 1.35); run.set("idler_lift", idler_lift); run.set("idler_radius", round_to(idler_r, 3)); run.set("idler_trim", 0.0);
    run.set("layout_count", (double)n_road); run.set("layout_radius", round_to(road_r, 3)); run.set("layout_spacing", spacing);
    run.set("layout_type", 0.0); run.set("mount_y", 0.0); run.set("offset", offset); run.set("rear_drive", rear_drive);
    run.set("rest", 0.38); run.set("return_rollers", (double)n_use); run.set("roller_trim", 0.0);
    run.set("shoe_length", round_to(shoe_l, 3)); run.set("speed", 10.8); run.set("spring", 420.0);
    run.set("track_style", track_style_of(bp)); run.set("travel", 0.28); run.set("wheel_style", wheel_style_of(road_r)); run.set("width", round_to(belt_w, 3));
    design.set("running", run);
    Json wheels = Json::array(); wheels.push(wh); wheels.push(wh); design.set("wheels", wheels);
    Json tr = Json::array(); tr.push(true); tr.push(true); design.set("tracks", tr);
    Json su = Json::array(); su.push(true); su.push(true); design.set("suspension", su);

    // Native v34 track_groups derived from the legacy running layout.
    {
        double hh = jnum(jget(design, "hull"), "height", 0.0);
        double hlen = jnum(jget(design, "hull"), "length", hull_len);
        if (hlen <= 1e-6) hlen = hull_len;
        double mount_y = jnum(run, "mount_y", 0.0);
        double susp_y = -hh * 0.5 + 0.27 + mount_y;
        double rest_base = jnum(run, "rest", 0.38);
        double belt_w_val = jnum(run, "width", belt_w);
        double track_style_val = jnum(run, "track_style", 0.0);
        bool rev = jbool(run, "rear_drive", false);
        double gap = jnum(run, "end_gap", 0.0) * hlen / 5.65;
        const Json& ew_all = *run.get("end_wheels");
        auto get_width = [&](const Json* rec, double def)->double {
            double v = (rec && rec->has("width")) ? jnum(*rec, "width", def) : def;
            return std::max(0.07, std::min(0.91, v));
        };
        struct FixedSpec {
            bool drive = false;
            int role = 1; // 1 sprocket, 2 idler, 3 roller
            double radius = 0.3, width = 0.3, lift = 0.0, trim = 0.0;
            double x_trim = 0.0, y_trim = 0.0, z_trim = 0.0;
            std::string model;
            Json record = Json::object();
        };
        auto make_end = [&](int side, bool drive)->FixedSpec {
            FixedSpec s; s.drive = drive; s.role = drive ? 1 : 2;
            int idx = drive ? 0 : 1;
            const Json* rec = nullptr;
            if (ew_all.is_array() && side < (int)ew_all.a.size() && ew_all.a[side].is_array() && idx < (int)ew_all.a[side].a.size())
                rec = &ew_all.a[side].a[idx];
            s.record = rec ? *rec : Json::object();
            double def_r = drive ? jnum(run, "drive_radius", drive_r) : jnum(run, "idler_radius", idler_r);
            s.radius = (rec && rec->has("radius")) ? jnum(*rec, "radius", def_r) : def_r;
            s.width = get_width(rec, belt_w_val * 0.72);
            s.lift = drive ? jnum(run, "drive_lift", drive_lift) : jnum(run, "idler_lift", idler_lift);
            s.trim = drive ? jnum(run, "drive_trim", 0.0) : jnum(run, "idler_trim", 0.0);
            s.x_trim = rec ? jnum(*rec, "x_trim", 0.0) : 0.0;
            s.y_trim = rec ? jnum(*rec, "y_trim", 0.0) : 0.0;
            s.z_trim = rec ? jnum(*rec, "z_trim", 0.0) : 0.0;
            s.model = rec ? jstr(*rec, "model", "") : "";
            return s;
        };
        auto end_clearance = [](double vertical, double radius_sum)->double {
            double v = radius_sum + 0.015;
            return std::sqrt(std::max(0.0, v * v - vertical * vertical));
        };
        Json groups = Json::array();
        int nroll = (int)std::llround(jnum(run, "return_rollers", 0.0));
        nroll = std::max(0, std::min(4, nroll));
        for (int side = 0; side < 2; ++side) {
            if (side >= (int)wheels.a.size() || wheels.a[side].a.empty()) continue;
            double handed = side == 0 ? -1.0 : 1.0;
            double side_x = handed * jnum(run, "offset", offset);
            const auto& wl = wheels.a[side].a;
            auto wheel_center = [&](const Json& w)->std::pair<double,double> {
                double wr = w.has("rest_m") ? std::max(0.12, std::min(1.25, jnum(w, "rest_m", rest_base)))
                                            : std::max(0.07, rest_base + jnum(w, "rest_trim", 0.0));
                double cy = susp_y + jnum(w, "y", 0.0) - wr;
                double cz = jnum(w, "z", 0.0) * hlen;
                return {cy, cz};
            };
            double front_z = 1e30, rear_z = -1e30, low_y = 1e30;
            for (const auto& w : wl) {
                auto [cy, cz] = wheel_center(w);
                front_z = std::min(front_z, cz); rear_z = std::max(rear_z, cz); low_y = std::min(low_y, cy);
            }
            FixedSpec front = make_end(side, !rev);
            FixedSpec rear = make_end(side, rev);
            double front_y = low_y + front.lift + front.y_trim;
            double rear_y = low_y + rear.lift + rear.y_trim;
            front_z -= gap + front.trim;
            rear_z += gap + rear.trim;
            for (const auto& w : wl) {
                auto [cy, cz] = wheel_center(w);
                double rr = jnum(w, "radius", road_r);
                front_z = std::min(front_z, cz - end_clearance(cy - front_y, rr + front.radius));
                rear_z = std::max(rear_z, cz + end_clearance(cy - rear_y, rr + rear.radius));
            }
            double front_px = side_x + handed * front.x_trim;
            double rear_px = side_x + handed * rear.x_trim;
            double front_pz = front_z + front.z_trim;
            double rear_pz = rear_z + rear.z_trim;
            auto fixed_json = [&](const FixedSpec& f, double px, double py, double pz)->Json {
                Json w = f.record;
                if (!w.is_object()) w = Json::object();
                if (!f.model.empty()) w.set("model", f.model);
                w.set("radius", round_to(f.radius, 4));
                w.set("width", round_to(f.width, 4));
                w.set("dx", round_to(px - side_x, 5));
                // Track-group sprockets/idlers/rollers use absolute Y/Z in meters.
                w.set("y", round_to(py, 5));
                w.set("z", round_to(pz, 5));
                return w;
            };
            Json sprockets = Json::array(), idlers = Json::array(), rollers = Json::array();
            for (int k = 0; k < 2; ++k) {
                bool is_drive = (k == 0);
                bool is_rear_end = (is_drive == rev);
                const FixedSpec& f = is_drive ? (rev ? rear : front) : (rev ? front : rear);
                double px = is_rear_end ? rear_px : front_px;
                double py = is_rear_end ? rear_y : front_y;
                double pz = is_rear_end ? rear_pz : front_pz;
                Json w = fixed_json(f, px, py, pz);
                if (f.drive) sprockets.push(w); else idlers.push(w);
            }
            for (int i = 0; i < nroll; ++i) {
                double f = (i + 1.0) / (nroll + 1.0);
                const Json* rec = nullptr;
                int idx = 2 + i;
                if (ew_all.is_array() && side < (int)ew_all.a.size() && ew_all.a[side].is_array() && idx < (int)ew_all.a[side].a.size())
                    rec = &ew_all.a[side].a[idx];
                FixedSpec r;
                r.role = 3; r.drive = false;
                r.record = rec ? *rec : Json::object();
                double def_r = std::max(roller_r, 0.09);
                r.radius = (rec && rec->has("radius")) ? jnum(*rec, "radius", def_r) : 0.17;
                r.width = get_width(rec, belt_w_val * 0.72);
                r.x_trim = rec ? jnum(*rec, "x_trim", 0.0) : 0.0;
                r.y_trim = rec ? jnum(*rec, "y_trim", 0.0) : 0.0;
                r.z_trim = rec ? jnum(*rec, "z_trim", 0.0) : 0.0;
                r.model = rec ? jstr(*rec, "model", "") : "";
                double top = front_y + front.radius + (rear_y + rear.radius - front_y - front.radius) * f;
                double py = top - 0.145 + jnum(run, "roller_trim", 0.0) + r.y_trim;
                double pz = front_pz + (rear_pz - front_pz) * f + r.z_trim;
                double px = side_x + handed * r.x_trim;
                rollers.push(fixed_json(r, px, py, pz));
            }
            Json g = Json::object();
            std::string gid = "g" + std::to_string(groups.a.size());
            g.set("id", gid);
            g.set("name", "Track " + std::to_string(groups.a.size() + 1));
            g.set("drive_side", side);
            g.set("mirror_pair_id", "");
            g.set("x_offset", round_to(side_x, 4));
            g.set("width", round_to(belt_w_val, 3));
            g.set("track_style", round_to(track_style_val, 3));
            g.set("belt_thickness", round_to(jnum(run, "belt_thickness", belt_t), 3));
            g.set("slack", 0.015);
            Json rw = Json::array();
            for (const auto& w : wl) {
                Json cw = w;
                if (!cw.has("y")) cw.set("y", 0.0);
                cw.set("dx", round_to(handed * jnum(w, "x_trim", 0.0), 5));
                rw.push(cw);
            }
            g.set("road_wheels", rw);
            g.set("sprockets", sprockets);
            g.set("idlers", idlers);
            g.set("return_rollers", rollers);
            groups.push(g);
        }
        if (!groups.a.empty()) {
            design.set("track_groups", groups);
            design.set("hybrid_steer", 0);
        }
    }

    if (Json* comp = info.get_mut("components"); comp && comp->is_object()) {
        Json rr = Json::object();
        rr.set("track_mm", cv(btp, "length", 0.0)); rr.set("separation", round_to(sep, 4));
        Json belt = Json::array(); belt.push(round_to(belt_w, 3)); belt.push(round_to(belt_t, 3)); belt.push(round_to(shoe_l, 3)); rr.set("belt", belt);
        Json road = Json::object(); road.set("count", n_road); road.set("radius", round_to(road_r, 3)); road.set("model", road_model);
        road.set("span", round_to(span, 3)); road.set("spacing", spacing);
        Json pm = Json::array(); double mid = pos.empty() ? 0 : (pos.front() + pos.back()) * 0.5;
        for (double p : pos) pm.push(round_to((p - mid) / 1000.0, 3));
        road.set("pos_m", pm); rr.set("road", road);
        Json sp = Json::object(); sp.set("radius", round_to(drive_r, 3)); sp.set("z", spr_z); sp.set("model", drive_model); rr.set("sprocket", sp);
        Json id = Json::object(); id.set("radius", round_to(idler_r, 3)); id.set("z", idl_z); id.set("model", idler_model); rr.set("idler", id);
        Json rol = Json::object(); rol.set("bp", n_roller); rol.set("used", n_use); rol.set("enabled", rollers_enabled);
        rol.set("radius", round_to(roller_r, 3)); rol.set("width", round_to(roller_w, 3)); rol.set("model", roller_model); rr.set("rollers", rol);
        rr.set("era", era_s); rr.set("track_style", track_style_of(bp)); rr.set("wheel_style", wheel_style_of(road_r));
        rr.set("final_ratio", trans_final); rr.set("drive", rear_drive ? "rear" : "front"); rr.set("rear_drive", rear_drive); rr.set("end_gap", end_gap);
        comp->set("running", rr);
    }
    if (rollers_enabled && n_roller > n_use) {
        if (Json* ws = info.get_mut("warnings"); ws && ws->is_array()) ws->push("running: rollers " + std::to_string(n_roller) + " > " + std::to_string(n_use) + " capped");
    }
    return run;
}

// ---------------------------------------------------------------- component mapping
static Json round_point(const Vec3& p, int n = 4) {
    Json a = Json::array();
    a.push(round_to(p.x, n)); a.push(round_to(p.y, n)); a.push(round_to(p.z, n));
    return a;
}

struct GunMeta {
    int gun_idx = -1;
    const Json* obj = nullptr;
    const Json* lay = nullptr;
    bool in_turret = false;
    int host_tid = 0;
    double caliber = 0.0;
    std::string round_type;
};

static Json apply_components(Json& design, const BP& bp, const Vec3& hull_align, Json& info,
                             const std::optional<Vec3>& turret_origin, const std::string& name,
                             const std::string& frames_dir) {
    const auto& objs = bp.objects;
    Json* turrets_p = design.get_mut("turrets");
    Json* tslot = (turrets_p && turrets_p->is_array() && !turrets_p->a.empty()) ? &turrets_p->a[0] : nullptr;
    int tid = tslot ? (int)jint(*tslot, "id", 0) : 0;
    Vec3 tpos(0, 0, 0);
    if (turret_origin) tpos = *turret_origin;
    else if (tslot) tpos = vec3_from_json(tslot->get("p"));
    double dy = hull_align.y;

    auto bpdef = [&](const Json* o, const std::string& key) -> const Json* {
        return o ? bp.bpdef_of(*o, key) : nullptr;
    };
    auto bpdef_val = [&](const Json* o, const std::string& key, const std::string& field, const Json& def) -> Json {
        const Json* bpv = bpdef(o, key);
        if (!bpv) return def;
        const Json* v = bpv->get(field);
        return v ? *v : def;
    };
    auto find_objs = [&](std::initializer_list<const char*> keys) {
        std::vector<const Json*> out;
        for (const Json* o : objs) {
            for (const char* k : keys) if (o->has(k)) { out.push_back(o); break; }
        }
        return out;
    };
    auto chain = [&](const Json* o) { return obj_chain(*o, bp); };
    auto world = [&](const Json* o) { return world_trs(*o, bp).pos; };
    auto yaw_of = [&](const Json* o) { return world_yaw_deg(*o, bp); };
    auto hull_pt = [&](const Json* o, double h = 0.0) -> Json {
        Vec3 w = world(o);
        Vec3 p{w.x, w.y + dy, -w.z};
        if (h != 0.0) {
            Vec3 up = world_up(*o, bp);
            double k = h * 0.5;
            p = p + up * k;
        }
        Json a = Json::array(); a.push(round_to(p.x, 4)); a.push(round_to(p.y, 4)); a.push(round_to(p.z, 4));
        return a;
    };
    auto hull_pt_vec = [&](const Json* o, double h = 0.0) -> Vec3 {
        Vec3 w = world(o);
        Vec3 p{w.x, w.y + dy, -w.z};
        if (h != 0.0) p = p + world_up(*o, bp) * (h * 0.5);
        return p;
    };
    auto turret_pt = [&](const Json* o, double h = 0.0) -> Json {
        Vec3 hp = hull_pt_vec(o, h);
        if (!tslot) return round_point(hp, 4);
        Vec3 p{hp.x - tpos.x, hp.y - tpos.y, hp.z - tpos.z};
        return round_point(p, 4);
    };
    auto in_turret = [&](const Json* o) {
        if (!tslot) return false;
        for (const Json* c : chain(o)) if (c->has("turretRing")) return true;
        return false;
    };
    std::map<int, std::pair<const Json*, std::string>> comp_owner;
    static const std::set<std::string> SKIP = {"vuid", "pvuid", "flags", "structureID", "plateStructure"};
    for (const Json* o : objs) {
        for (const auto& kv : o->o) {
            if (kv.second.type == Json::Int && !SKIP.count(kv.first)) {
                if (!comp_owner.count((int)kv.second.i)) comp_owner[(int)kv.second.i] = {o, kv.first};
            }
        }
    }
    auto shell_round_type = [&](const Json* shell_id) -> std::string {
        if (!shell_id || !shell_id->is_number()) return "AP";
        auto it = bp.blueprints.find(shell_id->integer());
        if (it == bp.blueprints.end()) return "AP";
        const Json* sb = it->second->get("blueprint");
        if (!sb) return "AP";
        const Json* gps = sb->get("generatedProjectiles");
        if (gps && gps->is_array()) for (const auto& gp : gps->a) {
            for (const auto& fn : jget(gp, "functions").a) {
                const Json* fid = fn.get("id");
                if (fid && fid->is_string() && !fid->s.empty() && fid->s != "Propellant") return fid->s;
            }
        }
        return "AP";
    };

    Json comp = Json::object();
    Json modules = Json::array();

    // engine
    {
        auto engines = find_objs({"engine"});
        if (!engines.empty()) {
            const Json* o = engines[0];
            Json em = Json::object();
            em.set("capacity", 73.3); em.set("cylinders", 8); em.set("displacement", 1.0);
            em.set("engine_family", "v_gas"); em.set("engine_size", 1.0);
            em.set("p", jarr_double({0, 0, 0})); em.set("power_rating", 1.0); em.set("turret_id", 0);
            em.set("type", "engine"); em.set("yaw", yaw_of(o)); em.set("zone", "hull");
            double mh = module_local_height(em);
            em.set("p", hull_pt(o, mh));
            modules.push(em);
            const Json* be = bpdef(o, "engineBlueprintVuid");
            Json ec = Json::object();
            auto put = [&](const char* k, const char* src) {
                if (be) ec.set(k, jnum_or_null(*be, src)); else ec.set(k, Json(nullptr));
            };
            put("blueprint_cylinders", "cylinders"); put("blueprint_displacement", "cylinderDisplacement");
            put("idleRPM", "idleRPM"); put("targetMinRPM", "targetMinRPM"); put("targetMaxRPM", "targetMaxRPM");
            put("torqueCoeff", "torqueCoeff"); put("tech", "tech"); put("revLimit", "revLimit");
            ec.set("p", em.get("p") ? *em.get("p") : Json::array());
            comp.set("engine", ec);
        }
    }

    // transmission
    {
        auto trans = find_objs({"transmission"});
        if (!trans.empty()) {
            const Json* main = trans[0];
            for (const Json* o : trans) if (world(o).x > world(main).x) main = o;
            const Json* bt = bpdef(trans[0], "transmissionBlueprintVuid");
            std::vector<double> fwd, rev;
            if (bt) {
                if (const Json* d = bt->get("d"); d && d->is_array()) for (const auto& v : d->a) fwd.push_back(v.number(1.0));
                if (const Json* r = bt->get("r"); r && r->is_array()) for (const auto& v : r->a) rev.push_back(v.number(1.0));
            }
            if (fwd.empty()) fwd.push_back(1.0);
            if (rev.empty()) rev.push_back(1.0);
            auto y = bp_year(bp);
            double gb_model = (!y || *y <= 1945) ? 0.0 : (*y <= 1980 ? 1.0 : 2.0);
            double fr = bt ? jnum(*bt, "finalDriveRatio", 0.0) : 0.0;
            bool fr_num = bt && bt->has("finalDriveRatio") && bt->get("finalDriveRatio")->is_number();
            bool native = fwd.size() >= 3 && fwd.size() <= 8 && rev.size() >= 1 && rev.size() <= 3;
            for (double x : fwd) if (!(x >= 0.5 && x <= 14.0)) native = false;
            for (double x : rev) if (!(x >= 0.5 && x <= 14.0)) native = false;
            if (!(fr_num && fr >= 2.5 && fr <= 55.0)) native = false;
            Json m = Json::object();
            m.set("capacity", 1.0); m.set("forward_gears", (int)fwd.size()); m.set("gearbox_model", gb_model);
            m.set("p", hull_pt(main, 0.37)); m.set("turret_id", 0); m.set("type", "gearbox");
            m.set("yaw", yaw_of(main)); m.set("zone", "hull");
            if (trans.size() > 1) m.set("pair", 2.0);
            m.set("reverse_gears", (int)rev.size());
            if (native) {
                Json cf = Json::array(); for (double x : fwd) cf.push(round_to(x, 4)); m.set("custom_forward_ratios", cf);
                Json cr = Json::array(); for (double x : rev) cr.push(round_to(x, 4)); m.set("custom_reverse_ratios", cr);
                m.set("final_ratio_override", round_to(fr, 3));
            }
            modules.push(m);
            Json tc = Json::object();
            tc.set("count", (int)trans.size()); tc.set("forward_gears", (int)fwd.size()); tc.set("reverse_gears", (int)rev.size());
            Json rf = Json::array(); for (double x : fwd) rf.push(x); tc.set("ratios", rf);
            Json rr = Json::array(); for (double x : rev) rr.push(x); tc.set("reverse_ratios", rr);
            tc.set("gearbox_model", gb_model); tc.set("native_converted", native);
            auto putn = [&](const char* k, const char* src) { tc.set(k, bt ? jnum_or_null(*bt, src) : Json(nullptr)); };
            putn("maxInputTorque", "maxInputTorque"); putn("finalDriveRatio", "finalDriveRatio");
            putn("msrRatioThreshold", "msrRatioThreshold"); putn("auxillaryGearRatio", "auxillaryGearRatio");
            comp.set("transmission", tc);
        }
    }

    // fuel tanks
    {
        auto fuels = find_objs({"fuelTank"});
        for (const Json* o : fuels) {
            const Json* bf = bpdef(o, "fuelTankBlueprintVuid");
            double x = (bf ? jnum(*bf, "x", 0.0) : 0.0) / 1000.0;
            double y = (bf ? jnum(*bf, "y", 0.0) : 0.0) / 1000.0;
            double z = (bf ? jnum(*bf, "z", 0.0) : 0.0) / 1000.0;
            double cap = round_to(x * y * z * 153.75, 1);
            Json m = Json::object();
            m.set("capacity", cap); m.set("p", hull_pt(o, y)); m.set("tank_shape", 0);
            Json ts = Json::array(); ts.push(round_to(x, 3)); ts.push(round_to(y, 3)); ts.push(round_to(z, 3)); m.set("tank_size", ts);
            m.set("turret_id", 0); m.set("type", "fuel"); m.set("yaw", yaw_of(o)); m.set("zone", "hull");
            if (fuels.size() > 1) m.set("pair", 2.0);
            modules.push(m);
        }
        if (!fuels.empty()) {
            Json fc = Json::object();
            fc.set("count", (int)fuels.size());
            Json each = Json::array();
            for (const Json* o : fuels) {
                const Json* bf = bpdef(o, "fuelTankBlueprintVuid");
                Json row = Json::array();
                for (const char* k : {"x", "y", "z"}) row.push(bf ? jnum_or_null(*bf, k) : Json(nullptr));
                each.push(row);
            }
            fc.set("each_mm", each);
            comp.set("fuel", fc);
        }
    }

    // cannons
    auto cannons = find_objs({"cannon"});
    Json guns_out = Json::array();
    std::vector<GunMeta> gun_meta;
    Json comp_cannons = Json::array();
    int gid_next = 2;
    for (size_t ci = 0; ci < cannons.size(); ++ci) {
        const Json* gun_obj = cannons[ci];
        bool in_t = in_turret(gun_obj);
        int host_tid = in_t ? tid : 0;
        int gid = gid_next++;
        design.set("next_station_id", std::max(jint(design, "next_station_id", 1), (long long)gid + 1));
        Json g = new_gun(host_tid);
        g.set("id", gid);
        auto gchain = chain(gun_obj);
        const Json* trun = nullptr;
        for (const Json* c : gchain) if (c->has("trunnions")) { trun = c; break; }
        long long root_vuid = trun ? jint(*trun, "pvuid", -1) : -1;
        const Json* lay = nullptr;
        if (trun && root_vuid != -1) {
            for (const Json* o : objs) if (o->has("layingDrive") && jint(*o, "pvuid", -999) == root_vuid) { lay = o; break; }
        }
        if (!lay) for (const Json* c : gchain) if (c->has("layingDrive")) { lay = c; break; }
        const Json* bc = bpdef(gun_obj, "cannonBlueprintVuid");
        double caliber = bc ? jnum(*bc, "caliber", 75.0) : 75.0;
        double blen = 0.0;
        if (bc) {
            if (const Json* segs = bc->get("segments"); segs && segs->is_array()) {
                for (const auto& grp : segs->a) {
                    if (!grp.is_object()) continue;
                    for (const auto& sg : jget(grp, "segments").a) blen += jnum(sg, "l", 0.0);
                }
            }
        }
        std::optional<double> elev, dep;
        if (lay) {
            const Json* bl = bpdef(lay, "layingDriveBlueprintVuid");
            if (bl) {
                const Json* el = bl->get("elevation");
                if (el && el->is_object()) {
                    elev = jnum(*el, "max", 20.0);
                    dep = jnum(*el, "min", -5.0);
                }
            }
        }
        std::string round_type = shell_round_type(bc ? bc->get("shellID") : nullptr);
        g.set("size", caliber);
        const Json* src = trun ? trun : (lay ? lay : gun_obj);
        double gyaw = yaw_of(src);
        if (std::abs(gyaw) > 0.01) g.set("yaw", gyaw);
        Vec3 tgt = in_t ? [&]() { auto a = turret_pt(src); return Vec3(a.a[0].number(), a.a[1].number(), a.a[2].number()); }()
                        : hull_pt_vec(src);
        // turret_pt rounds to 4 decimals; hull_pt also rounds to 4.
        if (!in_t) { tgt = {round_to(tgt.x, 4), round_to(tgt.y, 4), round_to(tgt.z, 4)}; }
        std::optional<double> zf;
        double H = 1.0;
        if (in_t) {
            if (tslot) {
                auto mr = mesh_rays(*tslot);
                H = jnum(*tslot, "height", 1.0);
                if (!mr.verts.empty() && !mr.faces.empty()) zf = front_z(mr.verts, mr.faces, tgt.x, tgt.y);
            }
            Json p = Json::array();
            p.push(round_to(tgt.x, 6)); p.push(round_to(tgt.y - H * MOUNT_HEIGHT, 6)); p.push(round_to(tgt.z - (zf ? *zf : 0.0), 6));
            g.set("p", p);
        } else {
            auto mr = mesh_rays(jget(design, "hull"));
            H = jnum(jget(design, "hull"), "height", 1.0);
            if (!mr.verts.empty() && !mr.faces.empty()) zf = front_z(mr.verts, mr.faces, tgt.x, tgt.y);
            Json p = Json::array();
            p.push(round_to(tgt.x, 6)); p.push(round_to(tgt.y - H * (MOUNT_HEIGHT - 0.5), 6)); p.push(round_to(tgt.z - (zf ? *zf : 0.0), 6));
            g.set("p", p);
        }
        g.set("turret_id", host_tid);
        if (blen > 0) g.set("calibers", round_to(blen / caliber, 2));
        g.set("split_load", false);
        g.set("cannon_template", "rifled");
        if (elev) g.set("elevation", round_to(*elev, 1));
        if (dep) g.set("depression", round_to(*dep, 1));
        g.set("primary", ci == 0);
        g.set("group", ci == 0 ? 0 : 1);
        g.set("elevation_link", 0);
        int gun_idx = (int)guns_out.a.size();
        guns_out.push(g);
        gun_meta.push_back({gun_idx, gun_obj, lay, in_t, host_tid, caliber, round_type});
        Json cm = Json::object();
        cm.set("caliber", caliber); cm.set("barrel_mm", blen);
        cm.set("calibers", g.get("calibers") ? *g.get("calibers") : Json(nullptr));
        cm.set("round_type", round_type);
        cm.set("elevation", elev ? Json(*elev) : Json(nullptr));
        cm.set("depression", dep ? Json(*dep) : Json(nullptr));
        cm.set("turret_id", host_tid); cm.set("p", *g.get("p")); cm.set("primary", ci == 0);
        comp_cannons.push(cm);
    }
    design.set("guns", guns_out);
    comp.set("cannons", comp_cannons);
    if (!comp_cannons.a.empty()) comp.set("cannon", comp_cannons.a[0]);

    // ammo racks
    auto ammos = find_objs({"ammoRack"});
    double total_rounds = 0;
    std::map<long long, int> rack_use;
    for (const Json* o : ammos) rack_use[jint(*o, "ammoRackBlueprintVuid", -1)]++;
    for (const Json* o : ammos) {
        const Json* ba = bpdef(o, "ammoRackBlueprintVuid");
        double dm = ba ? jnum(*ba, "diameter", 75.0) : 75.0;
        double lm = ba ? jnum(*ba, "length", 800.0) : 800.0;
        double rx = ba ? jnum(*ba, "x", 0.0) : 0.0;
        double ry = ba ? jnum(*ba, "y", 0.0) : 0.0;
        double rz = ba ? jnum(*ba, "z", 0.0) : 0.0;
        int nx = std::max(1, (int)std::floor(rx / std::max(dm, 1.0)));
        int ny = std::max(1, (int)std::floor(ry / std::max(dm, 1.0)));
        int nz = std::max(1, (int)std::floor(rz / std::max(lm, 1.0)));
        double cap = (double)(nx * ny * nz);
        total_rounds += cap;
        if (gun_meta.empty()) continue;
        auto gm = &gun_meta[0];
        for (auto& cand : gun_meta) if (std::abs(cand.caliber - dm) < std::abs(gm->caliber - dm)) gm = &cand;
        bool t_in = in_turret(o);
        Json m = Json::object();
        m.set("caliber", dm); m.set("capacity", cap); m.set("gun_id", jint(guns_out.a[gm->gun_idx], "id", 0));
        m.set("p", jarr_double({0, 0, 0}));
        Json rs = Json::array();
        rs.push(std::max(0.18, round_to(rx / 1000.0, 3)));
        rs.push(std::max(0.18, round_to(ry / 1000.0, 3)));
        rs.push(std::max(0.18, round_to(rz / 1000.0, 3)));
        m.set("rack_size", rs);
        m.set("round_type", gm->round_type); m.set("shells_only", true);
        m.set("turret_id", t_in ? tid : 0); m.set("type", "ammo"); m.set("yaw", yaw_of(o));
        m.set("zone", t_in ? "turret" : "hull");
        double ah = rs.a[1].number();
        m.set("p", t_in ? turret_pt(o, ah) : hull_pt(o, ah));
        if (rack_use[jint(*o, "ammoRackBlueprintVuid", -1)] > 1) m.set("pair", 2.0);
        modules.push(m);
    }
    if (!ammos.empty()) {
        Json ac = Json::object(); ac.set("count", (int)ammos.size()); ac.set("total_rounds", (int)total_rounds);
        comp.set("ammo_racks", ac);
    }

    // crew seats
    Json crews = Json::array();
    for (const Json* o : find_objs({"crewSeat"})) {
        const Json* bs = bpdef(o, "seatBlueprintVuid");
        std::set<std::string> keys;
        if (bs) {
            for (const auto& bid : jget(*bs, "operatedBehaviours").a) {
                if (bid.is_number()) {
                    auto it = comp_owner.find((int)bid.integer());
                    if (it != comp_owner.end()) keys.insert(it->second.second);
                }
            }
        }
        std::string role;
        if (keys.count("powertrainSteering")) role = "driver";
        else if (keys.count("cannon") || keys.count("layingDrive") || keys.count("motor")) role = "gunner";
        else if (keys.count("cupola")) role = "commander";
        else if (keys.count("breech")) role = "loader";
        else {
            std::string op;
            if (bs) { for (const auto& bid : jget(*bs, "operatedBehaviours").a) { if (!op.empty()) op += ", "; op += json_dump(Json(bid), -1); } }
            if (Json* ws = info.get_mut("warnings"); ws && ws->is_array())
                ws->push("crewSeat vuid=" + std::to_string(jint(*o, "vuid", 0)) + ": operatedBehaviours=[" + op + "] could not determine station");
            continue;
        }
        Json m = Json::object();
        m.set("p", in_turret(o) ? turret_pt(o, 0.70) : hull_pt(o, 0.70));
        m.set("type", role);
        m.set("turret_id", (role == "driver" || !tslot) ? 0 : tid);
        m.set("capacity", 0.0);
        if (role == "driver") { m.set("pose", 3.0); m.set("zone", "hull"); }
        else if (role == "commander") { m.set("pose", 0.0); m.set("zone", "ring"); }
        else if (role == "gunner") { m.set("zone", "ring"); }
        else if (role == "loader") { m.set("pose", 1.0); m.set("zone", "ring"); }
        if (!tslot) m.set("zone", "hull");
        modules.push(m);
        crews.push(role);
    }
    comp.set("crew", crews);

    // gun drives
    for (const auto& gm : gun_meta) {
        if (!gm.lay) continue;
        int g_id = (int)jint(guns_out.a[gm.gun_idx], "id", 0);
        Json m = Json::object();
        m.set("capacity", 0.0); m.set("gun_id", g_id);
        m.set("p", gm.in_turret ? turret_pt(gm.lay, 0.18) : hull_pt(gm.lay, 0.18));
        m.set("turret_id", gm.host_tid); m.set("type", "electric_elevation_unit");
        m.set("zone", gm.in_turret ? "turret" : "hull");
        modules.push(m);
    }
    const Json* mot0 = nullptr;
    for (const Json* o : objs) if (o->has("motor")) { mot0 = o; break; }
    if (mot0 && tslot) {
        Json m = Json::object();
        m.set("capacity", 0.0); m.set("p", turret_pt(mot0, 0.19)); m.set("turret_id", tid);
        m.set("type", "electric_traverse_unit"); m.set("yaw", yaw_of(mot0)); m.set("zone", "turret");
        modules.push(m);
    }
    design.set("modules", modules);
    comp.set("kept_template_modules", Json::array());
    comp.set("ignored", "hatches/optics/exhaust mapped from blueprint; external decorations/lights/decals not mapped");

    // hatches
    int sid = 101;
    Json hatches = Json::array();
    for (const Json* o : objs) {
        if (!o->has("hatch")) continue;
        bool is_cup = o->has("cupola");
        bool t_in = in_turret(o);
        WorldTRS w = world_trs(*o, bp);
        double k = std::max(0.5, (std::abs(w.scale.x) + std::abs(w.scale.y) + std::abs(w.scale.z)) / 3.0);
        std::string style;
        double ww, ll, h, th, wall, frame;
        bool swivel = false;
        if (is_cup) { style = "cupola_german"; ww = 0.72 * k; ll = 0.72 * k; h = round_to(0.16 * k, 3); th = 50.0; wall = 100.0; frame = 0.02; }
        else if (t_in) { style = "hatch_oval"; ww = 0.62 * k; ll = 0.62 * k; h = 0.0; th = 50.0; wall = 24.0; frame = 0.045; }
        else { style = "hatch_round"; ww = 0.62 * k; ll = 0.62 * k; h = 0.0; th = 30.0; wall = 24.0; frame = 0.045; }
        Vec3 up = world_up(*o, bp);
        Vec3 nvec{round_to(up.x, 6), round_to(up.y, 6), round_to(-up.z, 6)};
        double tilt_deg = t_in && tslot ? jnum(*tslot, "tilt", 0.0) : 0.0;
        if (std::abs(tilt_deg) > 1e-6) {
            double a = -tilt_deg * M_PI / 180.0;
            double ca = std::cos(a), sa = std::sin(a);
            nvec = {nvec.x, ca * nvec.y - sa * nvec.z, sa * nvec.y + ca * nvec.z};
        }
        double ln = length(nvec);
        if (ln == 0) ln = 1.0;
        nvec = nvec / ln;
        nvec = {round_to(nvec.x, 6), round_to(nvec.y, 6), round_to(nvec.z, 6)};
        Vec3 rworld{w.R[0][0], w.R[1][0], -w.R[2][0]};
        rworld = rworld - nvec * dot(nvec, rworld);
        Vec3 ref = std::abs(nvec.z) < 0.9 ? Vec3(0, 0, -1) : Vec3(0, 1, 0);
        Vec3 fwd = ref - nvec * dot(nvec, ref);
        double fl = length(fwd); if (fl == 0) fl = 1.0;
        fwd = fwd / fl;
        Vec3 zaxis = fwd * -1.0;
        Vec3 base_right = cross(nvec, zaxis);
        double rl = length(rworld);
        double yaw_deg = 0.0;
        if (rl > 1e-6) {
            rworld = rworld / rl;
            double c = dot(base_right, rworld);
            double s = dot(nvec, cross(base_right, rworld));
            yaw_deg = round_to(std::atan2(s, c) * 180.0 / M_PI, 2);
        }
        Json hh = Json::object();
        hh.set("id", sid); hh.set("style", style);
        hh.set("p", t_in ? turret_pt(o) : hull_pt(o));
        hh.set("yaw", yaw_deg);
        hh.set("normal", jarray3(nvec, 6));
        hh.set("width", round_to(ww, 3)); hh.set("length", round_to(ll, 3)); hh.set("height", h);
        hh.set("thickness", th); hh.set("wall", wall); hh.set("frame", frame);
        hh.set("angle", 105.0); hh.set("bracket", 0); hh.set("external", false); hh.set("flip", false);
        hh.set("swivel", swivel); hh.set("lid", true); hh.set("lid_scale", 1.0); hh.set("offset", 0.0); hh.set("optic", 1);
        hh.set("turret_id", t_in ? tid : 0);
        hatches.push(hh);
        sid++;
    }
    design.set("hatches", hatches);
    Json comp_hatches = Json::array();
    for (const auto& hh : hatches.a) {
        Json e = Json::object(); e.set("id", jint(hh, "id")); e.set("style", jstr(hh, "style"));
        e.set("p", *hh.get("p")); e.set("turret_id", jint(hh, "turret_id", 0));
        comp_hatches.push(e);
    }
    comp.set("hatches", comp_hatches);

    // optics (frames from game)
    std::vector<Frame> frames;
    bool have_frames = load_game_frames(name, frames_dir, frames);
    if (!have_frames) {
        frames.clear();
        std::string msg = name.empty() ? "vehicle name not provided" : ("game frames cache not found (out/game_frames/" + name + ".json)");
        if (Json* ws = info.get_mut("warnings"); ws && ws->is_array()) ws->push(msg + ", skipping optic mounts this run");
    }
    int turret_host_id = tslot ? (int)jint(*tslot, "id", 0) : 0;
    Vec3 t_origin = tslot ? tpos : Vec3(0, 0, 0);
    Json optics = Json::array();
    comp.set("optics", Json::array());
    for (const Json* o : objs) {
        if (!o->has("viewport")) continue;
        bool in_t = in_turret(o);
        Vec3 near = hull_pt_vec(o);
        near = {round_to(near.x, 4), round_to(near.y, 4), round_to(near.z, 4)};
        int host_tid = in_t ? turret_host_id : 0;
        int kind;
        if (in_t) kind = 4;
        else {
            Vec3 up = world_up(*o, bp);
            kind = std::abs(up.y) < 0.87 ? 0 : 2;
        }
        auto [mount, surf] = place_observation(frames, kind, near, host_tid);
        if (!mount) {
            if (Json* ws = info.get_mut("warnings"); ws && ws->is_array())
                ws->push("viewport vuid=" + std::to_string(jint(*o, "vuid", 0)) + ": no host panel can fit an observation device, skipped");
            continue;
        }
        Vec3 wp = round_vec(*surf, 4);
        Json ent = make_optic(wp.x, wp.y, wp.z, kind);
        ent.set("mount", *mount);
        optics.push(ent);
        Json ce = Json::object();
        ce.set("type", kind); ce.set("p", *ent.get("p"));
        ce.set("host", jstr(*mount, "host")); ce.set("turret_id", jint(*mount, "turret_id", 0));
        Json* co = comp.get_mut("optics");
        co->push(ce);
    }
    if (!comp.has("optics")) comp.set("optics", Json::array());
    design.set("optics", optics);

    // sights
    Json accs = Json::array();
    Json sight_acc = Json::array();
    for (const Json* o : objs) {
        if (!o->has("sight")) continue;
        bool in_t = in_turret(o);
        Vec3 near = hull_pt_vec(o);
        near = {round_to(near.x, 4), round_to(near.y, 4), round_to(near.z, 4)};
        int host_tid = in_t ? turret_host_id : 0;
        auto [mount, surf] = place_surface(frames, near, host_tid, 0.002);
        if (!mount) {
            if (Json* ws = info.get_mut("warnings"); ws && ws->is_array())
                ws->push("sight vuid=" + std::to_string(jint(*o, "vuid", 0)) + ": no mountable panel found on host, skipped");
            continue;
        }
        Vec3 wp = round_vec(*surf, 4);
        Json acc = Json::object();
        acc.set("id", sid); acc.set("type", "opt01"); acc.set("p", round_point(wp, 4));
        acc.set("base_aligned", true); acc.set("mount", *mount);
        std::vector<const GunMeta*> peers;
        for (const auto& gm : gun_meta) if ((int)jint(guns_out.a[gm.gun_idx], "turret_id", 0) == host_tid) peers.push_back(&gm);
        if (!peers.empty()) {
            const GunMeta* best = nullptr;
            double bestd = 1e30;
            for (const auto* gm : peers) {
                const auto& gpj = *guns_out.a[gm->gun_idx].get("p");
                Vec3 gp{gpj.a[0].number(), gpj.a[1].number(), gpj.a[2].number()};
                if ((int)jint(guns_out.a[gm->gun_idx], "turret_id", 0) == turret_host_id && turret_host_id != 0) gp = gp + t_origin;
                double d = dot(gp - near, gp - near);
                if (d < bestd) { bestd = d; best = gm; }
            }
            acc.set("sight_weapon", (int)jint(guns_out.a[best->gun_idx], "id", 0));
        }
        accs.push(acc);
        sight_acc.push(acc);
        sid++;
    }

    // exhausts
    int exhaust_count = 0;
    if (const Json* hm = design.get("hull")->get("engineering")->get("mesh"); hm) {
        for (const Json* o : objs) {
            if (!o->has("exhaust")) continue;
            Json pnt = hull_pt(o);
            Vec3 pv{pnt.a[0].number(), pnt.a[1].number(), pnt.a[2].number()};
            auto [fi, q, d] = nearest_face(*hm, pv, 6);
            Json mount = mount_of_face("hull", 0, *hm, fi, pv, 0.002);
            Json acc = Json::object();
            acc.set("id", sid); acc.set("type", "exhaust_straight"); acc.set("p", pnt);
            acc.set("base_aligned", true); acc.set("mount", mount);
            accs.push(acc);
            sid++; exhaust_count++;
        }
        if (exhaust_count == 0) {
            // v34 requires at least one exhaust accessory; place a default on the rear hull face.
            const Json& V = hm->o.at("vertices");
            const auto& faces = hm->o.at("faces").a;
            int best = -1; Vec3 best_q; double best_score = -1e30;
            for (size_t i = 0; i < faces.size(); ++i) {
                std::vector<Vec3> pts;
                for (const auto& idx : faces[i].o.at("indices").a) {
                    const auto& pv = V.a.at((size_t)idx.integer());
                    pts.push_back({pv.a[0].number(), pv.a[1].number(), pv.a[2].number()});
                }
                if (pts.empty()) continue;
                Vec3 n = face_normal(pts);
                Vec3 c{0, 0, 0};
                for (const auto& p : pts) c = c + p;
                c = c * (1.0 / (double)pts.size());
                double score = (n.z > 0.5 ? 10.0 : (n.z > 0.2 ? 0.0 : -10.0)) + c.z;
                if (score > best_score) { best_score = score; best = (int)i; best_q = c; }
            }
            if (best >= 0) {
                auto [fi, q, d] = nearest_face(*hm, best_q, 6);
                (void)d;
                Json mount = mount_of_face("hull", 0, *hm, fi, best_q, 0.002);
                Json pnt = jarr_double({round_to(best_q.x, 4), round_to(best_q.y, 4), round_to(best_q.z, 4)});
                Json acc = Json::object();
                acc.set("id", sid); acc.set("type", "exhaust_straight"); acc.set("p", pnt);
                acc.set("base_aligned", true); acc.set("mount", mount);
                accs.push(acc);
                sid++;
                if (Json* ws = info.get_mut("warnings"); ws && ws->is_array())
                    ws->push("blueprint has no exhaust object: adding default exhaust on hull rear");
            }
        }
    }
    design.set("accessories", accs);
    Json comp_sights = Json::array();
    for (const auto& a : sight_acc.a) {
        Json e = Json::object(); e.set("id", jint(a, "id")); e.set("type", jstr(a, "type"));
        e.set("p", *a.get("p"));
        e.set("sight_weapon", a.has("sight_weapon") ? *a.get("sight_weapon") : Json(nullptr));
        comp_sights.push(e);
    }
    comp.set("sight_accessories", comp_sights);
    Json comp_acc = Json::array();
    for (const auto& a : accs.a) {
        Json e = Json::object(); e.set("id", jint(a, "id")); e.set("type", jstr(a, "type")); e.set("p", *a.get("p"));
        comp_acc.push(e);
    }
    comp.set("accessories", comp_acc);
    design.set("next_station_id", sid);

    // stats
    Json hs = Json::object();
    MeshStats hst = mesh_stats(jget(design, "hull"));
    auto stat_to_json = [](const MeshStats& st) {
        Json o = Json::object();
        Json lo = Json::array(); for (int i = 0; i < 3; ++i) lo.push(st.lo[i]);
        Json hi = Json::array(); for (int i = 0; i < 3; ++i) hi.push(st.hi[i]);
        o.set("lo", lo); o.set("hi", hi); o.set("area", st.area); o.set("mean", st.mean);
        return o;
    };
    comp.set("hull_stats", stat_to_json(hst));
    comp.set("turret_stats", tslot ? stat_to_json(mesh_stats(*tslot)) : Json(nullptr));

    // warehouse summary
    Json* wh = design.get_mut("warehouse");
    if (!wh) { design.set("warehouse", Json::object()); wh = design.get_mut("warehouse"); }
    Json* sm = wh->get_mut("summary");
    if (!sm) { wh->set("summary", Json::object()); sm = wh->get_mut("summary"); }
    sm->set("caliber", gun_meta.empty() ? 0.0 : round_to(gun_meta[0].caliber, 1));
    sm->set("guns", (int)guns_out.a.size());
    sm->set("turrets", (int)turrets_p->a.size());
    const Json& hdr = jget(bp.root, "header");
    if (const Json* mass = hdr.get("mass"); mass && mass->is_number() && mass->number() != 0.0) sm->set("mass", mass->number());
    info.set("components", comp);
    return comp;
}

// ---------------------------------------------------------------- main conversion
struct ConvertResult {
    bool ok = false;
    Json design;
    Json info;
};

static ConvertResult convert_blueprint(Json bp_data, const std::string& name, const std::string& align_mode,
                                       double planar_tol, int material_idx, double joint,
                                       const std::string& frames_dir) {
    ConvertResult res;
    Json info = Json::object();
    info.set("source", name);
    info.set("warnings", Json::array());
    info.set("errors", Json::array());
    BP bp(std::move(bp_data));

    // Decor structures are filtered out before classification/apply.
    std::set<const Json*> decor_objs;
    for (const Json* o : bp.objects) {
        if (!o->has("structureBlueprintVuid")) continue;
        std::string nm;
        if (decor_structure_name(bp, *o, &nm)) {
            decor_objs.insert(o);
            if (Json* ws = info.get_mut("warnings"); ws && ws->is_array())
                ws->push("decor structure filtered: " + nm);
        }
    }
    // classify_structures skips decor objects by temporary check: replicate with filter.
    ChainItem hull, turret;
    std::vector<ChainItem> hull_ex, turret_ex;
    bool has_hull = false, has_turret = false;
    static const char* GUN_KEYS[] = {"mantlet", "cannon", "cannonBarrelSegment", "trunnions"};
    for (const Json* o : bp.objects) {
        if (!o->has("structureBlueprintVuid") || decor_objs.count(o)) continue;
        auto chain = obj_chain(*o, bp);
        bool under_ring = false;
        for (const Json* c : chain) if (c->has("turretRing")) { under_ring = true; break; }
        bool gun = false;
        for (const Json* c : chain) {
            for (const char* k : GUN_KEYS) if (c->has(k)) { gun = true; break; }
            if (gun) break;
        }
        long long pv = jint(*o, "pvuid", -1);
        if (!under_ring && pv == -1 && !has_hull) { hull = {o, chain}; has_hull = true; }
        else if (under_ring && !gun) {
            if (!has_turret) { turret = {o, chain}; has_turret = true; }
            else turret_ex.push_back({o, chain});
        } else if (under_ring && gun) turret_ex.push_back({o, chain});
        else hull_ex.push_back({o, chain});
    }
    if (!has_turret) { for (auto& c : turret_ex) hull_ex.push_back(c); turret_ex.clear(); }
    if (!has_hull) {
        Json* es = info.get_mut("errors"); if (es && es->is_array()) es->push("blueprint has no hull structure (structureBlueprintVuid with no parent)");
        res.info = info; return res;
    }

    Json design = blank_design();
    std::optional<Vec3> turret_pivot;
    if (has_turret) {
        const Json* ring = nullptr;
        for (const Json* o : bp.objects) if (o->has("turretRing")) { ring = o; break; }
        if (ring) {
            Vec3 p = world_trs(*ring, bp).pos;
            turret_pivot = Vec3{round_to(p.x, 6), round_to(p.y, 6), round_to(-p.z, 6)};
        }
    }

    auto transform_point = [&](const WorldTRS& w, const Vec3& v, const std::optional<Vec3>& pivot) -> Vec3 {
        Vec3 g = mat_vec(w.R, Vec3{w.scale.x * v.x, w.scale.y * v.y, w.scale.z * v.z}) + w.pos;
        Vec3 out{round_to(g.x, 6), round_to(g.y, 6), round_to(-g.z, 6)};
        if (pivot) out = {round_to(out.x - pivot->x, 6), round_to(out.y - pivot->y, 6), round_to(out.z - pivot->z, 6)};
        return out;
    };

    auto do_part = [&](const ChainItem& item, const std::string& host, int tid, const std::vector<ChainItem>& extras,
                       const std::optional<Vec3>& pivot, const std::map<int, int>* legacy_map,
                       double default_armor) -> std::optional<Json> {
        const Json* so = item.obj;
        const Json* sbp = bp.bpdef_of(*so, "structureBlueprintVuid");
        long long mv = sbp ? jint(*sbp, "bodyMeshVuid", -1) : -1;
        if (mv == -1) {
            if (Json* ws = info.get_mut("warnings"); ws && ws->is_array()) ws->push(host + ": structureMeshVuid missing");
            return std::nullopt;
        }
        RawMesh raw = decode_mesh(bp, mv);
        if (!raw.ok || raw.verts.empty()) {
            if (Json* ws = info.get_mut("warnings"); ws && ws->is_array()) ws->push(host + ": structure mesh missing/empty");
            return std::nullopt;
        }
        info.set("mesh_format", raw.fmt);
        WorldTRS w = world_trs(*so, bp);
        bool rot_identity = true;
        for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) {
            double expect = i == j ? 1.0 : 0.0;
            if (std::abs(w.R[i][j] - expect) > 1e-4) rot_identity = false;
        }
        if (!rot_identity) {
            if (Json* ws = info.get_mut("warnings"); ws && ws->is_array()) ws->push(host + ": structure has non-unit rotation; vertices are scaled per axis then rotated, per-axis scaling may differ from the game");
        }
        std::vector<Vec3> V;
        V.reserve(raw.verts.size());
        for (const auto& v : raw.verts) V.push_back(transform_point(w, v, pivot));
        auto F = raw.faces;
        auto T = raw.thick;
        int dropped = raw.dropped;
        Json extras_info = Json::array();
        for (const auto& ex : extras) {
            const Json* ebp = bp.bpdef_of(*ex.obj, "structureBlueprintVuid");
            long long emv = ebp ? jint(*ebp, "bodyMeshVuid", -1) : -1;
            if (emv == -1) continue;
            RawMesh er = decode_mesh(bp, emv);
            if (!er.ok || er.verts.empty()) continue;
            WorldTRS ew = world_trs(*ex.obj, bp);
            int off = (int)V.size();
            for (const auto& v : er.verts) V.push_back(transform_point(ew, v, pivot));
            for (size_t i = 0; i < er.faces.size(); ++i) {
                std::vector<int> f;
                for (int idx : er.faces[i]) f.push_back(idx + off);
                F.push_back(f);
                T.push_back(i < er.thick.size() ? er.thick[i] : std::nullopt);
            }
            dropped += er.dropped;
            Json ei = Json::object();
            ei.set("name", jstr(*ex.obj, "name")); ei.set("vuid", jint(*ex.obj, "vuid", 0));
            ei.set("verts", (int)er.verts.size()); ei.set("faces", (int)er.faces.size());
            extras_info.push(ei);
        }
        Json split_stats;
        split_and_orient(V, F, T, planar_tol, split_stats);
        int dup = dedupe_faces(F, T);
        CleanStats cs;
        clean_coplanar(V, F, T, cs);
        // remove unused vertices and remap
        std::vector<int> used(V.size(), 0);
        for (const auto& f : F) for (int i : f) if (i >= 0 && i < (int)V.size()) used[i] = 1;
        std::vector<int> remap(V.size(), -1);
        std::vector<Vec3> NV;
        for (size_t i = 0; i < V.size(); ++i) if (used[i]) { remap[i] = (int)NV.size(); NV.push_back(V[i]); }
        for (auto& f : F) for (int& i : f) i = remap[i];
        V = std::move(NV);
        if (host == "hull" && align_mode != "raw") {
            double miny = 1e30, maxy = -1e30;
            for (const auto& v : V) { miny = std::min(miny, v.y); maxy = std::max(maxy, v.y); }
            double dy_align = round_to(GROUND_Y - miny, 6);
            for (auto& v : V) v.y = round_to(v.y + dy_align, 6);
            info.set("hull_align", jarr_double({0.0, dy_align, 0.0}));
            info.set("hull_top", round_to(maxy + dy_align, 4));
        }
        int mat = std::max(0, std::min((int)MATERIALS.size() - 1, material_idx));
        MeshPartResult part = build_mesh_part(V, F, T, default_armor, mat, joint, legacy_map);
        Json part_json = Json::object();
        part_json.set("engineering", part.engineering);
        apply_mesh_meta(part_json);
        Json pinfo = Json::object();
        pinfo.set("host", host); pinfo.set("tid", tid); pinfo.set("mesh_vuid", mv);
        pinfo.set("verts", (int)V.size()); pinfo.set("faces", (int)F.size());
        Json zc = Json::object(); for (const auto& kv : part.zone_count) zc.set(std::to_string(kv.first), kv.second);
        pinfo.set("zones", zc);
        if (!part.armor_vals.empty()) {
            std::vector<double> av = part.armor_vals; std::sort(av.begin(), av.end());
            Json mm = Json::array(); mm.push(av.front()); mm.push(av.back());
            pinfo.set("armor_mm", mm);
        } else pinfo.set("armor_mm", Json(nullptr));
        Json split_all = split_stats;
        split_all.set("dup_faces", dup + raw.dropped);
        pinfo.set("split", split_all);
        pinfo.set("extras", extras_info);
        Vec3 lo(1e30, 1e30, 1e30), hi(-1e30, -1e30, -1e30);
        for (const auto& v : V) for (int i = 0; i < 3; ++i) { lo[i] = std::min(lo[i], v[i]); hi[i] = std::max(hi[i], v[i]); }
        Json bounds = Json::array();
        for (int i = 0; i < 3; ++i) { Json row = Json::array(); row.push(round_to(lo[i], 3)); row.push(round_to(hi[i], 3)); bounds.push(row); }
        pinfo.set("bounds", bounds);
        if (host == "hull") {
            double dy0 = 0.0;
            if (const Json* ha = info.get("hull_align"); ha && ha->is_array() && ha->a.size() >= 3) dy0 = ha->a[1].number();
            pinfo.set("align_offset", jarr_double({0.0, dy0, 0.0}));
        } else {
            pinfo.set("align_offset", info.has("hull_align") ? *info.get("hull_align") : jarr_double({0.0, 0.0, 0.0}));
        }
        if (!info.has("parts")) info.set("parts", Json::array());
        info.get_mut("parts")->push(pinfo);
        Json py = Json::object();
        py.set("engineering", part.engineering);
        py.set("width", *part_json.get("width"));
        py.set("length", *part_json.get("length"));
        py.set("height", *part_json.get("height"));
        py.set("armor", *part_json.get("armor"));
        py.set("plating", *part_json.get("plating"));
        return py;
    };

    // hull
    {
        auto part = do_part(hull, "hull", 0, hull_ex, std::nullopt, nullptr, 20.0);
        if (!part) { res.info = info; return res; }
        Json& hj = *design.get_mut("hull");
        for (const char* k : {"engineering", "width", "length", "height", "armor", "plating"})
            if (part->has(k)) hj.set(k, *part->get(k));
    }
    if (!has_turret) {
        if (Json* ws = info.get_mut("warnings"); ws && ws->is_array()) ws->push("no turret structure: main gun mounted directly on hull (gun shield and other add-on plates merged into hull mesh)");
    }

    // turret
    const std::map<int, int> TURRET_LEGACY = {{0, 0}, {1, 1}, {2, 14}, {3, 10}, {4, 8}, {6, 12}};
    std::optional<Vec3> turret_origin_aligned;
    if (has_turret) {
        int tidv = (int)jint(design, "next_station_id", 1);
        Json ts = new_turret();
        ts.set("id", tidv);
        design.set("next_station_id", tidv + 1);
        auto part = do_part(turret, "turret", tidv, turret_ex, turret_pivot, &TURRET_LEGACY, 33.0);
        if (!part) {
            if (Json* ws = info.get_mut("warnings"); ws && ws->is_array()) ws->push("turret: no usable structure mesh, skipping turret");
        } else {
            ts.set("engineering", *part->get("engineering"));
            ts.set("width", *part->get("width")); ts.set("length", *part->get("length")); ts.set("height", *part->get("height"));
            ts.set("armor", *part->get("armor")); ts.set("plating", *part->get("plating"));
            design.get_mut("turrets")->push(ts);
            Json& tslot = design.get_mut("turrets")->a[0];
            Vec3 pivot = turret_pivot ? *turret_pivot : Vec3(0, 0, 0);
            Json tr = Json::array(); tr.push(pivot.x); tr.push(pivot.y); tr.push(pivot.z); info.set("turret_ring_local", tr);
            Vec3 h(0, 0, 0);
            if (const Json* ha = info.get("hull_align"); ha && ha->is_array() && ha->a.size() >= 3) h = Vec3(ha->a[0].number(), ha->a[1].number(), ha->a[2].number());
            Vec3 to = pivot + h;
            turret_origin_aligned = Vec3{round_to(to.x, 6), round_to(to.y, 6), round_to(to.z, 6)};
            info.set("turret_origin", jarr_double({turret_origin_aligned->x, turret_origin_aligned->y, turret_origin_aligned->z}));
            auto roof = game_surface_y(jget(jget(design, "hull"), "engineering"), turret_origin_aligned->x, turret_origin_aligned->z, false);
            double roof_y = roof ? *roof : jnum(info, "hull_top", 0.0);
            double clearance = 0.08 + RING_HEIGHT - 0.12;
            tslot.set("ring_height", round_to(RING_HEIGHT, 4));
            auto bottom = game_surface_y(jget(tslot, "engineering"), 0.0, 0.0, true);
            double bottom_y = bottom ? *bottom : -jget(tslot, "plating").a.at(1).a.at(1).number() * 0.001;
            Json tp = Json::array();
            tp.push(round_to(turret_origin_aligned->x, 6));
            tp.push(round_to(turret_origin_aligned->y - roof_y - clearance + bottom_y, 6));
            tp.push(round_to(turret_origin_aligned->z, 6));
            tslot.set("p", tp);
            WorldTRS tw = world_trs(*turret.obj, bp);
            double fy = std::max(-1.0, std::min(1.0, tw.R[1][2]));
            tslot.set("tilt", round_to(std::asin(fy) * 180.0 / M_PI, 3));
            info.set("turret_bottom", bottom ? *bottom : Json(nullptr));
        }
    }

    // strip + components
    strip_host(design, "hull", 0);
    if (has_turret && design.get_mut("turrets")->a.size() > 0)
        strip_host(design, "turret", (int)jint(design.get_mut("turrets")->a[0], "id", 0));
    // warehouse
    Json wh = Json::object();
    std::string wh_name = name;
    if (wh_name.empty()) wh_name = jstr(jget(bp.root, "header"), "name", "Sprocket") + " - Sprocket";
    wh.set("name", wh_name);
    wh.set("stamp", std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count()) + ":0");
    wh.set("summary", Json::object());
    design.set("warehouse", wh);

    // Apply components
    Vec3 hu(0, 0, 0);
    if (const Json* ha = info.get("hull_align"); ha && ha->is_array() && ha->a.size() >= 3) hu = Vec3(ha->a[0].number(), ha->a[1].number(), ha->a[2].number());
    apply_components(design, bp, hu, info, turret_origin_aligned, name, frames_dir);
    apply_running(design, bp, info);

    info.set("source", name);
    res.design = std::move(design);
    res.info = std::move(info);
    res.ok = true;
    return res;
}

static std::string default_frames_dir(const char* argv0) {
    std::vector<fs::path> starts;
    std::error_code ec;
    fs::path exe = fs::absolute(argv0 ? argv0 : "", ec);
    if (!ec && !exe.empty()) starts.push_back(exe.parent_path());
    starts.push_back(fs::current_path(ec));
    for (auto p : starts) {
        for (int depth = 0; depth < 8 && !p.empty(); ++depth) {
            if (fs::exists(p / "tools" / "sprocket_to_design.py") || fs::exists(p / "out" / "game_frames")) {
                return (p / "out" / "game_frames").string();
            }
            fs::path parent = p.parent_path();
            if (parent == p) break;
            p = parent;
        }
    }
    return (fs::current_path(ec) / "out" / "game_frames").string();
}

int main(int argc, char** argv) {
    std::string blueprint, out_path, name, align = "keep-xz", material = "rolled", frames_dir, info_path;
    double planar_tol = 5e-4, joint = 0.0;
    bool force = false;
    std::vector<std::string> pos;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto next = [&]() -> std::string {
            if (i + 1 >= argc) { std::cerr << "missing value for " << a << "\n"; std::exit(2); }
            return argv[++i];
        };
        if (a == "-o" || a == "--out") out_path = next();
        else if (a == "--info-out") info_path = next();
        else if (a == "--base") { (void)next(); }
        else if (a == "--name") name = next();
        else if (a == "--align") align = next();
        else if (a == "--planar-tol") planar_tol = std::stod(next());
        else if (a == "--material") material = next();
        else if (a == "--joint") joint = std::stod(next());
        else if (a == "--frames-dir") frames_dir = next();
        else if (a == "--force") force = true;
        else if (a == "-h" || a == "--help") {
            std::cout << "usage: sprocket_to_design <blueprint> [-o out.json] [--name NAME] [--align keep-xz|raw] [--planar-tol TOL] [--material NAME] [--joint J] [--frames-dir DIR] [--force]\n";
            return 0;
        } else if (!a.empty() && a[0] == '-') {
            std::cerr << "unknown option: " << a << "\n"; return 2;
        } else pos.push_back(a);
    }
    if (!blueprint.empty() || !pos.empty()) blueprint = blueprint.empty() ? pos[0] : blueprint;
    if (blueprint.empty()) {
        std::cerr << "usage: sprocket_to_design <blueprint> [-o out.json] [--name NAME] [--align keep-xz|raw] [--planar-tol TOL] [--material NAME] [--joint J] [--frames-dir DIR] [--force]\n";
        return 2;
    }
    int mat_idx = 0;
    for (size_t i = 0; i < MATERIALS.size(); ++i) if (MATERIALS[i] == material) mat_idx = (int)i;
    if (align != "keep-xz" && align != "raw") align = "keep-xz";
    if (frames_dir.empty()) frames_dir = default_frames_dir(argv[0]);
    Json bp;
    try {
        bp = json_read_file(blueprint);
    } catch (const std::exception& e) {
        std::cerr << "failed to read blueprint: " << e.what() << "\n";
        return 2;
    }
    ConvertResult res;
    try {
        res = convert_blueprint(std::move(bp), name, align, planar_tol, mat_idx, joint, frames_dir);
    } catch (const std::exception& e) {
        std::cerr << "conversion error: " << e.what() << "\n";
        return 2;
    }
    const Json& info = res.info;
    const Json* hdr = nullptr; (void)hdr;
    std::string bp_name = jstr(jget(info, "bp_header"), "name", "");
    std::cout << "blueprint: " << (bp_name.empty() ? fs::path(blueprint).filename().string() : bp_name) << "\n";
    if (info.has("parts") && info.get("parts")->is_array()) {
        for (const auto& p : info.get("parts")->a) {
            std::cout << "  " << jstr(p, "host");
            if (p.has("tid") && p.get("tid")->number() != 0) std::cout << ":" << p.get("tid")->integer();
            std::cout << ": verts=" << jint(p, "verts") << " faces=" << jint(p, "faces")
                      << " zones=" << json_dump(jget(p, "zones"), -1)
                      << " armor=" << json_dump(jget(p, "armor_mm"), -1)
                      << " bounds=" << json_dump(jget(p, "bounds"), -1)
                      << " split=" << json_dump(jget(p, "split"), -1)
                      << " align=" << json_dump(jget(p, "align_offset"), -1) << "\n";
        }
    }
    if (info.has("components") && info.get("components")->is_object()) {
        std::string s = json_dump(*info.get("components"), -1);
        if (s.size() > 600) s = s.substr(0, 600);
        std::cout << "components: " << s << "\n";
    }
    const Json* errs = info.get("errors");
    const Json* warns = info.get("warnings");
    int ne = errs && errs->is_array() ? (int)errs->a.size() : 0;
    int nw = warns && warns->is_array() ? (int)warns->a.size() : 0;
    std::cout << "validation: " << ne << " errors, " << nw << " warnings\n";
    if (warns && warns->is_array()) {
        for (int i = 0; i < std::min(8, (int)warns->a.size()); ++i) std::cout << "  WARN: " << warns->a[i].str() << "\n";
    }
    if (errs && errs->is_array()) {
        for (int i = 0; i < std::min(8, (int)errs->a.size()); ++i) std::cout << "  ERROR: " << errs->a[i].str() << "\n";
    }
    bool written = false;
    if (res.ok && !out_path.empty() && (force || ne == 0)) {
        Json out_design = res.design;
        json_write_file(out_design, out_path);
        written = true;
        std::cout << "wrote: " << out_path << "\n";
    }
    if (!info_path.empty()) {
        Json meta = info;
        meta.set("written", written);
        meta.set("ok", res.ok);
        meta.set("output", out_path);
        try { json_write_file(meta, info_path); } catch (const std::exception& e) {
            std::cerr << "failed to write metadata: " << e.what() << "\n";
        }
    }
    if (!res.ok || (ne > 0 && !force)) return 1;
    return 0;
}