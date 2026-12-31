# awa.sprocket Flow

## Directory structure

```mermaid
flowchart TD
    subgraph Source[Directory source]
        Main["sprocket_bridge/wt2sprocket.py<br/>armour face classification, mesh cleanup, blueprint assembly, CLI"]
        Hit["wt_extract/wt_hitmodel.py<br/>DamageParts flattening, collision resource loading"]
        Docs["README.md, CHANGELOG.md, LICENSE, docs/Flow.md"]
    end

    subgraph ExternalInputs[External inputs - not in repository]
        WT["WT_ROOT<br/>tank .grp and unit .blk files"]
        DAE["DAE_SRC / DAE_SITE<br/>extract_collision_v3.py and zstandard"]
        Index["out/wt_dm_index.json<br/>out/wt_hitmodel_inventory.json"]
    end

    subgraph BuildOutputs[Generated artifacts - ignored by git]
        Blueprint(["out/sprocket_wt/Vehicles/WT_code.blueprint"])
        Manifest(["out/sprocket_wt/WT_code.manifest.toml"])
        Standalone(["out/sprocket_wt/Plate Structures/..."])
    end

    subgraph Todo[Known gaps]
        TODO1[["Index generation scripts for wt_dm_index.json and wt_hitmodel_inventory.json are not included"]]
        TODO2[["Only exterior armour groups are converted; module hitboxes and third-party assets are intentionally excluded"]]
    end

    Main --> Hit
    Hit --> WT
    Hit --> DAE
    Main --> Index
    Main --> Blueprint
    Main --> Manifest
    Main --> Standalone
    TODO1 --> Index
```

## Build products

No build artifact is committed to the repository. Running `sprocket_bridge/wt2sprocket.py` writes blueprints and manifests under the selected output directory, defaulting to `out/sprocket_wt/`. Ignored output directories are removed by deleting `out/`. Python bytecode caches are removed by deleting `__pycache__/`.

## Pending features

- Input index generation for `out/wt_dm_index.json` and `out/wt_hitmodel_inventory.json` is not included; users must supply those files.
- Only exterior armour groups are converted. Module hitboxes such as ammo, crew, fuel tanks, optics, gun, tracks, and chassis are intentionally not converted.
- Third-party mod packages, game files, and extracted assets are intentionally not included.
