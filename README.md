# AXIOM // FOLD（公理折叠）

> 面向 **TrimUI Brick Pro（Allwinner A133P + PowerVR GE8300）** 原生打造的自研非欧几里得空间渲染引擎 **`AxiomEngine`** 与第一人称几何解谜游戏（浙江大学 2026 学年《计算机图形学》课程项目三）。

默认入口是异常塔的「子午台」。从海上的长坡下来，试着走到缺口日晷的另一边。可以绕楼、进去看、留下东西再回来。没有 HUD、文字、准星或通关字幕。新版尚待真人试玩，掌机原生分辨率下 60 FPS 仍待测量。

---

## 核心文档导航

- **[NEXT_SESSION.md](NEXT_SESSION.md)** 是唯一交接入口，记录当前实现、验证范围和待讨论的问题。
- [AGENTS.md](AGENTS.md) 说明协作方式、工程约束、提交前验证和署名规则。
- [GAME_DESIGN.md](GAME_DESIGN.md) 记录试玩后确认的体验原则、原型差距和待探索的空间谜题。
- [ARCHITECTURE.md](ARCHITECTURE.md) 说明课程要求、引擎分层、空间一致性与掌机性能假设。
- [RESEARCH.md](RESEARCH.md) 收录数学推导、论文出处与算法实现思路。

---

## 本地开发

桌面构建和测试无需掌机，也无需交叉编译工具链。仓库包含 TG4040 固件 `1.1.2` 的相关头文件和符号清单。准备好依赖与工具链后，交叉编译和打包也可离线完成。

### 1. 准备交叉编译工具链（仅构建掌机版时需要）

```sh
python3 scripts/setup-toolchain.py
```
> 首次获取 **Zig 0.14.1** 可能需要联网。脚本可复用本地缓存，并依据仓库符号清单在 `sysroots/tg4040-device/` 下生成 `libSDL2` / `libGLESv2` / `libEGL` 链接桩库。

### 2. 桌面端构建、单元测试与运行

确保主机已安装 `cmake`、`ninja` 以及开发库 `sdl2`、`glesv2`（Arch Linux: `sudo pacman -S cmake ninja sdl2 mesa`；Ubuntu: `sudo apt install cmake ninja-build libsdl2-dev libgles2-mesa-dev`）：

```sh
cmake --preset desktop-debug
cmake --build --preset desktop-debug
ctest --preset desktop-debug --output-on-failure

# 启动桌面版（1024x768 4:3 同比例窗口，使用本机 OpenGL ES 驱动）
./build/desktop-debug/axiomfold
```

日常游玩建议用 `desktop-release` 替换上述预设和路径中的 `desktop-debug`。从仓库根目录无参数启动 `./build/desktop-release/axiomfold`。需要静音时加 `--mute`。

**新版《蚀·落款》** 用 `./build/desktop-release/axiomfold --eclipse-walk` 进入，需 GLES 3。从白塔檐下出发。WASD 走，Shift 慢走，鼠标或方向键看。抵住可动的门面继续走能施力。近旁也可按住 F 或鼠标左键开，右键合，松开停。V 或 `]` 换画法，`[` 反向切。R 复位，F12 截图，Esc 退出，可加 `--mute`。[初玩页](build/crossing/index.html)只展示出发处。保留下方入口用于对照。

**独立环程《蚀·落款》** 用 `./build/desktop-release/axiomfold --eclipse` 进入，需 GLES 3。WASD 走，Shift 慢走，鼠标或方向键环顾。方门旁按住 F 或鼠标左键推开，按住右键合上，松手保留角度。V 或 `]` 依次看共景、套色版画、夜色金线、朱黑剪影，`[` 反向切。R 回出生点并关门，F12 截图，Esc 退出。可加 `--mute`。初玩建议先自己绕一圈。[分镜对照](build/signature/index.html)和[步行记录](build/signature/README.md)含剧透。

下面是默认入口「子午台」的操作。

| 动作 | 键鼠 | SDL 手柄映射 |
| --- | --- | --- |
| 走动、环顾、跳跃 | WASD、鼠标、空格 | 左摇杆、右摇杆、B |
| 抓住视野中央附近有反应的东西，松开即放下 | 按住左键或 F | 按住 R1 或 A |
| 拉近、推远 | Q、E 或滚轮，也可用下、上 | 方向键下、上或 L2、R2 |
| 绕抓点水平转动 | Z、C 或左、右 | 方向键左、右 |
| 保持当前高度搬运，仍能低头看 | 同时按住右键 | 同时按住 X 或 L1 |
| 回到上次抓取前，最多 16 次 | Backspace | Select + B |
| 重开、退出 | R、Esc | Select + Y、Select + Start |

拿起时铜件变亮，碰到阻碍转橙。转身时物体会随抓点移动，朝向由你单独控制。遇到遮挡别急着再推，先侧走或看一眼卡在哪里。意外脱手后需要重新按下。手柄手感待实测。

V 或 F3 切换建筑线稿。F1 或 Tab 进出造物台，右键取景，F12 截图（造物台下同时导出 OBJ/MTL）。本机[窗口截图](build/meridian/window/)和[完整走法与输入记录](build/meridian/walk/)随构建目录清理，后者含剧透。复现方式见[交接](NEXT_SESSION.md)。

历史入口 `--solstice` 可玩 12 月 10 日的环庭，按住铜柄侧移或转身拉开栅扇。`--level 1`、`--level 2` 保留旧序幕的提示、强制透视和关卡判定，该入口内可按 1、2 换关。这些入口共用当前引擎。

### 3. 本地交叉编译与打包

日常桌面迭代执行上节的构建与测试即可。平台接口、依赖或打包输入变化时，以及准备掌机里程碑时，再执行相应的离线检查。

```sh
# 交叉编译 AArch64 Release 可执行文件
cmake --preset trimui-release
cmake --build --preset trimui-release

# 只检查本地输入、文件清单和哈希，不生成发布包
python3 scripts/package-app.py --version 0.1.0 --dry-run

# 需要发布包时再执行。会重建同版本的 dist/axiomfold/0.1.0 目录
python3 scripts/package-app.py --version 0.1.0
```

### 4. 可选的真机预检与部署

当前通过 WiFi 局域网连接掌机。部署脚本使用系统 SSH，默认别名为 `trimui`。掌机开机后，先核实别名指向当前设备，且能在局域网内非交互登录。脚本使用 `BatchMode=yes`，无需把地址或凭据写入仓库。

**以下预检会连接掌机。** 它需要已有发布包，会检查远端挂载、目录和剩余空间，不发布文件。掌机关机时跳过。

```sh
python3 scripts/deploy-app.py --host trimui --package dist/axiomfold/0.1.0 --target-root /mnt/SDCARD/Apps --app-name AxiomFold --dry-run
```

确认需要部署且预检通过后，去掉 `--dry-run` 才会上传、校验并发布。已有应用目录会保留为备份，本地回执在 `.cache/deploy-logs/`。要验证操作、画面和帧率，还需在掌机上启动游戏、实际游玩并记录测量条件。
