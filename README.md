# 装甲工程师 · 阿瓦系列模组

《装甲工程师》（ArmorCreation）的阿瓦系列模组统一发布页。

## 模组列表

| 模组 | 版本 | 适用游戏版本 | 下载 | 简介 |
| --- | --- | --- | --- | --- |
| 阿瓦的模组 · 装甲材料（`awa.armor`） | 0.2.1 | `>=0.71.0` | [awa.armor-0.2.1.aemod](mods/awa.armor/awa.armor-0.2.1.aemod?raw=1) | 77 种装甲材料（含基岩 Bedrock）、11 套复合装甲预设、3 套披挂/附加装甲板预设 |
| 阿瓦的模组 · 零件拓展（`awa.partexpansion`） | 0.1.0 | `>=0.71.0` | [awa.partexpansion-0.1.0.aemod](mods/awa.partexpansion/awa.partexpansion-0.1.0.aemod?raw=1) | 2 套 K1（接触-1）爆反块附加板预设，带自定义外形模型 |
| 阿瓦的模组 · 零件拓展+（`awa.partexpansionplus`） | 0.1.0 | `>=0.71.0` | [ERA 模型资产](mods/awa.partexpansionplus/assets/era/) | 暂无内容包；提供 12 个 ERA 爆反块 GLB 模型、预览图与贴图 |
| 阿瓦的模组 · 齿轮星蓝图转田夹星（`awa.sprocket`） | 源码 | — | [转换核心源码](mods/awa.sprocket/cpp/sprocket_to_design.cpp) | 将《齿轮星》车辆蓝图直接转换为《装甲工程师》（田夹星）v34 design JSON 的转换代码（MIT），不含齿轮星素材与 `.aemod` |

## 安装

游戏 → MOD 管理器 → 导入 `.aemod` → 启用 → 重启。

零件拓展+ 当前没有内容包，暂不提供 `.aemod` 下载，仅提供 ERA 模型资产。

`awa.sprocket` 为源码工具，直接用支持 C++17 的编译器编译 `mods/awa.sprocket/cpp/sprocket_to_design.cpp` 后运行，不通过 MOD 管理器安装。

## 模组文档

模组开发文档（在线）：<https://biancaoawa.github.io/ArmorCreation-Modding-Docs/>

- [awa.armor 使用说明](mods/awa.armor/awa.armor-0.2.1-README.md)
- [awa.armor 更新日志](mods/awa.armor/awa.armor-0.2.1-CHANGELOG.md)
- [awa.armor 打包源](mods/awa.armor/mod/)
- [awa.partexpansion 使用说明](mods/awa.partexpansion/awa.partexpansion-0.1.0-README.md)
- [awa.partexpansion 更新日志](mods/awa.partexpansion/awa.partexpansion-0.1.0-CHANGELOG.md)
- [awa.partexpansionplus 使用说明](mods/awa.partexpansionplus/awa.partexpansionplus-0.1.0-README.md)
- [awa.partexpansionplus 更新日志](mods/awa.partexpansionplus/awa.partexpansionplus-0.1.0-CHANGELOG.md)

## 许可

各模组与工具许可证单独存放：

- [awa.armor：GPL-3.0-only](mods/awa.armor/LICENSE)
- [awa.partexpansion：GPL-3.0-only](mods/awa.partexpansion/LICENSE)
- [awa.partexpansionplus：GPL-3.0-only](mods/awa.partexpansionplus/LICENSE)
- [awa.sprocket：MIT](mods/awa.sprocket/LICENSE)
