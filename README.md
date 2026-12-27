# Clover Day's Anzu Edition

一款用 Unreal Engine 5.9 制作的非官方同人散步游戏。沿横滨山手的坡道去看海，也可以回鹰仓家做一份可丽饼，或等一场雨。

[首次安装：Windows x64 基础包](https://github.com/leonard463/anzuUe5/releases/download/V0.0.4/V0.0.4.zip) · [最新更新](https://github.com/leonard463/anzuUe5/releases/latest) · [山手街区构建说明](Tools/Yamate/README.md)

首次安装请将基础包完整解压到可写目录，运行 `Windows/AnzuUE5.exe`。在 V0.0.4 封面右下角点一次「检查更新」，即可自动下载、校验并安装 V0.0.5。请预留 10 GB 空间，无需手动下载分卷。新版有单个文件超过 4 GB，无法安装到 FAT32 盘。

已安装 V0.0.3 的玩家可下载 [V0.0.4 覆盖包](https://github.com/leonard463/anzuUe5/releases/download/V0.0.4/Anzu-V0.0.3-to-V0.0.4-Overwrite.zip)。请先关闭游戏，将压缩包中 `Windows` 文件夹内的全部内容复制到旧版 `AnzuUE5.exe` 所在目录，合并文件夹并替换同名文件。

## V0.0.5 新增

- 乘电车去横滨港未来坐摩天轮，也可以去泳池游泳。
- 赛车新增单人计时和 AI 竞速，可选赛道、天气和车型。
- Extra 新增更衣室和实验性自由搭配，可为杏铃和杏璃分别挑选衣装、鞋袜和饰品。
- 角色互动和换装时支持自由镜头，按 Q 选动作、P 选运动姿势、B 打开双人合照，按 Enter 拍照或录制 5 秒短片。

## 显示

从核显、低、均衡、高、超高到电影逐级调整。也可以单独设置间接光照、反射、阴影、纹理、场景细节与特效。性能有限时可用 `AnzuUE5.exe -AnzuLite` 启动，建议先试 1280 × 720 窗口。核显档会关闭动态阴影和实时反射，仍需支持项目所用的 DirectX 12 和 Shader Model 6。

本仓库提供代码和构建工具。原始美术、音频和本地引擎插件需单独准备。车辆引擎音效使用 [Engine Sound Synth](Build/VehicleAudio.txt) 离线生成。地理资料来源见 [GSI.txt](Build/GSI.txt)，场景为游戏构图调整了布局与尺度。
