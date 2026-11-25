# AXIOM // FOLD · 核心学术文献与算法精确实现指南

本文档为 `AxiomEngine` 各核心模块的**算法级参考文献规范**。每一篇文献均明确指出：**具体阅读哪几节、提取哪条核心公式/算法步骤、落入仓库哪个 C++ 模块，以及在 TrimUI Brick Pro（PowerVR GE8300 + Cortex-A53）上的工程边界与避坑要点**。

---

## 模块一：常曲率空间实时硬件光栅化与连续曲率代数
> **对应代码模块**：`engine/math/CayleyKlein.{h,cpp}` · `engine/geometry/GeodesicTess.{h,cpp}` · `engine/render/CurvedPipeline.{h,cpp}`

### 1.1 [核心奠基] Jeff Weeks — *Real-Time Rendering in Curved Spaces*
- **发表信息**：*IEEE Computer Graphics and Applications (CG&A)*, Vol. 22, No. 6, pp. 90–95, Nov/Dec 2002.
- **公开全文**：[Geometry Games Author PDF](https://www.geometrygames.org/Articles/RealTimeRenderingInCurvedSpaces.pdf) · DOI: `10.1109/MCG.2002.1046633`
- **必读章节**：
  - **Section "Embedding in 4D" & "Matrices for Motion"**（pp. 91–93）：三维超球面 $\mathbb{S}^3 \subset \mathbb{E}^4$ 与三维双曲空间 $\mathbb{H}^3 \subset \mathbb{E}^{3,1}$ 的四维齐次嵌入与刚体运动矩阵构造；
  - **Section "Projection to 3D / Clipping"**（pp. 93–94）：中心投影（Gnomonic / Beltrami-Klein 投影）为何能直接复用标准 GPU 三角形光栅化管线与硬件深度缓冲，以及 $\mathbb{S}^3$ 前后双半球绘制消除对跖环绕裁剪问题。
- **提取的核心算法与定理**：
  1. **测地线保直定理**：在四维嵌入空间中，$\mathbb{S}^3$ 与 $\mathbb{H}^3$ 的任意测地线均为过四维原点 $\mathbf{0} \in \mathbb{R}^4$ 的二维平面与流形的交线；全测地曲面均为过原点的三维超平面 $\mathbf{c}^\top \mathbf{p} = 0$ 与流形的交面。因此，在齐次透视除法 $(x_{\text{clip}}/w_{\text{clip}}, y_{\text{clip}}/w_{\text{clip}}, z_{\text{clip}}/w_{\text{clip}})$ 下，**弯曲空间的测地线在屏幕上严格投影为欧氏直线，全测地三角形在屏幕空间严格具有仿射线性的齐次深度 $z_{\text{ndc}}$**！
  2. **无需 Ray-Marching 的 60 FPS 管线**：GPU 完全不需要逐像素积分测地线微分方程，也严禁在片元着色器改写 `gl_FragDepth`——仅需将网格局部三维坐标 $(x,y,z)$ 通过指数映射提升为四维流形点 $(x',y',z',w')^\top$，在顶点着色器做一次标准 $4\times 4$ 矩阵乘法即可交由 PowerVR 硬件光栅化与 HSR 处理。

### 1.2 [无奇点连续曲率扩展] Charles Gunn — *Geometry, Kinematics, and Rigid Body Mechanics in Cayley-Klein Geometries*
- **发表信息**：PhD Dissertation, Technische Universität Berlin, 2011（另见 *Advances in Applied Clifford Algebras*, 2011）.
- **必读章节**：**Chapter 2 & Chapter 3（Metric Projective Geometry & One-Parameter Families of Metrics）**。
- **提取的核心算法与本引擎统一公式（落入 `engine/math/CayleyKlein.h`）**：
  Weeks 原文分别给双曲（$\cosh/\sinh$）和超球（$\cos/\sin$）写了两套矩阵，当曲率 $K \to 0$ 过渡到欧氏空间时若直接除以 $\sqrt{|K|}$ 会出现 $0/0$ 数值奇点。结合凯莱-克莱因（Cayley-Klein）单参数度规族 $M_K = \operatorname{diag}(K, K, K, 1)$（流形约束 $K(x^2+y^2+z^2) + w^2 = 1$），定义处处解析的广义函数：
  $$c_K(d) = \begin{cases} \cos(\sqrt{K}d) & K > 10^{-5} \\ 1 - \frac{Kd^2}{2} + \frac{K^2 d^4}{24} & |K| \le 10^{-5} \\ \cosh(\sqrt{-K}d) & K < -10^{-5} \end{cases}, \qquad s_K(d) = \begin{cases} \sin(\sqrt{K}d)/\sqrt{K} & K > 10^{-5} \\ d - \frac{Kd^3}{6} + \frac{K^2 d^5}{120} & |K| \le 10^{-5} \\ \sinh(\sqrt{-K}d)/\sqrt{-K} & K < -10^{-5} \end{cases}$$
  - **算子 1（局部顶点指数提升 `liftPoint`）**：对局部网格顶点 $\mathbf{v} \in \mathbb{R}^3, r = \|\mathbf{v}\|$，映射 $\Phi_K(\mathbf{v}) = \big(\operatorname{sinc}_K(r)\mathbf{v},\; c_K(r)\big)^\top$，其中 $\operatorname{sinc}_K(r) = s_K(r)/r$ 在 $|Kr^2| \le 10^{-5}$ 时用 $1 - \frac{Kr^2}{6} + \frac{K^2 r^4}{120}$ 求值。
  - **算子 2（测地平移等距矩阵 `geodesicTranslate`）**：沿单位方向 $\mathbf{u}$ 前进距离 $d$：
    $$T_K(\mathbf{u}, d) = \begin{pmatrix} I_3 + (c_K(d)-1)\mathbf{u}\mathbf{u}^\top & s_K(d)\mathbf{u} \\ -K s_K(d)\mathbf{u}^\top & c_K(d) \end{pmatrix}, \qquad T_K(\mathbf{u}, d)^{-1} = T_K(\mathbf{u}, -d)$$
  - **算子 3（统一单调深度投影矩阵 `curvedPerspective`）**：令 $q_K(t) = c_K(t)/s_K(t)$。对垂直视场角 $\alpha$、宽高比 $a = 1024/768$、近远测地距离 $(t_n, t_f)$（$\mathbb{S}^3$ 主通道要求 $0 < t_n < t_f < \pi/\sqrt{K}$）：
    $$P_K = \begin{pmatrix} \frac{\cot(\alpha/2)}{a} & 0 & 0 & 0 \\ 0 & \cot(\alpha/2) & 0 & 0 \\ 0 & 0 & A & B \\ 0 & 0 & -1 & 0 \end{pmatrix}, \quad A = -\frac{q_K(t_n) + q_K(t_f)}{q_K(t_n) - q_K(t_f)}, \quad B = \frac{-2}{q_K(t_n) - q_K(t_f)}$$
  - **算子 4（$\mathbb{S}^3$ 闭合宇宙对跖回绕第二通道）**：当 $K > 0$ 且关卡需要看穿半个宇宙以上（距离 $t \in (\pi/\sqrt{K}, 2\pi/\sqrt{K}-\varepsilon)$，如第 3-3 关《黎曼之背影》看见自己的后脑勺）时，在该区间内 $s_K(t) < 0 \implies -z_{\text{view}} < 0$。此时仅需将视图矩阵右乘对跖翻转算子 $\operatorname{diag}(1, 1, 1, -1)$（或将投影矩阵符号取反 $P_K^{\text{anti}} = -P_K$ 并翻转绕序），把先画对跖远半球（距离 $(\pi/\sqrt{K}, 2\pi/\sqrt{K})$）或清空深度分两段映射，即可完整呈现 $360^\circ$ 环绕闭合宇宙！
  - **掌机避坑指南**：
    1. 测地线虽投影为直线，但硬件按 $1/(-z_{\text{view}})$ 做透视校正插值，而弯曲空间真实弧长含 $c_K$ 因子。若单个大墙面三角形跨度超过 $0.25/\sqrt{|K|}$，纹理 UV 会出现轻微折缝。因此 `GeodesicTess::subdivideForCurvature(mesh, maxEdgeLen)` 在网格构建期将大面片中点细分至边长 $\le 0.25$。
    2. 每模拟帧必须对相机与动态实体的 `Mat4d frame` 执行一次 **$M_K$-Gram-Schmidt 正交归一化**（第 4 列按 $K|\mathbf{x}|^2 + w^2 = 1$ 归一，前 3 列按切空间内积 $\langle \mathbf{a}, \mathbf{b} \rangle_{M_K} = \mathbf{a}_{xyz}\cdot\mathbf{b}_{xyz} + \frac{1}{K} a_w b_w$？注意：对于满足 $F^\top M_K F = M_K$ 的矩阵，前 3 列满足 $K|\mathbf{c}_i|^2 + c_{i,w}^2 = K \iff |\mathbf{c}_i|^2 + \frac{1}{K} c_{i,w}^2 = 1$！等价且在 $K=0$ 无除零的形式是直接用**位置向量 $\mathbf{p}$ + 局部欧氏正交旋转矩阵 $R \in \text{SO}(3)$ 极分解重构**或对偶行正交化——见 `CayleyKlein::orthonormalize` 实现，彻底消除 $1/K$ 除零！）。

---

## 模块二：多胞体粘合流形图与双曲局部坐标重归零
> **对应代码模块**：`engine/spatial/ManifoldGraph.{h,cpp}` · `engine/world/WorldState.{h,cpp}`

### 2.1 Seung-wook Kim, Jaehyung Doh, JungHyun Han — *Modeling and Rendering Non-Euclidean Spaces approximated with Concatenated Polytopes*
- **发表信息**：*ACM Transactions on Graphics (Proc. SIGGRAPH 2022)*, Vol. 41, No. 4, Article 78, July 2022.
- **DOI**：[10.1145/3528223.3530145](https://doi.org/10.1145/3528223.3530145)
- **必读章节**：
  - **Section 3（Polytope Concatenation & Adjacency Graph）**：用局部坐标图册（Polytope Cells）与边界面粘合转移矩阵表示任意非欧拓扑流形；
  - **Section 4（Navigation and Tracking across Cell Boundaries）**：实体与相机穿过共享面时的瞬时标架跳变与连续性保持。
- **提取的核心算法（落入 `ManifoldGraph`）**：
  1. **告别全局世界坐标**：引擎内**不存在全局世界坐标系**！任何位置唯一表示为 `(CellId cell, Mat4d localFrame)`。同一间 `Cell` 可经由两条不同拓扑门链同时出现在屏幕上（例如五象限方柱或无限环面天井），世界状态始终只有一份权威拷贝。
  2. **双曲指数漂移终结者（Chart Rebasing）**：在 $K < 0$ 的双曲空间中，$\cosh(\sqrt{-K}d)$ 随 $d$ 指数增长，单块区域若半径超过 $15$ 个曲率单位，`float32` 尾数将彻底耗尽。遵循多胞体拼接思想，我们将大型双曲空间划分为正交多胞体单元（如双曲五阶正方体蜂巢），只要玩家或物体跨过单元界面，立即执行 `pose.frame = edge.srcToDstMatrix * pose.frame; pose.cell = edge.dstCell;`，使其局部坐标始终保持在原点附近（$w < 6$），在 `float32` GPU 上获得无限双曲漫游精度！

---

## 模块三：单通道 TBDR 递归传送门可见性与斜近裁面
> **对应代码模块**：`engine/render/PortalPass.{h,cpp}` · `engine/math/CayleyKlein.cpp (obliqueNearPlane)`

### 3.1 David Luebke & Chris Georges — *Portals and Mirrors: Simple, Fast Evaluation of Potentially Visible Sets*
- **发表信息**：*Proceedings of the 1995 Symposium on Interactive 3D Graphics (ACM I3D)*, pp. 105–106, 1995.
- **公开全文**：[Author PDF](https://luebke.us/publications/pdf/portals.pdf) · DOI: `10.1145/199404.199422`
- **必读章节**：全文（共 2 页精炼经典），重点看递归屏幕二维包围框（2D Screen-Space Bounding Box）交集收缩算法。
- **落地方案**：在 `PortalPass::collectVisiblePortals` 中，从相机所在单元出发 DFS 遍历激活状态的 `PortalEdge`：
  1. 将门框多边形顶点经当前层 `P_curr * V_curr` 变换至四维齐次裁剪空间，对 $w_{\text{clip}} \ge \varepsilon$ 执行 Sutherland-Hodgman 裁剪（若相机距门面 $< 2 t_n$ 则视为覆盖父裁剪框并标记启用 `PortalPocket`）；
  2. 投影至像素坐标求整像素包围盒 `rect = intersect(parentScissor, projBounds(clippedPoly))`；
  3. 若 `rect.width * rect.height < 16` 或 `depth >= maxDepth`，立即剪枝；否则压入渲染树并在绘制该层时设置 `glScissor(rect.x, rect.y, rect.w, rect.h)`。

### 3.2 Eric Lengyel — *Oblique View Frustum Depth Projection and Clipping*
- **发表信息**：*Journal of Game Development*, Vol. 1, No. 2, pp. 5–16, 2005.
- **公开全文**：[Terathon Author PDF](https://terathon.com/lengyel/Lengyel-Oblique.pdf)
- **必读章节**：**Section 2 & Section 3（Modifying the Projection Matrix & Depth Buffer Precision）**，特别是公式 (6)–(10)。
- **提取的核心公式与弯曲空间推广（落入 `CayleyKlein::applyObliqueNearPlane`）**：
  当透过传送门观察目标单元时，虚拟相机 $C'$ 与目标门面之间可能存在其他墙壁或物体遮挡视线。若不裁剪掉门面“前方（靠近虚拟相机一侧）”的几何体，它们会错误地挡住门洞画面；若在 Fragment Shader 里用 `discard` 裁剪，则会彻底破坏 PowerVR GE8300 的硬件 HSR！
  - **关键数学推论**：OpenGL 硬件裁剪发生在四维齐次裁剪空间（检验 $-w_{\text{clip}} \le z_{\text{clip}} \le w_{\text{clip}}$），**完全位于透视除法之前，且不依赖第 4 分量是否为欧氏常数 $1$**！而在我们的凯莱-克莱因模型中，无论是欧氏平面还是 $\mathbb{H}^3 / \mathbb{S}^3$ 中的全测地门平面，其在视图空间中的方程**全部是严格的齐次线性形式** $\mathbf{c}_{\text{view}}^\top \mathbf{p}_{\text{view}} = 0$（指向门后可见侧满足 $\mathbf{c}_{\text{view}}^\top \mathbf{p}_{\text{view}} \ge 0$）！
  - 因此，Lengyel 算法**原封不动适用于任意曲率 $K \in \mathbb{R}$**：
    1. 计算裁剪空间平面余向量 $\mathbf{c}_{\text{clip}} = (P_K^{-1})^\top \mathbf{c}_{\text{view}}$；
    2. 求与该近裁面对角相对的视锥角点 $\mathbf{q}_{\text{clip}} = (\operatorname{sgn}(c_{\text{clip},x}), \operatorname{sgn}(c_{\text{clip},y}), 1, 1)^\top$，反推视图角点 $\mathbf{q}_{\text{view}} = P_K^{-1} \mathbf{q}_{\text{clip}}$；
    3. 计算缩放后的新第三行 $\mathbf{m}_3' = \dfrac{2.0}{\mathbf{c}_{\text{view}}^\top \mathbf{q}_{\text{view}}}\, \mathbf{c}_{\text{view}}^\top - \mathbf{m}_4$（其中 $\mathbf{m}_4 = (0, 0, -1, 0)$ 为 $P_K$ 的第四行），直接替换 $P_K$ 的第三行！零 Shader 指令开销，100% 保留硬件 HSR！

### 3.3 Thomas Rinsma (2013) & Imagination *PowerVR Performance Recommendations: The Golden Rules*
- **参考资料**：
  - [Thomas Rinsma, *Rendering Recursive Portals with OpenGL*, 2013](https://th0mas.nl/2013/05/19/rendering-recursive-portals-with-opengl/)
  - [Imagination Technologies, *PowerVR Performance Recommendations: The Golden Rules*](https://docs.imgtec.com/starter-guides/powervr-performance-recommendations/html/index.html)
- **落地方案**：结合 Rinsma 的单缓冲模板递增/递减法与 PowerVR TBDR 黄金准则，形成 [ARCHITECTURE.md](ARCHITECTURE.md) 第 4 节规定的 **4 步片上模板深度状态机 + 帧末 `glInvalidateFramebuffer(GL_DEPTH, GL_STENCIL)`**。

---

## 模块四：弯曲空间光照、法线输运与跨门阴影
> **对应代码模块**：`engine/render/Lighting.{h,cpp}` · `assets/shaders/lit_manifold.{vert,frag}`

### 4.1 László Szirmay-Kalos & Milán Magdics — *Adapting Game Engines to Curved Spaces*
- **发表信息**：*The Visual Computer*, Vol. 38, pp. 4383–4395, 2022.
- **公开全文**：[Springer Open Access DOI `10.1007/s00371-021-02303-2`](https://doi.org/10.1007/s00371-021-02303-2)
- **必读章节**：**Section 3（Transformations & Normals）** 与 **Section 5（Illumination in Curved Spaces）**。
- **提取的核心公式（落入 `lit_manifold.vert / .frag`）**：
  给定曲率 $K$ 空间中着色点 $\mathbf{p} \in \mathcal{M}_K$ 与点光源位置 $\mathbf{l} \in \mathcal{M}_K$（均变换至同一视图或单元齐次坐标）：
  1. **广义洛伦兹/球面内积**：定义双线性型 $\langle \mathbf{p}, \mathbf{l} \rangle_{M_K} = K(p_x l_x + p_y l_y + p_z l_z) + p_w l_w = c_K(d)$，从而两点间精确测地距离 $d$ 满足：
     - $K = 0$：$d = \|\mathbf{l}_{xyz} - \mathbf{p}_{xyz}\|$；
     - $K < 0$：$d = \operatorname{acosh}(\max(1.0, \langle \mathbf{p}, \mathbf{l} \rangle_{M_K})) / \sqrt{-K}$；
     - $K > 0$：$d = \arccos(\operatorname{clamp}(\langle \mathbf{p}, \mathbf{l} \rangle_{M_K}, -1.0, 1.0)) / \sqrt{K}$。
  2. **着点处指向光源的单位切向量 $\hat{\omega}_i$**：将 $\mathbf{l}$ 在 $\mathbf{p}$ 的 $M_K$-正交切空间上投影并归一化：
     $$\mathbf{v}_{\text{tangent}} = \mathbf{l} - \langle \mathbf{p}, \mathbf{l} \rangle_{M_K}\, \mathbf{p}$$
     （注意当 $K=0$ 时 $p_w=l_w=1, \langle \mathbf{p}, \mathbf{l} \rangle_0 = 1$，上式精确退化为 $(\mathbf{l}_{xyz} - \mathbf{p}_{xyz}, 0)^\top$！完全无分支统一！）
  3. **黎曼波前面积距离衰减律**：半径为 $d$ 的测地波前球面面积为 $4\pi s_K^2(d)$，因此物理一致的点光源辐照度衰减因子为：
     $$f_{\text{atten}}(d) = \frac{1}{1 + \alpha\, s_K(d) + \beta\, s_K^2(d)}$$
     - 在双曲空间（$K<0$）中，$s_K(d) \sim e^{\sqrt{-K}d}$，光强随距离呈指数深邃衰减；
     - 在超球空间（$K>0$）中，当 $d \to \pi/\sqrt{K}$（宇宙对跖点）时 $s_K(d) \to 0$，**点光源发出的所有光线在宇宙另一端重新聚焦形成明亮的对跖虚像光源**（第 3-3 关视觉奇观的严格物理来源）！
  4. **跨 Portal 虚拟光源**：在深度 $\le 1$ 的可见邻接门边 $e$ 上，将邻接房间的点光源经 `dstToSrcMatrix` 映射为当前房间的虚拟光源（并用门框立体角锥做聚光遮罩裁剪），实现“抱着发光球走到门边，实时照亮门对面走廊”的惊艳交互。

---

## 模块五：跨流形边界相容性、测地线激光与强迫透视求交
> **对应代码模块**：`engine/spatial/GeodesicRay.{h,cpp}` · `game/mechanics/PerspectiveGrab.{h,cpp}`

### 5.1 Dorota Celińska-Kopczyńska & Eryk Kopczyński — *Portals to Non-Euclidean Geometries*
- **发表信息**：*Proceedings of Bridges 2022: Mathematics, Art, Music, Architecture, Culture*, pp. 183–190, 2022.
- **公开全文**：[Bridges Archive PDF](https://archive.bridgesmathart.org/2022/bridges2022-183.pdf)
- **另参**：Rémi Coulon, Elisabetta A. Matsumoto, Henry Segerman, Steve J. Trettel, *"Ray-Marching Thurston Geometries"*, *Experimental Mathematics* 31(4), 2022 ([arXiv:2010.15801](https://arxiv.org/abs/2010.15801)).
- **必读结论与本项目的工程决策**：
  1. **门界面诱导度规相容性定理（Section 2–3）**：若两个三维流形沿二维门多边形实现无畸变全测地粘合，则两侧在门面上的第一基本形式（诱导度规）必须匹配。因此，**同曲率空间（$K_1 = K_2$，包括 $\mathbb{E}^3 \leftrightarrow \mathbb{E}^3$、$\mathbb{H}^3 \leftrightarrow \mathbb{H}^3$、$\mathbb{S}^3 \leftrightarrow \mathbb{S}^3$）之间的全测地平面门是 100% 精确无接缝的**，且完美兼容单虚拟针孔相机光栅化！而当玩家需要在欧氏区与双曲/超球区之间切换时，我们通过**「公理调谐台（在同一多胞体连通分支内连续插值全局/区域曲率 $K(t)$）」**实现数学上处处光滑、光栅管线零破绽的曲率演化！
  2. **单射线 CPU 解析测地线追踪（`GeodesicRay::cast`）**：虽然绝不在掌机做全屏像素 Ray-Marching，但游戏中**玩家准星拾取射线**与**机关激光束**每帧仅有 $1 \sim 8$ 条射线！对起点 $\mathbf{p}_0 \in \mathcal{M}_K$、单位切方向 $\mathbf{d}_0$ 的测地线 $\gamma(t) = c_K(t)\mathbf{p}_0 + s_K(t)\mathbf{d}_0$：
     - 与全测地平面/三角形所在超平面 $\mathbf{n}^\top \gamma(t) = 0$ 求交仅需解解析方程 $\frac{s_K(t)}{c_K(t)} = -\frac{\mathbf{n}^\top \mathbf{p}_0}{\mathbf{n}^\top \mathbf{d}_0}$（一次 `atan2 / atanh / 除法` 即可精确求得交点参数 $t$，无需数值步进！）；
     - 若最先命中激活的 `PortalEdge`，则按门跨界矩阵同步变换 $(\mathbf{p}_0, \mathbf{d}_0)$、累乘尺度因子 $S$ 与手性位 $\sigma$，继续在目标单元求交，从而在微秒级耗时内支撑跨多层传送门与弯曲空间的激光折射与强迫透视抓取！

---

## 模块六：传统计算几何自研模块参考规范（覆盖课程高阶建模与物理采分点）
> **对应代码模块**：`engine/geometry/NurbsSurface.cpp` · `engine/geometry/ArchBuilder.cpp` · `engine/spatial/PortalSweep.cpp`

1. **有理 B 样条曲面建模（NURBS）**：
   - **经典文献**：Les Piegl & Wayne Tiller, *The NURBS Book* (2nd Ed., Springer, 1997), **Chapter 2 (Algorithm A2.1/A2.2 Cox-de Boor 基函数递推) & Chapter 4 (Algorithm A4.3 有理曲面点与偏导求值)**。
   - **落地映射**：`NurbsSurface::tessellate(ctrlPts, weights, knotsU, knotsV, degU, degV, divsU, divsV)`，计算精确解析曲面点 $S(u,v)$ 与解析法向量 $\frac{\partial S}{\partial u} \times \frac{\partial S}{\partial v}$，生成第 4-2 关双曲马鞍圣殿穹顶及造物台实时控制点拖拽曲面。
2. **参数化墙-门-窗拓扑开洞（2.5D 建筑表达）**：
   - **算法选择**：针对矩形墙面 $(W \times H \times \text{thickness})$ 上的任意互不相交矩形/圆拱门洞与透视窗列表，在墙体二维参数域按门窗开口边界执行**条带剖分（Monotone Strip / Ear-Clipping Triangulation）**生成正反墙皮，并沿开口内沿缝合门框厚度侧面与窗台倒角，同时自动输出对应的 `PortalEdge` 锚点矩阵——无需引入臃肿的通用三维网格布尔库即可 100% 稳健无裂缝地表达任意门、窗、墙组合！
3. **跨传送门连续扫掠胶囊体碰撞（Swept Capsule Collision）**：
   - **经典文献**：Kasper Fauerby, *"Improved Collision detection and Response"*, *Peroxide Technical Report*, 2003（椭球/球扫掠三角形网格首次接触求解与切平面滑动响应 `CollideAndSlide`）。
   - **非欧跨门增强（`PortalSweep::moveCapsule`）**：当玩家胶囊体中心距激活门面距离小于胶囊半径 $R$ 时，开启**跨界联合碰撞集**：① 门框开口外侧墙体正常参与碰撞，门洞开口矩形内部区域跳过本侧墙背碰撞；② 将目标单元门附近的静态障碍三角形经 `dstToSrcMatrix` 映射至源空间并加入候选集，确保身体半截入洞时绝不穿入对面墙角；③ 一旦胶囊体球心越过门平面符号翻转，立即将角色位姿、速度矢量与手持物锚点变换至目标单元。
