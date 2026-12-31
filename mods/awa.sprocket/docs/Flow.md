# awa.sprocket Flow

## Directory structure

```mermaid
flowchart TD
    subgraph Source[Directory source]
        Main["cpp/sprocket_to_design.cpp<br/>blueprint parsing, conversion, design assembly, CLI"]
        Geom["cpp/geom.hpp<br/>vectors, matrices, geometry helpers"]
        Clean["cpp/clean.hpp<br/>coplanar cleanup and mesh processing"]
        Json["cpp/json.hpp<br/>JSON reader and writer"]
        Build["cpp/build.bat<br/>MSVC build script"]
        Wrapper["tools/sprocket_to_design.py<br/>Python wrapper"]
        Docs["README.md, CHANGELOG.md, LICENSE, docs/Flow.md"]
    end

    subgraph ExternalInputs[External inputs - not in repository]
        BP["Sprocket vehicle .blueprint"]
        Frames["out/game_frames/<name>.json<br/>optional optics mount cache"]
    end

    subgraph BuildOutputs[Generated artifacts - ignored by git]
        Exe(["cpp/build/sprocket_to_design.exe"])
        Design(["design JSON output"])
        Info(["conversion info JSON"])
    end

    subgraph Todo[Known gaps]
        TODO1[["Game frames cache generation is not included; optics mounts are skipped when it is absent"]]
        TODO2[["External decorations, lights, and decals are not mapped"]]
    end

    Main --> Geom
    Main --> Clean
    Main --> Json
    Build --> Exe
    Wrapper --> Exe
    Main --> BP
    Main --> Frames
    Main --> Design
    Main --> Info
    TODO1 --> Frames
    TODO2 --> Main
```

## Build products

No build artifact is committed to the repository. `cpp/build.bat` builds `cpp/build/sprocket_to_design.exe`, which is ignored by git. Running the converter writes the selected design JSON and optional info JSON; output directories are ignored by git. Build output is removed by deleting `cpp/build/` and `build/`.

## Pending features

- The game frames cache (`out/game_frames/<name>.json`) generator is not included; when the cache is missing, optics mounts are skipped with a warning.
- External decorations, lights, and decals are not mapped.
- Sprocket game files, mod packages, extracted assets, and generated designs are not included.
