# Wt2Sprocket

Converts War Thunder ground-vehicle hit-model exterior armour geometry into Sprocket vehicle blueprints using freeform plate structures.

## Scope

- Converts only exterior armour damage-model groups: `hull`, `turret`, `mask`, `body_shields`, and add-on armour groups (composite, ERA, grille, screens, and submodule add-on armour).
- Does not convert module hitboxes such as ammo, crew, power block, fuel tanks, optics, gun, tracks, chassis, or turret-drive equipment.
- Keeps War Thunder armour thickness and material on the outermost visible armour faces. Non-outer faces default to 1 mm.
- Keeps every original War Thunder vertex, snaps vertices to a 1 mm grid, flips winding outward, and writes meshes with 30 degree smooth angle and point-normal corner mode.
- Does not include War Thunder game files, extracted assets, mod packages, or generated blueprints.

## Requirements

- Python 3.10 or newer.
- `zstandard`.
- War Thunder game files containing tank `.grp` files (under `client/content/base/res/tanks` or `content/base/res/tanks`), plus an offline layout with unit `.blk` files, VROMFS/BLK reader sources, and the BLK dictionary archive when BLK decoding is used by `wt_extract/wt_hitmodel.py`.
- Dagor-Asset-Explorer sources providing `extract_collision_v3.py` for V3 collision resource parsing.
- Pre-generated index files at `out/wt_dm_index.json` and `out/wt_hitmodel_inventory.json` relative to this `Wt2Sprocket` directory.

Configure external paths through environment variables:

| Variable | Purpose |
| --- | --- |
| `WT_ROOT` | War Thunder root containing tank `.grp` files under `client/content/base/res/tanks` or `content/base/res/tanks`; BLK decoding expects the offline `work/` and `tools/` layout. |
| `DAE_SRC` | Directory containing `extract_collision_v3.py`. |
| `DAE_SITE` | Optional `site-packages` directory that provides `zstandard` and other parser dependencies. |

## Usage

```powershell
$env:WT_ROOT = "<offline-wt-root>"
$env:DAE_SRC = "<dagor-asset-explorer-src>"
$env:DAE_SITE = "<dagor-asset-explorer-site-packages>"

python sprocket_bridge/wt2sprocket.py --list-codes
python sprocket_bridge/wt2sprocket.py germ_pzkpfw_vi_ausf_h1_tiger
python sprocket_bridge/wt2sprocket.py germ_pzkpfw_vi_ausf_h1_tiger --out out/sprocket_wt --standalone
python sprocket_bridge/wt2sprocket.py --all --dry-run
```

Run the commands from the `Wt2Sprocket` directory. Outputs are written to `out/sprocket_wt` by default:

- `Vehicles/WT_<code>.blueprint`: Sprocket vehicle blueprint.
- `WT_<code>.manifest.toml`: conversion manifest with source facts, geometry policy, and skipped nodes.
- `Plate Structures/<vehicle>/<node>.blueprint`: per-node plate structure blueprints when `--standalone` is set.

## Repository layout

- `sprocket_bridge/wt2sprocket.py`: armour face classification, mesh cleanup, blueprint assembly, and CLI.
- `wt_extract/wt_hitmodel.py`: damage-model flattening and collision resource loading.
- `docs/Flow.md`: repository structure, generated artifacts, and known gaps.

## License

MIT. See [LICENSE](LICENSE).
