// Coplanar face cleanup and winding orientation ported from the Python pipeline.
#pragma once
#include "geom.hpp"
#include <cmath>
#include <map>
#include <optional>
#include <set>
#include <vector>

namespace clean_detail {
constexpr double EPS_PLANE = 5e-4;
constexpr double EPS_AREA = 1e-6;

struct P2 { double x = 0, y = 0; };
using Poly2 = std::vector<P2>;

inline Vec3 fnraw(const std::vector<Vec3>& pts) {
    double nx = 0, ny = 0, nz = 0;
    int n = (int)pts.size();
    for (int i = 0; i < n; ++i) {
        const Vec3& a = pts[i];
        const Vec3& b = pts[(i + 1) % n];
        nx += (a.y - b.y) * (a.z + b.z);
        ny += (a.z - b.z) * (a.x + b.x);
        nz += (a.x - b.x) * (a.y + b.y);
    }
    return {nx, ny, nz};
}
inline Vec3 norm3(const Vec3& a) {
    double l = length(a);
    return l > 1e-15 ? a / l : Vec3(0, 0, 0);
}
inline void basis(const Vec3& n, Vec3& u, Vec3& w) {
    Vec3 axis = std::abs(n.x) < 0.9 ? Vec3(1, 0, 0) : Vec3(0, 1, 0);
    u = norm3(cross(n, axis));
    w = cross(n, u);
}
inline Poly2 to2d(const std::vector<Vec3>& pts, const Vec3& o, const Vec3& u, const Vec3& w) {
    Poly2 out;
    for (const auto& p : pts) out.push_back({dot(p - o, u), dot(p - o, w)});
    return out;
}
inline double area2(const Poly2& poly) {
    double s = 0;
    int n = (int)poly.size();
    for (int i = 0; i < n; ++i) {
        const auto& a = poly[i]; const auto& b = poly[(i + 1) % n];
        s += a.x * b.y - b.x * a.y;
    }
    return 0.5 * s;
}
inline Poly2 ccw(Poly2 poly) {
    if (area2(poly) < 0) std::reverse(poly.begin(), poly.end());
    return poly;
}
inline Poly2 clip_half(const Poly2& poly, P2 a, P2 b, bool keep_left) {
    Poly2 out;
    int n = (int)poly.size();
    if (!n) return out;
    for (int i = 0; i < n; ++i) {
        P2 p = poly[i], q = poly[(i + 1) % n];
        double cp = (b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x);
        double cq = (b.x - a.x) * (q.y - a.y) - (b.y - a.y) * (q.x - a.x);
        bool inp = keep_left ? (cp >= -1e-12) : (cp <= 1e-12);
        bool inq = keep_left ? (cq >= -1e-12) : (cq <= 1e-12);
        if (inp) out.push_back(p);
        if (inp != inq) {
            double d = cp - cq;
            if (std::abs(d) > 1e-18) {
                double t = cp / d;
                out.push_back({p.x + t * (q.x - p.x), p.y + t * (q.y - p.y)});
            }
        }
    }
    Poly2 res;
    for (const auto& pt : out) {
        if (res.empty() || std::abs(pt.x - res.back().x) > 1e-9 || std::abs(pt.y - res.back().y) > 1e-9) res.push_back(pt);
    }
    if (res.size() > 1 && std::abs(res.front().x - res.back().x) < 1e-9 && std::abs(res.front().y - res.back().y) < 1e-9) res.pop_back();
    return res;
}
inline bool pt_in_convex(P2 p, const Poly2& poly, double eps = 1e-7) {
    int n = (int)poly.size();
    for (int i = 0; i < n; ++i) {
        P2 a = poly[i], b = poly[(i + 1) % n];
        double cr = (b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x);
        if (cr < -eps) return false;
    }
    return true;
}
inline bool strict_inside(P2 p, const Poly2& poly, double eps = 1e-7) {
    int n = (int)poly.size();
    for (int i = 0; i < n; ++i) {
        P2 a = poly[i], b = poly[(i + 1) % n];
        double cr = (b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x);
        if (cr <= eps) return false;
    }
    return true;
}
inline Poly2 clip_convex(Poly2 subject, const Poly2& clip) {
    int m = (int)clip.size();
    for (int i = 0; i < m; ++i) {
        subject = clip_half(subject, clip[i], clip[(i + 1) % m], true);
        if (subject.size() < 3) return {};
    }
    return subject;
}
inline std::vector<Poly2> convex_diff(const Poly2& A, const Poly2& B) {
    std::vector<Poly2> pieces;
    Poly2 Q = A;
    int m = (int)B.size();
    for (int k = 0; k < m; ++k) {
        P2 a = B[k], b = B[(k + 1) % m];
        Poly2 outside = clip_half(Q, a, b, false);
        if (outside.size() >= 3 && std::abs(area2(outside)) > EPS_AREA) pieces.push_back(ccw(outside));
        Q = clip_half(Q, a, b, true);
        if (Q.size() < 3) break;
    }
    return pieces;
}
inline std::vector<P2> sample_inside(const Poly2& poly, int n = 24) {
    double x0 = 1e30, x1 = -1e30, y0 = 1e30, y1 = -1e30;
    for (const auto& p : poly) { x0 = std::min(x0, p.x); x1 = std::max(x1, p.x); y0 = std::min(y0, p.y); y1 = std::max(y1, p.y); }
    std::vector<P2> pts;
    for (int ix = 1; ix < n; ++ix) {
        double x = x0 + (x1 - x0) * ix / n;
        for (int iy = 1; iy < n; ++iy) {
            double y = y0 + (y1 - y0) * iy / n;
            if (strict_inside({x, y}, poly)) pts.push_back({x, y});
        }
    }
    return pts;
}
} // namespace clean_detail

struct CleanStats {
    int groups = 0, flipped = 0, dropped_covered = 0, split_overlap = 0, new_verts = 0;
};

inline void clean_coplanar(std::vector<Vec3>& V, std::vector<std::vector<int>>& F, std::vector<std::optional<double>>& T, CleanStats& stats) {
    using namespace clean_detail;
    std::vector<char> done(F.size(), 0);
    std::vector<std::vector<int>> out_f;
    std::vector<std::optional<double>> out_t;
    for (size_t start = 0; start < F.size(); ++start) {
        if (done[start]) continue;
        std::vector<Vec3> pts0;
        for (int i : F[start]) pts0.push_back(V[i]);
        Vec3 n0 = norm3(fnraw(pts0));
        if (length(n0) < 0.5) { done[start] = 1; out_f.push_back(F[start]); out_t.push_back(T[start]); continue; }
        Vec3 c0 = pts0[0];
        std::vector<size_t> group{start};
        done[start] = 1;
        for (size_t j = start + 1; j < F.size(); ++j) {
            if (done[j]) continue;
            std::vector<Vec3> pts;
            for (int i : F[j]) pts.push_back(V[i]);
            Vec3 n = norm3(fnraw(pts));
            if (length(n) < 0.5) continue;
            if (std::abs(dot(n0, n)) > 0.9995 && std::abs(dot(n0, pts[0] - c0)) < EPS_PLANE) {
                group.push_back(j); done[j] = 1;
            }
        }
        if (group.size() < 2) { out_f.push_back(F[start]); out_t.push_back(T[start]); continue; }
        stats.groups++;
        Vec3 u, w;
        basis(n0, u, w);
        std::vector<Poly2> polys;
        std::vector<std::optional<double>> ths;
        std::vector<size_t> src_g;
        for (auto g : group) {
            std::vector<Vec3> pts;
            for (int i : F[g]) pts.push_back(V[i]);
            polys.push_back(to2d(pts, c0, u, w));
            ths.push_back(T[g]);
            src_g.push_back(src_g.size());
        }
        double pos = 0, neg = 0;
        for (const auto& p : polys) { double a = area2(p); if (a > 0) pos += std::abs(a); else if (a < 0) neg += std::abs(a); }
        double keep_sign = pos >= neg ? 1.0 : -1.0;
        for (auto& p : polys) {
            double a = area2(p);
            if ((a > 0 && keep_sign < 0) || (a < 0 && keep_sign > 0)) { std::reverse(p.begin(), p.end()); stats.flipped++; }
            p = ccw(p);
        }
        std::vector<char> alive(polys.size(), 1);
        bool changed = true;
        while (changed) {
            changed = false;
            for (size_t i = 0; i < polys.size(); ++i) {
                if (!alive[i]) continue;
                auto pts = sample_inside(polys[i]);
                if (pts.empty()) { alive[i] = 0; stats.dropped_covered++; changed = true; continue; }
                int cov = 0;
                for (const auto& p : pts) {
                    for (size_t j = 0; j < polys.size(); ++j) {
                        if (j != i && alive[j] && pt_in_convex(p, polys[j])) { cov++; break; }
                    }
                }
                if (cov >= (int)pts.size() * 0.999) {
                    bool mutual = false;
                    for (size_t j = 0; j < i; ++j) {
                        if (alive[j] && std::abs(area2(polys[j])) <= std::abs(area2(polys[i])) + 1e-9) {
                            auto sp = sample_inside(polys[j]);
                            bool all = true;
                            for (const auto& q : sp) if (!pt_in_convex(q, polys[i])) { all = false; break; }
                            if (all) { mutual = true; break; }
                        }
                    }
                    if (mutual) continue;
                    alive[i] = 0; stats.dropped_covered++; changed = true;
                }
            }
        }
        auto overlap_area = [&](size_t i, size_t j) {
            Poly2 inter = clip_convex(polys[i], polys[j]);
            return inter.size() >= 3 ? std::abs(area2(inter)) : 0.0;
        };
        int guard = 0;
        while (guard < 200) {
            guard++;
            bool found = false;
            size_t fi = 0, fj = 0;
            std::vector<size_t> ids;
            for (size_t i = 0; i < polys.size(); ++i) if (alive[i]) ids.push_back(i);
            for (size_t a = 0; a < ids.size() && !found; ++a) {
                for (size_t b = a + 1; b < ids.size(); ++b) {
                    if (overlap_area(ids[a], ids[b]) > EPS_AREA) { fi = ids[a]; fj = ids[b]; found = true; break; }
                }
            }
            if (!found) break;
            if (std::abs(area2(polys[fi])) < std::abs(area2(polys[fj]))) std::swap(fi, fj);
            auto pieces = convex_diff(polys[fi], polys[fj]);
            auto ti = ths[fi];
            if (pieces.empty()) { alive[fi] = 0; stats.dropped_covered++; continue; }
            alive[fi] = 0;
            stats.split_overlap++;
            for (const auto& pc : pieces) {
                polys.push_back(ccw(pc));
                ths.push_back(ti);
                src_g.push_back(src_g[fi]);
                alive.push_back(1);
            }
        }
        for (size_t k = 0; k < polys.size(); ++k) {
            if (!alive[k]) continue;
            std::vector<int> src_ids = F[group[src_g[k]]];
            std::vector<Vec3> src_pts;
            for (int id : src_ids) src_pts.push_back(V[id]);
            auto coords2 = to2d(src_pts, c0, u, w);
            std::vector<int> idx;
            for (const auto& pt : polys[k]) {
                int hit = -1;
                for (size_t m = 0; m < coords2.size(); ++m) {
                    if (std::abs(coords2[m].x - pt.x) < 1e-7 && std::abs(coords2[m].y - pt.y) < 1e-7) { hit = src_ids[m]; break; }
                }
                if (hit < 0) {
                    Vec3 v3 = c0 + u * pt.x + w * pt.y;
                    V.push_back(v3);
                    hit = (int)V.size() - 1;
                    stats.new_verts++;
                }
                idx.push_back(hit);
            }
            out_f.push_back(idx);
            out_t.push_back(ths[k]);
        }
    }
    F = std::move(out_f);
    T = std::move(out_t);
}

struct OrientStats { int components = 0, closed = 0, open = 0, flipped = 0; };

inline void orient_outward(const std::vector<Vec3>& vertices, std::vector<std::vector<int>>& faces, bool open_fix, OrientStats& stats) {
    int m = (int)faces.size();
    std::map<std::pair<int, int>, std::vector<std::tuple<int, int, int>>> edge_faces;
    for (int fi = 0; fi < m; ++fi) {
        auto& idx = faces[fi];
        for (size_t i = 0; i < idx.size(); ++i) {
            int a = idx[i], b = idx[(i + 1) % idx.size()];
            auto k = a < b ? std::make_pair(a, b) : std::make_pair(b, a);
            edge_faces[k].push_back({fi, a, b});
        }
    }
    std::vector<std::vector<std::pair<int, int>>> adj(m);
    for (const auto& kv : edge_faces) {
        if (kv.second.size() == 2) {
            auto [f1, a1, b1] = kv.second[0];
            auto [f2, a2, b2] = kv.second[1];
            int w = (a1 == a2 && b1 == b2) ? 1 : 0;
            adj[f1].push_back({f2, w});
            adj[f2].push_back({f1, w});
        }
    }
    std::vector<int> flip(m, -1), comp(m, -1);
    std::vector<std::vector<int>> comps;
    for (int s = 0; s < m; ++s) {
        if (flip[s] != -1) continue;
        int cid = (int)comps.size();
        flip[s] = 0; comp[s] = cid;
        std::vector<int> stack{s, }, members{s};
        while (!stack.empty()) {
            int u = stack.back(); stack.pop_back();
            for (auto [v, w] : adj[u]) {
                int want = flip[u] ^ w;
                if (flip[v] == -1) { flip[v] = want; comp[v] = cid; stack.push_back(v); members.push_back(v); }
            }
        }
        comps.push_back(members);
    }
    for (int i = 0; i < m; ++i) if (flip[i]) std::reverse(faces[i].begin(), faces[i].end());
    std::vector<std::map<std::pair<int, int>, int>> comp_edges(comps.size());
    for (int i = 0; i < m; ++i) {
        int cid = comp[i];
        auto& d = comp_edges[cid];
        auto& f = faces[i];
        for (size_t k = 0; k < f.size(); ++k) {
            int a = f[k], b = f[(k + 1) % f.size()];
            auto key = a < b ? std::make_pair(a, b) : std::make_pair(b, a);
            d[key]++;
        }
    }
    std::vector<std::set<int>> comp_verts(comps.size());
    for (int i = 0; i < m; ++i) for (int v : faces[i]) comp_verts[comp[i]].insert(v);
    stats = {};
    stats.components = (int)comps.size();
    for (size_t cid = 0; cid < comps.size(); ++cid) {
        auto& edges = comp_edges[cid];
        bool closed = !edges.empty();
        for (auto& kv : edges) if (kv.second != 2) { closed = false; break; }
        bool need = false;
        if (closed) {
            stats.closed++;
            double vol = 0;
            for (int i : comps[cid]) {
                auto& f = faces[i];
                const Vec3& a = vertices[f[0]];
                for (size_t t = 1; t + 1 < f.size(); ++t) vol += dot(a, cross(vertices[f[t]], vertices[f[t + 1]]));
            }
            if (std::abs(vol) > 1e-12) need = vol < 0;
        } else {
            stats.open++;
            if (!open_fix) continue;
            Vec3 c(0, 0, 0); int nv = 0;
            for (int vi : comp_verts[cid]) { c += vertices[vi]; nv++; }
            c = c / std::max(1, nv);
            double score = 0;
            for (int i : comps[cid]) {
                auto& f = faces[i];
                std::vector<Vec3> pts;
                for (int j : f) pts.push_back(vertices[j]);
                Vec3 n = face_normal(pts);
                double area = 0;
                for (size_t t = 1; t + 1 < pts.size(); ++t) area += length(cross(pts[t] - pts[0], pts[t + 1] - pts[0])) * 0.5;
                Vec3 fc(0, 0, 0); for (auto& p : pts) fc += p; fc = fc / (double)pts.size();
                score += area * dot(n, fc - c);
            }
            need = score < 0;
        }
        if (need) {
            stats.flipped++;
            for (int i : comps[cid]) std::reverse(faces[i].begin(), faces[i].end());
        }
    }
}