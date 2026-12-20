# AXIOM // FOLD · 技术研究笔记

保留原有文献线索和数学推导，供选择实现时比较。文献解读、原型实现和待测假设分开看。这里的研究主题不规定玩法、画风或开发顺序。当前工程边界见 [架构](ARCHITECTURE.md)，验证记录见 [交接](NEXT_SESSION.md)。

---

## 模块一：常曲率空间实时硬件光栅化与连续曲率代数
> 相关实现见 [数学核](engine/math/CayleyKlein.cpp) 与 [顶点着色器](assets/shaders/lit_manifold.vert)。

### 1.1 [核心奠基] Jeff Weeks — *Real-Time Rendering in Curved Spaces*
- **发表信息**：*IEEE Computer Graphics and Applications (CG&A)*, Vol. 22, No. 6, pp. 90–95, Nov/Dec 2002.
- **公开全文**：[Geometry Games Author PDF](https://www.geometrygames.org/Articles/RealTimeRenderingInCurvedSpaces.pdf) · DOI: `10.1109/MCG.2002.1046633`
- **相关章节**：
  - **Section "Embedding in 4D" & "Matrices for Motion"**（pp. 91–93）：三维超球面 $\mathbb{S}^3 \subset \mathbb{E}^4$ 与三维双曲空间 $\mathbb{H}^3 \subset \mathbb{E}^{3,1}$ 的四维齐次嵌入与刚体运动矩阵构造；
  - **Section "Projection to 3D / Clipping"**（pp. 93–94）：中心投影（Gnomonic / Beltrami-Klein 投影）为何能直接复用标准 GPU 三角形光栅化管线与硬件深度缓冲，以及 $\mathbb{S}^3$ 前后双半球绘制消除对跖环绕裁剪问题。
- **提取的核心算法与定理**：
  1. **测地线保直定理**：在四维嵌入空间中，$\mathbb{S}^3$ 与 $\mathbb{H}^3$ 的任意测地线均为过四维原点 $\mathbf{0} \in \mathbb{R}^4$ 的二维平面与流形的交线；全测地曲面均为过原点的三维超平面 $\mathbf{c}^\top \mathbf{p} = 0$ 与流形的交面。因此，在齐次透视除法 $(x_{\text{clip}}/w_{\text{clip}}, y_{\text{clip}}/w_{\text{clip}}, z_{\text{clip}}/w_{\text{clip}})$ 下，**弯曲空间的测地线在屏幕上严格投影为欧氏直线，全测地三角形在屏幕空间严格具有仿射线性的齐次深度 $z_{\text{ndc}}$**。
  2. **光栅化路径**。可把局部顶点提升到四维，再做齐次矩阵变换和硬件裁剪，避免逐像素积分测地线。是否满足掌机帧时间目标取决于场景与驱动。

### 1.2 [无奇点连续曲率扩展] Charles Gunn — *Geometry, Kinematics, and Rigid Body Mechanics in Cayley-Klein Geometries*
- **发表信息**：PhD Dissertation, Technische Universität Berlin, 2011（另见 *Advances in Applied Clifford Algebras*, 2011）.
- **相关章节**：**Chapter 2 & Chapter 3（Metric Projective Geometry & One-Parameter Families of Metrics）**。
- **提取的核心算法与本引擎统一公式（落入 `engine/math/CayleyKlein.h`）**：
  当前表示使用 $M_K=\operatorname{diag}(K,K,K,1)$ 和约束 $K(x^2+y^2+z^2)+w^2=1$。令 $u=\sqrt{|K|}d$，则
  $$ (c_K(d),s_K(d))=\begin{cases}(\cos u,\sin u/\sqrt K)&K>0\\(1,d)&K=0\\(\cosh u,\sinh u/\sqrt{-K})&K<0\end{cases} $$
  当 $x=Kd^2$ 接近零，用 $c_K=1-x/2+x^2/24+O(x^3)$ 和 $s_K=d(1-x/6+x^2/120+O(x^3))$ 展开。CPU 与着色器精度不同，分支阈值和截断阶数见各自实现。
  - **算子 1（局部顶点指数提升 `liftPoint`）**：对局部网格顶点 $\mathbf{v} \in \mathbb{R}^3, r = \|\mathbf{v}\|$，映射 $\Phi_K(\mathbf{v}) = \big(\operatorname{sinc}_K(r)\mathbf{v},\; c_K(r)\big)^\top$，其中 $\operatorname{sinc}_K(r) = s_K(r)/r$ 在原点取连续极限 $1$。
  - **算子 2（测地平移等距矩阵 `geodesicTranslate`）**：沿单位方向 $\mathbf{u}$ 前进距离 $d$：
    $$T_K(\mathbf{u}, d) = \begin{pmatrix} I_3 + (c_K(d)-1)\mathbf{u}\mathbf{u}^\top & s_K(d)\mathbf{u} \\ -K s_K(d)\mathbf{u}^\top & c_K(d) \end{pmatrix}, \qquad T_K(\mathbf{u}, d)^{-1} = T_K(\mathbf{u}, -d)$$
  - **算子 3（统一单调深度投影矩阵 `curvedPerspective`）**：令 $q_K(t) = c_K(t)/s_K(t)$。对垂直视场角 $\alpha$、宽高比 $a = 1024/768$、近远测地距离 $(t_n, t_f)$（$\mathbb{S}^3$ 主通道要求 $0 < t_n < t_f < \pi/\sqrt{K}$）：
    $$P_K = \begin{pmatrix} \frac{\cot(\alpha/2)}{a} & 0 & 0 & 0 \\ 0 & \cot(\alpha/2) & 0 & 0 \\ 0 & 0 & A & B \\ 0 & 0 & -1 & 0 \end{pmatrix}, \quad A = -\frac{q_K(t_n) + q_K(t_f)}{q_K(t_n) - q_K(t_f)}, \quad B = \frac{-2}{q_K(t_n) - q_K(t_f)}$$
  - **标架稳定性**。`orthonormalizeFrame` 归一化位置后，将标架拉回原点，在欧氏切空间正交化并保留手性，再移回原处，避免除以 $K$。相关回归见 [数学测试](tests/test_cayley_klein.cpp)。
  - **待研究的投影边界**。当 $K>0$ 且 $t$ 越过 $\pi/\sqrt K$，$s_K(t)$ 变号。若要绘制更远的路径，可研究分段投影，但需验证裁剪、深度顺序与绕序。大三角形的纹理插值也可能偏离预期，可对比按曲率或屏幕误差细分的代价。

---

## 模块二：多胞体粘合流形图与双曲局部坐标重归零
> 当前邻接关系见 [WorldState](engine/world/WorldState.h)。

### 2.1 Seung-wook Kim, Jaehyung Doh, JungHyun Han — *Modeling and Rendering Non-Euclidean Spaces approximated with Concatenated Polytopes*
- **发表信息**：*ACM Transactions on Graphics (Proc. SIGGRAPH 2022)*, Vol. 41, No. 4, Article 78, July 2022.
- **DOI**：[10.1145/3528223.3530145](https://doi.org/10.1145/3528223.3530145)
- **相关章节**：
  - **Section 3（Polytope Concatenation & Adjacency Graph）**：用局部坐标图册（Polytope Cells）与边界面粘合转移矩阵表示任意非欧拓扑流形；
  - **Section 4（Navigation and Tracking across Cell Boundaries）**：实体与相机穿过共享面时的瞬时标架跳变与连续性保持。
- **局部坐标与路径**。同一 `Cell` 可经多条路径出现在画面中，各视图共享实体状态。沿路径有序复合边变换，即使起点与终点的单元相同，合成变换也可能改变尺度或手性。应区分走一条新回路与沿配对逆边原路返回。
- **候选数值策略**。双曲坐标中的 $\cosh(\sqrt{-K}d)$ 随距离快速增长。若单精度上传误差可见，可换到邻近局部坐标系。切换时要同步变换相关位姿和方向，并检查前后投影和碰撞的连续性。切换阈值应由误差测量决定。

---

## 模块三：单通道 TBDR 递归传送门可见性与斜近裁面
> **对应代码模块**：`engine/render/PortalPass.{h,cpp}` · `engine/math/CayleyKlein.cpp (applyObliqueNearPlane)`

### 3.1 David Luebke & Chris Georges — *Portals and Mirrors: Simple, Fast Evaluation of Potentially Visible Sets*
- **发表信息**：*Proceedings of the 1995 Symposium on Interactive 3D Graphics (ACM I3D)*, pp. 105–106, 1995.
- **公开全文**：[Author PDF](https://luebke.us/publications/pdf/portals.pdf) · DOI: `10.1145/199404.199422`
- **相关章节**：全文（共 2 页精炼经典），重点看递归屏幕二维包围框（2D Screen-Space Bounding Box）交集收缩算法。
- **本项目的实现**。在 `PortalPass::collectVisiblePortals` 中按有向门递归。对门框多边形先裁到正 w、远面与父级凸开口侧面，子层再裁掉入射门前方。投影轮廓的半像素余量与整像素外扩用于保守裁剪。若更近的同级开口严格盖住本门，才可略过整棵子树。没有按面积小于 16 像素直接剪枝。
- **贴门特例**。根门被常规近裁面截断时保留实际投影轮廓，仅把眼侧那片的 NDC 深度钳到 −1。将斜面归一到眼空间后，眼距小于 1 mm、整个有效开口已在普通近裁面之前、或分母退化时保留普通投影。[测试](tests/test_aperture.cpp)分别覆盖贴近、嵌套与多重开口。

### 3.2 Eric Lengyel — *Oblique View Frustum Depth Projection and Clipping*
- **发表信息**：*Journal of Game Development*, Vol. 1, No. 2, pp. 5–16, 2005.
- **公开全文**：[Terathon Author PDF](https://terathon.com/lengyel/Lengyel-Oblique.pdf)
- **相关章节**：**Section 2 & Section 3（Modifying the Projection Matrix & Depth Buffer Precision）**，特别是公式 (6)–(10)。
- **斜近裁面推导**。虚拟相机和目标门面之间的几何可能错误遮挡门内画面。用门面替代近裁面可在透视除法之前裁剪，减少在片元阶段执行 `discard` 的需要。
  - 对可写成 $\mathbf c_{\text{view}}^\top\mathbf p_{\text{view}}=0$ 的门面，令可见侧为非负。使用 OpenGL 的 $-w\le z\le w$ 裁剪约定。以下推导要求投影可逆且缩放分母远离零。现有 `applyObliqueNearPlane` 利用了上文 $P_K$ 的特定矩阵结构。
    1. 计算裁剪空间平面余向量 $\mathbf{c}_{\text{clip}} = (P_K^{-1})^\top \mathbf{c}_{\text{view}}$；
    2. 求与该近裁面对角相对的视锥角点 $\mathbf{q}_{\text{clip}} = (\operatorname{sgn}(c_{\text{clip},x}), \operatorname{sgn}(c_{\text{clip},y}), 1, 1)^\top$，反推视图角点 $\mathbf{q}_{\text{view}} = P_K^{-1} \mathbf{q}_{\text{clip}}$；
    3. 计算缩放后的新第三行 $\mathbf{m}_3' = \dfrac{2.0}{\mathbf{c}_{\text{view}}^\top \mathbf{q}_{\text{view}}}\, \mathbf{c}_{\text{view}}^\top - \mathbf{m}_4$（其中 $\mathbf{m}_4 = (0, 0, -1, 0)$ 为 $P_K$ 的第四行），直接替换 $P_K$ 的第三行。

### 3.3 Thomas Rinsma (2013) & Imagination *PowerVR Performance Recommendations: The Golden Rules*
- **参考资料**：
  - [Thomas Rinsma, *Rendering Recursive Portals with OpenGL*, 2013](https://th0mas.nl/2013/05/19/rendering-recursive-portals-with-opengl/)
  - [Imagination Technologies, *PowerVR Performance Recommendations: The Golden Rules*](https://docs.imgtec.com/starter-guides/powervr-performance-recommendations/html/index.html)
- 原型使用模板递增与递减，帧末按需丢弃深度和模板附件。具体过程及需要实测的开销见 [掌机渲染与测量](ARCHITECTURE.md)。

---

## 模块四：弯曲空间光照、法线输运与跨门阴影
> 可对照 [现有片元着色器](assets/shaders/lit_manifold.frag)。以下是候选光照模型，不规定最终材质或美术风格。

### 4.1 László Szirmay-Kalos & Milán Magdics — *Adapting Game Engines to Curved Spaces*
- **发表信息**：*The Visual Computer*, Vol. 38, pp. 4383–4395, 2022.
- **公开全文**：[Springer Open Access DOI `10.1007/s00371-021-02303-2`](https://doi.org/10.1007/s00371-021-02303-2)
- **相关章节**：**Section 3（Transformations & Normals）** 与 **Section 5（Illumination in Curved Spaces）**。
- **距离与入射方向的候选计算**
  给定曲率 $K$ 空间中着色点 $\mathbf{p} \in \mathcal{M}_K$ 与点光源位置 $\mathbf{l} \in \mathcal{M}_K$（均变换至同一视图或单元齐次坐标）：
  1. **广义洛伦兹/球面内积**：定义双线性型 $\langle \mathbf{p}, \mathbf{l} \rangle_{M_K} = K(p_x l_x + p_y l_y + p_z l_z) + p_w l_w = c_K(d)$，从而两点间精确测地距离 $d$ 满足：
     - $K = 0$：$d = \|\mathbf{l}_{xyz} - \mathbf{p}_{xyz}\|$；
     - $K < 0$：$d = \operatorname{acosh}(\max(1.0, \langle \mathbf{p}, \mathbf{l} \rangle_{M_K})) / \sqrt{-K}$；
     - $K > 0$：$d = \arccos(\operatorname{clamp}(\langle \mathbf{p}, \mathbf{l} \rangle_{M_K}, -1.0, 1.0)) / \sqrt{K}$。
  2. **着点处指向光源的单位切向量 $\hat{\omega}_i$**：将 $\mathbf{l}$ 在 $\mathbf{p}$ 的 $M_K$-正交切空间上投影并归一化：
     $$\mathbf{v}_{\text{tangent}} = \mathbf{l} - \langle \mathbf{p}, \mathbf{l} \rangle_{M_K}\, \mathbf{p}$$
     $K=0$ 时向量退化为 $(\mathbf{l}_{xyz}-\mathbf{p}_{xyz},0)^\top$。重合点和球面对跖点处不能直接归一化零向量。
  3. **距离衰减的近似**。受测地波前面积 $4\pi s_K^2(d)$ 启发，可试用带可调参数的衰减函数
     $$f_{\text{atten}}(d) = \frac{1}{1 + \alpha\, s_K(d) + \beta\, s_K^2(d)}$$
     - 在双曲空间（$K<0$）中，$s_K(d) \sim e^{\sqrt{-K}d}$，光强随距离呈指数深邃衰减；
     - 当 $K>0$ 且 $d\to\pi/\sqrt K$ 时，$s_K(d)\to 0$。此近似无法单独描述对跖点附近的聚焦现象。
  4. **跨门虚拟光源**。可先考虑相邻单元，将光源经 `dstToSrcMatrix` 映射到当前单元，用开口限制照明范围。遮挡、缩放和镜像下的方向与能量，以及额外阴影绘制开销均需验证。

---

## 模块五：跨界相容性、射线与强迫透视
> **对应代码模块**：`engine/spatial/GeodesicRay.{h,cpp}` · `game/mechanics/PerspectiveGrab.{h,cpp}`

### 5.1 Dorota Celińska-Kopczyńska & Eryk Kopczyński — *Portals to Non-Euclidean Geometries*
- **发表信息**：*Proceedings of Bridges 2022: Mathematics, Art, Music, Architecture, Culture*, pp. 183–190, 2022.
- **公开全文**：[Bridges Archive PDF](https://archive.bridgesmathart.org/2022/bridges2022-183.pdf)
- **另参**：Rémi Coulon, Elisabetta A. Matsumoto, Henry Segerman, Steve J. Trettel, *"Ray-Marching Thurston Geometries"*, *Experimental Mathematics* 31(4), 2022 ([arXiv:2010.15801](https://arxiv.org/abs/2010.15801)).
- **界面条件**。若要求无畸变粘合，门面两侧的诱导度规需要匹配。仅有相同曲率还不能保证开口、标架、尺度和裁剪均匹配。局部几何不同时，需先说明观察、穿越、碰撞和交互各自遵循的映射。
- **已有实现**。`GeodesicRay::cast` 在单元内使用三维射线求交，过门变换起点和方向并累积尺度与手性。拾取查询不需要显示准星。当前游戏单元均为 $K=0$。
- **子午台的两类闭路**。五间方房依次粘合，沿 A→B→C→D→E→A 输运水平标架得到四分之一转，不改变长度。室外经工坊等大窗入、放大窗出，乘积为 2，人或物各自累乘。原路逆行的乘积恒为 1。实际抓点在物体局部坐标保持不变，`Carry` 通过有序门路径把它展开到眼睛一侧。远程选中不计作跨界。
- **本关的展开验证**。各室以地板中心为原点，令 $p=x+iz$。沿五道内门依次对当前坐标加 $10i,-10,-10i,10$，再作 $p \mapsto 10-ip$。复合变换 $H(p)=10-ip$ 固定东北墙角 $5-5i$，水平向量 $v$ 变为 $-iv$。这是路径输运的结果，实际走到哪里还取决于每一步位移。正逆复合与搬运同一石印的检查分别见[拓扑测试](tests/test_five_rooms.cpp)和[连续行走](tests/test_meridian.cpp)。
- **常曲率求交候选**。对单位切方向 $\mathbf d_0$，测地线 $\gamma(t)=c_K(t)\mathbf p_0+s_K(t)\mathbf d_0$ 与全测地平面相交时满足 $\mathbf n^\top\gamma(t)=0$。分母非零时可化为
  $$\frac{s_K(t)}{c_K(t)}=-\frac{\mathbf n^\top\mathbf p_0}{\mathbf n^\top\mathbf d_0}.$$
  分母接近零时回到原方程。还需筛选有效弧段上的最近正根并检查开口边界，尤其注意正曲率下的多解。
- **旧序幕的强迫透视**。`retinalScaleRatio` 采用 $|s_K(d')/s_K(d)|$，在欧氏正距离下退化为 $d'/d$。分母接近零需保护。公式本身不验证跨门落点、遮挡或玩家是否能理解变化。

---

## 模块六：课程建模与碰撞参考

1. **有理 B 样条曲面建模（NURBS）**：
   - **经典文献**：Les Piegl & Wayne Tiller, *The NURBS Book* (2nd Ed., Springer, 1997), **Chapter 2 (Algorithm A2.1/A2.2 Cox-de Boor 基函数递推) & Chapter 4 (Algorithm A4.3 有理曲面点与偏导求值)**。
   - 可用 Cox–de Boor 递推求基函数，再由有理曲面 $S(u,v)$ 的偏导叉积计算法向。需处理重复节点、权重分母和退化法向。当前没有完整的曲面求值模块。
2. **参数化墙-门-窗拓扑开洞（2.5D 建筑表达）**：
   - [ArchBuilder](engine/geometry/ArchBuilder.cpp) 在墙面二维参数域处理门窗轮廓，剖分正反面并构造开口的厚度侧面。检查网格绕序、开口边界和碰撞几何是否对应。
3. **跨门胶囊体碰撞**
   - **经典文献**：Kasper Fauerby, *"Improved Collision detection and Response"*, *Peroxide Technical Report*, 2003（椭球/球扫掠三角形网格首次接触求解与切平面滑动响应 `CollideAndSlide`）。
   - [PortalSweep::stepCapsule](engine/spatial/PortalSweep.cpp) 使用有限子步、接触修正和邻室几何参与碰撞，过门时更新位姿、尺度、手性和速度。有限子步不能保证任意速度下连续无穿透。高速移动、门框边缘和跨门尺度变化需要分别验证。
