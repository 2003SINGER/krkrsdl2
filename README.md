# Kirikiri SDL2 · X55

Linux and AArch64 integration fork of [krkrsdl2/krkrsdl2](https://github.com/krkrsdl2/krkrsdl2). Running unmodified commercial games is unsupported.

`x55/main` 集成九项改动及一套无需游戏资源的测试。原版保留在 `main`（`16a5555`）。[原版说明](README.upstream.md) · [英文说明](README.en_US.md) · [许可证](LICENSE)

## 单项审查

每个分支都直接从同一原版提交分出。旧的 `pr/01-*`、`pr/02-*` 和 `pr/04-*` 各包含多个改动，保留用于追溯。审查时可直接选择下表的一项。

| 独立分支 | 改动及注意事项 |
|---|---|
| [pr/03-option-use-system-sdl2](https://github.com/2003SINGER/krkrsdl2/tree/pr/03-option-use-system-sdl2) | Linux 可选系统 SDL2，默认关闭。 |
| [fix/linux-arm64-jpeg](https://github.com/2003SINGER/krkrsdl2/tree/fix/linux-arm64-jpeg) | AArch64 构建选择内置 JPEG 的 NEON 实现。 |
| [fix/sdl-memory-units](https://github.com/2003SINGER/krkrsdl2/tree/fix/sdl-memory-units) | 先扩宽整数再把 MiB 换算成字节，避免 2048 MiB 起的有符号溢出。需复核缓存预算变化。 |
| [fix/explicit-project-path](https://github.com/2003SINGER/krkrsdl2/tree/fix/explicit-project-path) | 有效显式路径优先，无效路径保留自动发现结果。 |
| [fix/dirty-texture-offset](https://github.com/2003SINGER/krkrsdl2/tree/fix/dirty-texture-offset) | 按脏矩形偏移上传纹理，完成后重置更新区域。 |
| [fix/font-message](https://github.com/2003SINGER/krkrsdl2/tree/fix/font-message) | 字体错误提示使用 TJS 的 `%1` 占位符。 |
| [fix/zero-paintbox](https://github.com/2003SINGER/krkrsdl2/tree/fix/zero-paintbox) | 绘制区域宽高无效时释放旧 surface。 |
| [fix/linux-font-discovery](https://github.com/2003SINGER/krkrsdl2/tree/fix/linux-font-discovery) | FreeType 搜索系统和用户字体，优先 Noto/CJK，最多尝试 64 个。 |
| [fix/linux-case-walk](https://github.com/2003SINGER/krkrsdl2/tree/fix/linux-case-walk) | 中间目录可访问但枚举未命中时继续解析后续路径。覆盖 QEMU 环境，权限及挂载边界仍需验证。 |

## Linux 冒烟测试

按原版说明备齐依赖，安装系统 SDL2 开发包、字体、Ninja 和 Xvfb。在仓库根目录执行。

```sh
cmake -S . -B build -G Ninja -DOPTION_USE_SYSTEM_SDL2=ON -DCMAKE_BUILD_TYPE=Debug
cmake --build build --target krkrsdl2 -j4
xvfb-run -a bash tests/linux-host-smoke.sh build/krkrsdl2
```

已有支持 SDL dummy 视频驱动的 ARM64 构建时，可加第二个程序路径。需要 `qemu-aarch64`，默认 sysroot 为 `/usr/aarch64-linux-gnu`，可通过 `ARM_SYSROOT` 覆盖。

```sh
xvfb-run -a bash tests/linux-host-smoke.sh build/krkrsdl2 /path/to/arm64/krkrsdl2
```

[测试脚本](tests/linux-host-smoke.sh) 在临时目录生成 TJS，每次启动新进程，以退出码 41 表示脚本执行到预期终点。组合源码 `635fcb6` 在 WSL x86-64（系统 SDL2）和 QEMU ARM64（内置 SDL2）通过 10/10 项检查，覆盖脚本、异常、字体枚举、拉丁文字宽度和二进制数组跨架构互读。

这些检查没有覆盖中文缺字、实际 KAG 存档、菜单交互或 X55 真机画面。掌机专用启动器及按作品适配的脚本未包含在此分支中。

## 桌面开发分支的 KAG 实验

CMake 选项 `OPTION_ENABLE_PORTABLE_KAG` 默认关闭。开启后在 macOS 和桌面 Linux 上内置 KAGParser，提供基本的 MenuItem 对象和 Window.menu 兼容属性。菜单弹出、滚动条等操作尚未实现原生交互。只在 macOS arm64 验证开关构建。内置解析器测试使用 `-DOPTION_ENABLE_EXTERNAL_PLUGINS=OFF`，未验证与外部同名插件并用。

代码沿用 [x55-krkr](https://github.com/2003SINGER/x55-krkr) 的补丁 06（菜单部分）和 07（基于 [KAGParser](https://github.com/krkrsdl2/KAGParser) 的静态集成），保留原作者声明。此开关不实现 Windows 的 TextRenderBase、WIN32Dialog 或 getSample 接口。目录加载和菜单测试通过不能证明特定商业游戏可以运行。

在已登录的桌面运行 `python3 tests/portable-kag.py <开启版二进制> <关闭版二进制>`，验证解析器可实例化、菜单子项增删以及默认构建未注入兼容对象。
