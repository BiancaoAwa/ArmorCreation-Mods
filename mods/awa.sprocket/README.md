# awa.sprocket

《齿轮星》（Sprocket）车辆蓝图 → 《装甲工程师》（ArmorCreation，田夹星）v34 design JSON 转换器。

## 范围

- 读取《齿轮星》车辆 `.blueprint`，转换车体/炮塔结构、装甲板、行走系、部件与观瞄挂点。
- 输出《装甲工程师》v34 design JSON。
- 不包含《齿轮星》游戏文件、模组包、模型、贴图或其他第三方素材。

## 编译

使用支持 C++17 的 C++ 编译器编译 `cpp/sprocket_to_design.cpp`（包含同目录头文件）即可。

## 使用

```powershell
sprocket_to_design.exe "<vehicle>.blueprint" -o out\design.json
```

常用参数：

- `-o <file>`：输出 design JSON。
- `--name <name>`：指定载具名。
- `--align keep-xz|raw`：水平对齐方式，默认 `keep-xz`。
- `--planar-tol <value>`：共面判定容差，默认 `0.0005`。
- `--material <name>`：默认材料，可选 `rolled`、`cast`、`ceramic`、`composite`、`fiber`、`aluminum`、`elastic`、`air`、`space`、`shell`，默认 `rolled`。
- `--joint <value>`：关节参数。
- `--frames-dir <dir>`：观瞄挂点使用的游戏 frames 缓存目录，默认 `out/game_frames/`；缺少缓存时跳过观瞄挂点并写入警告。
- `--info-out <file>`：写出转换信息 JSON。
- `--force`：覆盖已有输出。

## 目录

- `cpp/sprocket_to_design.cpp`：转换入口、蓝图解析与 design 组装。
- `cpp/geom.hpp`：向量、矩阵与几何计算。
- `cpp/clean.hpp`：共面清理与网格处理。
- `cpp/json.hpp`：JSON 读写。
- `docs/Flow.md`：目录结构、产物与已知缺口。

## 许可

MIT。见 [LICENSE](LICENSE)。
