# -*- coding: utf-8 -*-
"""WT hit-model -> Sprocket vehicle blueprint (freeform plate structures).

Policy (2026-12-30):
  * Only WT exterior armour groups are converted (hull / turret / mask / body_shields).
    WT module hitboxes (ammo, crew, power_block, fuel tanks, optics, gun, tracks, chassis,
    turret-drive equipment ...) are not converted at all.
  * Winding is flipped outward to match Sprocket convention (+ signed volume).
  * Only the outermost visible armour faces keep their WT thickness/material; every other
    face of the kept armour parts defaults to 1 mm (no overlapping armour values).
  * Mesh data uses Sprocket's built-in 15 degree smooth angle.
  * Adjacent triangles of one part are merged into quads whenever they share an edge,
    have equal thickness and a dihedral <= 15 degrees, and form a convex quad.

Usage:
    wt2sprocket.py <wt_code> [--out DIR] [--standalone] [--skip-nonarmor]
    wt2sprocket.py --list-codes
"""
import argparse
import collections
import json
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
WT_DIR = os.path.join(os.path.dirname(HERE), "wt_extract")
sys.path.insert(0, WT_DIR)
import wt_hitmodel as W  # noqa: E402

PROJECT = os.path.dirname(HERE)
OUT_DEFAULT = os.path.join(PROJECT, "out", "sprocket_wt")
DM_INDEX = os.path.join(PROJECT, "out", "wt_dm_index.json")
INVENTORY = os.path.join(PROJECT, "out", "wt_hitmodel_inventory.json")

# WT DM groups that are exterior armour geometry; every other group is a module hitbox.
KEEP_GROUPS = {"hull", "turret", "mask", "body_shields"}
# Add-on / composite / screen armour must never be dropped even though WT stores
# it under its own DM groups outside the base exterior groups above.
ADDON_ARMOR_GROUPS = {
    "turret_composite_armor", "hull_composite_armor", "turret_grille_armor",
    "body_screens", "body_side_screens", "body_side_screens/timber",
    "chassis/submodule",
}


def keep_dm_group(group, node_name=""):
    if group in KEEP_GROUPS or group in ADDON_ARMOR_GROUPS:
        return True
    g = group or ""
    if "screens" in g or "composite_armor" in g or "additional_armor" in g or "addon_armor" in g:
        return True
    if "ex_armor" in node_name and ("submodule" in g or "additional" in g or "addon" in g):
        return True
    return False

# WT armorClass -> (sprocket armourTechID, tier, note)
# tier: exact | approx | nonarmor | unmapped
E = "exact"
A = "approx"
N = "nonarmor"
U = "unmapped"
ARMOR_TECH_MAP = {
    # --- exact: same metallurgy modelled natively by Sprocket
    "RHA_tank": ("rha", E, "rolled homogeneous armour == rha"),
    "RHA_tank_modern": ("rha", E, "rolled homogeneous armour == rha"),
    "RHAHH_tank": ("hha", E, "high-hardness rolled armour == hha"),
    "RHAHH_tank_modern": ("hha", E, "high-hardness rolled armour == hha"),
    "aluminum_armor_5083": ("al5083", E, "AA5083 == al5083"),
    "rubber_tank": ("rubber", E, "rubber == rubber"),
    "sand": ("sand", E, "sand == sand"),
    # --- approx: mapped to the closest tech, semantics differ
    "CHA_tank": ("rha", A, "cast steel has no Sprocket tech; folded into rha"),
    "CHA_tank_modern": ("rha", A, "cast steel has no Sprocket tech; folded into rha"),
    "aluminum_armor_7039": ("al", A, "AA7039 -> generic al"),
    "aluminum_armor_7020": ("al", A, "AA7020 -> generic al"),
    "aluminum_armor_AA_7017": ("al", A, "AA7017 -> generic al"),
    "aluminum_armor_AMS_4050A": ("al", A, "AMS4050A -> generic al"),
    "aluminum_armor_AMS_4050A_tank": ("al", A, "AMS4050A -> generic al"),
    "aluminum_alloy_armor": ("al", A, "generic aluminium armour -> al"),
    "aluminium": ("al", A, "structural aluminium -> al"),
    "titanium_alloy_tank": ("ti", A, "titanium alloy -> ti"),
    "titanium_alloy_vt6": ("ti", A, "titanium alloy -> ti"),
    "armour_aramide_fabric": ("kevlar", A, "aramid fabric == kevlar (spall liner)"),
    "nbc_liner_tank": ("kevlar", A, "NBC liner has no counterpart; soft liner approximated as kevlar"),
    "fireproof_composite": ("kevlar", A, "fireproof composite -> kevlar"),
    "t_90_rubber_fabric_screens": ("rubber", A, "rubber-fabric screens -> rubber"),
    "rubber_metal_screens": ("rubber", A, "rubber-metal screens -> rubber"),
    # structural / mild steel
    "tank_structural_steel": ("sheetMetal", A, "mild structural steel -> sheetMetal"),
    "armor_tank_engine": ("sheetMetal", A, "engine-bay steel -> sheetMetal"),
    "steel": ("sheetMetal", A, "generic steel -> sheetMetal"),
    "grille_structural_steel": ("sheetMetal", A, "structural steel grille -> sheetMetal"),
    "tank_snowball_steel": ("sheetMetal", A, "field-expedient steel -> sheetMetal"),
    "hull_side_special_armor": ("sheetMetal", A, "special armour with no Sprocket model -> sheetMetal"),
    "side_pro_additional_armor": ("sheetMetal", A, "additional armour -> sheetMetal"),
    "roof_pro_additional_armor": ("sheetMetal", A, "additional armour -> sheetMetal"),
    "abt_102": ("sheetMetal", A, "ABT-102 -> sheetMetal"),
    "ABT-101": ("sheetMetal", A, "ABT-101 -> sheetMetal"),
    # ERA / NERA / composite -> Sprocket nera (heavily lossy: no ERA mechanic)
    "ERA_Blazer": ("nera", A, "ERA has no Sprocket mechanic -> nera"),
    "ERA_Relict": ("nera", A, "ERA -> nera"),
    "ERA_K_V": ("nera", A, "ERA -> nera"),
    "ERA_K_I": ("nera", A, "ERA -> nera"),
    "ERA_FY_1D1": ("nera", A, "ERA -> nera"),
    "ERA_FY_2": ("nera", A, "ERA -> nera"),
    "ERA_FY_4": ("nera", A, "ERA -> nera"),
    "ERA_FY_5": ("nera", A, "ERA -> nera"),
    "ERA_ARAT": ("nera", A, "ERA -> nera"),
    "ERA_ARAT_2": ("nera", A, "ERA -> nera"),
    "ERA_Duplet": ("nera", A, "ERA -> nera"),
    "ERA_DYNAS": ("nera", A, "ERA -> nera"),
    "ERA_AZUR": ("nera", A, "ERA -> nera"),
    "ERA_Nizh": ("nera", A, "ERA -> nera"),
    "ERA_tank": ("nera", A, "ERA -> nera"),
    "us_era_m_60": ("nera", A, "ERA -> nera"),
    "uk_era_romor_a": ("nera", A, "ERA -> nera"),
    "cn_era_type_59d_turret": ("nera", A, "ERA -> nera"),
    "cn_era_type_59d_hull": ("nera", A, "ERA -> nera"),
    "leopard_2a5_turret_nera": ("nera", A, "NERA -> nera (layout details lost)"),
    "mexas_2": ("nera", A, "composite add-on -> nera"),
    "mexas_2c": ("nera", A, "composite add-on -> nera"),
    "composite_uhh_tank": ("nera", A, "composite -> nera"),
    "t_80b_composite_armor": ("nera", A, "composite -> nera"),
    "t_80u_turret_composite_armor": ("nera", A, "composite -> nera"),
    "t_72b_turrert_composite_armor": ("nera", A, "composite -> nera"),
    "t_62m_composite_armor": ("nera", A, "composite -> nera"),
    # --- nonarmor: not plates in Sprocket's sense, kept as sheetMetal geometry for completeness
    "tank_steel_wheels": ("sheetMetal", N, "road wheel; no armour plate analogue"),
    "car_wheels": ("sheetMetal", N, "wheel; no armour plate analogue"),
    "tank_traks": ("sheetMetal", N, "track link; Sprocket tracks are not armour plates"),
    "tank_barrel": ("sheetMetal", N, "gun barrel; Sprocket cannon is not an armour plate"),
    "optics_tank": ("sheetMetal", N, "optics; no glass tech in Sprocket, thickness taken from WT when present"),
    "pas_1a": ("sheetMetal", N, "unclear class -> sheetMetal fallback"),
    "tank_textolite": (None, U, "textolite has no Sprocket tech"),
    "tank_ultra_porcelain": (None, U, "ultra porcelain has no Sprocket tech"),
    "glass": (None, U, "glass has no Sprocket tech"),
    "glass12": (None, U, "glass has no Sprocket tech"),
    "armored_glass": (None, U, "armoured glass has no Sprocket tech"),
    "glass_fibre": (None, U, "fibreglass has no Sprocket tech"),
    "wood": (None, U, "wood has no Sprocket tech"),
    "ship_wood": (None, U, "wood has no Sprocket tech"),
    "spaced_armor_air": (None, U, "air gap is not a material"),
}

# ThickenMode byte per corner: Auto (1). Real Sprocket saves pack 3 bytes for triangles,
# 4 bytes for quads (tri 65793 = 0x00010101, quad 16843009 = 0x01010101).
TM_AUTO_TRI = 0x080808
TM_AUTO_QUAD = 0x08080808
TM_AUTO_ALL = TM_AUTO_QUAD  # backwards-compatible alias
# tm is one byte per corner: 8 = FaceCornerThickenMode.AlongVertexNormal (point normal)
# Part-definition GUIDs registered by the game (objects[].guid must reference a PartDefinition):
#   HULL_PART_GUID  "compartment" - the vehicle's single root hull, pvuid -1.
#   ADDON_PART_GUID "addonPlateStructure" - every armour block bolted onto the hull.
# objects[].plateStructure is a separate PlateStructure VUID living in the SAME VUID register as
# objects[].vuid, so the two must be disjoint (the game interleaves them: object vuid, ps = vuid+1).
HULL_PART_GUID = "7f8a9d20-eb45-482e-b149-014c964c4e2c"
ADDON_PART_GUID = "8f8a9d20-eb45-482e-b149-014c964c4e2c"
SMOOTH_ANGLE_DEG = 30
QUAD_MAX_DIHEDRAL_DEG = 15.0
DEFAULT_THICKNESS_MM = 1
RIVETS = {"profiles": [{"model": 0, "spacing": 0.1, "diameter": 0.05, "height": 0.025, "padding": 0.04}], "nodes": []}
GAME_VERSION = "0.2.51.26 Experimental"


# ----------------------------------------------------------------------------- vector helpers
def vsub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def vadd(a, b):
    return (a[0] + b[0], a[1] + b[1], a[2] + b[2])


def vmul(a, s):
    return (a[0] * s, a[1] * s, a[2] * s)


def vdot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def vcross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def vlen(a):
    return math.sqrt(vdot(a, a))


def vnorm(a):
    l = vlen(a)
    return (a[0] / l, a[1] / l, a[2] / l) if l > 1e-12 else (0.0, 0.0, 0.0)


def transform(v):
    """WT (x fwd, y up, z left) -> Sprocket (x right, y up, z fwd). det = +1."""
    return [-v[2], v[1], v[0]]


# ----------------------------------------------------------------------------- BVH ray caster
class _RayBVH:
    """Minimal AABB-tree over triangles for two-sided ray occlusion tests."""

    def __init__(self, pts, leaf=8):
        self.pts = pts
        self.cent = [vmul(vadd(vadd(p[0], p[1]), p[2]), 1.0 / 3.0) for p in pts]
        self.nodes = []
        self._build(list(range(len(pts))), leaf)

    def _bbox(self, ids):
        mn = [1e9, 1e9, 1e9]
        mx = [-1e9, -1e9, -1e9]
        for i in ids:
            for p in self.pts[i]:
                for ax in range(3):
                    if p[ax] < mn[ax]:
                        mn[ax] = p[ax]
                    if p[ax] > mx[ax]:
                        mx[ax] = p[ax]
        return tuple(mn), tuple(mx)

    def _build(self, ids, leaf):
        idx = len(self.nodes)
        self.nodes.append(None)
        mn, mx = self._bbox(ids)
        if len(ids) <= leaf:
            self.nodes[idx] = (mn, mx, -1, -1, ids)
            return idx
        cent = self.cent
        cmin = [min(cent[i][ax] for i in ids) for ax in range(3)]
        cmax = [max(cent[i][ax] for i in ids) for ax in range(3)]
        axis = max(range(3), key=lambda ax: cmax[ax] - cmin[ax])
        ids.sort(key=lambda i: cent[i][axis])
        mid = len(ids) // 2
        left = self._build(ids[:mid], leaf)
        right = self._build(ids[mid:], leaf)
        self.nodes[idx] = (mn, mx, left, right, None)
        return idx

    def any_hit(self, o, d, max_t=1e9, skip=-1):
        stack = [0]
        nodes = self.nodes
        pts = self.pts
        while stack:
            ni = stack.pop()
            mn, mx, left, right, ids = nodes[ni]
            tmin = 0.0
            tmax = max_t
            hit = True
            for ax in range(3):
                if abs(d[ax]) < 1e-15:
                    if o[ax] < mn[ax] or o[ax] > mx[ax]:
                        hit = False
                        break
                else:
                    inv = 1.0 / d[ax]
                    t1 = (mn[ax] - o[ax]) * inv
                    t2 = (mx[ax] - o[ax]) * inv
                    if t1 > t2:
                        t1, t2 = t2, t1
                    if t1 > tmin:
                        tmin = t1
                    if t2 < tmax:
                        tmax = t2
                    if tmin > tmax:
                        hit = False
                        break
            if not hit:
                continue
            if ids is None:
                stack.append(left)
                stack.append(right)
            else:
                for i in ids:
                    if i == skip:
                        continue
                    a, b, c = pts[i]
                    e1 = vsub(b, a)
                    e2 = vsub(c, a)
                    pvec = vcross(d, e2)
                    det = vdot(e1, pvec)
                    if abs(det) < 1e-12:
                        continue
                    inv_det = 1.0 / det
                    tvec = vsub(o, a)
                    u = vdot(tvec, pvec) * inv_det
                    if u < -1e-6 or u > 1 + 1e-6:
                        continue
                    qvec = vcross(tvec, e1)
                    v = vdot(d, qvec) * inv_det
                    if v < -1e-6 or u + v > 1 + 1e-6:
                        continue
                    t = vdot(e2, qvec) * inv_det
                    if 1e-7 < t <= max_t + 1e-7:
                        return True
        return False


def classify_outer(tris):
    """Return a list of bools: True if triangle is an outermost visible armour face.

    tris items: (p0, p1, p2, node_key, t_mm). Normals must already point outward.
    A face is outer when a ray shot along its outward normal from (at least 2 of 4)
    sample points escapes the whole vehicle mesh. Coplanar near-coincident surfaces
    are reduced to one representative (the more outward / thicker / larger one).
    """
    n = len(tris)
    if n == 0:
        return []
    normals = []
    areas = []
    samples = []
    pts = []
    for p0, p1, p2, _nm, _t in tris:
        cr = vcross(vsub(p1, p0), vsub(p2, p0))
        normals.append(vnorm(cr))
        areas.append(0.5 * vlen(cr))
        pts.append((p0, p1, p2))
        samples.append([
            vmul(vadd(vadd(p0, p1), p2), 1.0 / 3.0),
            (p0[0] * 0.6 + p1[0] * 0.2 + p2[0] * 0.2,
             p0[1] * 0.6 + p1[1] * 0.2 + p2[1] * 0.2,
             p0[2] * 0.6 + p1[2] * 0.2 + p2[2] * 0.2),
            (p0[0] * 0.2 + p1[0] * 0.6 + p2[0] * 0.2,
             p0[1] * 0.2 + p1[1] * 0.6 + p2[1] * 0.2,
             p0[2] * 0.2 + p1[2] * 0.6 + p2[2] * 0.2),
            (p0[0] * 0.2 + p1[0] * 0.2 + p2[0] * 0.6,
             p0[1] * 0.2 + p1[1] * 0.2 + p2[1] * 0.6,
             p0[2] * 0.2 + p1[2] * 0.2 + p2[2] * 0.6),
        ])
    bvh = _RayBVH(pts, leaf=8)
    eps = 2e-4
    outer = []
    for i in range(n):
        nm = normals[i]
        occluded = 0
        for s in samples[i]:
            o = (s[0] + nm[0] * eps, s[1] + nm[1] * eps, s[2] + nm[2] * eps)
            if bvh.any_hit(o, nm, skip=i):
                occluded += 1
        outer.append(occluded < 2)

    # Resolve coplanar duplicates among surviving outer faces: keep one layer.
    cand = [i for i in range(n) if outer[i]]
    cell = 0.5
    grid = collections.defaultdict(list)
    for i in cand:
        c = samples[i][0]
        grid[(int(math.floor(c[0] / cell)), int(math.floor(c[1] / cell)), int(math.floor(c[2] / cell)))].append(i)

    def contains(i, p, tol=0.003):
        p0, p1, p2 = pts[i]
        nm = normals[i]
        if abs(vdot(vsub(p, p0), nm)) > tol:
            return False
        c0 = vdot(vcross(vsub(p1, p0), vsub(p, p0)), nm)
        c1 = vdot(vcross(vsub(p2, p1), vsub(p, p1)), nm)
        c2 = vdot(vcross(vsub(p0, p2), vsub(p, p2)), nm)
        return c0 >= -1e-6 and c1 >= -1e-6 and c2 >= -1e-6

    dup_losers = set()
    for i in cand:
        n1 = normals[i]
        c1 = samples[i][0]
        ci = (int(math.floor(c1[0] / cell)), int(math.floor(c1[1] / cell)), int(math.floor(c1[2] / cell)))
        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                for dz in (-1, 0, 1):
                    for j in grid.get((ci[0] + dx, ci[1] + dy, ci[2] + dz), []):
                        if j <= i:
                            continue
                        if vdot(n1, normals[j]) < 0.995:
                            continue
                        c2 = samples[j][0]
                        dplan = vdot(vsub(c2, c1), n1)
                        if abs(dplan) > 0.002:
                            continue
                        inside_j = sum(1 for s in samples[i] if contains(j, s))
                        inside_i = sum(1 for s in samples[j] if contains(i, s))
                        if inside_j < 2 and inside_i < 2:
                            continue
                        if dplan > 1e-5:
                            loser = i       # j sits in front of i
                        elif dplan < -1e-5:
                            loser = j       # i sits in front of j
                        else:
                            # same plane: prefer thicker, then larger, then earlier
                            si = (tris[i][4], areas[i], -i)
                            sj = (tris[j][4], areas[j], -j)
                            loser = j if si > sj else i
                        dup_losers.add(loser)
    for loser in dup_losers:
        outer[loser] = False
    return outer


# ----------------------------------------------------------------------------- mesh builder
def face_normal(verts, f):
    nx = ny = nz = 0.0
    n = len(f)
    for k in range(n):
        p = verts[f[k]]
        q = verts[f[(k + 1) % n]]
        nx += (p[1] - q[1]) * (p[2] + q[2])
        ny += (p[2] - q[2]) * (p[0] + q[0])
        nz += (p[0] - q[0]) * (p[1] + q[1])
    return vnorm((nx, ny, nz))


def poly_area(verts, f):
    cr = (0.0, 0.0, 0.0)
    for k in range(1, len(f) - 1):
        cr = vadd(cr, vcross(vsub(verts[f[k]], verts[f[0]]), vsub(verts[f[k + 1]], verts[f[0]])))
    return 0.5 * vlen(cr)


def merge_quads(verts, tris, tvals=None):
    """Greedily merge adjacent triangles of equal thickness into convex quads.

    tris: list of (a,b,c); tvals: optional thickness per tri. Returns [(face_tuple, t)].
    """
    ntri = len(tris)
    if ntri == 0:
        return []
    if tvals is None:
        tvals = [DEFAULT_THICKNESS_MM] * ntri
    edge_map = collections.defaultdict(list)
    for i, (a, b, c) in enumerate(tris):
        for u, v in ((a, b), (b, c), (c, a)):
            key = (u, v) if u < v else (v, u)
            edge_map[key].append(i)

    def tri_normal(i):
        a, b, c = tris[i]
        return vnorm(vcross(vsub(verts[b], verts[a]), vsub(verts[c], verts[a])))

    def has_dir(i, u, v):
        a, b, c = tris[i]
        return (a == u and b == v) or (b == u and c == v) or (c == u and a == v)

    def third_vertex(i, u, v):
        for x in tris[i]:
            if x != u and x != v:
                return x
        return None

    cos_limit = math.cos(math.radians(QUAD_MAX_DIHEDRAL_DEG))

    def quad_valid(i, j, u, v):
        c = third_vertex(i, u, v)
        d = third_vertex(j, v, u)
        if c is None or d is None:
            return None
        q = [u, d, v, c]
        p = [verts[k] for k in q]
        n1 = vcross(vsub(p[1], p[0]), vsub(p[2], p[0]))
        n2 = vcross(vsub(p[2], p[0]), vsub(p[3], p[0]))
        nq = vcross(vsub(p[2], p[0]), vsub(p[3], p[1]))
        if vlen(nq) < 1e-12:
            nq = vadd(n1, n2)
        nq = vnorm(nq)
        if vlen(nq) == 0:
            return None
        for k in range(4):
            e1 = vsub(p[(k + 1) % 4], p[k])
            e2 = vsub(p[(k + 2) % 4], p[(k + 1) % 4])
            if vdot(vcross(e1, e2), nq) <= 1e-10:
                return None
        if vdot(vcross(vsub(p[2], p[0]), vsub(p[3], p[0])), nq) <= 1e-12:
            return None
        return q

    candidates = []
    for (u, v), lst in edge_map.items():
        if len(lst) != 2:
            continue
        i, j = lst
        if tvals[i] != tvals[j]:
            continue
        dt = vdot(tri_normal(i), tri_normal(j))
        if dt < cos_limit:
            continue
        if not has_dir(i, u, v):
            if has_dir(i, v, u):
                u, v = v, u
            else:
                continue
        if not has_dir(j, v, u):
            continue
        q = quad_valid(i, j, u, v)
        if q is None:
            continue
        angle = math.degrees(math.acos(max(-1.0, min(1.0, dt))))
        area = 0.5 * (vlen(vcross(vsub(verts[tris[i][1]], verts[tris[i][0]]), vsub(verts[tris[i][2]], verts[tris[i][0]]))) +
                      vlen(vcross(vsub(verts[tris[j][1]], verts[tris[j][0]]), vsub(verts[tris[j][2]], verts[tris[j][0]]))))
        candidates.append((round(angle, 6), -area, i, j, q))
    candidates.sort(key=lambda x: (x[0], x[1], x[2], x[3]))
    used = [False] * ntri
    out = []
    for _angle, _negarea, i, j, q in candidates:
        if used[i] or used[j]:
            continue
        used[i] = used[j] = True
        out.append((tuple(q), tvals[i]))
    for i in range(ntri):
        if not used[i]:
            out.append((tuple(tris[i]), tvals[i]))
    return out


def _cap_loop_safe(verts, loop, max_verts=16, planar_tol=0.002, min_area=1e-4, max_area=0.05):
    """Return True only for small convex planar boundary loops safe to fan-cap.

    After inner-face removal most remaining boundaries are open rims around
    intentionally deleted sheets. Capping a large/non-planar/concave loop with
    an original-vertex fan creates giant overlapping triangles that visibly
    explode the thickened mesh in Sprocket, so only tiny planar convex holes
    are capped.
    """
    n = len(loop)
    if n < 3 or n > max_verts:
        return False
    pts = [verts[i] for i in loop]
    nrm = face_normal(verts, tuple(loop))
    if vlen(nrm) < 1e-9:
        return False
    cx = sum(p[0] for p in pts) / n
    cy = sum(p[1] for p in pts) / n
    cz = sum(p[2] for p in pts) / n
    for p in pts:
        if abs(vdot(vsub(p, (cx, cy, cz)), nrm)) > planar_tol:
            return False
    # Strictly convex loop (all consecutive turns agree with the loop normal).
    for k in range(n):
        e1 = vsub(pts[(k + 1) % n], pts[k])
        e2 = vsub(pts[(k + 2) % n], pts[(k + 1) % n])
        if vdot(vcross(e1, e2), nrm) <= 1e-10:
            return False
    cap_area = poly_area(verts, tuple(loop))
    if cap_area < min_area or cap_area > max_area:
        return False
    return True


def close_original_mesh(verts, tris, pair_tol=0.35):
    """Fill open WT armour shell into a closed solid using ONLY original vertices.

    * If already watertight (every edge shared by 2 faces), nothing is added (fully enclosed).
    * Boundary edges of paired front/back sheet components are connected by wall quads;
      the wall span equals the geometric front/back sheet gap (thickness read from both sheets).
    * Any remaining boundary loop is capped with existing loop vertices.
    Returns (walls, caps, stats).
    """
    nv = len(verts)
    par = list(range(nv))

    def find(x):
        while par[x] != x:
            par[x] = par[par[x]]
            x = par[x]
        return x

    def uni(a, b):
        ra, rb = find(a), find(b)
        if ra != rb:
            par[rb] = ra

    for a, b, c in tris:
        uni(a, b)
        uni(b, c)

    edge_use = collections.defaultdict(list)
    for fi, (a, b, c) in enumerate(tris):
        for u, v in ((a, b), (b, c), (c, a)):
            key = (u, v) if u < v else (v, u)
            edge_use[key].append((fi, u, v))
    boundary = []
    for key, lst in edge_use.items():
        if len(lst) == 1:
            fi, u, v = lst[0]
            boundary.append((fi, u, v, find(u)))

    stats = {"enclosure": len(boundary) == 0, "walls": 0, "caps": 0, "loops": 0,
             "caps_skipped": 0,
             "sheet_gap_mm": None, "sheet_gap_min_mm": None, "sheet_gap_max_mm": None}
    if not boundary:
        return [], [], stats

    cands = []
    for i in range(len(boundary)):
        fi, u, v, cu = boundary[i]
        pu, pv = verts[u], verts[v]
        for j in range(len(boundary)):
            if i == j:
                continue
            fj, u2, v2, cv = boundary[j]
            if cu == cv:
                continue
            d1 = vlen(vsub(pu, verts[v2]))
            d2 = vlen(vsub(pv, verts[u2]))
            if d1 <= pair_tol and d2 <= pair_tol:
                cost = d1 + d2 + 0.1 * abs(vlen(vsub(pu, pv)) - vlen(vsub(verts[u2], verts[v2])))
                cands.append((cost, i, j))
    cands.sort()
    used = set()
    walls = []
    matched = []
    for _cost, i, j in cands:
        if i in used or j in used:
            continue
        used.add(i)
        used.add(j)
        fi, u, v, _ = boundary[i]
        fj, u2, v2, _ = boundary[j]
        walls.append((u, v2, u2, v))
        matched.append(vlen(vsub(verts[u], verts[v2])))
    # Drop collinear / sliver wall quads created when two boundary edges are
    # matched but do not enclose area, including quads that would collapse
    # after turret-local vertex rounding (1 um precision).
    def _wall_ok(w):
        if poly_area(verts, w) <= 1e-6 or vlen(face_normal(verts, w)) <= 1e-6:
            return False
        q = [(round(verts[i][0], 6), round(verts[i][1], 6), round(verts[i][2], 6)) for i in w]
        return poly_area(q, tuple(range(len(q)))) > 1e-9
    walls = [w for w in walls if _wall_ok(w)]
    if matched:
        ms = sorted(matched)
        stats["sheet_gap_mm"] = round(ms[len(ms) // 2] * 1000.0, 2)
        stats["sheet_gap_min_mm"] = round(ms[0] * 1000.0, 2)
        stats["sheet_gap_max_mm"] = round(ms[-1] * 1000.0, 2)

    faces = [tuple(f) for f in tris] + walls
    caps = []
    rounds = 0
    while True:
        rounds += 1
        ec = collections.defaultdict(list)
        for f in faces:
            n = len(f)
            for k in range(n):
                a, b = f[k], f[(k + 1) % n]
                key = (a, b) if a < b else (b, a)
                ec[key].append((a, b))
        open_edges = [lst[0] for lst in ec.values() if len(lst) == 1]
        if not open_edges:
            break
        if rounds > 8:
            # Non-manifold boundary residue: leave the few open edges as-is.
            break
        outs = collections.defaultdict(list)
        for a, b in open_edges:
            outs[a].append(b)
        remaining = set(open_edges)
        new_caps = []
        while remaining:
            a, b = next(iter(remaining))
            remaining.discard((a, b))
            loop = [a]
            cur, prev = b, a
            closed = False
            while True:
                if cur == a:
                    closed = True
                    break
                loop.append(cur)
                opts = [nxt for nxt in outs.get(cur, []) if (cur, nxt) in remaining]
                if not opts:
                    # Non-manifold / bow-tie boundary vertex: leave this chain open.
                    break
                if len(opts) == 1:
                    nxt = opts[0]
                else:
                    dv = vnorm(vsub(verts[cur], verts[prev]))

                    def _turn(nx):
                        dw = vnorm(vsub(verts[nx], verts[cur]))
                        return -vdot(dv, dw)
                    nxt = min(opts, key=_turn)
                remaining.discard((cur, nxt))
                prev, cur = cur, nxt
                if len(loop) > len(open_edges) + 4:
                    break
            if not closed or len(loop) < 3:
                continue
            rp = list(reversed(loop))
            if not _cap_loop_safe(verts, rp):
                # Large, non-planar or concave boundary loops are holes left by
                # internal-face removal, not missing covers. Fan-capping them
                # creates giant sheets that cut through the vehicle (mesh explosion).
                stats["caps_skipped"] = stats.get("caps_skipped", 0) + 1
                continue
            stats["loops"] += 1
            if len(rp) <= 4:
                new_caps.append(tuple(rp))
            else:
                for k in range(1, len(rp) - 1):
                    new_caps.append((rp[0], rp[k], rp[k + 1]))
        faces.extend(new_caps)
        caps.extend(new_caps)
        if not new_caps:
            break
    stats["walls"] = len(walls)
    stats["caps"] = len(caps)
    return walls, caps, stats


def ray_triangle(origin, direction, a, b, c):
    e1 = vsub(b, a)
    e2 = vsub(c, a)
    pv = vcross(direction, e2)
    det = vdot(e1, pv)
    if abs(det) < 1e-14:
        return None
    inv = 1.0 / det
    tv = vsub(origin, a)
    u = vdot(tv, pv) * inv
    if u < -1e-7 or u > 1.0 + 1e-7:
        return None
    qv = vcross(tv, e1)
    v = vdot(direction, qv) * inv
    if v < -1e-7 or u + v > 1.0 + 1e-7:
        return None
    t = vdot(e2, qv) * inv
    if t <= 0.0:
        return None
    return t



def _bvh_count_hits(bvh, o, d):
    """Count ray/triangle intersections through a _RayBVH (two-sided)."""
    count = 0
    stack = [0]
    nodes = bvh.nodes
    pts = bvh.pts
    while stack:
        ni = stack.pop()
        mn, mx, left, right, ids = nodes[ni]
        tmin = 0.0
        tmax = 1e9
        hit = True
        for ax in range(3):
            if abs(d[ax]) < 1e-15:
                if o[ax] < mn[ax] or o[ax] > mx[ax]:
                    hit = False
                    break
            else:
                inv = 1.0 / d[ax]
                t1 = (mn[ax] - o[ax]) * inv
                t2 = (mx[ax] - o[ax]) * inv
                if t1 > t2:
                    t1, t2 = t2, t1
                if t1 > tmin:
                    tmin = t1
                if t2 < tmax:
                    tmax = t2
                if tmin > tmax:
                    hit = False
                    break
        if not hit:
            continue
        if ids is None:
            stack.append(left)
            stack.append(right)
        else:
            for i in ids:
                a, b, c = pts[i]
                e1 = vsub(b, a)
                e2 = vsub(c, a)
                pvec = vcross(d, e2)
                det = vdot(e1, pvec)
                if abs(det) < 1e-12:
                    continue
                inv_det = 1.0 / det
                tvec = vsub(o, a)
                u = vdot(tvec, pvec) * inv_det
                if u < -1e-7 or u > 1 + 1e-7:
                    continue
                qvec = vcross(tvec, e1)
                v = vdot(d, qvec) * inv_det
                if v < -1e-7 or u + v > 1 + 1e-7:
                    continue
                t = vdot(e2, qvec) * inv_det
                if t > 1e-7:
                    count += 1
    return count


def remove_buried_internal_faces(worked, tri_refs, gtris, outer_flags=None):
    """Global connected-shell merge + internal-face culling.

    1. All vertices are welded on a 1 mm grid to build face connectivity
       (connected faces/shells are merged conceptually into one topology).
    2. Every original face is tested +/-0.5 mm along its normal against every
       other closed armour node's solid volume. A face with either offset point
       strictly inside another closed shell is an internal face (overlapped /
       buried by hull, add-on armour or another plate) and is removed.
    """
    n_nodes = len(worked)
    infos = []
    for wi, w in enumerate(worked):
        verts = w["verts"]
        tris = w["tris"]
        pts = [(verts[a], verts[b], verts[c]) for (a, b, c) in tris]
        mn = [1e9, 1e9, 1e9]; mx = [-1e9, -1e9, -1e9]
        for tri in pts:
            for p in tri:
                for ax in range(3):
                    if p[ax] < mn[ax]: mn[ax] = p[ax]
                    if p[ax] > mx[ax]: mx[ax] = p[ax]
        edge_count = collections.Counter()
        vol6 = 0.0
        for (a, b, c) in tris:
            for u, v in ((a, b), (b, c), (c, a)):
                edge_count[(u, v) if u < v else (v, u)] += 1
            vol6 += vdot(verts[a], vcross(verts[b], verts[c]))
        closed = bool(edge_count) and all(c == 2 for c in edge_count.values()) and vol6 > 0.0
        infos.append({"bvh": _RayBVH(pts, leaf=8) if pts else None,
                      "min": tuple(mn), "max": tuple(mx), "closed": closed})
    # --- merge connected faces on a 1 mm welded vertex topology (stats) ---
    weld = {}
    face_vids = []
    for tri in gtris:
        ids = []
        for p in tri[:3]:
            key = (int(round(p[0] * 1000.0)), int(round(p[1] * 1000.0)), int(round(p[2] * 1000.0)))
            vid = weld.get(key)
            if vid is None:
                vid = len(weld); weld[key] = vid
            ids.append(vid)
        face_vids.append(ids)
    parent = list(range(len(gtris)))
    def find(x):
        while parent[x] != x:
            parent[x] = parent[parent[x]]; x = parent[x]
        return x
    def union(a, b):
        ra, rb = find(a), find(b)
        if ra != rb: parent[rb] = ra
    edge_face = {}
    for fi, (a, b, c) in enumerate(face_vids):
        for u, v in ((a, b), (b, c), (c, a)):
            ek = (u, v) if u < v else (v, u)
            prev = edge_face.get(ek)
            if prev is None:
                edge_face[ek] = fi
            else:
                union(prev, fi)
    comps_before = len({find(i) for i in range(len(gtris))})
    # --- buried/internal face test against other closed shells ---
    ray_d = vnorm((0.3721, 0.6182, 0.6927))
    eps = 0.0005
    buried_by_node = [set() for _ in range(n_nodes)]
    pair_hits = collections.Counter()
    for wi, w in enumerate(worked):
        verts = w["verts"]
        for li, tri in enumerate(w["tris"]):
            a, b, c = tri
            p0, p1, p2 = verts[a], verts[b], verts[c]
            cr = vcross(vsub(p1, p0), vsub(p2, p0))
            ln = vlen(cr)
            if ln < 1e-12:
                continue
            nrm = (cr[0] / ln, cr[1] / ln, cr[2] / ln)
            ctr = ((p0[0] + p1[0] + p2[0]) / 3.0,
                   (p0[1] + p1[1] + p2[1]) / 3.0,
                   (p0[2] + p1[2] + p2[2]) / 3.0)
            p_a = (ctr[0] - nrm[0] * eps, ctr[1] - nrm[1] * eps, ctr[2] - nrm[2] * eps)
            p_b = (ctr[0] + nrm[0] * eps, ctr[1] + nrm[1] * eps, ctr[2] + nrm[2] * eps)
            hit = None
            for p in (p_a, p_b):
                for wj, info in enumerate(infos):
                    if wj == wi or not info["closed"] or info["bvh"] is None:
                        continue
                    mn, mx = info["min"], info["max"]
                    if (p[0] < mn[0] - 1e-4 or p[0] > mx[0] + 1e-4 or
                        p[1] < mn[1] - 1e-4 or p[1] > mx[1] + 1e-4 or
                        p[2] < mn[2] - 1e-4 or p[2] > mx[2] + 1e-4):
                        continue
                    if _bvh_count_hits(info["bvh"], p, ray_d) % 2 == 1:
                        hit = wj
                        break
                if hit is not None:
                    break
            if hit is not None:
                buried_by_node[wi].add(li)
                pair_hits[(w["name"], worked[hit]["name"])] += 1
    # Internal-face culling must never remove an armour piece's own exterior
    # skin: base hull plates hidden behind add-on armour still contribute to
    # stacked armour in Sprocket, and layers inside composite armour stay as
    # separate tech nodes. Keep global-visible faces plus every face pointing
    # away from its local connected component centre; only inward-facing back
    # sheets / inner cavity walls are removed.
    delete_by_node = [set() for _ in range(n_nodes)]
    gmin = [1e9, 1e9, 1e9]
    gmax = [-1e9, -1e9, -1e9]
    for w in worked:
        for p in w["verts"]:
            for k in range(3):
                if p[k] < gmin[k]: gmin[k] = p[k]
                if p[k] > gmax[k]: gmax[k] = p[k]
    gcenter = tuple((gmin[k] + gmax[k]) * 0.5 for k in range(3))
    for wi, w in enumerate(worked):
        verts = w["verts"]
        tris = w["tris"]
        vpar = list(range(len(verts)))

        def vfind(x):
            while vpar[x] != x:
                vpar[x] = vpar[vpar[x]]
                x = vpar[x]
            return x

        def vuni(a, b):
            ra, rb = vfind(a), vfind(b)
            if ra != rb:
                vpar[rb] = ra

        for a, b, c in tris:
            vuni(a, b)
            vuni(b, c)
        comp_mn = {}
        comp_mx = {}
        for a, b, c in tris:
            root = vfind(a)
            mn = comp_mn.get(root)
            if mn is None:
                comp_mn[root] = [verts[a][k] for k in range(3)]
                comp_mx[root] = [verts[a][k] for k in range(3)]
                mn = comp_mn[root]; mx = comp_mx[root]
            else:
                mx = comp_mx[root]
            for vi in (a, b, c):
                p = verts[vi]
                for k in range(3):
                    if p[k] < mn[k]: mn[k] = p[k]
                    if p[k] > mx[k]: mx[k] = p[k]
        comp_center = {r: ((comp_mn[r][0] + comp_mx[r][0]) * 0.5,
                           (comp_mn[r][1] + comp_mx[r][1]) * 0.5,
                           (comp_mn[r][2] + comp_mx[r][2]) * 0.5)
                       for r in comp_mn}
        idxs = tri_refs[wi]
        for li, tri in enumerate(tris):
            gi = idxs[li]
            if outer_flags is not None and outer_flags[gi]:
                continue
            a, b, c = tri
            p0, p1, p2 = verts[a], verts[b], verts[c]
            cr = vcross(vsub(p1, p0), vsub(p2, p0))
            ln = vlen(cr)
            if ln < 1e-12:
                continue
            nrm = (cr[0] / ln, cr[1] / ln, cr[2] / ln)
            ctr = ((p0[0] + p1[0] + p2[0]) / 3.0,
                   (p0[1] + p1[1] + p2[1]) / 3.0,
                   (p0[2] + p1[2] + p2[2]) / 3.0)
            cc = comp_center[vfind(a)]
            # >= 0 also keeps ambiguous near-zero open single sheets.
            # A concave exterior panel can point toward its component bbox
            # centre; in that case keep it when it still faces away from the
            # whole-vehicle centre (or was globally visible above).
            local_out = vdot(nrm, vsub(ctr, cc))
            global_out = vdot(nrm, vsub(ctr, gcenter))
            if local_out >= -1e-6 or global_out > 0.0:
                continue
            delete_by_node[wi].add(li)
    n_nonouter = sum(len(s) for s in delete_by_node)
    kept_faces = set()
    for wi in range(n_nodes):
        for li in range(len(worked[wi]["tris"])):
            if li not in delete_by_node[wi]:
                kept_faces.add(tri_refs[wi][li])
    # count components after removing internal faces
    seen = {}
    for fi in range(len(gtris)):
        if fi in kept_faces:
            seen[fi] = find(fi)
    comps_after = len(set(seen.values()))
    stats = {
        "algorithm": "1mm vertex weld -> face connectivity components -> keep globally outer faces and each component's outward-facing exterior skin; delete only inward-facing back-sheet/inner-cavity faces (exterior faces hidden behind add-on armour or other layers are retained)",
        "welded_vertices": len(weld),
        "face_components_before": comps_before,
        "face_components_after": comps_after,
        "buried_faces_removed": 0,
        "buried_faces_kept": sum(len(x) for x in buried_by_node),
        "non_outer_faces_removed": n_nonouter,
        "internal_faces_removed": sum(len(x) for x in delete_by_node),
        "buried_pairs": [{"outer": k[0], "host": k[1], "faces": v}
                         for k, v in pair_hits.most_common(12)],
    }
    return delete_by_node, stats


def find_pierced_faces(verts, tris, outer_flags_local, tvals):
    """Detect inner surface faces punched through by a thicker opposite face.

    Sprocket extrudes every face inward by its thickness value. For a thin
    double-sheet armour box, WT thickness (e.g. 100 mm) can be much larger than
    the geometric sheet gap (10 mm): the thickened face then pokes through the
    opposite sheet ("zha-mian"). Any original non-outer face hit within another
    face's thickness is dropped; side walls are kept.
    """
    n = len(tris)
    norms = []
    cents = []
    for (a, b, c) in tris:
        nv = vcross(vsub(verts[b], verts[a]), vsub(verts[c], verts[a]))
        ln = vlen(nv)
        if ln < 1e-12:
            norms.append(None)
            cents.append(None)
            continue
        norms.append((nv[0] / ln, nv[1] / ln, nv[2] / ln))
        cents.append(((verts[a][0] + verts[b][0] + verts[c][0]) / 3.0,
                      (verts[a][1] + verts[b][1] + verts[c][1]) / 3.0,
                      (verts[a][2] + verts[b][2] + verts[c][2]) / 3.0))
    pierced = set()
    events = []
    for i in range(n):
        if norms[i] is None:
            continue
        tn = tvals[i]
        if tn <= DEFAULT_THICKNESS_MM:
            continue
        ni = norms[i]
        ci = cents[i]
        # move start 0.1 mm inward along -normal
        origin = (ci[0] - ni[0] * 1e-4, ci[1] - ni[1] * 1e-4, ci[2] - ni[2] * 1e-4)
        direction = (-ni[0], -ni[1], -ni[2])
        limit = tn / 1000.0
        si = set(tris[i])
        for j in range(n):
            if i == j or j in pierced or norms[j] is None:
                continue
            if si.intersection(tris[j]):
                continue
            nj = norms[j]
            # only opposite-facing sheets count as the far outer surface
            if vdot(ni, nj) > -0.5:
                continue
            t = ray_triangle(origin, direction, verts[tris[j][0]], verts[tris[j][1]], verts[tris[j][2]])
            if t is None or t <= 0.0001 or t > limit:
                continue
            # keep the outermost visible sheet itself; drop the pierced inner sheet
            if outer_flags_local[j]:
                continue
            pierced.add(j)
            events.append({"piercer": i, "pierced": j, "thickness_mm": tn,
                           "gap_mm": round((t + 0.1) * 1000.0, 2)})
    return pierced, events


COMPLEX_FILL_NODES = ("gun_mask_dm", "gun_mask_01_dm", "gun_barrel_armor_dm")


def is_complex_fill_node(name):
    return name in COMPLEX_FILL_NODES or name.startswith("gun_mask")


def fill_face_thicknesses(verts, tris, wt_t_mm, outer_flags_local=None):
    """Fill a complex closed armour body solid: each face thickness reaches the
    opposite inner wall along its inward normal (clamped there so it fills the
    body without poking through the other side). Returns per-tri thickness (mm).
    """
    n = len(tris)
    norms = []
    cents = []
    for (a, b, c) in tris:
        nv = vcross(vsub(verts[b], verts[a]), vsub(verts[c], verts[a]))
        ln = vlen(nv)
        if ln < 1e-12:
            norms.append(None); cents.append(None); continue
        norms.append((nv[0] / ln, nv[1] / ln, nv[2] / ln))
        cents.append(((verts[a][0] + verts[b][0] + verts[c][0]) / 3.0,
                      (verts[a][1] + verts[b][1] + verts[c][1]) / 3.0,
                      (verts[a][2] + verts[b][2] + verts[c][2]) / 3.0))
    out = []
    for i in range(n):
        if norms[i] is None:
            out.append(wt_t_mm if (outer_flags_local is None or outer_flags_local[i]) else DEFAULT_THICKNESS_MM)
            continue
        if outer_flags_local is not None and not outer_flags_local[i]:
            out.append(DEFAULT_THICKNESS_MM)
            continue
        ni = norms[i]; ci = cents[i]
        origin = (ci[0] - ni[0] * 1e-4, ci[1] - ni[1] * 1e-4, ci[2] - ni[2] * 1e-4)
        direction = (-ni[0], -ni[1], -ni[2])
        si = set(tris[i])
        best = None
        for j in range(n):
            if j == i or norms[j] is None:
                continue
            if si.intersection(tris[j]):
                continue
            # nearest wall of any orientation bounds the armour fill
            t = ray_triangle(origin, direction, verts[tris[j][0]], verts[tris[j][1]], verts[tris[j][2]])
            if t is None or t <= 0.0001:
                continue
            if best is None or t < best:
                best = t
        if best is None:
            out.append(wt_t_mm)
        else:
            depth_mm = int(math.floor((best + 0.0001) * 1000.0))
            out.append(max(1, depth_mm))
    return out


def find_inner_sheet_faces(verts, tris, outer_flags_local, max_gap=0.15):
    """Classify non-outer faces that are the hidden back sheet of an armour plate.

    An inner sheet face lies parallel and opposite-facing to an outer face at the
    small plate gap (typically 8-55 mm). Side/perimeter faces run across the gap
    and are NOT removed, so the side rim stays (side rim kept).
    """
    n = len(tris)
    norms = []
    cents = []
    for (a, b, c) in tris:
        nv = vcross(vsub(verts[b], verts[a]), vsub(verts[c], verts[a]))
        ln = vlen(nv)
        if ln < 1e-12:
            norms.append(None); cents.append(None); continue
        norms.append((nv[0] / ln, nv[1] / ln, nv[2] / ln))
        cents.append(((verts[a][0] + verts[b][0] + verts[c][0]) / 3.0,
                      (verts[a][1] + verts[b][1] + verts[c][1]) / 3.0,
                      (verts[a][2] + verts[b][2] + verts[c][2]) / 3.0))
    outer_idx = [i for i in range(n) if outer_flags_local[i] and norms[i] is not None]
    out = set()
    for j in range(n):
        if outer_flags_local[j] or norms[j] is None:
            continue
        nj = norms[j]; cj = cents[j]
        sj = set(tris[j])
        direction = (-nj[0], -nj[1], -nj[2])
        for i in outer_idx:
            if sj.intersection(tris[i]):
                continue
            ni = norms[i]
            if vdot(nj, ni) > -0.6:
                continue
            t = ray_triangle(cj, direction, verts[tris[i][0]], verts[tris[i][1]], verts[tris[i][2]])
            if t is not None and 0.0005 < t <= max_gap:
                out.add(j)
                break
    return out


def fill_corner_thicknesses(verts, tris, outer_flags_local, wt_t_mm):
    """Per-corner point-normal fill thickness for complex exempt bodies.

    For each outer vertex, cast a ray along its inward vertex normal and take
    the distance to the nearest non-incident wall; every corner of every outer
    face uses that depth, so adjacent faces stay continuous and fill the body
    without spikes. Inner faces stay at 1 mm; outer side only is filled.
    """
    n = len(tris)
    norms = []
    for (a, b, c) in tris:
        nv = vcross(vsub(verts[b], verts[a]), vsub(verts[c], verts[a]))
        ln = vlen(nv)
        norms.append((nv[0] / ln, nv[1] / ln, nv[2] / ln) if ln >= 1e-12 else None)
    vsum = {}
    for i, (a, b, c) in enumerate(tris):
        if not outer_flags_local[i] or norms[i] is None:
            continue
        ni = norms[i]
        for v in (a, b, c):
            vsum[v] = vadd(vsum.get(v, (0.0, 0.0, 0.0)), ni)
    vth = {}
    for v, acc in vsum.items():
        nv = vnorm(acc)
        if vlen(nv) < 1e-9:
            vth[v] = wt_t_mm
            continue
        px, py, pz = verts[v]
        origin = (px - nv[0] * 1e-4, py - nv[1] * 1e-4, pz - nv[2] * 1e-4)
        direction = (-nv[0], -nv[1], -nv[2])
        best = None
        for j, tri in enumerate(tris):
            if norms[j] is None or v in tri:
                continue
            t = ray_triangle(origin, direction, verts[tri[0]], verts[tri[1]], verts[tri[2]])
            if t is None or t <= 0.0001:
                continue
            if best is None or t < best:
                best = t
        if best is None:
            vth[v] = wt_t_mm
        else:
            vth[v] = max(1, int(math.floor((best + 0.0001) * 1000.0)))
    return vth


def build_cut_rim_walls(verts, tris_out, outer_flags_local, walls, max_gap=0.25):
    """Generate side-rim wall quads for closed shells whose inner faces were removed.

    For each boundary edge of the kept outer skin, pair it with the nearest
    parallel edge of the removed inner skin and connect the two with an
    outward-facing quad using existing original vertices only.
    """
    outer_tris = [tris_out[i] for i in range(len(tris_out)) if outer_flags_local[i]]
    if not outer_tris:
        return []
    all_edges = collections.defaultdict(int)
    for tri in outer_tris:
        a, b, c = tri
        for u, v in ((a, b), (b, c), (c, a)):
            k = (u, v) if u < v else (v, u)
            all_edges[k] += 1
    for w in walls:
        L = len(w)
        for k in range(L):
            u, v = w[k], w[(k + 1) % L]
            kk = (u, v) if u < v else (v, u)
            all_edges[kk] += 1
    # boundary directed edges of kept outer faces
    boundary = []
    for tri in outer_tris:
        a, b, c = tri
        nrm = vnorm(vcross(vsub(verts[b], verts[a]), vsub(verts[c], verts[a])))
        for u, v in ((a, b), (b, c), (c, a)):
            kk = (u, v) if u < v else (v, u)
            if all_edges[kk] == 1:
                boundary.append((u, v, nrm))
    if not boundary:
        return []
    # candidate edges from removed (non-outer) faces
    rem_edges = {}
    for i, tri in enumerate(tris_out):
        if outer_flags_local[i]:
            continue
        a, b, c = tri
        for u, v in ((a, b), (b, c), (c, a)):
            kk = (u, v) if u < v else (v, u)
            if kk not in rem_edges:
                rem_edges[kk] = (u, v)
    cand_list = list(rem_edges.values())
    used_cand = set()
    extra = []
    for (u, v, nrm) in boundary:
        pu, pv = verts[u], verts[v]
        d = vnorm(vsub(pv, pu))
        best = None
        for (a, b) in cand_list:
            ek = (a, b) if a < b else (b, a)
            if ek in used_cand:
                continue
            if a in (u, v) or b in (u, v):
                continue
            pa, pb = verts[a], verts[b]
            d2 = vsub(pb, pa)
            l2 = vlen(d2)
            if l2 < 1e-9:
                continue
            if abs(vdot(d, (d2[0] / l2, d2[1] / l2, d2[2] / l2))) < 0.6:
                continue
            # pairing 1: u-a, v-b ; pairing 2: u-b, v-a
            c1 = vlen(vsub(pu, pa)) + vlen(vsub(pv, pb))
            c2 = vlen(vsub(pu, pb)) + vlen(vsub(pv, pa))
            if min(c1, c2) > max_gap * 2.0:
                continue
            if c1 <= c2:
                q = [v, u, a, b]
                cost = c1
                u2, v2 = a, b
            else:
                q = [v, u, b, a]
                cost = c2
                u2, v2 = b, a
            if vlen(vsub(pu, verts[u2])) > max_gap or vlen(vsub(pv, verts[v2])) > max_gap:
                continue
            if best is None or cost < best[0]:
                best = (cost, ek, q)
        if best is None:
            continue
        _cost, ek, q = best
        used_cand.add(ek)
        # orient outward: compare with expected lateral outward normal cross(edge_dir, outer_normal)
        qn = face_normal(verts, tuple(q))
        exp = vcross(d, nrm)
        if vdot(qn, exp) < 0.0:
            q = list(reversed(q))
        extra.append(tuple(q))
    return extra


def build_closed_mesh(verts, tris_out, outer_flags_local, wt_t_mm, node_name="", buried_local=None):
    """Build Sprocket freeform mesh from original WT mesh, closing open shells.

    All original vertices are kept (no welding, no removal, no new vertices).
    No quad merging. Thickness corner mode is point-normal (tm byte 8).
    Complex gun-mantlet bodies keep one-sided armour: their per-node outward
    faces get the full uniform WT plate thickness (same fixed thickness as a
    normal Sprocket plate), and the opposite/inner faces stay 1 mm. This avoids
    per-corner ray-depth spikes that poked through the hollow mantlet shell.
    All original faces and points stay in the mesh.
    """
    walls, caps, cstats = close_original_mesh(verts, tris_out)
    exempt = is_complex_fill_node(node_name)
    pierced = set()
    pierce_events = []
    vth = None
    fill_vals = []
    if exempt:
        fill_vals = [wt_t_mm for i in range(len(tris_out)) if outer_flags_local[i]]
    else:
        # Inner-surface cleaning disabled: keep every original face and point;
        # only original open-shell boundary walls/caps are added.
        pierced = set()
    faces = []
    for i, tri in enumerate(tris_out):
        if i in pierced or (buried_local and i in buried_local):
            continue
        # Every retained original face is exterior skin of this armour piece
        # (inner/back sheets were removed); give it the full WT plate thickness
        # even when it was occluded by another armour node in the visibility test.
        faces.append((tuple(tri), [wt_t_mm] * len(tri), True))
    for w in walls:
        faces.append((w, [DEFAULT_THICKNESS_MM] * len(w), False))
    for c in caps:
        faces.append((c, [DEFAULT_THICKNESS_MM] * len(c), False))

    edges = collections.defaultdict(int)
    faces_json = []
    quads = 0
    outer_area = 0.0
    default_area = 0.0
    n_outer = 0
    n_default = 0
    armour_vol = 0.0
    geo_vol = 0.0
    all_ts = []
    for f, tlist, is_armour in faces:
        L = len(f)
        if L < 3:
            continue
        ps = [verts[k] for k in f]
        ar = poly_area(verts, f)
        if ar < 1e-10:
            continue
        tm = TM_AUTO_QUAD if L == 4 else TM_AUTO_TRI
        faces_json.append({"v": list(f), "t": list(tlist), "tm": tm, "te": 0})
        all_ts.extend(tlist)
        if L == 4:
            quads += 1
        if is_armour:
            n_outer += 1
            outer_area += ar
            armour_vol += ar * (sum(tlist) / float(L) / 1000.0)
        else:
            n_default += 1
            default_area += ar
        for k in range(L):
            a, b = f[k], f[(k + 1) % L]
            edges[(a, b) if a < b else (b, a)] += 1
        p0 = ps[0]
        for k in range(1, L - 1):
            geo_vol += vdot(p0, vcross(ps[k], ps[k + 1])) / 6.0
    nonman = sum(1 for c in edges.values() if c > 2)
    open_e = sum(1 for c in edges.values() if c < 2)
    closed = (nonman == 0 and open_e == 0)
    edge_index = {}
    edge_flat = []
    for key in sorted(edges):
        idx = len(edge_index)
        edge_index[key] = idx
        edge_flat.extend([key[0], key[1]])
    flat = []
    for v in verts:
        flat.extend([float(v[0]), float(v[1]), float(v[2])])
    mesh = {
        "majorVersion": 0,
        "minorVersion": 3,
        "vertices": flat,
        "edges": edge_flat,
        "edgeFlags": [0] * len(edge_index),
        "faces": faces_json,
    }
    stats = {
        "verts": len(verts), "faces": len(faces_json), "quads": quads,
        "tri_faces": len(faces_json) - quads, "tris": len(faces_json) + quads,
        "edges": len(edge_index), "walls": len(walls), "caps": cstats["caps"],
        "loops": cstats["loops"], "caps_skipped": cstats.get("caps_skipped", 0),
        "enclosure": cstats["enclosure"],
        "sheet_gap_mm": cstats["sheet_gap_mm"], "sheet_gap_min_mm": cstats["sheet_gap_min_mm"],
        "sheet_gap_max_mm": cstats["sheet_gap_max_mm"],
        "pierced_faces_removed": len(pierced),
        "internal_faces_removed": len(buried_local) if buried_local else 0,
        "inner_faces_removed": len(pierced) + (len(buried_local) if buried_local else 0),
        "pierce_events": pierce_events[:8],
        "complex_fill": bool(exempt),
        "fill_thickness_mm_min": (min(fill_vals) if fill_vals else None),
        "fill_thickness_mm_max": (max(fill_vals) if fill_vals else None),
        "outer_faces": n_outer, "default_faces": n_default,
        "area_m2": round(outer_area + default_area, 4),
        "outer_area_m2": round(outer_area, 4),
        "default_area_m2": round(default_area, 4),
        "armourVolume": round(armour_vol, 6),
        "geometric_volume_m3": round(abs(geo_vol), 6),
        "closed": closed, "nonmanifold_edges": nonman, "open_edges": open_e,
    }
    return mesh, stats


def prune_degenerate_faces(mesh, min_area=1e-9):
    """Remove faces that collapse after final 1 mm grid snapping; rebuild edges."""
    flat = mesh["vertices"]
    verts = [(flat[i], flat[i + 1], flat[i + 2]) for i in range(0, len(flat), 3)]
    faces = mesh["faces"]
    kept = []
    removed = []
    for j, f in enumerate(faces):
        if poly_area(verts, f["v"]) > min_area:
            kept.append(f)
        else:
            removed.append((j, f))
    if not removed:
        return []
    mesh["faces"] = kept
    ek = set()
    for f in kept:
        v = f["v"]
        for k in range(len(v)):
            a, b = v[k], v[(k + 1) % len(v)]
            ek.add((a, b) if a < b else (b, a))
    edge_flat = []
    for a, b in sorted(ek):
        edge_flat.extend([a, b])
    mesh["edges"] = edge_flat
    mesh["edgeFlags"] = [0] * len(ek)
    return removed


def standalone_structure(name, mesh):
    return {
        "v": "0.2", "name": name, "smoothAngle": SMOOTH_ANGLE_DEG, "gridSize": 1, "format": "freeform",
        "mesh": mesh, "rivets": RIVETS,
    }


def toml_value(v):
    if isinstance(v, bool):
        return "true" if v else "false"
    if isinstance(v, str):
        return json.dumps(v, ensure_ascii=False)
    if isinstance(v, (int, float)):
        return repr(v)
    if isinstance(v, list):
        return "[" + ", ".join(toml_value(x) for x in v) + "]"
    return json.dumps(str(v), ensure_ascii=False)


def dump_toml(obj):
    """Minimal TOML writer: top-level scalars, then [table] scalars, then [[array-of-tables]]."""
    lines = []
    scalars = {k: v for k, v in obj.items()
               if not isinstance(v, (dict, list)) or (isinstance(v, list) and v and not isinstance(v[0], dict))}
    for k, v in scalars.items():
        lines.append(f"{k} = {toml_value(v)}")
    for k, v in obj.items():
        if isinstance(v, dict):
            lines.append("")
            lines.append(f"[{k}]")
            for kk, vv in v.items():
                lines.append(f"{kk} = {toml_value(vv)}")
    for k, v in obj.items():
        if isinstance(v, list) and v and isinstance(v[0], dict):
            for item in v:
                lines.append("")
                lines.append(f"[[{k}]]")
                for kk, vv in item.items():
                    if vv is None:
                        continue
                    lines.append(f"{kk} = {toml_value(vv)}")
    return "\n".join(lines) + "\n"


def find_record(code, inv):
    recs = inv["records"]
    for r in recs:
        if r.get("code") == code and r.get("nodes") and r.get("grp") != "tanks.grp" and "geometry_error" not in r:
            return r
    # inventory is keyed per .grp: fall back to the grp whose stem equals the unit code
    for r in recs:
        if r.get("grp") == code + ".grp" and r.get("nodes") and "geometry_error" not in r:
            return r
    return None


_DM_CACHE = None
_INV_CACHE = None


def _load_indices():
    global _DM_CACHE, _INV_CACHE
    if _DM_CACHE is None:
        _DM_CACHE = json.load(open(DM_INDEX, encoding="utf-8"))
    if _INV_CACHE is None:
        _INV_CACHE = json.load(open(INVENTORY, encoding="utf-8"))
    return _DM_CACHE, _INV_CACHE



def add_turret_ring_and_laying_drive(vehicle, ring_pos, mantlet_pos, turret_names,
                                      ring_diameter=1830, motor_torque=700.0, motor_ratio=50.0,
                                      motor_resist=0.75, elev_max=15.0, elev_min=-8.0):
    """Attach minimal functional turret ring + gun laying drive parts.

    - Reparents selected turret armour plate structures under the turret ring
      with compensating local offset so the rest-pose geometry is unchanged.
    - Adds a turret ring + traverse motor, and a blank mantlet carrying a
      laying drive + trunnions (laying drive is hosted by a mantlet part).
    """
    blueprints = vehicle["blueprints"]
    objects = vehicle["objects"]
    name_by_bp = {b["id"]: b["blueprint"].get("name") for b in blueprints if b["type"] == "structure"}
    ring_vuid = 1000
    motor_vuid = 1001
    mantlet_vuid = 1002
    drive_vuid = 1003
    trunnion_vuid = 1004
    bp_ring, bp_turret, bp_motor, bp_basket, bp_drive = 1000, 1001, 1002, 1003, 1004
    c_ring, c_basket, c_decoupler, c_ring_model = 2000, 2001, 2002, 2003
    c_motor, c_motor_model = 2004, 2005
    c_mantlet, c_drive, c_drive_model, c_trunnion, c_trunnion_model = 2006, 2007, 2008, 2009, 2010
    rx, ry, rz = ring_pos
    moved = 0
    first_turret_vuid = None
    meshes_by_name = {m["meshData"]["name"]: m for m in vehicle["meshes"]}
    for o in objects:
        bp_id = o.get("structureBlueprintVuid")
        if bp_id in name_by_bp and name_by_bp[bp_id] in turret_names:
            nm = name_by_bp[bp_id]
            o["pvuid"] = ring_vuid
            # Bake world-space rest geometry into ring-local coordinates so
            # the child object itself sits at the ring origin (Sprocket's
            # plateStructure convention), avoiding double/ignored offsets.
            o["transform"]["pos"] = [0.0, 0.0, 0.0]
            vv = meshes_by_name[nm]["meshData"]["mesh"]["vertices"]
            for i in range(0, len(vv), 3):
                vv[i] = round(vv[i] - rx, 6)
                vv[i + 1] = round(vv[i + 1] - ry, 6)
                vv[i + 2] = round(vv[i + 2] - rz, 6)
            moved += 1
            if first_turret_vuid is None:
                first_turret_vuid = o["vuid"]
    if first_turret_vuid is None:
        return {"installed": False, "reason": "no turret structures matched"}
    blueprints.extend([
        {"id": bp_ring, "type": "turretRing", "blueprint": {"v": "0.0", "name": None, "description": None,
            "ringHeight": 25, "ringDiameter": ring_diameter, "ringThickness": 10, "motorVuid": c_motor}},
        {"id": bp_turret, "type": "turret", "blueprint": {"v": "0.1", "name": None, "description": None,
            "maxRot": 180, "minRot": -180, "radial": True}},
        {"id": bp_motor, "type": "motor", "blueprint": {"v": "0.2", "name": None, "description": None,
            "torque": motor_torque, "ratio": motor_ratio, "type": 2, "resist": motor_resist}},
        {"id": bp_basket, "type": "turretBasket", "blueprint": {"v": "0.0", "name": None, "description": None,
            "segments": [{"diameter": ring_diameter, "depth": 600}]}},
        {"id": bp_drive, "type": "layingDrive", "blueprint": {"v": "1.0", "name": None, "description": None,
            "elevation": {"v": "0.4", "flags": 3, "torqueMultiplier": 1.0, "ratio": 50.0, "max": elev_max, "min": elev_min},
            "azimuth": {"v": "0.4", "flags": 3, "torqueMultiplier": 1.0, "ratio": 50.0, "max": 0.0, "min": 0.0}}},
    ])
    zero_t = lambda pos, mirror=-1: {"mirrorVuid": mirror, "pos": [float(x) for x in pos],
                                      "rot": [0.0, 0.0, 0.0, 0.0], "scale": [1.0, 1.0, 1.0]}
    objects.extend([
        {"guid": "99281776-6b29-4ffb-9d8b-04139ca7b6a2", "vuid": ring_vuid, "pvuid": 0, "flags": 0,
         "turretRing": c_ring, "basket": c_basket, "decoupler": c_decoupler, "ringModel": c_ring_model,
         "transform": zero_t(ring_pos), "ringBlueprintVuid": bp_ring,
         "structureID": first_turret_vuid, "basketBlueprintVuid": bp_basket},
        {"guid": "147d4042-4a13-4477-9adf-12e8291481e0", "vuid": motor_vuid, "pvuid": ring_vuid, "flags": 2,
         "motor": c_motor, "motorModel": c_motor_model,
         "transform": zero_t([0.25, 0.12, -0.35]), "traverseConstraintsVuid": bp_turret,
         "motorBlueprintVuid": bp_motor},
        {"guid": "222f379f-f58c-4e09-9d8b-e81de7acab48", "vuid": mantlet_vuid, "pvuid": ring_vuid, "flags": 2,
         "mantlet": c_mantlet,
         "transform": zero_t([mantlet_pos[0] - rx, mantlet_pos[1] - ry, mantlet_pos[2] - rz]),
         "mantletBlueprint": {"drive_vuid": c_drive, "trunnions_vuid": c_trunnion, "shield_vuid": -1}},
        {"guid": "0c396ede-f39b-46ac-9d7e-e37c22b2c89e", "vuid": drive_vuid, "pvuid": mantlet_vuid, "flags": 3,
         "layingDrive": c_drive, "model": c_drive_model,
         "transform": zero_t([-0.32, -0.18, -0.55]), "layingDriveBlueprintVuid": bp_drive},
        {"guid": "e11ce433-c0b3-4e52-899f-898bfe6d3fd3", "vuid": trunnion_vuid, "pvuid": mantlet_vuid, "flags": 2,
         "trunnions": c_trunnion, "model": c_trunnion_model,
         "transform": zero_t([0.0, 0.0, 0.0])},
    ])
    return {"installed": True, "ring_vuid": ring_vuid, "ring_pos": list(ring_pos),
            "mantlet_pos": list(mantlet_pos), "reparented_turret_structures": moved,
            "turret_ring_diameter_mm": ring_diameter, "ring_height_mm": 25, "ring_thickness_mm": 10,
            "laying_drive": {"elevation_max_deg": elev_max, "elevation_min_deg": elev_min, "ratio": 50.0},
            "motor": {"torque": motor_torque, "ratio": motor_ratio, "resist": motor_resist}}


TURRET_ROTATING_NAMES = (
    "turret_side_dm", "turret_top_dm", "turret_bottom_dm",
    "turret_commander_dm", "ex_decor_06_dm",
    "gun_mask_dm", "gun_mask_01_dm", "gun_barrel_armor_dm",
)

VEHICLE_TURRET_CONFIGS = {
    "germ_pzkpfw_vi_ausf_h1_tiger": {
        "ring_pos": (0.0, 1.33, -0.061), "mantlet_pos": (0.0, 1.75, 1.22),
        "ring_diameter": 1830, "rotating": TURRET_ROTATING_NAMES,
        "motor_torque": 700.0, "motor_ratio": 50.0, "motor_resist": 0.75,
        "elev_max": 15.0, "elev_min": -8.0,
    },
    "cn_ztz_96": {
        "ring_pos": None, "mantlet_pos": (0.0, 1.30, 1.10),
        "ring_diameter": 2200,
        "rotating": (
            "turret_bottom_dm", "turret_top_dm", "turret_02_side_dm",
            "turret_01_side_dm", "turret_03_bottom_dm", "turret_03_front_dm",
            "turret_01_bottom_dm", "turret_01_top_dm", "turret_commander_dm",
            "gun_trunnion_dm", "gun_mask_dm", "turret_back_dm", "turret_01_back_dm",
            "turret_01_front_dm", "turret_06_front_dm", "composite_armor_turret_01_dm",
            "composite_armor_turret_02_dm", "composite_armor_turret_03_dm",
            "composite_armor_turret_04_dm",
        ),
        "motor_torque": 600.0, "motor_ratio": 45.0, "motor_resist": 0.75,
        "elev_max": 14.0, "elev_min": -6.0,
    },
}


def resolve_turret_config(code, vehicle):
    """Return turret ring/laying drive placement for this vehicle."""
    meshes = {m["meshData"]["name"]: m["meshData"]["mesh"]["vertices"] for m in vehicle["meshes"]}
    cfg = dict(VEHICLE_TURRET_CONFIGS.get(code, {}))
    if "rotating" not in cfg:
        # Generic fallback: nodes named turret_*/gun_mask whose bbox rises above
        # the hull roof; avoid hull-rear parts by requiring z > -2.0 m.
        roof = 0.0
        for nm, vv in meshes.items():
            if "superstructure_top" in nm or "body_top" in nm:
                roof = max(roof, max(vv[1::3]))
        rot = []
        for nm, vv in meshes.items():
            ys = vv[1::3]; zs = vv[2::3]
            if (nm.startswith("turret") or nm.startswith("gun_") or "commander" in nm) and max(ys) > roof + 0.08 and max(zs) > -2.0:
                rot.append(nm)
        cfg["rotating"] = tuple(rot)
        cfg.setdefault("ring_diameter", 2100)
        cfg.setdefault("mantlet_pos", None)
        cfg.setdefault("motor_torque", 650.0); cfg.setdefault("motor_ratio", 45.0); cfg.setdefault("motor_resist", 0.75)
        cfg.setdefault("elev_max", 15.0); cfg.setdefault("elev_min", -8.0)
    if cfg.get("ring_pos") is None:
        base = meshes.get("turret_bottom_dm")
        if base is not None:
            xs = base[0::3]; ys = base[1::3]; zs = base[2::3]
            cfg["ring_pos"] = ((min(xs) + max(xs)) * 0.5, min(ys), (min(zs) + max(zs)) * 0.5)
        else:
            cfg["ring_pos"] = (0.0, 1.15, 0.0)
    if cfg.get("mantlet_pos") is None:
        cfg["mantlet_pos"] = (0.0, cfg["ring_pos"][1] + 0.3, cfg["ring_pos"][2] + 1.1)
    return cfg


def convert(code, out_dir, standalone=False, skip_nonarmor=False, dry=False):
    dm, inv = _load_indices()
    unit = dm["units"].get(code)
    if unit is None:
        raise SystemExit(f"unit not in dm index: {code}")
    rec = find_record(code, inv)
    if rec is None:
        raise SystemExit(f"no vehicle hit model record for {code}")
    parts = unit["parts"]
    grp = os.path.join(W.TANK_GRP_DIR, rec["grp"])
    nodes, _diag = W.parse_collision_resource(grp, rec["resource"])

    name = rec.get("vehicle") or code
    model = (unit.get("meta") or {}).get("model") or code
    mass = int(round(float((unit.get("meta") or {}).get("mass") or 1000.0)))

    worked = []
    skipped = []
    for node in nodes:
        nm = node["name"]
        p = parts.get(nm)
        if p is None:
            skipped.append({"name": nm, "tris": len(node["faces"]),
                            "reason": "no matching WT DamagePart -> no thickness/material"})
            continue
        cls = p.get("armorClass")
        th = p.get("armorThickness")
        grp_name = p.get("group")
        if not keep_dm_group(grp_name, nm):
            skipped.append({"name": nm, "dm_path": p.get("path"), "dm_group": grp_name,
                            "wt_class": cls, "wt_thickness": th, "tris": len(node["faces"]),
                            "reason": f"WT module hitbox (group={grp_name}) not converted"})
            continue
        is_addon_armor = grp_name not in KEEP_GROUPS
        tech, tier, note = ARMOR_TECH_MAP.get(cls, (None, U, "armorClass missing from mapping table"))
        if tech is None and th is None:
            # WT class carries no thickness at all (soft part: crew, optics, grilles).
            tech, tier, note = "sheetMetal", N, "WT class without thickness (soft part) -> placeholder 1 mm"
        if tech is None and is_addon_armor:
            # Add-on armour geometry is mandatory; fold unmapped material to sheetMetal.
            tech, tier, note = "sheetMetal", A, f"{cls}: add-on armour has no direct Sprocket tech -> sheetMetal"
        if tech is None:
            skipped.append({"name": nm, "dm_path": p.get("path"), "dm_group": grp_name,
                            "wt_class": cls, "wt_thickness": th, "tris": len(node["faces"]), "reason": note})
            continue
        if tier == N and skip_nonarmor:
            skipped.append({"name": nm, "dm_path": p.get("path"), "dm_group": grp_name,
                            "wt_class": cls, "wt_thickness": th, "tris": len(node["faces"]),
                            "reason": "nonarmor (skipped by flag)"})
            continue
        no_thick = th is None
        if no_thick:
            t_mm = DEFAULT_THICKNESS_MM
        else:
            t_mm = int(math.floor(float(th) + 0.5))
            if t_mm < 1:
                t_mm = 1
        quant_err = None if no_thick else round(t_mm - float(th), 4)
        verts_raw = [transform(v) for v in node["verts"]]
        # Preserve every original WT vertex (no welding / compaction).
        verts = [(v[0], v[1], v[2]) for v in verts_raw]
        # WT collision faces are wound inward; flip to outward CCW for Sprocket.
        tris_flipped = []
        for (a, b, c) in node["faces"]:
            tris_flipped.append((a, c, b))
        worked.append({
            "node": node, "name": nm, "part": p, "wt_class": cls,
            "wt_thickness_mm": (None if no_thick else float(th)),
            "sprocket_thickness_mm": t_mm, "quantization_error_mm": quant_err,
            "tech": tech, "fidelity": tier, "note": note,
            "variable_thickness": bool(p.get("variableThickness")),
            "effective_thickness_max": p.get("armorEffectiveThicknessMax"),
            "no_thickness_in_wt": no_thick,
            "verts": verts, "tris": tris_flipped,
        })

    if not worked:
        raise SystemExit(f"{code}: no exterior armour nodes mapped, nothing written")

    # Global list of outward triangles for visibility testing.
    gtris = []
    tri_refs = [[] for _ in worked]  # per worked node: list of global tri index (same order as tris)
    for wi, w in enumerate(worked):
        v = w["verts"]
        for a, b, c in w["tris"]:
            gi = len(gtris)
            gtris.append((v[a], v[b], v[c], wi, w["sprocket_thickness_mm"]))
            tri_refs[wi].append(gi)
    outer_flags = classify_outer(gtris)
    # Fully occluded nodes (turret bottom/top/back/side plates) have no visible
    # face in the global visibility pass; assign their own outward-facing side
    # using the vehicle bbox centre so they still receive armour thickness.
    gminx = gminy = gminz = 1e9
    gmaxx = gmaxy = gmaxz = -1e9
    for a, b, c, _wi, _t in gtris:
        for p in (a, b, c):
            gminx = min(gminx, p[0]); gmaxx = max(gmaxx, p[0])
            gminy = min(gminy, p[1]); gmaxy = max(gmaxy, p[1])
            gminz = min(gminz, p[2]); gmaxz = max(gmaxz, p[2])
    gcenter = ((gminx + gmaxx) * 0.5, (gminy + gmaxy) * 0.5, (gminz + gmaxz) * 0.5)
    hidden_processed = []
    for wi, w in enumerate(worked):
        idxs = tri_refs[wi]
        if any(outer_flags[gi] for gi in idxs):
            continue
        best = None
        scored = []
        gi_score = {}
        for gi in idxs:
            a, b, c = gtris[gi][0], gtris[gi][1], gtris[gi][2]
            nv = vnorm(vcross(vsub(b, a), vsub(c, a)))
            ctr = ((a[0] + b[0] + c[0]) / 3.0, (a[1] + b[1] + c[1]) / 3.0, (a[2] + b[2] + c[2]) / 3.0)
            vec = vsub(ctr, gcenter)
            lv = vlen(vec)
            sc = vdot(nv, vec) / lv if lv > 1e-9 else 0.0
            scored.append((sc, gi))
            gi_score[gi] = sc
            if best is None or sc > best[0]:
                best = (sc, gi)
        # connected face components of this node (sheets)
        comp = {}
        for gi in idxs:
            comp[gi] = gi
        def cfind(x):
            while comp[x] != x:
                comp[x] = comp[comp[x]]
                x = comp[x]
            return x
        def cuni(a, b):
            ra, rb = cfind(a), cfind(b)
            if ra != rb:
                comp[rb] = ra
        vmap = {}
        for gi in idxs:
            for vi in w["tris"][idxs.index(gi)]:
                pass
        # use global tri vertex ids via gtris coordinates match: build from worked tris
        for li, tri in enumerate(w["tris"]):
            gi = idxs[li]
            for vi in tri:
                if vi in vmap:
                    cuni(gi, vmap[vi])
                else:
                    vmap[vi] = gi
        groups = {}
        for gi in idxs:
            groups.setdefault(cfind(gi), []).append(gi)
        # if node has multiple disconnected sheets (open paired shells), pick
        # the whole outward-facing sheet component(s), not stray single faces
        if len(groups) > 1:
            chosen = []
            for root, glist in groups.items():
                avg = sum(gi_score[g] for g in glist) / len(glist)
                if avg > 0.0:
                    chosen.append((avg, glist))
            if not chosen:
                root = max(groups, key=lambda r: sum(gi_score[g] for g in groups[r]) / len(groups[r]))
                chosen = [(0.0, groups[root])]
            for _avg, glist in chosen:
                for gi in glist:
                    outer_flags[gi] = True
        else:
            for sc, gi in scored:
                if sc > 0.35:
                    outer_flags[gi] = True
            if not any(outer_flags[gi] for gi in idxs) and best is not None:
                outer_flags[best[1]] = True
        hidden_processed.append(w["name"])
    # Complex gun-mantlet structures: global visibility misses many exposed
    # pocket faces; use per-node outward orientation (relative to node bbox
    # centre) to select the outer side for one-sided fill.
    for wi, w in enumerate(worked):
        if not is_complex_fill_node(w["name"]):
            continue
        vv = w["verts"]
        xs = [p[0] for p in vv]; ys = [p[1] for p in vv]; zs = [p[2] for p in vv]
        nc = ((min(xs) + max(xs)) * 0.5, (min(ys) + max(ys)) * 0.5, (min(zs) + max(zs)) * 0.5)
        for gi in tri_refs[wi]:
            a, b, c = gtris[gi][0], gtris[gi][1], gtris[gi][2]
            nv = vnorm(vcross(vsub(b, a), vsub(c, a)))
            ctr = ((a[0] + b[0] + c[0]) / 3.0, (a[1] + b[1] + c[1]) / 3.0, (a[2] + b[2] + c[2]) / 3.0)
            vec = vsub(ctr, nc)
            lv = vlen(vec)
            sc = vdot(nv, vec) / lv if lv > 1e-9 else 0.0
            outer_flags[gi] = sc > 0.0
        if not any(outer_flags[gi] for gi in tri_refs[wi]):
            # safety fallback: pick max outward face
            best = max(tri_refs[wi], key=lambda gi: 0.0)
            outer_flags[best] = True

    blueprints = []
    objects = []
    # Global connected-face merge + internal-face deletion across all kept nodes.
    buried_by_node, global_cleanup = remove_buried_internal_faces(worked, tri_refs, gtris, outer_flags)
    buried_global = set()
    for wi in range(len(worked)):
        for li in buried_by_node[wi]:
            buried_global.add(tri_refs[wi][li])

    meshes = []
    manifest_nodes = []
    omitted = []
    standalone_meshes = []
    total_area = 0.0
    total_outer_area = 0.0
    total_vol = 0.0
    total_geo_vol = 0.0
    total_quads = 0
    total_faces = 0
    total_tris_eq = 0
    total_walls = 0
    total_caps = 0
    total_pierced = 0
    total_internal = 0
    enclosure_nodes = 0
    walled_nodes = 0
    all_closed = True
    chassis_ground_ref = None
    chassis_ground_fallback = None
    chassis_ground_node = None
    chassis_ground_fallback_node = None
    struct_idx = 0

    for wi, w in enumerate(worked):
        nm = w["name"]
        local_outer = [outer_flags[gi] for gi in tri_refs[wi]]
        mesh, st = build_closed_mesh(w["verts"], w["tris"], local_outer, w["sprocket_thickness_mm"], nm,
                                      buried_local=buried_by_node[wi])
        if st["faces"] == 0:
            omitted.append({"name": nm, "reason": "all faces were internal (buried inside other closed armour)"})
            continue
        if nm == "body_bottom_dm" and chassis_ground_ref is None:
            ys = [w["verts"][vi][1] for fi, tri in enumerate(w["tris"]) if local_outer[fi] for vi in tri]
            if ys:
                chassis_ground_ref = min(ys)
                chassis_ground_node = nm
        elif chassis_ground_fallback is None and nm.endswith("_bottom_dm") and w["part"].get("group") == "hull":
            ys = [w["verts"][vi][1] for fi, tri in enumerate(w["tris"]) if local_outer[fi] for vi in tri]
            if ys:
                chassis_ground_fallback = min(ys)
                chassis_ground_fallback_node = nm
        k = struct_idx
        blueprints.append({
            "id": k + 1, "type": "structure",
            "blueprint": {
                "v": "0.2", "name": nm, "description": w["part"].get("path"),
                "armourVolume": st["armourVolume"], "bodyMeshVuid": k,
                "partRepositioning": False, "collisionEnabled": True, "armourTechID": w["tech"],
            },
        })
        mesh_data = {"v": "0.2", "name": nm, "smoothAngle": SMOOTH_ANGLE_DEG, "gridSize": 1, "format": "freeform",
                     "mesh": mesh, "rivets": RIVETS}
        meshes.append({"vuid": k, "type": "plateStructureMesh", "meshData": mesh_data})
        objects.append({
            "guid": HULL_PART_GUID if k == 0 else ADDON_PART_GUID,
            "vuid": 2 * k, "pvuid": -1 if k == 0 else 0, "flags": 2,
            "plateStructure": 2 * k + 1,
            "transform": {"mirrorVuid": -1, "pos": [0.0, 0.0, 0.0], "rot": [0.0, 0.0, 0.0, 0.0], "scale": [1.0, 1.0, 1.0]},
            "structureBlueprintVuid": k + 1,
        })
        if standalone:
            standalone_meshes.append((nm, mesh))

        total_area += st["area_m2"]
        total_outer_area += st["outer_area_m2"]
        total_vol += st["armourVolume"]
        total_geo_vol += st["geometric_volume_m3"]
        total_quads += st["quads"]
        total_faces += st["faces"]
        total_tris_eq += st["tris"]
        total_walls += st["walls"]
        total_caps += st["caps"]
        total_pierced += st["pierced_faces_removed"]
        total_internal += st["internal_faces_removed"]
        if st["enclosure"]:
            enclosure_nodes += 1
        else:
            walled_nodes += 1
        all_closed = all_closed and st["closed"]

        manifest_nodes.append({
            "index": k, "name": nm, "dm_path": w["part"].get("path"), "dm_group": w["part"].get("group"),
            "wt_class": w["wt_class"], "wt_thickness_mm": w["wt_thickness_mm"],
            "sprocket_thickness_mm": w["sprocket_thickness_mm"], "quantization_error_mm": w["quantization_error_mm"],
            "tech": w["tech"], "fidelity": w["fidelity"], "note": w["note"],
            "variable_thickness": w["variable_thickness"],
            "effective_thickness_max": w["effective_thickness_max"],
            "no_thickness_in_wt": w["no_thickness_in_wt"],
            "verts": st["verts"], "faces": st["faces"], "quads": st["quads"],
            "tri_faces": st["tri_faces"], "tris": st["tris"], "edges": st["edges"],
            "outer_faces": st["outer_faces"], "default_faces": st["default_faces"],
            "wall_faces": st["walls"], "cap_faces": st["caps"], "open_loops_capped": st["loops"],
            "open_loops_skipped": st["caps_skipped"],
            "pierced_faces_removed": st["pierced_faces_removed"],
            "internal_faces_removed": st["internal_faces_removed"],
            "inner_faces_removed": st["inner_faces_removed"], "complex_fill": st["complex_fill"],
            "fill_thickness_mm_min": st["fill_thickness_mm_min"], "fill_thickness_mm_max": st["fill_thickness_mm_max"],
            "enclosure": st["enclosure"], "sheet_gap_mm": st["sheet_gap_mm"],
            "sheet_gap_min_mm": st["sheet_gap_min_mm"], "sheet_gap_max_mm": st["sheet_gap_max_mm"],
            "outer_area_m2": st["outer_area_m2"], "area_m2": st["area_m2"],
            "armour_volume_m3": st["armourVolume"], "geometric_volume_m3": st["geometric_volume_m3"],
            "closed": st["closed"], "open_edges": st["open_edges"], "nonmanifold_edges": st["nonmanifold_edges"],
        })
        struct_idx += 1

    if struct_idx == 0:
        raise SystemExit(f"{code}: no armour nodes mapped, nothing written")

    if chassis_ground_ref is None:
        if chassis_ground_fallback is None:
            raise SystemExit(f"{code}: chassis bottom armour node not found for grounded y=0")
        chassis_ground_ref = chassis_ground_fallback
        chassis_ground_node = chassis_ground_fallback_node
    ground_shift = -chassis_ground_ref
    snap_scale = 1000.0  # 1 mm grid

    def snap_coord(x):
        v = round(x * snap_scale) / snap_scale
        return 0.0 if v == 0.0 else v

    minx = miny = minz = 1e9
    maxx = maxy = maxz = -1e9
    for m in meshes:
        vv = m["meshData"]["mesh"]["vertices"]
        for i in range(0, len(vv), 3):
            x = snap_coord(vv[i])
            y = snap_coord(vv[i + 1] + ground_shift)
            z = snap_coord(vv[i + 2])
            vv[i] = x; vv[i + 1] = y; vv[i + 2] = z
            minx = min(minx, x); maxx = max(maxx, x)
            miny = min(miny, y); maxy = max(maxy, y)
            minz = min(minz, z); maxz = max(maxz, z)
    for (nm, sm) in standalone_meshes:
        vv = sm["vertices"]
        for i in range(0, len(vv), 3):
            vv[i] = snap_coord(vv[i])
            vv[i + 1] = snap_coord(vv[i + 1] + ground_shift)
            vv[i + 2] = snap_coord(vv[i + 2])
    # Final 1 mm snap can collapse micro-sliver wall quads; prune them and
    # keep manifest counts in sync with the actual blueprint meshes.
    for mi, mm in enumerate(meshes):
        mesh = mm["meshData"]["mesh"]
        orig_n = len(mesh["faces"])
        node = manifest_nodes[mi] if mi < len(manifest_nodes) else None
        caps_start = orig_n - node["cap_faces"] if node else orig_n
        removed = prune_degenerate_faces(mesh)
        if not removed or node is None:
            continue
        for j, f in removed:
            total_faces -= 1
            node["faces"] -= 1
            if len(f["v"]) == 4:
                total_quads -= 1
                node["quads"] -= 1
                total_tris_eq -= 2
            else:
                total_tris_eq -= 1
            node["tri_faces"] = node["faces"] - node["quads"]
            node["tris"] = node["faces"] + node["quads"]
            if j >= caps_start and node["cap_faces"] > 0:
                node["cap_faces"] -= 1
                total_caps -= 1
            elif node["wall_faces"] > 0:
                node["wall_faces"] -= 1
                total_walls -= 1
    if standalone and not dry:
        sd = os.path.join(out_dir, "Plate Structures", name)
        os.makedirs(sd, exist_ok=True)
        for nm, sm in standalone_meshes:
            safe = nm.replace("/", "_")
            with open(os.path.join(sd, safe + ".blueprint"), "w", encoding="utf-8") as f:
                json.dump(standalone_structure(nm, sm), f, separators=(",", ":"))

    length_mm = int(round((maxz - minz) * 1000))
    width_mm = int(round((maxx - minx) * 1000))
    blueprints.insert(0, {
        "id": 0, "type": "chassis",
        "blueprint": {"v": "0.0", "name": None, "description": None,
                      "length": length_mm, "width": width_mm, "groundClearance": 0},
    })
    vehicle = {
        "v": "2.0",
        "header": {
            "v": "0.2", "name": f"WT {model}", "gameVersion": GAME_VERSION, "mass": mass,
            "creationDate": "1942.01.01", "class": "",
            "desc": f"War Thunder hit model import: {code} ({struct_idx} armor plate structures)",
            "cost": max(1, int(round(mass * 0.83))),
        },
        "blueprints": blueprints,
        "objects": objects,
        "meshes": meshes,
    }
    # Minimal functional turret ring + laying drive (per-vehicle placement).
    tcfg = resolve_turret_config(code, vehicle)
    turret_mech = add_turret_ring_and_laying_drive(
        vehicle, ring_pos=tcfg["ring_pos"], mantlet_pos=tcfg["mantlet_pos"],
        turret_names=tcfg["rotating"], ring_diameter=tcfg["ring_diameter"],
        motor_torque=tcfg["motor_torque"], motor_ratio=tcfg["motor_ratio"],
        motor_resist=tcfg["motor_resist"], elev_max=tcfg["elev_max"], elev_min=tcfg["elev_min"])
    turret_mech["config_source"] = "explicit" if code in VEHICLE_TURRET_CONFIGS else "generic"
    vdir = os.path.join(out_dir, "Vehicles")
    os.makedirs(vdir, exist_ok=True)
    vpath = os.path.join(vdir, f"WT_{code}.blueprint")
    if not dry:
        with open(vpath, "w", encoding="utf-8") as f:
            json.dump(vehicle, f, separators=(",", ":"))

    tier_hist = collections.Counter(n["fidelity"] for n in manifest_nodes)
    tech_hist = collections.Counter(n["tech"] for n in manifest_nodes)
    skip_hist = collections.Counter(s.get("dm_group") or s.get("reason", "").split(" ")[0] for s in skipped)
    total_verts = sum(n["verts"] for n in manifest_nodes)
    manifest = {
        "source": {"game": "War Thunder (real install)", "code": code, "model": model,
                   "grp": rec["grp"], "resource": rec["resource"], "mass_kg": mass},
        "output": {"vehicle_blueprint": vpath, "structures": struct_idx, "verts": total_verts,
                   "faces": total_faces, "quads": total_quads, "tri_faces": total_faces - total_quads,
                   "tris": total_tris_eq, "wall_faces": total_walls, "cap_faces": total_caps,
                   "pierced_faces_removed": total_pierced,
                   "internal_faces_removed": total_internal,
                   "global_cleanup": global_cleanup,
                   "enclosure_nodes": enclosure_nodes, "walled_nodes": walled_nodes,
                   "all_original_points_kept": True, "grid_snap_m": 0.001,
                   "area_m2": round(total_area, 3),
                   "outer_area_m2": round(total_outer_area, 3),
                   "armour_volume_m3": round(total_vol, 4),
                   "geometric_volume_m3": round(total_geo_vol, 4),
                   "all_closed_manifold": all_closed,
                   "chassis_ground_node": chassis_ground_node,
                   "hidden_nodes_processed": hidden_processed,
                   "ground_shift_m": round(ground_shift, 6),
                   "bbox_m": {"x": [round(minx, 4), round(maxx, 4)], "y": [round(miny, 4), round(maxy, 4)],
                              "z": [round(minz, 4), round(maxz, 4)]}},
        "geometry": {"transform": "(xs, ys, zs) = (-z_wt, y_wt, x_wt), det=+1",
                     "winding": "flipped to outward CCW (positive signed volume)",
                     "ground": f"chassis bottom armour node {chassis_ground_node} shifted so its lowest outer face is y = 0; bbox min y not forced (not used)",
                     "grid_snap": "all vertices snapped to 0.001 m (1 mm) grid",
                     "smoothAngle": SMOOTH_ANGLE_DEG,
                     "corner_mode": "pointnormal (tm corner byte 8 = FaceCornerThickenMode.AlongVertexNormal)",
                     "solid": "all vertices welded at 1 mm for global face connectivity; keep globally visible faces plus each component's outward-facing exterior skin (including faces hidden behind add-on armour); delete only inward-facing back-sheet/inner-cavity faces; remaining original faces keep WT plate thickness; open shells completed by validated small wall quads/caps at 1 mm; degenerate snapped faces pruned",
                     "precision": "all original WT vertices kept, no welding/removal/new points; coordinates snapped to 1 mm grid",
                     "quad_merge": "disabled (no quadrangulation)"},
        "armour_policy": {"kept_dm_groups": sorted(KEEP_GROUPS | ADDON_ARMOR_GROUPS),
                          "addon_armor_policy": "composite/NERA/ERA/grille/screen/submodule add-on armour is always kept; unmapped add-on material falls back to sheetMetal",
                          "outermost_face_rule": "ray along outward normal escapes on >=2 of 4 samples; coplanar duplicates keep one layer",
                          "outer_thickness": "WT armorThickness (mm, half-up)", "default_thickness_mm": DEFAULT_THICKNESS_MM,
                          "solid_filled": "front/back sheets paired by geometric gap; closed enclosure kept whole; walls/caps = 1 mm",
                          "all_points_kept": True,
                          "module_hitboxes_converted": False},
        "thicken": {"tm": "triangles 0x080808 (526344), quads 0x08080808 (134744072): per-corner AlongVertexNormal (8) byte",
                    "te": 0, "edgeFlags": "all 0", "gridSize": 1, "format": "freeform"},
        "fidelity_hist": dict(tier_hist),
        "tech_hist": dict(tech_hist),
        "quantized_nodes": sum(1 for n in manifest_nodes if n["quantization_error_mm"] not in (None, 0.0)),
        "max_abs_quant_mm": max([abs(n["quantization_error_mm"]) for n in manifest_nodes
                                 if n["quantization_error_mm"] is not None] or [0.0]),
        "variable_thickness_nodes": sum(1 for n in manifest_nodes if n["variable_thickness"]),
        "effective_max_nodes": sum(1 for n in manifest_nodes if n["effective_thickness_max"] is not None),
        "no_thickness_nodes": sum(1 for n in manifest_nodes if n["no_thickness_in_wt"]),
        "outer_faces": sum(n["outer_faces"] for n in manifest_nodes),
        "default_faces": sum(n["default_faces"] for n in manifest_nodes),
        "omitted_hidden_nodes": len(omitted),
        "skipped_nodes": len(skipped) + len(omitted),
        "skipped_modules": sum(1 for s in skipped if str(s.get("reason", "")).startswith("WT module hitbox")),
        "turret_mechanics": turret_mech,
    }
    mpath = os.path.join(out_dir, f"WT_{code}.manifest.toml")
    if not dry:
        with open(mpath, "w", encoding="utf-8") as f:
            f.write(dump_toml({**manifest, "nodes": manifest_nodes, "omitted": omitted, "skipped": skipped}))
    return manifest, vpath, mpath


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("codes", nargs="*")
    ap.add_argument("--out", default=OUT_DEFAULT)
    ap.add_argument("--standalone", action="store_true", help="also write standalone Plate Structure .blueprint per node")
    ap.add_argument("--skip-nonarmor", action="store_true")
    ap.add_argument("--list-codes", action="store_true")
    ap.add_argument("--dry-run", action="store_true")
    ap.add_argument("--all", action="store_true", help="convert every unit present in the DM index")
    a = ap.parse_args()
    if a.list_codes:
        dm = json.load(open(DM_INDEX, encoding="utf-8"))
        for k in sorted(dm["units"]):
            print(k)
        return
    codes = a.codes
    if a.all:
        dm = json.load(open(DM_INDEX, encoding="utf-8"))
        codes = sorted(dm["units"])
    if not codes:
        codes = ["germ_pzkpfw_vi_ausf_h1_tiger"]
    os.makedirs(a.out, exist_ok=True)
    for code in codes:
        try:
            man, vpath, mpath = convert(code, a.out, standalone=a.standalone, skip_nonarmor=a.skip_nonarmor, dry=a.dry_run)
        except SystemExit as ex:
            print(json.dumps({"code": code, "error": str(ex)}))
            continue
        print(json.dumps({"code": code, "structures": man["output"]["structures"],
                          "verts": man["output"]["verts"], "faces": man["output"]["faces"],
                          "quads": man["output"]["quads"], "tris": man["output"]["tris"],
                          "wall_faces": man["output"]["wall_faces"],
                          "all_closed": man["output"]["all_closed_manifold"],
                          "bbox_y": man["output"]["bbox_m"]["y"],
                          "geometric_volume_m3": man["output"]["geometric_volume_m3"],
                          "outer_faces": man["outer_faces"], "default_faces": man["default_faces"],
                          "fidelity": man["fidelity_hist"], "tech": man["tech_hist"],
                          "quantized": man["quantized_nodes"], "max_quant_mm": man["max_abs_quant_mm"],
                          "omitted_hidden": man["omitted_hidden_nodes"],
                          "skipped": man["skipped_nodes"], "skipped_modules": man["skipped_modules"],
                          "blueprint": vpath}))


if __name__ == "__main__":
    main()