# -*- coding: utf-8 -*-
"""War Thunder ground-vehicle hit model (damage model) extraction core.

Environment variables:
  WT_ROOT   War Thunder root that contains tank `.grp` files (under
            `client/content/base/res/tanks` or `content/base/res/tanks`) and,
            for BLK decoding, the offline `work/` and `tools/` layout.
  DAE_SRC   directory containing Dagor-Asset-Explorer's `extract_collision_v3.py`
            (required for collision parsing).
  DAE_SITE  optional directory providing `zstandard` and other Dagor-Asset-Explorer
            dependencies.

Sources (all read-only):
  * `<tank>.grp` in client/content/base/res/tanks -> resource `*_collision`
    (Dagor V3 collision resource, classId 0xACE50000): the per-DM-part closed
    triangle shell that the game ray-casts shells against.
  * `work/patches/aces.vromfs.bin/gamedata/units/tankmodels/<code>.blk`
    -> `DamageParts`: DM part hierarchy with inherited armorThickness /
    armorClass / variableThickness / armorEffectiveThicknessMax ...

Geometry decoding reuses Dagor-Asset-Explorer's V3 collision parser
(`extract_collision_v3.py`).  The parser applies the per-node AUTHORED_TM and
then flips Y for OBJ/Blender export; here Y is flipped back so every node is
in the native War Thunder tank frame: +X forward, +Y up, +Z left, metres.
"""
import contextlib
import io
import json
import os
import struct
import sys
import zstandard

ROOT = os.environ.get("WT_ROOT", "")
_TANK_CANDIDATES = (
    os.path.join(ROOT, "client", "content", "base", "res", "tanks"),
    os.path.join(ROOT, "content", "base", "res", "tanks"),
) if ROOT else ()
TANK_GRP_DIR = next((p for p in _TANK_CANDIDATES if os.path.isdir(p)), _TANK_CANDIDATES[0] if ROOT else "")
UNIT_BLK_DIR = (os.path.join(ROOT, "work", "patches", "aces.vromfs.bin", "gamedata", "units", "tankmodels")
                if ROOT else "")
DAE_SRC = os.environ.get("DAE_SRC", "")
DAE_SITE = os.environ.get("DAE_SITE", "")
COLLISION_CLASS_ID = 0xACE50000

# --- import Dagor-Asset-Explorer parser lazily (it imports zstandard) -------
_dae = None
_dae_archive = None
_blk_ready = False


def _dae_mod():
    global _dae
    if _dae is None:
        if not DAE_SRC:
            raise RuntimeError("DAE_SRC is not set; point it at the directory containing extract_collision_v3.py")
        if DAE_SRC not in sys.path:
            sys.path.insert(0, DAE_SRC)
        import extract_collision_v3 as m
        _dae = m
    return _dae


def _ensure_blk_imports():
    """Import the offline work's typed-BLK reader without its bundled zstandard."""
    global _blk_ready, _dae_archive
    if not ROOT:
        raise RuntimeError("WT_ROOT is not set; point it at the extracted offline War Thunder root")
    if DAE_SITE and DAE_SITE not in sys.path:
        sys.path.insert(0, DAE_SITE)
    import zstandard as _zstd  # noqa: F401  (resolve from DAE venv first)
    if _blk_ready:
        return
    for sub in (("work", "vromfs-tool", "src"), ("work", "blk-tool", "src"), ("tools",)):
        p = os.path.join(ROOT, *sub)
        if p not in sys.path:
            sys.path.insert(0, p)
    import extract_resources  # noqa: F401  (adds work/python-libs at sys.path[0])
    # work/python-libs carries a broken zstandard build; keep DAE's working one.
    if DAE_SITE in sys.path:
        sys.path.remove(DAE_SITE)
    if DAE_SITE:
        sys.path.insert(0, DAE_SITE)
    _blk_ready = True


def _archive():
    global _dae_archive
    if _dae_archive is None:
        _ensure_blk_imports()
        from vromfs.bin import BinFile
        from vromfs.vromfs import VromfsFile
        from pathlib import Path
        _dae_archive = VromfsFile(BinFile(Path(os.path.join(ROOT, "work", "backups", "aces-original.vromfs.bin"))))
    return _dae_archive


def decode_blk(raw):
    """Decode one typed BLK (FAT/SLIM, zstd or not) with a cached archive."""
    _ensure_blk_imports()
    from blk.binary import BlkType, compose_partial_fat, compose_partial_fat_zst, compose_partial_slim, compose_partial_slim_zst
    arch = _archive()
    kind = BlkType.from_byte(raw[:1])
    if kind in (BlkType.SLIM_ZST, BlkType.SLIM_ZST_DICT):
        # Decompress the whole zstd frame up-front with the archive dictionary.
        # stream_reader() loops forever on frames whose dictionary id mismatches
        # (a few unit blks are broken that way); the one-shot API fails fast.
        data = arch.dctx.decompress(raw[1:], max_output_size=256 * 1024 * 1024)
        return compose_partial_slim(arch.nm, io.BytesIO(data))
    stream = io.BytesIO(raw[1:])
    if kind == BlkType.FAT:
        return compose_partial_fat(stream)
    if kind == BlkType.FAT_ZST:
        return compose_partial_fat_zst(stream, arch.dctx)
    if kind == BlkType.SLIM:
        return compose_partial_slim(arch.nm, stream)
    raise ValueError("unsupported blk type %r" % (kind,))


# --- DamageParts flattening --------------------------------------------------
def _first(v):
    while isinstance(v, list):
        v = v[0] if len(v) == 1 else v
    return v


def _scalar(v):
    v = _first(v)
    if isinstance(v, bool):
        return bool(v)
    if isinstance(v, (int, float, str)):
        try:
            return float(v) if not isinstance(v, bool) else bool(v)
        except Exception:
            return str(v)
    return str(v)


DM_SCALAR_KEYS = (
    "armorThickness", "armorClass", "armorThrough", "variableThickness",
    "armorEffectiveThicknessMax", "armorEffectiveThicknessMin",
    "genericEffectiveThicknessMax", "ignoreSolidDimension", "allowRicochet",
    "hp", "genericDamageMult", "cumulativeDamageMult", "pressureDamageMult",
    "fireProtectionHp", "restrainDamage", "stopChanceOnDeadPart",
    "createSecondaryShatters", "hidableInViewer", "fireParamsPreset",
    "armorVolume", "damageType",
)


def flatten_damage_parts(blk):
    """Return (root_defaults, parts: name -> resolved properties with 'path')."""
    dp = _first(blk["DamageParts"])
    parts = {}
    root = {}

    def is_section(v):
        return hasattr(v, "items") and not isinstance(v, (str, bytes, list))

    def walk(sec, path, inherited):
        props = dict(inherited)
        children = []
        for k, v in sec.items():
            ks = str(k)
            vv = _first(v)
            if is_section(vv):
                children.append((ks, vv))
            elif ks in DM_SCALAR_KEYS:
                props[ks] = _scalar(vv)
        if not path:
            root.update(props)
        if children:
            for ks, child in children:
                walk(child, path + [ks], props)
        elif path:
            name = path[-1]
            rec = dict(props)
            rec["path"] = "/".join(path)
            rec["group"] = "/".join(path[:-1])
            parts[name] = rec

    walk(dp, [], {})
    return root, parts


def load_unit(tank_code):
    p = os.path.join(UNIT_BLK_DIR, tank_code + ".blk")
    with open(p, "rb") as f:
        raw = f.read()
    blk = decode_blk(raw)
    model = str(_scalar(blk["model"])) if "model" in blk else None
    root, parts = flatten_damage_parts(blk)
    meta = {k: _scalar(blk[k]) for k in ("model", "type", "subclass", "mass", "hasDmg2", "hasExpl") if k in blk}
    meta.setdefault("model", model)
    return {"code": tank_code, "meta": meta, "root": root, "parts": parts}


# --- inventory ---------------------------------------------------------------
def list_tank_grps():
    return sorted(f for f in os.listdir(TANK_GRP_DIR) if f.endswith(".grp"))


def scan_inventory():
    """List every 0xACE50000 collision resource inside tank grps."""
    m = _dae_mod()
    out = []
    for fn in list_tank_grps():
        path = os.path.join(TANK_GRP_DIR, fn)
        try:
            entries = m.parse_grp(path)
        except Exception as e:  # pragma: no cover
            out.append({"grp": fn, "error": repr(e)})
            continue
        for e in entries:
            if e["classId"] == COLLISION_CLASS_ID:
                out.append({"grp": fn, "code": fn[:-4], "resource": e["name"], "size": e["size"], "offset": e["offset"]})
    return out


# --- collision geometry ------------------------------------------------------
def parse_collision_resource(grp_path, resource_name):
    """Decode one `_collision` resource; returns (nodes, diagnostics).

    Each node: name, verts (WT frame, metres), faces (triangles).
    """
    m = _dae_mod()
    with open(grp_path, "rb") as f:
        entries = m.parse_grp(grp_path)
        ent = next((e for e in entries if e["name"] == resource_name), None)
        if ent is None:
            raise KeyError(resource_name)
        f.seek(ent["offset"])
        raw = f.read(ent["size"])
    buf = io.StringIO()
    with contextlib.redirect_stdout(buf):
        nodes = m.parse_v3_collision(raw)
    # Undo DAE's OBJ-oriented Y flip -> native WT frame (+X fwd, +Y up, +Z left).
    out = []
    for n in nodes:
        verts = [(v[0], -v[1], v[2]) for v in n["verts"]]
        out.append({"name": n["name"], "verts": verts, "faces": [tuple(f) for f in n["faces"]]})
    diag = _collision_diag(raw)
    return out, diag


def _collision_diag(raw):
    """Header facts of the decompressed collision stream (counts + bbox)."""
    cSz = int.from_bytes(raw[4:7], "little")
    method = raw[7]
    if method == 0x60:
        import zlib
        d = zlib.decompress(raw[8:8 + cSz])
    else:
        d = zstandard.ZstdDecompressor().decompress(raw[8:8 + cSz])
    counts = struct.unpack_from("<11I", d, 64)
    N = counts[0]
    nr = 108 + N * 8
    idx_sum = 0
    for i in range(N):
        idx_sum += struct.unpack_from("<I", d, nr + i * 48 + 4)[0]
    return {
        "magic": "0x%08X" % struct.unpack_from("<I", raw, 0)[0],
        "compressed": cSz, "decompressed": len(d), "counts": list(counts),
        "expected_faces": idx_sum // 3, "idx_sum_mod3": idx_sum % 3,
    }


def node_topology(verts, faces):
    """Cheap validity stats for one node."""
    ec = {}
    deg = 0
    area2 = 0.0
    for f in faces:
        a, b, c = verts[f[0]], verts[f[1]], verts[f[2]]
        ux, uy, uz = b[0] - a[0], b[1] - a[1], b[2] - a[2]
        vx, vy, vz = c[0] - a[0], c[1] - a[1], c[2] - a[2]
        nx, ny, nz = uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx
        area2 += (nx * nx + ny * ny + nz * nz) ** 0.5
        if nx * nx + ny * ny + nz * nz < 1e-18:
            deg += 1
        for x, y in ((f[0], f[1]), (f[1], f[2]), (f[2], f[0])):
            k = (x, y) if x < y else (y, x)
            ec[k] = ec.get(k, 0) + 1
    hist = {}
    for v in ec.values():
        hist[v] = hist.get(v, 0) + 1
    used = set()
    for f in faces:
        used.update(f)
    return {
        "verts": len(verts), "faces": len(faces), "area_m2": round(area2 * 0.5, 4),
        "degenerate": deg, "edge_hist": {str(k): v for k, v in sorted(hist.items())},
        "closed": all(v == 2 for v in ec.values()) and len(ec) > 0,
        "open_edges": sum(v for k, v in hist.items() if k == 1),
        "nonmanifold_edges": sum(v for k, v in hist.items() if k > 2),
        "unused_verts": len(verts) - len(used),
    }