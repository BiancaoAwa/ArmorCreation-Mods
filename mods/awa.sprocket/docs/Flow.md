# awa.sprocket Flow

## Directory structure

```mermaid
flowchart TD
    subgraph Source[Directory source]
        Main["cpp/sprocket_to_design.cpp<br/>blueprint parsing, conversion, design assembly, CLI"]
        Geom["cpp/geom.hpp<br/>vectors, matrices, geometry helpers"]
        Clean["cpp/clean.hpp<br/>coplanar cleanup and mesh processing"]
        Json["cpp/json.hpp<br/>JSON reader and writer"]
        Docs["README.md, CHANGELOG.md, LICENSE, docs/Flow.md"]
    end

    subgraph ExternalInputs[External inputs - not in repository]
        BP["Sprocket vehicle .blueprint"]
        Frames["out/game_frames/<name>.json<br/>optional optics mount cache"]
    end

    subgraph GeneratedOutputs[Generated artifacts - ignored by git]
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
    Main --> BP
    Main --> Frames
    Main --> Design
    Main --> Info
    TODO1 --> Frames
    TODO2 --> Main
```

## Build products

The repository contains only source code, with no build script or compiled artifacts committed. Compiling `cpp/sprocket_to_design.cpp` with a C++17 compiler produces an executable outside the repository; running it writes the selected design JSON and optional info JSON. Output directories and build directories are ignored by git.

## Pending features

- The game frames cache (`out/game_frames/<name>.json`) generator is not included; when the cache is missing, optics mounts are skipped with a warning.
- External decorations, lights, and decals are not mapped.
- Sprocket game files, mod packages, extracted assets, and generated designs are not included.
