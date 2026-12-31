# 阿瓦的模组 · 装甲材料（awa.armor）

- 版本：`0.2.0`
- 作者：Biancao Awa
- 邮箱：bc_awa@163.com
- 许可：GPL-3.0-only
- 适用游戏：`>=0.71.0`
- 安装：游戏 → MOD 管理器 → 导入 `awa.armor-0.2.0.aemod` → 启用 → 重启
- 发布页：https://github.com/BiancaoAwa/ArmorCreation-Mods
- 爱发电：https://afdian.com/a/bc_awa

## 内容

- 54 种装甲材料：16 种装甲钢/铸钢、10 种防弹陶瓷、6 种钛合金、6 种装甲铝合金、6 种纤维复合材料、3 种复合层间材料、6 种典型NERA 归一化装甲材料、1 种特殊材料。
- 11 套现实复合装甲预设：参照现实苏系坦克复合层，不含最外层外板。
- 3 套披挂/附加装甲板预设。
- 材料名统一为“材料类型 标号”。

## 参数读法

- 防护列：动能（AP/APDS/APFSDS）/ 破甲（HEAT）/ 高爆（HE/HESH），每毫米等效；原版轧制钢基准 1.00 / 1.00 / 1.00。材料系数按公开弹道厚度/质量效率、密度与结构折算。
- 密度只影响装甲质量；耐久为结构耐久系数，按断裂韧性、延展性与抗多发表现核定（RHA=1.00）；`base` 决定继承的时代与材料族。

## 装甲钢与铸钢（16 种）

| 游戏显示名 | 条目 ID | base | 密度 kg/m³ | 动能防护 | 破甲防护 | 高爆防护 | 耐久 | 色值 | 现实对应 / 定位 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 装甲钢 603 | `awa.armor:steel_603` | `core:rolled` | 7850 | 1.03 | 0.99 | 1.02 | 1.05 | `#8e9482` | 30CrMnMoRE；坦克车体主装甲、复合背板 |
| 装甲钢 617 | `awa.armor:steel_617` | `core:rolled` | 7870 | 1.05 | 0.99 | 1.02 | 1.04 | `#7f8b86` | 30CrMnNi2MoRE；主战坦克首上/首下/侧/尾装甲 |
| 高硬度装甲钢 675 | `awa.armor:steel_675` | `core:hard` | 7880 | 1.18 | 0.97 | 1.04 | 0.88 | `#6d7f92` | 30CrNi3MoV；调质 352–415 HB，复合装甲面板/夹层板 |
| 装甲钢 GY4 | `awa.armor:steel_gy4` | `core:rolled` | 7850 | 1.00 | 0.98 | 1.01 | 1.06 | `#8a8c7d` | 28Cr2Mo；顶/底/尾部装甲、复合夹层板 |
| 装甲钢 616 | `awa.armor:steel_616` | `core:rolled` | 7850 | 1.10 | 0.97 | 1.01 | 1.02 | `#969b82` | 22SiMn2TiB；轻装甲车辆薄板车体（6–22 mm） |
| 装甲钢 GY5 | `awa.armor:steel_gy5` | `core:rolled` | 7840 | 0.97 | 0.98 | 1.00 | 1.03 | `#80857a` | 26SiMnMo；发动机顶盖/百叶窗/窗板 |
| 装甲钢 685 | `awa.armor:steel_685_back` | `core:rolled` | 7860 | 1.13 | 1.02 | 1.03 | 1.14 | `#7a8478` | 30MnCrNiMo；复合装甲背板、炮塔披挂（韧性优先） |
| 装甲钢 695 | `awa.armor:steel_695_applique` | `core:hard` | 7870 | 1.25 | 0.94 | 1.02 | 0.92 | `#627381` | 43CrNiMoV；2–20 mm 披挂装甲板 |
| 铸钢 623 | `awa.armor:cast_623` | `core:cast` | 7800 | 0.92 | 0.96 | 0.98 | 1.04 | `#857e6d` | ZG30MnNiCuBXt；调质 248–293 HB，炮塔/炮尾铸件 |
| 铸钢 601 | `awa.armor:cast_601` | `core:cast` | 7800 | 0.96 | 0.95 | 0.99 | 1.00 | `#777263` | ZG28CrMnMoXt；调质 302–363 HB，炮盾/炮框铸件 |
| 高硬度装甲钢 500HB | `awa.armor:steel_46100` | `core:hard` | 7850 | 1.15 | 0.95 | 1.05 | 0.86 | `#5f7186` | 500 HB 级高硬度装甲钢（MIL-A-46100 / AR500 一类）；披挂与轻型车附加装甲 |
| 高硬度装甲钢 550HB | `awa.armor:steel_550hb` | `core:hard` | 7850 | 1.20 | 0.94 | 1.06 | 0.82 | `#56697f` | 550 HB 级高硬度装甲钢；附加装甲/局部加强，抗多发低于 500HB |
| 双硬度装甲钢 46099 | `awa.armor:steel_46099` | `core:hard` | 7850 | 1.35 | 1.04 | 1.04 | 1.04 | `#667586` | MIL-A-46099 双硬度装甲钢（硬面 + 韧背）；轻型装甲车车体 |
| 装甲钢 4340 | `awa.armor:steel_4340` | `core:rolled` | 7850 | 1.00 | 0.98 | 1.01 | 1.12 | `#7c8890` | AISI 4340 / 30CrNi2MoA 高强度合金钢；装甲加强件、炮盾支架 |
| 装甲钢 RHA | `awa.armor:rha` | `core:rolled` | 7850 | 1.00 | 1.00 | 1.00 | 1.00 | `#818181` | 均质轧制装甲钢（Rolled Homogeneous Armor）；苏系复合装甲前后面板，对应剖面图灰色层 |
| 高硬度装甲钢 HHA | `awa.armor:hha` | `core:hard` | 7850 | 1.14 | 0.96 | 1.05 | 0.90 | `#4d4d4d` | 高硬度装甲钢（High Hardness Armor）；T-64BV / T-72A 1984 / T-72B / T-80 系夹层硬板，对应剖面图深灰层 |

## 防弹陶瓷（10 种）

| 游戏显示名 | 条目 ID | base | 密度 kg/m³ | 动能防护 | 破甲防护 | 高爆防护 | 耐久 | 色值 | 现实对应 / 定位 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 氧化铝陶瓷 99瓷 | `awa.armor:alumina_99` | `core:ceramic` | 3820 | 1.04 | 0.72 | 0.50 | 0.58 | `#d7c6a3` | 99 瓷；重型复合装甲面板 |
| 氧化铝陶瓷 95瓷 | `awa.armor:alumina_95` | `core:ceramic` | 3400 | 0.86 | 0.64 | 0.44 | 0.50 | `#c9b28f` | 95 瓷；低成本复合装甲面板 |
| 刚玉陶瓷 铬刚玉 | `awa.armor:corundum_chrome` | `core:ceramic` | 3850 | 1.05 | 0.72 | 0.50 | 0.60 | `#b5836b` | 铬刚玉；高硬度复合装甲面板 |
| 刚玉陶瓷 钒刚玉 | `awa.armor:corundum_vanadium` | `core:ceramic` | 3820 | 1.06 | 0.73 | 0.51 | 0.60 | `#cdb68e` | 钒刚玉；高硬度复合装甲面板 |
| 碳化硼陶瓷 B4C | `awa.armor:boron_carbide` | `core:ceramic` | 2520 | 1.02 | 0.60 | 0.42 | 0.40 | `#3f4448` | B4C；最轻、最硬，但韧性低、耐多发差 |
| 碳化硅陶瓷 SiC | `awa.armor:silicon_carbide` | `core:ceramic` | 3150 | 1.22 | 0.66 | 0.43 | 0.58 | `#5a6163` | SiC；性能/成本折中，主流重型复合装甲陶瓷 |
| 氮化硅陶瓷 Si3N4 | `awa.armor:silicon_nitride` | `core:ceramic` | 3200 | 1.10 | 0.66 | 0.43 | 0.82 | `#777c72` | Si3N4；韧性好、抗多发，适合反复受击部位 |
| 氧化铝陶瓷 ZTA | `awa.armor:ceramic_zta` | `core:ceramic` | 4100 | 1.06 | 0.74 | 0.52 | 0.86 | `#b8b49b` | 氧化锆增韧氧化铝（ZTA）；比纯氧化铝更抗裂纹扩展，适合多发面板 |
| 硼化钛陶瓷 TiB2 | `awa.armor:ceramic_tib2` | `core:ceramic` | 4520 | 1.65 | 0.80 | 0.58 | 0.66 | `#6b6f78` | TiB2；高硬度高密度，重量大，用于局部加强/重型复合面板 |
| 赛隆陶瓷 SiAlON | `awa.armor:ceramic_sialon` | `core:ceramic` | 3200 | 0.98 | 0.64 | 0.42 | 0.80 | `#8a8f84` | SiAlON；韧性/抗热震好，适合炮塔正面、发动机舱附近反复受热部位 |

## 钛合金与铝合金（12 种）

| 游戏显示名 | 条目 ID | base | 密度 kg/m³ | 动能防护 | 破甲防护 | 高爆防护 | 耐久 | 色值 | 现实对应 / 定位 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 钛合金 Ti-6Al-4V | `awa.armor:titanium_ti64` | `core:aluminum` | 4430 | 0.90 | 0.77 | 0.74 | 1.05 | `#9aa6b0` | Ti-6Al-4V；比钢轻约 40%，质量效率约 1.5，空降/轻型车 |
| 钛合金 Ti-5111 | `awa.armor:titanium_ti5111` | `core:aluminum` | 4480 | 0.91 | 0.77 | 0.74 | 1.10 | `#93a2aa` | Ti-5Al-1Sn-1Zr-1V-0.8Mo；船用/两栖装甲钛合金，耐蚀、可焊 |
| 钛合金 Ti-5Al-2.5Sn | `awa.armor:titanium_ti52` | `core:aluminum` | 4480 | 0.87 | 0.76 | 0.73 | 1.12 | `#a0acb4` | Ti-5Al-2.5Sn；经典 α 型钛合金，可焊、低温韧性好，适合焊接车体 |
| 钛合金 Ti-6242 | `awa.armor:titanium_ti6242` | `core:aluminum` | 4540 | 0.92 | 0.77 | 0.75 | 1.02 | `#8e9aa2` | Ti-6Al-2Sn-4Zr-2Mo；近 α 型，高温强度好，适合发动机/炮塔附近 |
| 钛合金 Ti-662 | `awa.armor:titanium_ti662` | `core:aluminum` | 4540 | 0.94 | 0.78 | 0.76 | 0.98 | `#8897a1` | Ti-6Al-6V-2Sn；高强可热处理钛合金，用于承力装甲板 |
| 钛合金 Beta-C | `awa.armor:titanium_betac` | `core:aluminum` | 4820 | 0.98 | 0.80 | 0.78 | 0.95 | `#7f8f9b` | Ti-3Al-8V-6Cr-4Mo-4Zr；β 型高强钛合金，冷成形性好、密度偏高 |
| 铝合金 7039 | `awa.armor:aluminum_7039` | `core:aluminum` | 2770 | 0.45 | 0.52 | 0.43 | 0.94 | `#aebac2` | 7039 铝镁锌装甲铝合金；轻型履带车、空降车辆车体 |
| 铝合金 5083 | `awa.armor:aluminum_5083` | `core:aluminum` | 2660 | 0.32 | 0.42 | 0.38 | 1.02 | `#b6c2c6` | 5083 铝镁合金；焊接性好、耐蚀，两栖车/轻型车体 |
| 铝合金 5086 | `awa.armor:aluminum_5086` | `core:aluminum` | 2660 | 0.33 | 0.43 | 0.39 | 1.00 | `#b2bec3` | 5086 铝镁合金；船用/两栖车辆薄板与舱壁 |
| 铝合金 6061-T6 | `awa.armor:aluminum_6061` | `core:aluminum` | 2700 | 0.32 | 0.46 | 0.40 | 0.95 | `#aab8bf` | 6061-T6；通用结构铝合金，附加板、支架、非主装甲件 |
| 铝合金 2024-T3 | `awa.armor:aluminum_2024` | `core:aluminum` | 2780 | 0.38 | 0.50 | 0.42 | 0.88 | `#bfc7c4` | 2024-T3 铝铜合金；航空高强铝，空降车/轻型装甲板 |
| 铝合金 7075-T6 | `awa.armor:aluminum_7075` | `core:aluminum` | 2810 | 0.40 | 0.52 | 0.44 | 0.84 | `#c3ccd1` | 7075-T6 铝锌合金；超高强、耐蚀焊接性差，用于局部加强/非焊接件 |

## 纤维复合材料（6 种）

| 游戏显示名 | 条目 ID | base | 密度 kg/m³ | 动能防护 | 破甲防护 | 高爆防护 | 耐久 | 色值 | 现实对应 / 定位 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 聚乙烯纤维 UHMWPE | `awa.armor:uhmwpe` | `core:fiber` | 970 | 0.42 | 0.50 | 0.33 | 0.86 | `#cfd8da` | UHMWPE；最轻的防弹纤维，做背板/内衬 |
| 玻璃钢 S-2 | `awa.armor:fiberglass_s2` | `core:fiber` | 2480 | 0.48 | 0.65 | 0.82 | 0.94 | `#a7b6a0` | S-2 玻璃纤维增强复合材料；传统复合装甲背板、防崩落层 |
| 芳纶层压板 Kevlar 49 | `awa.armor:aramid_laminate` | `core:fiber` | 1440 | 0.40 | 0.32 | 0.46 | 0.92 | `#c8b47a` | Kevlar 49 / Twaron 类芳纶层压板；抗破片、防崩落内衬 |
| PBO 纤维 Zylon | `awa.armor:fiber_pbo` | `core:fiber` | 1560 | 0.46 | 0.44 | 0.50 | 0.82 | `#d4c9a8` | 聚苯并双噁唑（PBO/Zylon）；强度模量高，但耐紫外/湿热较差 |
| 碳纤维复合材料 T300 | `awa.armor:fiber_carbon_t300` | `core:fiber` | 1600 | 0.32 | 0.36 | 0.50 | 0.68 | `#4a4f55` | T300 碳纤维/环氧层压板；轻质高刚，防弹依赖树脂与多层层压 |
| 聚乙烯纤维 Dyneema SK78 | `awa.armor:fiber_dyneema_sk78` | `core:fiber` | 970 | 0.44 | 0.52 | 0.35 | 0.88 | `#c6d2d4` | Dyneema SK78 高强 UHMWPE 牌号；层压防弹板、轻量化内衬 |

## 复合装甲层间材料（3 种）

| 游戏显示名 | 条目 ID | base | 密度 kg/m³ | 动能防护 | 破甲防护 | 高爆防护 | 耐久 | 色值 | 现实对应 / 定位 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 层压板 Textolite | `awa.armor:textolite` | `core:elastic` | 1350 | 0.12 | 0.38 | 0.36 | 0.70 | `#ecab36` | 织物增强酚醛层压板；苏系复合装甲玻璃钢夹层 |
| 橡胶板 Rubber | `awa.armor:rubber` | `core:elastic` | 1200 | 0.05 | 0.12 | 0.22 | 0.95 | `#e30026` | 抗弹/减振橡胶层；T-72B obr.89 / T-90 复合层夹层 |
| 辐射防护衬里 BPE | `awa.armor:radiation_lining` | `core:elastic` | 1000 | 0.07 | 0.18 | 0.32 | 0.90 | `#a7a401` | 含硼聚乙烯辐射防护衬里；T-72B obr.89 / T-90 复合层内侧 |

## 特殊材料（1 种）

| 游戏显示名 | 条目 ID | base | 密度 kg/m³ | 动能防护 | 破甲防护 | 高爆防护 | 耐久 | 色值 | 定位 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 基岩 Bedrock | `awa.armor:bedrock` | `core:hard` | 100000 | 4.00 | 3.50 | 3.00 | 100.00 | `#2f3238` | 超高密度重型特殊装甲；单位厚度防护与耐久顶级，密度约为均质钢 12.7 倍，重量代价极高 |

## 典型NERA 归一化装甲（6 种 · 面密度取整）

统一按 35 mm 厚典型 NERA 夹层折算：两层橡胶共 10 mm（每层 5 mm），其余体积由钢板与空气间隙组成。给定面密度后，先扣除 10 mm 橡胶质量（12 kg/m²），余量作为钢板质量，剩余厚度为空气间隙；体积密度按 `体积密度 = 面密度 ÷ 0.035 m` 计算并取整。三种防护分别按公开 NERA 质量效率折算，面密度取整数。

| 游戏显示名 | 条目 ID | base | 体积密度 kg/m³ | 面密度 kg/m² | 钢板/橡胶/空气 mm | 动能防护 | 破甲防护 | 高爆防护 | 耐久 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 典型NERA 面密度50 | `awa.armor:typical_nera_50` | `core:elastic` | 1429 | 50 | 4.84 / 10 / 20.16 | 0.18 | 0.91 | 0.18 | 0.72 |
| 典型NERA 面密度80 | `awa.armor:typical_nera_80` | `core:elastic` | 2286 | 80 | 8.66 / 10 / 16.34 | 0.30 | 1.34 | 0.29 | 0.77 |
| 典型NERA 面密度100 | `awa.armor:typical_nera_100` | `core:elastic` | 2857 | 100 | 11.21 / 10 / 13.79 | 0.39 | 1.53 | 0.36 | 0.81 |
| 典型NERA 面密度120 | `awa.armor:typical_nera_120` | `core:elastic` | 3429 | 120 | 13.76 / 10 / 11.24 | 0.48 | 1.66 | 0.44 | 0.85 |
| 典型NERA 面密度150 | `awa.armor:typical_nera_150` | `core:elastic` | 4286 | 150 | 17.58 / 10 / 7.42 | 0.63 | 1.80 | 0.55 | 0.90 |
| 典型NERA 面密度200 | `awa.armor:typical_nera_200` | `core:elastic` | 5714 | 200 | 23.95 / 10 / 1.05 | 0.87 | 2.04 | 0.73 | 0.96 |

## 复合装甲预设（11 套 · 参照现实）

预设参照现实苏系坦克复合层，不含最外层外板；ERA 与附加钢板不计入。

缩写：RHA 均质装甲钢；HHA 高硬度装甲钢；Textolite 层压板；Rubber 橡胶板；BPE 辐射防护衬里；Alumina95 氧化铝陶瓷 95瓷；Air 空气间隔。

| 预设名 | 条目 ID | 总厚 mm | 等效动能 mm | 等效破甲 mm | 等效高爆 mm | 面密度 kg/m² | 复合层（外→内，mm） |
| --- | --- | --- | --- | --- | --- | --- | --- |
| T-64/T-72/T-80 早期复合层 | `awa.armor:t64_early_base` | 125 | 32.6 | 59.9 | 57.8 | 299 | Textolite 105 + RHA 20 |
| T-64BV 1983 复合层 | `awa.armor:t64bv_1983_base` | 145 | 87.6 | 100.4 | 101.7 | 683 | Textolite 35 + HHA 30 + Textolite 35 + RHA 45 |
| T-80 复合层 | `awa.armor:t80_base` | 145 | 63.3 | 81.2 | 83.2 | 488 | Textolite 100 + HHA 45 |
| T-62B 167M 复合层 | `awa.armor:t62b_167m_base` | 140 | 43.2 | 71.8 | 69.6 | 384 | Textolite 110 + RHA 30 |
| T-72A 1976 复合层 | `awa.armor:t72a_1976_base` | 155 | 62.6 | 89.9 | 87.8 | 534 | Textolite 105 + RHA 50 |
| T-72A 1984 复合层 | `awa.armor:t72a_1984_base` | 155 | 101.3 | 93.2 | 97.2 | 746 | Air 15 + HHA 15 + Air 15 + HHA 15 + Air 15 + HHA 15 + Air 15 + RHA 50 |
| T-72B 1985 复合层 | `awa.armor:t72b_1985_base` | 160 | 118.4 | 107.6 | 113.0 | 864 | Air 10 + HHA 10 + Air 10 + HHA 10 + Air 10 + HHA 20 + Air 10 + HHA 20 + Air 10 + RHA 50 |
| T-72B obr.89 / T-90 复合层 | `awa.armor:t72b_obr89_t90_base` | 155 | 118.0 | 118.8 | 121.7 | 933 | Rubber 5 + HHA 3 + Air 19 + HHA 3 + Rubber 5 + RHA 60 + BPE 10 + RHA 50 |
| T-80BV / T-80U 1985 复合层 | `awa.armor:t80bv_u_1985_base` | 170 | 115.4 | 124.6 | 127.7 | 880 | Textolite 35 + HHA 50 + Textolite 35 + RHA 50 |
| T-80UD 复合层 | `awa.armor:t80ud_base` | 165 | 92.6 | 105.4 | 106.7 | 723 | Textolite 35 + HHA 30 + Air 15 + Textolite 35 + RHA 50 |
| T-80U 1989 复合层 | `awa.armor:t80u_1989_base` | 160 | 150.1 | 128.4 | 117.6 | 905 | Alumina95 35 + HHA 35 + Air 5 + Alumina95 35 + RHA 50 |

## 披挂 / 附加装甲板预设（3 套）

| 预设名 | 条目 ID | 宽 × 高 × 厚 | 说明 |
| --- | --- | --- | --- |
| 披挂装甲板 695 20mm | `awa.armor:plate_695` | 1.8 × 1.4 m，20 mm | 搭配装甲钢 695 使用，默认板件几何 |
| 复合背板 685 30mm | `awa.armor:plate_685` | 2.0 × 1.5 m，30 mm | 厚重背板/基板，适合复合装甲底层 |
| 轻型附加板 616 12mm | `awa.armor:plate_616` | 1.5 × 1.2 m，12 mm | 轻型车附加防护，减重优先 |
