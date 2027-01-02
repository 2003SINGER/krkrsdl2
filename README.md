# Kirikiri SDL2 · X55

Linux and AArch64 integration fork of [krkrsdl2/krkrsdl2](https://github.com/krkrsdl2/krkrsdl2). Running unmodified commercial games is unsupported.

`x55/main` 集成九项改动及一套无需游戏资源的测试。原版保留在 `main`（`16a5555`）。[原版说明](README.upstream.md) · [英文说明](README.en_US.md) · [许可证](LICENSE)

同一目录约定 · [yuris-kernel](https://github.com/2003SINGER/yuris-kernel/blob/dev/portable-launcher/README.md) · [krkrsdl2](https://github.com/2003SINGER/krkrsdl2/blob/dev/portable-kag/README.md) · [artemis-compat](https://github.com/2003SINGER/artemis-compat/blob/docs/portable-games/README.md)

## Windows 从这里开始 · KiriKiri

`dev/portable-kag` 用于桌面 KAG 实验。先确认游戏入口和插件清单。以入口为 `data.xp3` 的工程为例，下面是 macOS SDL2 宿主的参数形式，`ROOT` 指向单作目录。

```sh
krkrsdl2 "$ROOT/Game/data.xp3" "-datapath=$ROOT/Save/" -debugwin=no
```

Windows 先核对所用宿主的[启动参数解析](src/core/base/sdl2/SysInitImpl.cpp)和[特殊路径处理](src/core/environ/sdl2/ApplicationSpecialPath.h)，确认 `-datapath=` 作为一个参数传入并保留末尾分隔符。记录实际工程目录、`System.exePath` 和存档落点。Mac 的可执行文件位于 .app 内，脚本用该路径拼资源目录时应检查实际查找位置。

遇到“成员不存在”先找第一条异常和所需插件。`OPTION_ENABLE_PORTABLE_KAG` 是非 Windows 实验选项。旧版 FreeType 类型兼容属于编译修复，Windows DLL 也无法直接供 Mac 加载。单作脚本可参考 [X55 适配记录](https://github.com/2003SINGER/x55-krkr)，需验证 XP3 与外部资源的实际查找优先级。

## macOS 便携 KAG：野良 2 KR 版（2027-01-02）

`dev/portable-kag` 已在 macOS 上用**非 diag** 的 `krkrsdl2` 封装出可玩 App（位于游戏目录的 `【KR】野良与皇女与流浪猫之心2.app`），`diag` 的自动点击和截图代码没有进入 App。启动器按上方目录约定工作：App 父目录为根，`Game/` 原样保留，`Save/` 为存档，`Patches/common/` 放兼容脚本与由 PIMG/PSB 资源转出的 PNG。`Contents/Resources/init.tjs` 只加载 `-portable-assets` 下的 `kag.tjs`、`TextRenderBase.tjs`、`compat.tjs`，不扫描游戏目录中的其他脚本。

### macOS Metal 局部刷新黑块修复（P0）

正式 App 之前使用 12:48 构建的旧运行时，仍走“局部矩形更新”路径。现场复现与修复记录（2027-01-02）：

- 根因：`KRKRSDL2_RENDERER_FULL_UPDATES` 此前只在 `__linux__` 定义。SDL 规范规定 `SDL_RenderPresent` 之后 backbuffer 内容失效；macOS 的 Metal renderer 确实不保留上一帧。非 full 路径只在 dirty rect 恰好覆盖整个逻辑画面时才清屏，否则仅上传并绘制 dirty rect，下一帧的其余区域就会读到陈旧或全黑的 backbuffer。
- 证据：在隐藏窗口、强制真实窗口尺寸 1280×803（逻辑 1920×1080）下，用 `SDL_RenderReadPixels` 在 `SDL_RenderPresent` 前采样最终渲染目标，并保存同帧 CPU surface 作为对照。`diag`（修复前）在 224 帧里，帧 157、171、180、181、182 出现整行 1280 像素宽、9 像素高的纯黑带（输出 y=471–479），而 CPU surface 同一区域有正常画面；`diag-full`（同一源码定义 `KRKRSDL2_RENDERER_FULL_UPDATES`）在 221 帧里没有该黑带。两轮都覆盖标题、点击进入正文和正文推进。用户删除的原始五张截图无法复查；本次自动流程稳定复现的是同一 backbuffer 失效机制下的全宽黑带，截图中更大的底部缺口没有在本次 56 秒流程中逐一复现。
- 修复：将 `KRKRSDL2_RENDERER_FULL_UPDATES` 的启用条件扩展为 `__linux__ || __APPLE__`。full 路径每帧清空整个目标并绘制完整纹理；纹理本身跨帧保留最后一次局部上传的结果，因此不再依赖 Present 后 backbuffer 的内容。Linux 行为不变，其他平台未改动。
- 验证：重新构建**非 diag** 运行时时已移除所有 `KR_DIAG` / 自动点击 / 最终帧采样代码；`tests/portable-kag.py` 在 ON 构建与匹配的 OFF 构建上均通过。受“不要抢占前台焦点”的约束，全部对照测试均使用隐藏窗口，没有做受控的可见窗口/肉眼验收；正式 App 的实际显示与全屏/缩放路径仍待检查。

### 诊断模式、独立测试存档与 Launcher 参数（2027-01-02）

三个引擎统一的诊断约定如下（KiriKiri 实现于 `SysInitImpl.cpp`、`SDLApplication.cpp` 与 `tools/portable/Launcher.swift`）：

- 引擎参数 `--diagnostic` 必须与 `--test-save-dir DIR` 同时给出（`--test-save-dir=DIR` 也支持）；缺一、空路径或重复给目录会打印用法并以退出码 2 结束，不会启动游戏或创建存档。
- 诊断模式下窗口以 `SDL_WINDOW_HIDDEN` 创建，并设置 SDL 的 macOS 后台应用提示；`SetVisible`/`BringToFront` 不调用 show/raise/activate，也不会进入全屏。窗口仅存在于进程内用于渲染与脚本运行。所有存档/日志都改写到你给 `--test-save-dir` 的目录，正常的 `-datapath` 路径不会被创建或写入（已用“同时给普通 `-datapath` 和测试目录”的对照验证）。
- Launcher：
  - `--diagnostic` 固定使用游戏根目录的 `Save-test/`；执行的 argv 中 `-datapath` 也指向 `Save-test/`，并追加 `--diagnostic --test-save-dir=<root>/Save-test/`，普通 `Save/` 完全不参与。诊断运行只创建/检查 `Save-test/`。
  - `--check-paths` 只打印即将执行的 argv 并退出 0（不创建目录）；`--diagnostic --check-paths` 显示诊断 argv；`--help`/`-h` 打印用法并退出 0。
  - 未知参数与多余位置参数在创建目录、启动引擎或弹窗之前直接打印错误与用法，退出码 2；macOS 的 `-psn_*` 会被忽略。诊断/检查参数模式下的运行错误只写 stderr，不弹 NSAlert。正常双击启动仍使用 `Save/`。
- 示例（隐藏运行并只写测试档）：

```sh
ROOT=/path/to/游戏目录
"$ROOT/游戏.app/Contents/MacOS/Launcher" --diagnostic --check-paths
"$ROOT/游戏.app/Contents/MacOS/Launcher" --diagnostic   # 后台隐藏运行，终止后结束
# 或直接调用引擎（同样必须成对使用）：
"$ROOT/游戏.app/Contents/MacOS/krkrsdl2" "$ROOT/Game/data.xp3" \
  "-datapath=$ROOT/Save/" --diagnostic "--test-save-dir=$ROOT/Save-test/" -debugwin=no ...
```

构建（macOS）：

```sh
# 从仓库根目录构建，按本机布局调整相邻仓库和构建目录。
B=../games/TEMP/portable
cmake -S . -B "$B/kag-on" \
  -DOPTION_ENABLE_PORTABLE_KAG=ON \
  -DARTEMIS_PSB_ROOT="$PWD/../artemis-compat/src"
cmake --build "$B/kag-on" --target krkrsdl2 -j6
```

打包时把 [init.tjs](tools/portable/init.tjs) 放进 App 的 `Contents/Resources/`，签名前核对脚本加载顺序。默认关闭控制台文件日志。诊断时使用独立存档目录。正式启动器在带空格的目录中通过中文标题截图验收。诊断版另测了设置、正文、PSB 场景、WebP、立绘、快速存读档以及 BGM、音效和语音的解码打开。听感和全路线尚未验收。2027-01-02 修复 Metal 局部刷新黑块后，已用非 diag 构建替换正式 App 的 `Contents/MacOS/krkrsdl2`。

首章角色 010 的基础图和编号表情已加载，观察到 000、010、090 切换。该版本的 `fgimage.xp3` 里以 `_1m.` 或 `_2a.` 命名的 24 个附加层都属于角色 011。010 的同名请求由游戏捕获，保留原处理，避免误用其他角色的图层。系统语音表偶有查找警告。

[macOS 对照测试](.github/workflows/portable-kag.yml) 在同一份源码上分别设置 `OPTION_ENABLE_PORTABLE_KAG=ON` 和 `OFF`，关闭 App bundle，使用独立构建目录。运行 `python3 tests/portable-kag.py build-ON/krkrsdl2 build-OFF/krkrsdl2`。测试使用临时样例，覆盖启动顺序、脚本接口、存档写入和关闭时的隔离。CI 无需游戏资源或 Artemis，PSB 场景需在本地另测。

为 macOS 便携 KAG 增加的通用内容：

- `src/core/environ/sdl2/PortablePsb.cpp`：可选读取 PSB 场景数据（`-DARTEMIS_PSB_ROOT` 启用）。
- `src/core/environ/sdl2/PortableWebP.cpp`：macOS 用系统 ImageIO 解码扩展名为 `.png` 的 WebP；仅覆盖 `.png` 加载器并在内容为 WebP 时分派，普通 PNG 仍走原加载器。
- `src/plugins/portable-opus.cpp`：内置 Opus 解码器同时接受 `.ogg`（本作音频扩展名与编码不一致）。
- `src/core/environ/sdl2/PortableScripts.cpp`：补齐 scriptsEx 的 `Scripts.isNullContext` / `Scripts.getObjectContext` 与 `Storages.dirlist` / `Storages.isExistentDirectory`。
- `tools/portable/TextRenderBase.tjs`：为游戏自带的 `TextRender.tjs` 提供 TJS 版排版/计时/链接基类，替代 Windows 的 `textrender.dll`。
- `tools/portable/kag.tjs`：CSVParser、Scripts、字体及上述脚本接口的便携补丁。
- `tools/portable/Launcher.swift`：只调用显式传入的 init/patch 和 `Patches/common` 资源的本地启动器。

### 许可证注意

- 启用 `ARTEMIS_PSB_ROOT` 会把 [artemis-compat](../artemis-compat)（**GPL-3.0**）的 `pack/psb.cpp` 编入可执行文件；此时分发包含该解析器的 App 必须按 GPL-3.0 履行源码提供等义务。若要以本仓库的 MIT 许可分发，请不要启用这个可选 PSB 依赖，或改用许可兼容的 PSB 读取器。
- 其余改动为 MIT 许可；`tools/portable/TextRenderBase.tjs` 是独立 TJS 实现，参考了公开的 TextRender 格式文档与 [3c1u/TextRender](https://github.com/3c1u/TextRender)（MIT/Apache-2.0），详见 `tools/portable/THIRD_PARTY_NOTICES.md`。
- 系统 ImageIO、CoreGraphics、CoreFoundation 是 macOS 系统框架，不随仓库分发。没有引入 wuvorbis（本作音频实际为 Opus，直接使用 `external/krkrz` 内置 Opus 解码器）。

## 便携游戏目录

每款游戏独立一个目录。以下是三端共用的目标布局，只放实际用到的启动器和补丁层。

```text
游戏名/
├── Game/              原版完整目录，保留原 EXE、插件和资源的相对位置
├── Save/              玩家存档，升级和回滚时保留
├── Patches/           可选，按游戏版本维护
│   ├── common/        多端共用
│   ├── windows/       Windows
│   ├── macos/         macOS
│   └── linux/x55/     X55 专用
├── 游戏名.exe          Windows 便携启动器（规划）
├── 游戏名.app          macOS 启动器
└── 游戏名.sh           X55 启动脚本
```

**Windows 接入**　已有相同版本的原版时，把完整原版放在 `Game/`，只需另外部署对应运行时、启动器和适用补丁。首次迁移先备份旧档，在副本上验证读写。直接打开 `Game/` 里的原 EXE 仍遵循原存档规则。不同运行时互读验证通过后再共用 `Save/`，否则分子目录隔离。避免多端同时写档。

### 谁加载补丁

**以下是约定，自动加载尚未实现。** 三端启动器都可以调度补丁。以启动器自身所在目录为根（macOS 取 .app 的父目录），用绝对路径逐项传参，支持中文和空格。Windows 可从 `GetModuleFileNameW` 取得启动器路径，避免依赖快捷方式的工作目录。

1. 启动器检查游戏版本、引擎构建和所需能力。按明确列出的补丁及顺序选择 `common`，再选当前平台，最后选设备。X55 依次使用 `common → linux → linux/x55`，普通 Linux 跳过最后一层。只加载声明的文件，禁止路径越界和自动执行目录里的程序。
2. 引擎通过已有参数或资源查找接口读取选中的文件。同一资源由后层覆盖前层，同层冲突要明确顺序。未覆盖的资源回到 `Game/`。缺少必需补丁、版本不符或宿主无法加载时，报出具体原因并停止。可选项跳过时记录原因。
3. 每款游戏记录可复现的组合，包括原版版本、引擎提交、补丁版本和顺序。启动日志列出实际生效的层和存档路径。排错时先用测试档禁用全部补丁，再逐层启用。回滚时恢复匹配的运行时和补丁组合，保留玩家档。

**从 X55 迁移**　逐条检查现有脚本。编译依赖、缺失的引擎接口和通用读档修复进引擎仓库，重新构建对应平台。单作脚本或资源修正放该作补丁层，按键和性能参数留在启动器。先验证共用修正，再为确实有差异的平台加覆盖。仓库只提交代码、说明和可分发的测试样例。

**验收**　从其他工作目录启动，检查标题、对话推进、存档、退出重开和读档。再把整个目录移到带空格的中文路径重复测试，核对 `Game/` 没有新增写入。跨端验证用存档副本做 A 存 → B 读写 → A 再读。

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
