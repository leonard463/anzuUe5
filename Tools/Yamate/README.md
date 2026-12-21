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
| `./Tools/Build.ps1 -Task Driving` | 静音离屏检查驾驶、骑车、车门、视角、双手握点、自动行驶、氮气和下车。 |
| `./Tools/Build.ps1 -Task Facades` | 重建立面及鹰仓家网格、室内陈设和镜面材质。 |
| `./Tools/Build.ps1 -Task Mirrors` | 只改镜面材质时使用。 |
| `./Tools/Build.ps1 -Task Climate` | 重建天气相关材质。 |
| `node Tools/DrawExcursion.cjs` | 更新巡礼地图、地点表和位置投影，需 Node.js、@napi-rs/canvas 与中日文字体。 |
| `./Tools/Build.ps1 -Task Package -RefreshCity` | 重新生成街区并打包到 Playable/Windows。街区已更新时可省略 -RefreshCity。 |

完成 City 后可离线打开 `Art/YamateReference/streets.html` 检查道路、灯位、建筑轮廓和标高。移动交互物时，还需同步游戏中的碰撞与动作坐标。摩天轮的轮体由 Cosmo.py 生成，轮心数字由 AnzuDistrict 根据游戏时钟更新。

## 地面与载具

铺地用 `WalkConcrete`、道路面层或浅色石材。砖面保留在围墙和立面。修改 `Pavement.py`、`Coachwork.py`、`Berlinetta.py`、`SingleSeater.py`、`Livery.py`、`Motorworks.py` 或 `Transport.py` 后运行 City。生成时 `RoadCheck.py` 核对地面材质、泊位相交、车身零件、方向盘、轮距边界和贴膜数量。

街区使用 68 台汽车、30 辆自行车和 1 辆电动轮椅。车辆的 X 轴指向前方，Y 轴指向右侧。车门玻璃、轮组、车把或方向盘是可独立变换的组件。公园的四款车膜取自 `Art/YamateVinyl`，车身与活动车门共用贴图坐标。自行车的两种图案各用五次，仅出现在后轮的两面。贴膜原画的角色、服装和生成记录在同目录的 `Vinyl.md`。

| 车型 | 车长 × 车宽 × 车高（米） | 轴距（米） | 参考 |
| --- | --- | --- | --- |
| Toyota GR Supra | 4.380 × 1.865 × 1.295 | 2.470 | [丰田 GR Supra 车型资料](https://global.toyota/en/newsroom/toyota/42475735.html) |
| Ferrari 296 GTB | 4.565 × 1.958 × 1.187 | 2.600 | [法拉利 296 GTB 技术表](https://cdn.ferrari.com/cms/network/media/pdf/CS_296_GTB_final_ita_update.pdf#page=15) |
| Ferrari SF-26 | 约 5.365 × 1.900 × 1.078 | 3.400 | [Formula 1 发布图集](https://www.formula1.com/en/latest/article/gallery-check-out-every-angle-of-ferraris-2026-f1-car.7HdOPtJJwN5VHJ8XAWVtuS) |
| Red Bull RB22 | 约 5.365 × 1.900 × 1.078 | 3.400 | [Formula 1 发布图集](https://www.formula1.com/it-IT/latest/article/gallery-red-bull-release-rb22-images-ahead-of-barcelona-shakedown-week.71dMxUc0hX6LVsz3G56sV7) |

方程式赛车在场景中按实际尺寸建模，参考 [FIA 2026 规则说明](https://www.fia.com/news/new-era-competition-fia-showcases-future-focused-formula-1-regulations-2026-and-beyond) 的车宽和轴距上限。整车长度、高度、气动外形及涂装按发布照片估算和绘制，未使用车队 CAD。参数化车身和驾驶性能适配街区游戏，驾驶手感在 `AnzuDrive.cpp` 中定义。

`Postal.py` 与 `PostalType.ps1` 生成邮局和招牌，`Grade.py` 处理邮局路口、坡道和前场的高差衔接。更改后通过 City 重建。车身坐标、车位和自行车架由 `Transport.py` 与 `Plots.py` 管理。

引擎声使用 [Engine Sound Synth](https://github.com/rawcommit-dev/engine-sound-synth) 的 MIT 开源声学模型。家用车、跑车和两台 F1 采用不同的气缸与排气参数，共八套音色。游戏按转速、负荷与换挡状态混合。车门、启动电机与轮椅冲刺音由程序生成。原始授权在 `Build/VehicleAudio.txt`。用 Node 24 和带 NumPy 的 Python 运行 `Tools/RoadSound.py` 即可重建 `Content/AnzuData/Engines/Motors.bank`，构建和运行游戏都无需联网。

主角裙装的面板和约束参数见 `Content/AnzuData/Physics`。编辑器用 Chaos Cloth 和 Dataflow 准备面板，运行时由 `AnzuDrape.cpp` 的 XPBD 解算程序驱动原始角色渲染网格。

`AnzuDriveReview.cpp` 的开发版检查在 `-AnzuReview -AnzuDriveReview` 下生效。加 `-DriveStudio` 可在同一光照和空旷路面复查前后、侧面与车顶。加 `-DriveDynamics` 可在同一路段检查十款车的起步、左右转、制动、倒车与驾驶接管，并检查普通汽车从左侧绕行到右侧上车。两位主角各两套服装在每款载具上检查方向回正、左转到底、右转到底共 240 个手部握点。发动机和轮椅喷气从录音混音器读取起步和加速样本，静音检查信号电平与转速响应。加 `-DriveSurvey` 可逐个检查车位，包括交互、开门角度、下车空间、前后移动和沿路行驶。默认每台汽车模拟 600 个 40 毫秒时间步，`-DriveTicks` 调整时长。Driving 会连跑三项检查，自动驾驶对每台车模拟 400 秒。检查图片在 `Saved/Review/Drive`，完成目检后清除。
