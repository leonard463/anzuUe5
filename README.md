# Clover Day's Anzu Edition

一款用 Unreal Engine 5.9 制作的非官方同人散步游戏。沿横滨山手的坡道去看海，也可以回鹰仓家做一份可丽饼，或等一场雨。

[下载 Windows x64 版](https://github.com/leonard463/anzuUe5/releases/latest) · [山手街区构建说明](Tools/Yamate/README.md)

下载发布页的 Windows 压缩包，完整解压后打开 `Windows/AnzuUE5.exe`。请保留同目录下的游戏文件。

已安装 V0.0.3 的玩家可下载 [V0.0.4 覆盖包](https://github.com/leonard463/anzuUe5/releases/download/V0.0.4/Anzu-V0.0.3-to-V0.0.4-Overwrite.zip)。请先关闭游戏，将压缩包中 `Windows` 文件夹内的全部内容复制到旧版 `AnzuUE5.exe` 所在目录，合并文件夹并替换同名文件。

V0.0.4 已内置更新程序。从 V0.0.5 起，点击主菜单右下角的「检查更新」即可下载适用的增量包，校验后自动安装并重启。请将游戏解压到可写目录。

## 显示

从核显、低、均衡、高、超高到电影逐级调整。也可以单独设置间接光照、反射、阴影、纹理、场景细节与特效。性能有限时可用 `AnzuUE5.exe -AnzuLite` 启动，建议先试 1280 × 720 窗口。核显档会关闭动态阴影和实时反射，仍需支持项目所用的 DirectX 12 和 Shader Model 6。

本仓库提供代码和构建工具。原始美术、音频和本地引擎插件需单独准备。车辆引擎音效使用 [Engine Sound Synth](Build/VehicleAudio.txt) 离线生成。地理资料来源见 [GSI.txt](Build/GSI.txt)，场景为游戏构图调整了布局与尺度。
