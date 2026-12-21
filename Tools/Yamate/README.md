# 横滨山手街区

本目录将道路中心线、地块、房屋和园路生成离线网格与游戏索引。场景以米为单位设计，导入 Unreal 时换算成厘米。鹰仓家、邮局、喷泉、教堂、展望台保留游戏中的锚点。外围路网和建筑轮廓使用日本国土地理院资料，做过裁切、缩放与衔接处理。

## 准备工作

在项目根目录运行命令。需要已配置的 UE 5.9 Windows C++ 工程、对应插件和本地美术资源，包括 `Content/AnzuData`、`Content/Anzu` 与 `Art` 下的源文件。本仓库不包含这些资源。

1. 用 `./Tools/Build.ps1 -Task Doctor` 检查构建环境。街区生成使用项目所在盘根目录下 Blender 5.2.5 自带的 Python 3.13 和 NumPy，额外依赖放在 `Intermediate/YamatePython`。本次使用 Shapely 2.1.2。
2. 将 [来源清单](../../Build/GSI.txt) 中缩放层级 16 的九张矢量瓦片放到 `Intermediate/GSI`，按 `X-Y.pbf` 命名，如 `58190-25861.pbf`。目录内只放这组瓦片。
3. 用装有 Shapely 和 NumPy 的 Python 运行下列命令生成本地街区数据。已有该数据时可跳过。

```powershell
New-Item -ItemType Directory -Force -Path Art/YamateReference | Out-Null
python Tools/Yamate/Survey.py Intermediate/GSI Art/YamateReference/BluffSurvey.json
```

## 按改动范围重建

| 命令 | 作用 |
| --- | --- |
| `./Tools/Build.ps1 -Task Editor` | 编译 C++ 及烘焙命令。 |
| `./Tools/Build.ps1 -Task City` | 运行 Plan.py、Glazes.py 和 AnzuBake，更新街区、车辆、港湾摩天轮、碰撞与点位。 |
| `./Tools/Build.ps1 -Task Facades` | 重建立面及鹰仓家网格、室内陈设和镜面材质。 |
| `./Tools/Build.ps1 -Task Mirrors` | 只改镜面材质时使用。 |
| `./Tools/Build.ps1 -Task Climate` | 重建天气相关材质。 |
| `node Tools/DrawExcursion.cjs` | 更新巡礼地图、地点表和位置投影，需 Node.js、@napi-rs/canvas 与中日文字体。 |
| `./Tools/Build.ps1 -Task Package -RefreshCity` | 重新生成街区并打包到 Playable/Windows。街区已更新时可省略 -RefreshCity。 |

完成 City 后可离线打开 `Art/YamateReference/streets.html` 检查道路、灯位、建筑轮廓和标高。移动交互物时，还需同步游戏中的碰撞与动作坐标。摩天轮的轮体由 Cosmo.py 生成，轮心数字由 AnzuDistrict 根据游戏时钟更新。
