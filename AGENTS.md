# AGENTS.md · 双人与 AI 协同开发宪章

本仓库由 **2 名开发者及其 AI 编程助手**协同开发，目标平台为 **TrimUI Brick Pro（Allwinner A133P + PowerVR Rogue GE8300，`1024×768@60Hz`）** 与 **Linux 桌面开发端**。任何进入本仓库工作的开发者或 AI Agent 在修改代码前必须通读并遵守以下硬性规范。

---

## 1. 权威设计文档索引

动手编码前，先核对对应规范文档，切勿凭空臆造接口或数学符号：

- **引擎模块边界、核心数据结构与双人分工**：[ARCHITECTURE.md](ARCHITECTURE.md)
- **核心数学公式、论文对应章节与算法实现细节**：[RESEARCH.md](RESEARCH.md)
- **五大解谜机制、12 关蓝图、掌机键位与造物台交互**：[GAME_DESIGN.md](GAME_DESIGN.md)

---

## 2. 不可逾越的技术红线（Iron Laws）

1. **禁止引入现成游戏引擎或 CSG 库**：
   严禁引入 Godot、Unity、Irrlicht、Raylib、bgfx、CGAL、Assimp 等重型框架。平台层仅链接 `SDL2` 与 `GLESv2`（导出至 ES 3.2 符号）；所有几何建模、OBJ/MTL 导入导出、NURBS 求值、流形图、渲染管线与碰撞求解必须保持自研清晰可读，确保团队成员可向课程教师逐行解释原理。
2. **PowerVR Rogue GE8300 TBDR 性能死线**：
   - **禁止多层离屏 FBO（RTT）递归渲染传送门**：主门洞渲染必须走默认帧缓冲内的 **Single-FBO Stencil + Scissor + Lengyel Oblique Near-Plane** 路径。
   - **禁止在不透明几何体片元着色器中使用 `discard` 或写入 `gl_FragDepth`**：必须 100% 保持 PowerVR 硬件隐面消除（HSR）处于激活状态。
   - **帧末必须调用 `glInvalidateFramebuffer`** 丢弃默认帧缓冲或离屏缓冲中不再需要的 `DEPTH` 与 `STENCIL` 附件，杜绝无谓的外部内存写回。
3. **非欧几何数学一致性**：
   - 右手坐标系（`+X` 右、`+Y` 上、`-Z` 相机前向），列主序 `Mat4`。
   - 统一使用 `engine/math/CayleyKlein.h` 中的度规 $M_K = \operatorname{diag}(K, K, K, 1)$ 与无奇点广义函数 `(c_k, s_k, sinc_k)`，禁止写仅对 $K=-1$ 或 $K=+1$ 生效且在 $K \to 0$ 时除零崩溃的硬编码公式。
   - 穿过 `chiralityFlip == -1`（莫比乌斯镜像门）时，必须同步累乘 `parity` 并翻转 `glFrontFace(GL_CCW / GL_CW)`。
4. **干净的仓库卫生**：
   - 严禁将 `build/`、`dist/`、`.cache/`、`toolchains/zig-*/`、`sysroots/` 或大于 5 MB 的二进制资产提交进 Git。
   - 跨平台工具链通过 `python3 scripts/setup-toolchain.py` 一键生成。

---

## 3. 模块所有权与防冲突规则

- **开发者 A 领地**：`engine/platform/`、`engine/math/`、`engine/render/`、`assets/shaders/`、`cmake/`、`scripts/`。
- **开发者 B 领地**：`engine/geometry/`、`engine/io/`、`engine/world/`、`engine/spatial/`、`game/`。
- 如需修改跨领地公共接口（主要是 `engine/world/WorldState.h` 或 `engine/math/CayleyKlein.h`），优先只做向后兼容的增量扩展，并补齐 `tests/` 下的纯 CPU 单元测试。

---

## 4. 每次提交前的强制验证清单

在创建 Git 提交前，必须确保以下三步全部零警告通过：

```sh
# 1. 桌面端构建与数学/几何/物理单元测试
cmake --preset desktop-debug
cmake --build --preset desktop-debug
ctest --preset desktop-debug --output-on-failure

# 2. TrimUI Brick Pro (AArch64 glibc 2.33) 交叉编译与符号链接校验
cmake --preset trimui-release
cmake --build --preset trimui-release

# 3. 打包清单预检（如有实机 SSH 连接可追加 deploy-app.py --dry-run）
python3 scripts/package-app.py --version 0.1.0 --dry-run
```

## 5. Git 与签名规范

- 提交信息采用清晰的英文或中文 Conventional Commits 风格（如 `feat(math): ...`, `feat(render): ...`, `docs: ...`）。
- 启用 GPG 签名（`git commit -S`），并在 AI 协同完成的提交末尾附带共同署名：
  `Co-Authored-By: Gemini 4 Carbon <noreply@google.com>`
