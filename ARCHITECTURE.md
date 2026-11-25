# AXIOM // FOLD · 图形引擎架构与模块工程规范

本文档确立 **`AxiomEngine`** 自研非欧几里得图形引擎与 **《AXIOM // FOLD》** 游戏层的完整工程边界、数据结构契约、PowerVR GE8300 硬件级优化准则及双人并行开发分工。配套学术推导见 [RESEARCH.md](RESEARCH.md)，玩法与关卡设计见 [GAME_DESIGN.md](GAME_DESIGN.md)。

---

## 1. 核心架构原则

1. **零外部引擎依赖（100% 自研图形内核）**：严格遵守课程约束，不使用任何开源/商业游戏引擎或现成 CSG 引擎。平台层仅使用固件原生 **SDL 2.30.8**（窗口、输入、音频、时钟）与 **OpenGL ES 3.0 / 2.0**（直接调用 `libGLESv2.so.2` GPU 接口）；图像编解码仅在需要时引入单头文件 `stb_image / stb_image_write`。数学、几何建模、OBJ/MTL 双向编解码、NURBS 求值、流形空间图、可见性裁剪、渲染器与物理碰撞**全部自主实现**。
2. **分段常曲率多胞体流形统一抽象（Unified Piecewise Constant-Curvature Manifold）**：将“拓扑传送门”、“非等距缩放门”、“莫比乌斯手性镜像门”与“双曲 $\mathbb{H}^3$ / 超球 $\mathbb{S}^3$ 内蕴弯曲空间”统一收敛于同一个 **`(CellId, ManifoldFrame4x4)`** 图结构与同一套 **Cayley-Klein 4×4 顶点着色器光栅管线**，拒绝为不同玩法堆砌互不兼容的特判补丁。
3. **PowerVR Rogue GE8300 TBDR 硬件亲和优先**：针对实机 `4× Cortex-A53 + PowerVR GE8300 + 1024×768@60Hz` 窄带宽特征，以**单帧缓冲（Single-FBO）模板+裁剪框递归**、**零 `discard` 斜近裁面保全硬件 HSR** 及**帧末丢弃片上深度模板附件（`glInvalidateFramebuffer`）**作为不可动摇的渲染基线。
4. **效果驱动引擎演进 + 内置造物台（Game-First + In-World Architect Overlay）**：主可执行程序 `axiomfold` 同时承载完整解谜流程与按 `SELECT + L1`（桌面 `F1`）呼出的**「公理造物台」**，在同一套运行时内自然覆盖建模、OBJ 导入导出、材质/光源实时编辑、Orbit/Pan/ZoomToFit 漫游与多帧动画截图。

---

## 2. 目录分层、模块职责与依赖契约

依赖方向严格遵循单向有向无环图：**`apps → game → engine`**；`engine` 内部遵循 **`render / spatial → world → geometry / io → math → platform`**，严禁 `engine` 反向引用任何 `game` 头文件。

```text
AXIOMFOLD/
├── CMakeLists.txt                  # 统一构建定义：axiom_engine, axiom_game, axiomfold, 单元测试集
├── CMakePresets.json               # desktop-debug / desktop-release / trimui-release 三套标准预设
├── cmake/                          # Zig 0.14.1 -> aarch64-linux-gnu.2.33 交叉编译工具链定义
├── toolchains/tg4040-abi/          # 入库版本控制的开源 GLES/EGL/SDL2 头文件与 TG4040 精确符号清单
├── scripts/                        # setup-toolchain.py / package-app.py / deploy-app.py
├── package/                        # TrimUI Brick Pro 应用菜单描述 config.json 与启动器 launch.sh
├── engine/
│   ├── platform/                   # [M-Platform] SDL2 窗口、GLES3/2 上下文、双摇杆/按键映射、音频、RGB 灯环接口
│   ├── math/                       # [M-Math] Vec/Mat/Quat、Cayley-Klein 连续曲率算子、M_K 正交化、斜视锥裁剪矩阵
│   ├── geometry/                   # [M-Geom] 6 类基本体素、NURBS 曲面求值器、测地线自动细分器、墙-门-窗拓扑开洞器
│   ├── io/                         # [M-IO] 零依赖 Wavefront OBJ+MTL 双向导入导出器、JSON 关卡加载、PNG 帧缓冲截图
│   ├── world/                      # [M-World] 权威场景状态：Cell 曲率、实体池、材质参数、光源组件、关键帧/轨迹动画
│   ├── spatial/                    # [M-Spatial] 多胞体门邻接图、跨界测地线射线查询、跨门扫掠胶囊体碰撞、视网膜缩放落点
│   └── render/                     # [M-Render] VAO/VBO/Shader 管理、Single-FBO Stencil 门递归、跨门光照与 Shadow Map、线框/HUD
├── game/
│   ├── player/                     # [G-Player] 第一人称非欧控制器（自适应尺度/手性/曲率）与 Orbit/Pan/ZoomToFit 审视相机
│   ├── mechanics/                  # [G-Mech] 强迫透视抓取器、视线坍缩检测器、曲率调谐器、测地线激光与手性棱镜锁
│   ├── workshop/                   # [G-Workshop] 内置「公理造物台」交互层（体素/NURBS 生成、材质光源滑块、OBJ 导出、遥测面板）
│   └── levels/                     # [G-Levels] 序幕 + 四幕 12 关程序化/数据驱动装配器与进度存档管理
├── apps/
│   └── axiom_fold/                 # 主程序入口 main.cpp、固定步长模拟与可变帧率渲染主循环
├── assets/                         # GLSL ES 着色器、关卡描述 JSON、示例 OBJ 模型、点阵/SDF 字库与合成音效参数
└── tests/                          # 纯 CPU 确定性单元测试（数学不变量、OBJ 往返一致性、跨门射线与碰撞回归测试）
```

### 模块接口与所有权速查表

| 模块 ID | 核心头文件（规划） | 唯一职责与边界约束 |
| :--- | :--- | :--- |
| **`M-Math`** | `engine/math/CayleyKlein.h`<br/>`engine/math/LinearAlgebra.h` | 定义右手系（`+X` 右、`+Y` 上、`-Z` 观察前方）、列主序 `Mat4`、广义三角函数 `(c_k, s_k, sinc_k)`、指数映射 $\Phi_K$、测地平移 $T_K(\mathbf{u}, d)$、统一投影 $P_K$ 与 Lengyel 斜近裁面修正。**纯值类型无状态，CPU 侧标架运算用 `double`，输出渲染矩阵用 `float`。** |
| **`M-Geom`** | `engine/geometry/Primitives.h`<br/>`engine/geometry/NurbsSurface.h`<br/>`engine/geometry/ArchBuilder.h`<br/>`engine/geometry/GeodesicTess.h` | 输出统一 CPU 网格结构 `MeshData`（含位置、切空间法线/切线、UV、预计算顶点 Cavity AO）。负责立方体/球/圆柱/圆锥/多面棱柱/多面棱台、Cox-de Boor NURBS 曲面、2.5D 墙体门窗开洞剖分及面向 $|K|>0$ 的最大边长阈值细分。 |
| **`M-IO`** | `engine/io/ObjCodec.h`<br/>`engine/io/SceneSerializer.h`<br/>`engine/io/Screenshot.h` | 手写 `.obj + .mtl` 导入与导出（支持多子网格与材质绑定，零第三方模型库依赖）；场景 JSON 读写；`glReadPixels` 垂直翻转并编码输出 PNG。 |
| **`M-World`** | `engine/world/WorldState.h`<br/>`engine/world/Animation.h` | 持有所有 `Cell`、`Entity`、`PortalEdge`、`Material`、`Light` 的紧凑句柄池（Flat Generational Arena）。每模拟步统一提交状态变更，供 `spatial` 与 `render` 只读消费。 |
| **`M-Spatial`** | `engine/spatial/ManifoldGraph.h`<br/>`engine/spatial/GeodesicRay.h`<br/>`engine/spatial/PortalSweep.h` | 执行跨多层 Portal 及常曲率空间的精确射线投射（返回命中实体、测地总弧长 $d$、累积尺度 $S$ 与累积手性 $\sigma$）；执行跨门洞双侧几何联合裁剪的胶囊体扫掠碰撞与贴墙滑动。 |
| **`M-Render`** | `engine/render/GlesRenderer.h`<br/>`engine/render/PortalPass.h` | **唯一允许调用 `GLES3/gl3.h` 的模块。** 负责可见门树裁剪、Single-FBO Stencil 递归绘制、$\mathbb{S}^3$ 对跖双通道叠加、跨门虚拟光源与单张 `512×512` 深度阴影图、程序化等距网格着色器与调试线框/HUD。 |
| **`G-Player / Mech`** | `game/player/PlayerController.h`<br/>`game/mechanics/PerspectiveGrab.h`<br/>`game/mechanics/CurvatureDial.h` | 将双摇杆与肩键输入转化为移动意图、强迫透视缩放计算（$s' = s \cdot s_K(d')/s_K(d)$）、视线锁死拓扑切换及激光机关逻辑。 |
| **`G-Workshop`** | `game/workshop/ArchitectOverlay.h` | 掌机/桌面通用的轻量级即时模式叠层 UI：一键切入 Orbit/Pan/ZoomToFit 相机，现场增删体素/NURBS/门窗、实时拖动材质与光源滑块、回放多帧动画并触发 OBJ 导出。 |

---

## 3. 核心数据结构契约（C++17 权威定义）

以下契约是引擎各模块与双人协作的锚点，所有空间计算围绕它们展开：

```cpp
namespace axiom {

using CellId   = uint32_t;
using EntityId = uint32_t;
using PortalId = uint32_t;

// 空间单元：既可是 K=0 的欧氏房间，也可是 K<0 双曲厅或 K>0 超球神龛
struct Cell {
    CellId id;
    double curvatureK = 0.0;          // 连续曲率参数 K ∈ [-1.5, +1.5]，K=0 为标准欧氏空间
    Vec3f ambientColor{0.14f, 0.16f, 0.20f};
    Vec3f fogColor{0.06f, 0.07f, 0.09f};
    float fogDensity = 0.04f;
    std::vector<PortalId> outgoingPortals;
    std::vector<EntityId> entities;
};

// 实体在流形中的权威位姿：归属单元 + M_K 正交标架 + 局部均匀尺度 + 手性奇偶位
struct ManifoldPose {
    CellId cell = 0;
    Mat4d frame = Mat4d::identity();  // 满足 frame^T * M_K * frame = M_K，第 4 列为齐次位置 p ∈ M_K
    double uniformScale = 1.0;        // 经非等距缩放门或强迫透视改变后的物理尺度 s > 0
    int parity = +1;                  // +1 正常右手系，-1 经莫比乌斯镜像门翻转后的左手系
};

// 有向流形门连接边：T_src_from_dst 将目标单元局部坐标映射到源单元局部坐标
struct PortalEdge {
    PortalId id;
    PortalId twinId;                  // 反向配对边 ID（单向门可为 INVALID_ID）
    CellId srcCell;
    CellId dstCell;
    Mat4d srcFrame;                   // 源门框在 srcCell 中的标架 A（局部 +Z 朝门内法向，XY 为门面）
    Mat4d dstFrame;                   // 目标门框在 dstCell 中的标架 B
    Mat4d dstToSrcMatrix;             // 预计算跨界矩阵，用于虚拟相机 V_next = V_curr * dstToSrcMatrix
    Vec2f halfExtents{1.0f, 1.5f};    // 矩形/拱形开口局部半宽高，附精确凸多边形顶点集用于裁剪
    double scaleRatio = 1.0;          // 穿过该门时施加的尺度倍率 s
    int chiralityFlip = +1;           // +1 保向门，-1 莫比乌斯镜像翻转门
    bool active = true;               // 可由「视线坍缩机关」在运行时动态开关或改接 dstCell
};

} // namespace axiom
```

---

## 4. PowerVR Rogue GE8300 渲染管线与七条优化红线

TrimUI Brick Pro 的 GPU 为 **PowerVR Rogue GE8300**（`1024×768@60Hz`，共享 `998 MB` LPDDR3）。任何提交到 `engine/render` 的代码必须遵守以下硬件铁律：

1. **红线 1 — 严禁使用多层离屏 RTT 渲染常规传送门**：
   所有可见传送门必须在默认帧缓冲的**同一个 Render Pass** 内通过 `GL_DEPTH24_STENCIL8` 模板递归完成，确保片上 Tile SRAM 不发生中途 DRAM 写回。
2. **红线 2 — 严禁在不透明几何体的 Fragment Shader 中使用 `discard` 或写 `gl_FragDepth`**：
   这两项操作会强制关闭 PowerVR 硬件 **HSR（Hidden Surface Removal）** 导致像素填充率暴跌。门平面裁剪一律采用 **Lengyel 齐次斜视锥近裁面矩阵修正**在顶点裁剪阶段完成；弯曲空间深度直接依赖 `P_K` 齐次线性单调深度，绝不逐像素改写深度。
3. **红线 3 — 帧末显式丢弃片上深度与模板附件**：
   在每帧主渲染结束、调用 `SDL_GL_SwapWindow` **之前**，在 OpenGL ES 3.0 上下文调用：
   ```cpp
   const GLenum attachments[2] = {GL_DEPTH_ATTACHMENT, GL_STENCIL_ATTACHMENT};
   glInvalidateFramebuffer(GL_FRAMEBUFFER, 2, attachments); // 默认 FBO 使用 GL_DEPTH / GL_STENCIL
   ```
   告知 TBDR 驱动无需将 `1024×768×4B` 的深度模板缓冲刷回主存，立省约 **`180 MB/s`** 内存写带宽！
4. **红线 4 — 紧包围盒 `glScissor` + 递归预算门控**：
   每层子门投影到屏幕求二维 AABB 并与父级裁剪框取交集调用 `glScissor`。交集面积 `< 16 px²` 立即剪枝；掌机默认最大递归深度 `maxPortalDepth = 3`（周期天井/镜廊特写关上限 `4`），超限门面直接绘制目标房间雾色封底。
5. **红线 5 — 片上门框多边形深度重置（零中途 `glClear`）**：
   深入 `d+1` 层前，以 `glStencilFunc(GL_EQUAL, d+1, 0xFF)`、`glDepthFunc(GL_ALWAYS)`、`glColorMask(0,0,0,0)` 绘制门面多边形并令顶点输出 `z_ndc = +1.0`，纯在 Tile 寄存器内清空门洞深度；退栈回 `d` 层时再绘一次门面多边形写回真实父级深度并 `GL_DECR` 恢复模板值。
6. **红线 6 — 双曲大坐标单元重归零（Chart Rebasing）**：
   当双曲空间（$K < 0$）内的实体距所属单元原点测地距离 $d > 2.5$（即 $w = \cosh(\sqrt{-K}d) > 6.1$）且跨越邻接单元边界面时，立即将其 `frame` 左乘跨界等距矩阵重归零到新单元中心附近，彻底杜绝 `float32` 顶点上传时的指数精度丢失。
7. **红线 7 — 同屏批次与阴影预算硬指标**：
   - 全场景（含所有可见递归门内副本）每帧总 Draw Call **`≤ 120`**，提交总三角形数 **`≤ 80,000`**；
   - 实时阴影仅对当前激活的 1 盏主焦点光源启用单张 `512×512` 深度纹理（`GL_DEPTH_COMPONENT16` + 硬件/2-tap PCF），其余静态房间立体感由构建期计算的**顶点转角环境光遮蔽（Cavity Vertex AO）**与解析等距网格着色器承担。

---

## 5. 主循环时序与确定性模拟步

```text
while (running) {
    1. Platform::PollEvents()          // 采集双霍尔摇杆、按键、窗口尺寸与热键（FN+R1 截图、SELECT+L1 造物台）
    2. while (accumulator >= dt_fixed = 1/60s) {
           Player::StepIntent()        // 处理移动、视角、视线锁定、L2/R2 曲率平滑插值
           Mechanics::StepWorld()      // 更新强迫透视抓持尺度、激光测地线求交、动态拓扑门开关、关键帧动画
           Spatial::ResolveSweeps()    // 跨门扫掠胶囊体碰撞响应 + 单元过界归属切换 + M_K 正交化防漂移
       }
    3. Render::BuildPortalTree()       // 从相机所在 Cell 出发 DFS 裁剪可见门树，生成排序后的 RenderView 节点数组
    4. Render::ExecuteShadowPass()     // （可选）512x512 焦点光源深度图更新
    5. Render::ExecuteMainTbdrPass()   // 单一默认 FBO：递归 Stencil+Scissor+Oblique 绘制 + S^3 对跖通道 + 激光光束
    6. Workshop::RenderOverlay()       // 绘制准星/极简 HUD 或「公理造物台」交互面板与性能遥测曲线
    7. Render::InvalidateDepthStencil() & Platform::SwapBuffers()
}
```

---

## 6. 双人 + AI Agent 零冲突并行开发切分

针对本组 **2 名开发者（均配备 AI 编程助手）** 的高频并行协作，按头文件与目录严格划定所有权，避免同一文件并发修改冲突：

| 开发者 | 独占负责目录 | 核心交付里程碑 |
| :--- | :--- | :--- |
| **开发者 A（渲染内核、非欧数学与工具链）** | `engine/platform/`<br/>`engine/math/`<br/>`engine/render/`<br/>`assets/shaders/`<br/>`cmake/` & `scripts/` | **M0**：双端工具链与 Cayley-Klein 数学核单元测试<br/>**M1**：GLES3/2 基础渲染器、程序化度规网格材质、跨门 Blinn-Phong 光照与 Shadow Map<br/>**M2**：Single-FBO Stencil 递归传送门（含缩放、镜像 `CW/CCW` 翻转与 Portal Pocket）<br/>**M3**：$K \in [-1, +1]$ 连续曲率光栅管线、$\mathbb{S}^3$ 对跖环视通道与掌机 60 FPS 压测 |
| **开发者 B（几何建模、空间物理、解谜机制与造物台）** | `engine/geometry/`<br/>`engine/io/`<br/>`engine/world/`<br/>`engine/spatial/`<br/>`game/*` | **M0**：`WorldState` 数据结构、6 类基本体素建模器与手写 OBJ+MTL 双向导入导出器<br/>**M1**：墙-门-窗拓扑开洞器 `ArchBuilder`、NURBS 曲面求值器、Orbit/FPS 双相机与截图系统<br/>**M2**：跨门测地线射线检测、扫掠胶囊体碰撞、强迫透视抓取器与前两幕（序幕+拓扑+手性）关卡<br/>**M3**：曲率调谐器、测地线激光机关、第三/四幕关卡拼装与「公理造物台」内嵌编辑 UI |

> **协作汇合接口**：双方仅在 `engine/world/WorldState.h`（只增字段不删改语义）与 `apps/axiom_fold/main.cpp` 交汇。每次合并前必须同时通过桌面单元测试 `ctest --preset desktop-debug` 与掌机交叉编译 `cmake --build --preset trimui-release`。
