# AXIOM // FOLD（公理折叠）

> 面向 **TrimUI Brick Pro（Allwinner A133P + PowerVR GE8300）** 原生打造的自研非欧几里得空间渲染引擎 **`AxiomEngine`** 与第一人称几何解谜游戏（浙江大学 2026 学年《计算机图形学》课程项目三）。

当《Superliminal》的**视网膜强迫透视缩放**，遇上《Antichamber》的**非平凡流形传送门、莫比乌斯手性回廊**与《Hyperbolica》的**双曲 $\mathbb{H}^3$ / 超球 $\mathbb{S}^3$ 连续弯曲宇宙**——在一个统一的凯莱-克莱因四维齐次光栅化引擎中，以掌机原生 `1024×768 @ 60 FPS` 探索欧几里得第五公设崩塌后的世界。

---

## 核心文档导航

- **[GAME_DESIGN.md](GAME_DESIGN.md)** —— 五大标志性解谜机制、序幕+四幕共 12 关详细关卡蓝图、掌机操控与「公理造物台」交互设计、5 分钟答辩黄金演示动线。
- **[ARCHITECTURE.md](ARCHITECTURE.md)** —— 引擎分层架构、C++17 核心数据结构契约、PowerVR GE8300 七条 TBDR 硬件优化红线、双人零冲突并行分工。
- **[RESEARCH.md](RESEARCH.md)** —— 核心学术论文（Weeks 2002、Kim et al. SIGGRAPH 2022、Lengyel 2005、Szirmay-Kalos 2022、Gunn 2011、Kopczyński 2022 等）精确到章节与公式的落地指南。
- **[AGENTS.md](AGENTS.md)** —— 双人团队 + AI Agent 协同开发规范、构建验证清单与 Git 签名约定。

---

## 快速上手（双人协作零配置开箱）

仓库内已包含面向 TrimUI Brick Pro（TG4040 固件 `1.1.2`，`aarch64-linux-gnu.2.33`）的全套开源头文件与精确导出符号表，无需连接真机即可在任意组员电脑上完成桌面开发与 AArch64 交叉编译校验。

### 1. 初始化交叉编译工具链与链接 Sysroot（首次克隆执行一次）

```sh
python3 scripts/setup-toolchain.py
```
> 自动检测并拉取（或复用本地缓存的）**Zig 0.14.1** 编译器，并在 `sysroots/tg4040-device/` 下合成与实机固件 100% 符号一致的 `libSDL2` / `libGLESv2` / `libEGL` 链接桩库。

### 2. 桌面端构建、单元测试与运行

确保主机已安装 `cmake`、`ninja` 以及开发库 `sdl2`、`glesv2`（Arch Linux: `sudo pacman -S cmake ninja sdl2 mesa`；Ubuntu: `sudo apt install cmake ninja-build libsdl2-dev libgles2-mesa-dev`）：

```sh
cmake --preset desktop-debug
cmake --build --preset desktop-debug
ctest --preset desktop-debug --output-on-failure

# 启动桌面版（1024x768 4:3 同比例窗口，运行与掌机一致的 OpenGL ES 上下文）
./build/desktop-debug/axiomfold
```

### 3. TrimUI Brick Pro 掌机交叉编译、打包与原子化部署

```sh
# 交叉编译 AArch64 Release 可执行文件
cmake --preset trimui-release
cmake --build --preset trimui-release

# 生成带 SHA-256 校验清单的发布包 dist/axiomfold/0.1.0
python3 scripts/package-app.py --version 0.1.0

# 连接掌机 SSH（Host: trimui）先执行只读预检，确认无误后去掉 --dry-run 原子发布至 TF 卡
python3 scripts/deploy-app.py --host trimui --package dist/axiomfold/0.1.0 --target-root /mnt/SDCARD/Apps --app-name AxiomFold --dry-run
```
