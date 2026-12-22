# Clover Day's Anzu Edition

一款用 Unreal Engine 5.9 制作的非官方同人散步游戏。沿横滨山手的坡道去看海，也可以回鹰仓家做一份可丽饼，或等一场雨。

[下载 Windows x64 版](https://github.com/leonard463/anzuUe5/releases/latest) · [山手街区构建说明](Tools/Yamate/README.md)

下载发布页的 Windows 压缩包，完整解压后打开 `Windows/AnzuUE5.exe`。请保留同目录下的游戏文件。

从 V0.0.4 起，在主菜单右下角点击「检查更新」即可下载适用的增量包。校验完成后游戏会自动关闭、安装并重启。请将游戏解压到可写目录。V0.0.3 用户的首次升级步骤见 [V0.0.4 发布说明](https://github.com/leonard463/anzuUe5/releases/tag/V0.0.4)。

## 显示

从核显、低、均衡、高、超高到电影逐级调整。也可以单独设置间接光照、反射、阴影、纹理、场景细节与特效。性能有限时可用 `AnzuUE5.exe -AnzuLite` 启动，建议先试 1280 × 720 窗口。核显档会关闭动态阴影和实时反射，仍需支持项目所用的 DirectX 12 和 Shader Model 6。

本仓库提供代码和构建工具。原始美术、音频和本地引擎插件需单独准备。车辆引擎音效使用 [Engine Sound Synth](Build/VehicleAudio.txt) 离线生成。地理资料来源见 [GSI.txt](Build/GSI.txt)，场景为游戏构图调整了布局与尺度。
