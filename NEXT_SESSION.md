# AXIOM // FOLD 项目交接

## 12 月 19 日 · 《蚀·落款》新版「从桥上去，从桥下回来」

从项目根目录运行 `./build/desktop-release/axiomfold --eclipse-walk`。[初玩页](build/crossing/index.html)只展示出发处。WASD 走，Shift 慢走，鼠标或方向键看。抵住门面走能施力，近旁也可按住左键或 F 开、右键合。松开停步即停，受阻先退开。V 或 `]` 换版，`[` 上一版，R 从头开始，F12 截图，Esc 退出，可加 `--mute`。上一版 `--eclipse` 保留给 A/B，无参仍进子午台。

[图稿和走查，含剧透](build/crossing/gallery.html) · [连续影片](build/crossing/film/walk.mp4) · [实窗与复现](build/crossing/README.md) · [自动核验](build/crossing/logs/verify.log)。本轮证据仅在本机忽略目录 `build/crossing/`，清理前需另留。旧 `build/signature/`、`build/eclipse/` 的记录仍在。

- 上一版初见没有读懂全景，只有横向转折给人惊喜。新版先给能记住的[白桥](game/levels/WhiteBridge.cpp)和一条燕尾幡。两弯折到同一座桥的下面。[浅池](game/levels/PoolWalk.cpp)旁可进五室，正路先遇见一枚跨过昼夜的铆钉。[夜桥](game/levels/NightBridge.cpp)长窗有视差，左路到栏边，右路通桥腹。白拱桥头有两面。门在近处和窗前是同一网格。[体验记录](GAME_DESIGN.md) · [空间和绘制](ARCHITECTURE.md)。
- [实窗完整往返](build/crossing/final/window.log)含误入、门半开保留、两面开合、回池重访和复位。[实窗斜切](build/crossing/diagonal/window.log)覆盖主路八处过口。白拱外壳避开门面后又[正向](build/crossing/through/window.log)和[逆向](build/crossing/backtrack/window.log)走过。均为 xdotool 驱动 SDL 窗口。[离线影片路线](tests/test_crossing.cpp)用 60 Hz 输入、30 fps 取帧，约 2 分 37 秒。窗前横移 3 米时投影断口约 34 像素，[九处定点](build/crossing/survey/measure.txt)都有透红菱孔。
- Debug、Release、ASan + UBSan 各 27/27。旧环程 56 图同相位 RGB 一致。子午台 11 份回放状态吻合，三张窗口图最终相同，早先并行复位比图有一个像素波动。离线 AArch64 构建、本地打包预检通过。[性能记录](build/crossing/perf/summary.csv)是桌面 llvmpipe 绘制加读回，600 帧的 P50 / P95 为 14.918 / 20.200 ms。真实掌机、手柄和扬声器未验。
- 还需真人初见判断是否会从短台找到另一条扶手、能否预判断桥、会不会自愿侧望孔里的补丁。直走一旦失去接触，门会留在途中。窗边最左处桥墩会进日轮，细线运动时偶有走样。[初稿读图](build/crossing/review.md)仅是模型的分段画面审阅。
- 分支 `main`、HEAD `c576d94`。保留原工作区，按委托未暂存、提交、推送、接机或部署。Codex 主会话（GPT-6）负责夜桥、整合、审图、改进和验收，三位 Codex 内部子代理分别做白桥、浅池与五室、独立读图。未递归增派，未交给外部模型。署名约定待确认。

## 12 月 19 日 · 《蚀·落款》可玩环程

无参数仍进子午台。根目录运行 `./build/desktop-release/axiomfold --eclipse`。WASD 走，Shift 慢走，鼠标或方向键看。方门旁按住 F 或左键推开，右键合上，松开停在当前角度。站到扫掠区内会挡住门，退开即可继续。V 或 `]` 看下一版，`[` 上一版，R 回台并复位，F12 截图，Esc 退出。可加 `--mute`。

[从观台出发](build/signature/film/first.png) · [分镜与实拍索引](build/signature/index.html) · [连续行走录像](build/signature/film/walk.mp4) · [证据与复现](build/signature/README.md)。以上媒体、脚本和日志仅存本机忽略目录 `build/signature/`。清理 build 前需保留。上轮 `build/eclipse/` 仍是旧样间的记录。

- [体验与剧透](GAME_DESIGN.md) · [空间和绘制](ARCHITECTURE.md)。[整圈](game/levels/Colophon.cpp)用四道厚廊换向，经[双箍塔和上桥](game/levels/FrameWalks.cpp)、[白庭与内环](game/levels/WhiteCourt.cpp)、[分桥两路](game/levels/SplitBridge.cpp)到高桥背面。可从台背先到门或从幡窗直去夜廊。门是一份带菱孔的实体，角度保留到复位。可看[孔中的台阶](build/signature/film/eye.png)、[夜面回望](build/signature/film/return.png)、[自然回台](build/signature/play/natural.png)和[复闭后](build/signature/bypass/gone.png)。
- [正式入口正走](build/signature/play/window.log)、[逆走](build/signature/backwards/window.log)、[捷径和回访](build/signature/bypass/window.log)用 X11 键鼠脚本完成。录像由[输入路线](tests/test_colophon.cpp)离线取帧。九点横移均能看见[门印透红](build/signature/survey/nine.png)。[分桥](build/signature/fixed/gaps.log)横移 3 米时断口 90 像素，眼高降至 1.20 米时 91 像素。[三套桌面测试](build/signature/logs/verify.log)各 26/26。子午台三张图 RGB 与上轮一致，11 份回放状态吻合。离线 AArch64 构建与打包预检通过。
- 还需真人初见确认能否自己猜到第五弯、认出分桥、想起回台再看。构图沿用同一焦距，向东走下廊时左夜右昼，和原分镜左右相反。细金线运动时偶有走样，高架和门扇不进观台的静态影图。[桌面测量](build/signature/perf/summary.csv)是 llvmpipe 1024×768 绘制加读回。实体手柄、扬声器和掌机帧率未验。
- `main` 仍在 `c576d94`，保留原工作区，按委托未暂存、提交、推送、接机或部署。本轮由 Codex 主会话（GPT-6）整合、审图、测试，三位 Codex 内部子代理分别复现分镜、制作白庭内环和分桥，未递归增派。署名约定待确认。

## 12 月 19 日 · 早期独立美术样间《蚀》（历史记录）

以下是扩建前的玩法和验证范围。当前版本以本页首节为准。

无参数仍进子午台。仓库根目录运行 `./build/desktop-release/axiomfold --eclipse`，需要重新构建时用下方的桌面命令。WASD 移动，Shift 慢走，鼠标或方向键环顾。V 从共景依次切到套色、金线、剪影再回来，`[` 逆向切。R 回到开场，F12 截图，Esc 退出。样间没有跳跃、搬运、造物台或谜题。

[开场](build/eclipse/walk/00-opening.png) · [同机位换画法与原试作](build/eclipse/index.html) · [连续往返录像](build/eclipse/walk/walk.mp4) · [本机证据和复现命令](build/eclipse/README.md)。截图、录像、对照页与运行日志都在被忽略的 `build/eclipse/`，清理构建目录后会丢失。参考 JS 只在其中的 `reference/` 用于比图。

- [城市与廊桥](game/levels/EclipseCity.cpp)和[相机](game/levels/Eclipse.cpp)按人眼高度重接台阶和下框。入口在三道朱带右侧。走到另一头能从侧窗看见原来的阶梯，再沿窗边返回。为解决贴栏上行在坡顶卡住的问题，改过共用的 [PortalSweep](engine/spatial/PortalSweep.cpp)，补了[接触反例](tests/test_contacts.cpp)。
- [印版着色](assets/shaders/plate.frag)按眼点到最近表面的线段是否穿过框口选版。侧移到幡遮住夜空时，[核对的 2,883 个朱红像素](build/eclipse/logs/verify.log)全保留套色。还修过背面幡穿柱和底端斜踩上栏杆。薄线在运动中仍有走样。更多见[架构](ARCHITECTURE.md)和[体验记录](GAME_DESIGN.md)。
- 已用 [Release 真窗口键鼠](build/eclipse/trip/)往返。另用[只发输入的 60 Hz 路线](tests/test_eclipse.cpp)录下 3,619 帧，含出生帧。Mesa llvmpipe、GLES 3.2、1024×768。Debug、Release、ASan + UBSan 各 25/25。子午台无参出生图与旧图 RGB 一致，[11 条旧路线](build/eclipse/logs/replay-meridian.log)的 42,885 步状态吻合。离线 AArch64 链接和本地打包预检通过。真人初见、实体手柄和掌机画面及帧时间待验。
- 分支 `main`，HEAD 仍为 `c576d94`，保留原有工作区。按本次委托未暂存、提交、推送、接机或部署。Codex 主会话（GPT-6）负责实现、取舍和审图。三位 Codex 内部子代理分别复现参考、找碰撞反例和独立走访，未进一步转交。署名约定待确认。

## 12 月 12 日 · 子午台原交接

2026-12-12 · `main` 仍在 `c576d94`，工作区含此前和本轮未提交成果。无参数进入 **子午台 Meridian**，一段可回访的异常空间塔。12 月 9 日的环庭未通过真人试玩，12 月 10 日的 Solstice 改进了画面、碰撞与铜栅操作，用户仍认为玩法单薄。新版把独立运输、第五间房和观察实验放在一起。**仍待真人试玩。**

## 先玩

从仓库根目录运行。依赖和完整键位见 [README](README.md)。

```sh
cmake --preset desktop-release
cmake --build --preset desktop-release
./build/desktop-release/axiomfold
```

从海堤走到日晷的另一侧，再回头看。WASD 走，鼠标看，空格跳。按住左键或 F 拿东西，Q 拉近、E 推远，滚轮也可用。Z/C 转物件，按住右键锁住高度。松开抓取键放手，脱手后重新按。Backspace 回到上次成功抓取前，连人一起回退。R 重开，V 切线稿，Tab 进出造物台，Esc 退出。可加 `--mute`。无提示、计分或通关字幕。

## 空间与证据（含剧透）

[玩家视角和尺寸](GAME_DESIGN.md) · [引擎边界](ARCHITECTURE.md) · [闭路推导](RESEARCH.md) · [默认场景](game/levels/Meridian.cpp) · [本地证据索引](build/meridian/README.md)。图、录像和日志未入库，清理构建目录后会丢失。

- [五间方房](game/levels/FiveRooms.cpp)的外墙围住 2×2 四个开间。[逐窗搬入再取出](build/meridian/windows/)验证四套窗内外对应。[外圈、内圈和逆行](build/meridian/circuit/)用同一枚石印做记号。五个直角才回到 A，同一视角下，印从[三角](build/meridian/circuit/72-a-sign.png)变成[三横](build/meridian/circuit/72-b-sign.png)。无需搬印才可进 E，从 A 逆走一步就到。
- [工坊与断廊](game/levels/Harbour.cpp)共用第五间 E。看[主路日志](build/meridian/walk/walk.log)与[输入](build/meridian/walk/inputs.csv)。梁 #87 第 414 步由街窗 W 进入 E。高台通过[普通拱 T](build/meridian/walk/15-normal.png)或[方口 L](build/meridian/walk/17-end.png)看到同一根梁。[隔窗抓住](build/meridian/walk/18-unscaled-grip.png)仍为原长，中心第 2034 步出 L，2.60 m 变 5.20 m。[实际架桥](build/meridian/walk/25-span.png)后原身会撞低拱。第 2714 步人进 L 缩半，第 2940 步从 T 出，[梁依旧放大](build/meridian/walk/32-on-bridge.png)。
- [原梁试错](build/meridian/short/)含绕抓点转动、远端撞墙、在近岸垫脚、跳短落水、经 T 运回换口、架桥与过拱，没用重开和撤销。[反运](build/meridian/reverse/)第 2872 步梁从 L 缩回，最后回到街面原台。[石印实验](build/meridian/seal/)让印走 W→L→T→W，人在原处比较[出发前](build/meridian/seal/130-miniature.png)与[回来后](build/meridian/seal/137-keepsake.png)。[八分之一身高](build/meridian/gutter/)可不动梁，沿墙脚过沟、沿楼梯边的槽登顶。
- [取景庭](game/levels/Parallax.cpp)的熏晶框描出实际宽顶面。半身[正看](build/meridian/walk/35-straight.png)中路像接上了，[挪动](build/meridian/walk/35-displaced.png)后[侧看](build/meridian/walk/36-side.png)，断口分离，左路仍连着。镜片不改物理，也可[绕墙查看](build/meridian/walk/38-break.png)。走真坡、穿过同一座[日晷](build/meridian/walk/42-dial.png)、登[观象台](game/levels/Observatory.cpp)认出[四顶](build/meridian/walk/45-lookout.png)，可落回原路。

## 怎么核验

```sh
ctest --preset desktop-release --output-on-failure
# 从已有 CSV 开环重放。仅消费输入列，逐步核对状态。
./build/desktop-release/test_meridian --replay build/meridian/walk/inputs.csv
# 需可用的桌面 GLES。目录换新名可保留原检查结果。
./build/desktop-release/test_meridian build/meridian/recheck crossing
```

- [无参数窗口](build/meridian/window/)由 [xdotool 键鼠](build/meridian/inputs/final-window.txt)控制，覆盖出生、进巷、线稿、造物台、重开。另有三次独立窗口走访，见下。环境为私有 Xvfb、1024×768、Mesa llvmpipe GLES 3.2、D24S8。键鼠按时间驱动，受负载影响。
- [十一条行走路线](tests/test_meridian.cpp)从出生点起，程序按位置、视线和当前状态决定输入，只用 [InputState](tests/MeridianWalk.h) 操作。60 Hz，关键帧经实际渲染器截图。[开环复放](build/meridian/logs/replay.log)共 42,885 步，在同一 Release 构建中所有记录列一致。独立单元测试另有指定姿态和简化场景，不能互相替代。
- [主路录像](build/meridian/film/walk.mp4) · [五室环路](build/meridian/film/circuit.mp4) · [石印放大往返](build/meridian/film/seal.mp4)。按每步一帧离线渲染，音轨同步合成。[主路逐帧记录](build/meridian/film/walk/frames.csv)中每帧绘制次数中位数为 43，95 分位为 136，对应两项三角形统计为 29,516 和 99,362。远景和多门仍有压力。播放速率由模拟步长决定。
- [Debug](build/meridian/logs/desktop-debug-tests.log)、[Release](build/meridian/logs/desktop-release-tests.log)、[ASan + UBSan](build/meridian/logs/asan-tests.log) 各 24/24。[离线 ARM 链接](build/meridian/logs/arm-elf.log)和[本地打包预检](build/meridian/logs/package-dry-run.log)通过。没有连接掌机、部署、提交或推送。60 FPS 是待测目标。

## 走访后改了什么，哪些问题还在

- [wanderer](build/meridian/review/wanderer/observations.md)先抄近路、曾误从原窗折回，后来搬框验证中路。修了按下与转头同帧漏抓、门背板干扰和近处闪纹，增加量杆。[navigator](build/meridian/review/navigator/README.md)得到一次巷口提示才发现门，两处装饰圆盘都被当作机关。入口增加[铜绿雨棚](build/meridian/window/05-portico.png)，路口改为分叉嵌线。
- [mariner](build/meridian/review/mariner/observations.md)未获路线提示，独立搭桥、缩身、登顶，看见四顶后回去数房间，主动验证石印转向。初看镜框像箱子，往后退时矮墙挡桥。后续补室内浮雕、镜面斜光与刻度，降低梯口末端并改为透栏。对照[修改前](build/meridian/before-rail/45-rail.png)和[修改后](build/meridian/after-rail/45-rail.png)。三位均为 Codex 看图后操作键鼠，未让他们把最终版再当成初见。
- [搬运](game/mechanics/Carry.cpp)使用直立有向盒、水平支撑和失稳回收，一次最多横跨一个开口。没有自由翻倒。回收点被占用时需让开。极小尺度下台阶会难走，宜反穿或撤销。镜框可绕开。真人能否独立发现运输办法、愿不愿意回访、能否读懂镜内视差，仍需观察。手柄、实体扬声器、掌机画质与帧时间均未验。
- 本轮主会话整合并实看旧图、新图。10 个 Codex 内部子代理参与。puzzles 先独立推演谜题再实现取景庭，topology 做五室与输运，carry 做搬运与支撑，observatory 做观象台，aperture 做递归裁剪，resonance 做声音，tolerances 专找反例，其余三位负责上面的走访。子代理为 GPT-6.3 Astra，声音 high，其余 xhigh。主会话沿用 Desktop 选择，未核实自身 effort。未向其他模型或外部代理转交资料。

## 历史与留档

动工前有 22 个修改文件、12 个未跟踪文件。完整 188 个非忽略源文件及清单、原补丁、两个旧程序已存入本机 `/home/Akolic/.local/state/axiomfold/solstice-20261212-fISXZyv1/`。在独立的 `source/` 重建并通过原 6 项测试，见该目录的 `check.log`。需要精确旧版时从 `source.tar` 解到新目录，勿覆盖现工作区。`--solstice` 用当前引擎玩旧关卡，原[窗口](build/solstice/window/)、[步行图](build/solstice/walk/)、[抬升修复前](build/contact-lab/old.log)和[修复后](build/contact-lab/probe-new.log)仍保留。

11 月 25 日 `3a99beb` 为 M0 数学核与工具链，`6dc7a47` 撤去预设分工。11 月 26 日 `c576d94` 是 M1 里程碑。`--level 1/2` 保留旧序幕。旧发布回执 `.cache/deploy-logs/AxiomFold-20261126-150858-cd4e50a0.json` 只证明当时的发布。`deploy-app.py --dry-run` 也会连接设备，待用户安排。此前迁移、文档与 Solstice 有 GPT-6.2 Astra 参与。沿用原作者及 GPG 配置，模型邮箱和共同署名约定待确认。
