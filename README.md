## 2026-11-23：族基虚 device 与静态实现（用户定）

`SimCardDevice` 的挂载候选名称、日志和连接状态恢复经 `FamilyBase::device()` 访问 `DeviceBase`，不再使用代理函数；`FamilyDevice` 以 `final` 覆写 `device()` 并直接返回 `*this`。

验证：SimCardDevice CTest 4/4；主程序 CTest 8/8；设备生命周期 8/8；simonly CTest 11/11。

## 2026-11-23：连接身份改用对象地址并交由 QML 管理云台（用户定）

`SimCardParams::sourceKey` 改为 `const void*`，仅用于比较连接身份，不再依赖 `objectName`。`SimCardDevice` 删除 `objectOf` 和 C++ `destroyed` 注销链，新增 `removeGimbal`；两个 QML 页面按连接阶段在 `Acquired` 注册、`AboutToRelease/Released` 注销云台。候选云台列表和选中项行为不变。

验证：SimCardDevice CTest 4/4；主程序 CTest 8/8；设备生命周期 8/8；simonly CTest 11/11。

## 2026-11-22：风场读取归仿真官邸（用户定）

`hasValidGrid` 与 `windAt` 从 FamilyCore 迁入 `LidarForward`：运行时缩放校验、按高度反查分数下标及相邻风矢量插值都由仿真读取侧持有。`SimSpectrumGenerator` 与正向合成使用新入口，递增、递减和负缩放行为不变。

验证：SimCard Release 构建通过，CTest 4/4；风廓线专项和 simonly 回归通过。

## 2026-11-17：构造链接收 QObject 父对象（用户定）

SimCardHandle 构造显式接收 parent 并交入 Handle，LidarSimCardHandle 沿用继承构造，由 QThread/QObject 建立父子关系。原累积定时器和回调初始化保持，默认独立构造仍有效；采样、重试、取消及关闭链不变。验证见主程序维护操作，暂不推送。

## 2026-11-17：占用者名称使用标准字符串（用户定）

DeviceCore::holder 改为 optional<std::string> 后，换转台拒绝日志直接格式化返回的 UTF-8 名称，删除 toStdString 转换。占用判断、换转台、采样及取消链保持，验证见主程序维护操作；暂不推送。

## 2026-11-17：命令集合使用 vector（用户定）

Collector::buildStart/buildStop 和设备 stopCommands 接入 std::vector<std::vector<unsigned char>>。原 encode 在命令集合出口转为自有字节；请求号、累积/停止命令、重试生成新身份以及旧结果拒收保持。

不新增命令缓存或兼容包装。验证见主程序 docs/maintenance/validation.md；使用相邻源码覆盖，暂不推送。

## 2026-11-17：onTX 接入 vector 只读引用（用户定）

onTX 输入统一为 const std::vector<unsigned char>&，同步传参不复制调用方数组；RX 仍用只读 span。仿真命令解码和工作线程交付保持，裁决仍取得独立字节所有权。 不新增成员状态；使用相邻本地 HandleCore 源码覆盖，远端锁定版本暂不变，不推送。Windows build-rxspan 独立 Handle Release 与 CTest 1/1 通过。 证据见主程序 docs/maintenance/validation.md 本轮记录。

## 2026-11-14：connSend 引用传输验证

发送实现/测试替身适配 connSend 的 vector 只读引用；生产 RX 保持 span。Windows Release 独立构建和 CTest 1/1 通过，主程序增量构建和生命周期 8/8、8 秒离屏冒烟通过。证据相邻主程序 build/connsend-SimCardDevice-*.log。无硬件操作，仅本地、不推送。

## 2026-11-14：connSend 使用自有数组的只读引用（用户定）

connSend 覆盖改为 const std::vector<unsigned char>&，与 HandleCore 保持一致；仅同步读取最终报文字节，不增加成员缓存或兼容转发。接收视图、协议、重连及关闭行为不变。

## 2026-11-14：vector 引用发送验证

测试命令适配 const vector& 发送入口；Windows 独立构建、公开头及 CTest 1/1 通过。证据主程序 build/vectorsend-SimCardDevice-{build,test}.log。未操作硬件、不推送。

## 2026-11-14：onData 只读 span 验证

上传/测试替身适配 span；只在现有 Qt 解析或断言边界借用适配。Windows 独立构建、公开头和 CTest 1/1 通过；日志在主程序 build/ondata-SimCardDevice-{build,test}.log。仅本地，不推送，无真实硬件操作。

## 2026-11-14：发送裁决所有权与收发 span（用户定）

适配拥有型 TXRuling 与只读 span 收发口。Windows Release 独立构建及 CTest 1/1 通过；原输入寿命、排队所有权和协议字节回归通过。日志：相邻主程序 build/wire-SimCardDevice-{build,test}.log。重连、关闭与业务时序保持，仅本地提交，不推送；不涉及实物测试。

## 2026-11-14：Handle 收发边界

采集 Handle 的收包 sink、onRX/onTX、connSend 改用只读 span。发送裁决拥有字节，命令同步解析后仅保存请求值；连接回报只在同步派发期间借用。 发送顺序、重连和关闭不变；本轮不部署硬件、不推送。统一契约见 HandleCore/docs/reference.md。

## 2026-11-14：适配只读发送视图

Handle 测试适配只读 span 单条发送入口，临时 QByteArray 只在完整发送表达式内借用；生产采样、取消、历史输入和线程关闭保持。

Windows build-rxspan 构建及 Handle 测试 1/1 通过；日志 sendspan-{build,test}.log；主程序生命周期回归 8/8 通过。 本轮不推送。

## 2026-11-14：UTF-8 日志接口（用户定）

仿真 Handle 与采集设备日志统一为 UTF-8 std::string；场景设置、风场描述和动态消息改用 std::format，原有指定的小数精度保持。只改日志和接收测试，不改场景历史、合成、采样和生命周期。

需要支持 C++20 std::format 的标准库。本轮仅本地修改与验证，不推送。

验证：独立 Handle 测试 1/1（build-rxspan/logstring-*.log）、FamilyCore processing_contract 1/1、主程序增量构建及生命周期 8/8 通过。

## 历史：2026-11-14 TXRuling 只读 span（已被上方拥有型裁决取代）

onTX 返回输入字节的只读 span，命令仍在 connSend 同步解码为自有参数。 重连和关闭保持，与本地 HandleCore 同批使用，暂不推送。

Windows build-rxspan 独立 Handle 构建及 sim_card_probe 1/1 通过。 Windows 日志为上述构建目录的 txspan-{build,test}.log。

## 2026-11-14：只读 span 接收裁决（用户定）

2026-11-14 接收裁决适配：onRX 返回 `std::span<const unsigned char>` 借用接收数据，onData 同步借用只读 span，现有 Qt 解析器在消费处零拷贝适配。留存或异步投递前必须复制取得字节所有权，不能仅浅拷贝视图。协议、重连和关闭逻辑不变；与本地 HandleCore 同批使用，尚未推送。

Windows/MSVC：build-rxspan 独立 Handle 构建及 sim_card_probe 1/1 通过。验证日志为相应构建目录下 rxspan-build.log / rxspan-test.log（Linux 使用上述命名）。

## 2026-11-14：清理 Collector 元类型登记（用户定）

删除无用户的 Collector 只读份额 Q_DECLARE_METATYPE 声明；Collector 仅在 C++ 收集、协程及四束历史中流转。通道结果及风廓线的 Qt/QML 登记保持，算法、保存格式、取消链与数据保活方式不变。曲面轴配置和谱页保活范围暂缓；本轮不推送。

验证：主程序原 build Windows/MSVC Release 增量构建通过，覆盖本官邸的元对象、QML 类型登记及链接；8 秒离屏存活冒烟通过，stderr 为空。仅本地验证，未连接实物。证据见 LiDAR_DataACQ/build/collector-metatype-build.log 与 collector-metatype-smoke.{out,err,json}。

## 2026-11-14：静态功率谱、径向风与 CNR（用户定）

虚拟卡凑齐后直接填写 Spectrum<SimCardChannelSpec> 的最终数组；径向风/CNR、QML 图页接线改用静态帧只读份额，删除动态谱转换和旧信号。真值风场、随机序列、累积窗口、请求号、取消、四束历史和保存口径保持。

本轮仅本地联调，不推送；与配套 FamilyCore、ChartCore 及官邸源码一起使用。

验证：Windows/MSVC Release 构建及 CTest 4/4 通过，覆盖协议参数、静态收集帧、前向合成和 QML 页面；主程序三任务生命周期回归另通过。固定累积窗口、随机序列与取消链保持。证据：build-params/static-frames*.log 与 Testing/Temporary/LastTest.log。

## 2026-11-14：仿真正向模型归属（用户定）

LidarForward.h 从 Algorithm 移入本库 include，随其迁入前向投影与缺测验证。风场、探测器配置和谱合成继续由仿真官邸负责；模型直接使用 FamilyCore 的风廓线帧、插值与转台模型，通用数学仍来自 Algorithm。随机数序列、固定累积窗口、谱布局、四束历史与共享份额不变，不在 Algorithm 保留转发头。

Windows/MSVC Release、公开头编译和 CTest 4/4 通过，覆盖页面、正向投影、合成与 Handle 采样/取消。未更新远端版本，不推送。

## 2026-11-14：接入 FamilyCore（用户定）

依赖声明与开关改用 FamilyCore / FAMILYCORE_WITH_*，协程头由 DeviceCore 提供。当前仅本地整理，GitHub 仍为 TaskCore，旧固定提交暂不更新；联调使用 `FETCHCONTENT_SOURCE_DIR_LIDAR_FAMILYCORE` 指向相邻 FamilyCore，并覆盖配套 DeviceCore/Algorithm 等源码。Windows 主程序或 simonly 的实际消费目标构建通过，业务与数据格式不变；未推送、未更新交付包。

## 2026-11-14：删除 WindField.h（用户定）

Windows/MSVC Release 与公开头编译通过，CTest 3/3；simonly 整体回归 10/10。

仿真真值统一为 `VerticalWindProfileUnit<SimCardChannelSpec>`，使用 450 层、0 m 起点、60 m 间距及 90° 高度角，保持原真值高度网格。帧在最终地址填充后发布只读共享份额，场景历史、在途采样与真值图共用原数组；不新增包装层。`WindField.h` 与其动态 `Frame`、工厂入口删除。

匀强、线性剪切的生成收回 SimCardDevice 的 `WindFieldSource::field<Spec>`；算法层 `WindProfile::windAt` 直接采样新帧，保留 ENU 插值、边界外取端值、精确节点和缺测行为。投影后网格仍检查有限正步长；层数和规格轴由编译期约束。时域变化、随机序列、固定累积窗口、四束反演、保存格式与取消链不变。下方历史记录中 WindField/视图相关旧接口由本条取代。本轮不推送。

## 2026-11-14 风廓线原帧直接传输（用户定）

反演结果直接传递 VerticalWindProfileUnit<SimCardChannelSpec> 的只读份额；真值直接传递 shared_ptr<const WindField::Frame>。两图使用各自的具体原帧历史，删除 shareWindProfile 及旧元类型接线；不复制风层，不改变四束、场景历史、随机序列或算法。Windows/MSVC Release 构建及 CTest 3/3 通过；simonly 整体运行与页面回归 10/10 通过。 本轮不推送。

## 2026-11-13 仿真直接持有风场帧（用户定）

SimSceneStamp 和采样输入直接持有 shared_ptr<const WindField::Frame>，历史覆盖后在途采样仍保活原帧；合成器直接调用原帧的 hasValidGrid 和 windAt，不再通过 WindProfileView。仅 truthReady / publishTruth 在真值绘图边界创建视图，共用原数组；重复发布保证时间和数组相同，不保证视图对象地址相同。DAQ、绘图和保存接口、四束历史及算法保持不变。

验证覆盖原帧无复制、历史覆盖后的保活与最后份额释放、插值、相同随机种子下与原视图路径生成的谱完全一致，以及无效网格和空帧拒绝；保留累积窗口、随机序列和重连测试。本轮不推送。

## 2026-11-13 仿真数组传输收尾（用户定）

采样输入持有只读角度窗口份额，取数不再从 QVariant 深拷贝历史；后台仍拥有独立窗口，不借用图窗的环形缓冲。首个有效分段的合成谱移动给累加数组，后续按原顺序累加，随机序列和线协议不变。

风场工厂直接接收时间与网格参数，不再每拍分配空白风矢量模板。synthesis 专项覆盖角度/风场分段积分、密集角度、缺失输入和随机序列跨请求保持及换种子重置。

# SimCardDevice

## 场景历史（2026-11-13 用户定）

删除 SceneSlot 与独立参数槽数组，`SimSceneStamp` 将只读风场帧及对应探测参数一起按值纳入 `WallClockHistory`，时间从帧读取。采样复用公共窗口抽取；仍要求起点覆盖和有序历史，并排除恰好在终点变化的场景（积分区间为 `[begin, end)`）。

取数归主线程；交给后台前复制本次窗口的场景值/只读帧份额，不交借用范围。最新真值发布、固定累积窗口、合成、随机数、重试和取消关闭行为不变。采样帧直接从 `WindField.h` 引入；`WindProfile.h` 仅用于保留的绘图/DAQ 边界。


2026-11-13：适配 Algorithm 的 RadialWindCalculation 计算命名空间，为同级 RadialWind<Spec> 静态数据类型让出名称；现有计算公式、传输与保存链路不变。

2026-11-13 用户定：通道规格的距离门数量与频点数量分别命名为 `rangeGateCount`、`frequencyBinCount`，取代 `rows`、`columns`。同步规格使用方，数值与数据布局不变；通用二维传输对象和 SpectrumLike 的行列接口保持。

2026-11-12：场景风廓线的网格元素改为 std::optional<LinAlg::Vec3>，生成器填入实际 ENU 值；缺测不再藏在 Vec3 内。采样、累积窗口、线程和取消行为保持。

本轮验证：通过主程序 build/virtual-lifecycle 使用本地依赖构建设备与任务目标，CTest 8/8 通过，包含历史采样与合成链。未单独重跑本仓库完整测试。

2026-11-10 用户定（凑帧归官邸）：一包即一整帧，`assemble` 校验请求号后去掉报头直接解析，不攒缓冲。

2026-11-10 用户定（收包与解析分离）：收包校验请求号，去掉报头后 `store`；`decode` 把 quint16 转为功率谱。

2026-11-10 用户定（二维线性数组）：通道规格给出功率谱网格；频点间隔 `binMHz = 1`（频点 i 记作 i MHz），合成器系数由 λ/2 × binMHz 派生。

2026-11-10 用户定（波长与抽稀）：`wavelengthM = 1.55 μm`（用户定）交族基，合成器 `freq2WsSlope` 由 λ/2 派生（频点 i 记作 i MHz），合成与反演同步由 1.0 变为 0.775 m/s/bin。

2026-11-10 用户定（线性数组）：通道规格以 `radialWind = cnr = LinearArray<double>(起点, 门距)` 给出距离轴；`radialReady` 发线性数组，页面原样交给径向风图。

2026-11-10 用户定：通道规格改为起点 + 步长（第 0 门在 0 m），`radialReady` 不带斜距、`profileReady` 发均匀风廓线；页面统一用 `Wind2DView`（配置含 `rangeStart`）与 `WindBarbItem`。页面测试补充族信号经页面交给图窗不出 QML 类型警告的检查。同时修正 2026-11-09 DAQ 第一步引入的回归：族层当时发非均匀风廓线，本页均匀 `WindBarbItem` 收不进（风羽图无数据）；通道斜距也由原 (k+1)·门距 变成 k·门距。现按用户定统一为第 0 门在 0 m。

2026-11-09 用户定（DAQ 第二步）：Collector 的 createPrototype（只读原型）改为 `create(const DAQParameters&)`，按请求参数造完整实例并备齐收集区；makeSelf 只供看门狗重试，复用 create。

2026-11-09 用户定：删除处理线程、中间 Core 与型号处理 lambda；末端直接继承 `DAQDevice<HandleT, CollectorT>`，唯一 QObject 来自 Handle。Collector 继承族基的通道数组，型号只给通道规格并按协议整理功率谱，收齐末包调用 complete() 由族基在收包线程做标准处理；显示、落盘（每帧一个 JSON）与风廓线由族层完成。页面改接族信号 spectrumReady/radialReady/profileReady（按通道下标），family 改为 QtObject，删除 device.device 自引用。单路 SIM，与合成器同一组标定。删除 SimCardProcessing.h。验证：独立构建零警告，CTest 2/2。

2026-11-09 用户定：云台族基不再是 QObject。虚拟卡登记云台仍收 QObject* 并交叉转换验族，退场监听设备对象本身的 destroyed；取名称/QML 父页时经同一对象交叉转换到 QObject。页面 gimbals/gimbal 类型改为 QtObject。本卡（DAQ 族）不变。

2026-11-03 上传接口：官邸仍拥有唯一具体 Core；Core 继承 `Device<HandleT, CollectorT>`，Device 直接继承 Handle 并重写 onData。Core 只提供 Qt 属性、锁信号与末端预析构；不增设上传回调、状态缓存或逐包信号转发。协议、Collector 与 UI 逻辑保持。

全功能与 simonly 页面共用的采集图窗统一命名为 `功率谱`、`径向风`、`风廓线`，径向风页继续包含风速和 CNR；独立的 `风场真值` 图保持原名称。仅调整名称，不改历史采样、处理与保存接口。

LiDAR 的独立官邸：具体 C++ 后端、Collector/协议/处理逻辑及其 QML 页面在同一仓库维护。来自 LiDAR_DataACQ master `5cc6d65`，分仓后的全功能入口保持原行为。

验证：MSVC Release、公开头编译与 CTest 2/2 通过；QML 官邸冒烟与采样机制验证通过。 使用本地依赖覆盖，未推送。

## 边界与接入

- QML 模块：`Lidar.SimCard`；页面：`SimCardModule`。
- CMake 目标：`Lidar::SimCardDevice`；静态插件：`LidarSimCardDeviceplugin`，最终可执行文件显式 `Q_IMPORT_QML_PLUGIN(LidarSimCardDevicePlugin)`，并导入 TaskUI/UI/Charts 的静态插件。
- 页面以 attached 对象拥有唯一具体后端，后端不能在 QML 直接创建。设备通过只读 `family` 借出族引用；任务页面只接收族列表，不依赖设备官邸。
- 依赖由 `cmake/Dependencies.cmake` 固定到提交；可用标准 FetchContent 源码覆盖做联调。多个官邸并用时，先开启所有需要的 HandleCore/FamilyCore 可选项，再配置共享库，避免已创建目标后补开模块。
- 保留 QML 角度/风场历史源；不显示窗口时仍需创建历史对象，但可以关闭绘制。

## 构建与验证

C++20、CMake >= 3.28、Qt 6.11.2（Quick/Qml/GuiPrivate/ShaderTools）。Windows 使用 MSVC x64；Linux 使用 GCC，Qt 与原生依赖由环境提供。

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="<Qt前缀;需要的原生依赖前缀>"
cmake --build build --config Release --parallel 2
ctest --test-dir build -C Release --output-on-failure
cmake --build build --config Release --target LidarSimCardDevice_qmllint
```

独立测试逐头编译、创建真实页面并销毁后端；不连接实物设备。硬件收发仍需对应设备实测。主程序负责跨官邸仿真、任务及取消链回归。

## 许可

MIT，Copyright (c) 2026 周涛（ZHOU TAO）。Qt、libserialport、libpcap/Npcap 等依赖各自授权，MIT 不替代这些许可；详见 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)。本仓库不包含第三方 SDK、运行库或驱动。

## 两套 QML 官邸（2026-10-27）

同一 QML 模块同时提供 `SimCardModule`（全功能）和 `SimCardSimOnlyModule`（数字样机）。每个页面以 Qt attached 机制拥有唯一的同类型 C++ 后端，没有第二套设备/任务实现。全功能主程序继续使用原入口。

simonly 页面接收唯一云台设备 gimbal（QtObject），保留完整风场、探测器、环境及四个图窗，不提供单卡试采、挂载选择或保存设置。两套页面共用 SimWindFields、SimDetectorFields、SimCardPlots。配置应用后 captureScene 同步记录完整场景，再由应用连接；历史查询仍经云台 QML 官邸。field 暴露 WindFieldSource 的实际只读类型，设置和采样机制不变。

[LiDAR_DataACQ-simonly](https://github.com/Lateef-ZHOU/LiDAR_DataACQ-simonly) 通过固定版本装配这些入口，负责 JSON、命令行、设备就绪后启动和系统信号取消。窗口隐藏仍保留历史，不触发实际绘制。测试创建两套真实页面并检查后端唯一性、销毁和精简分区；跨设备的三任务采样与保存由应用集成测试覆盖。

## 资源阶段通知（2026-11-02）

连接采用 HandleCore 的 `connectionChanged(ResourcePhase)`；主动关闭前在所属线程同步发 `AboutToRelease`，完成事件用于回读现状。页面借出已有 `deviceState` 机制对象，不再保存 isOpen/isLocked/holder 的 QML 转交属性；标签通过连接/锁完成阶段回读，不恢复通用 statusChanged。固定依赖已同步；本轮提交尚未推送，验证使用显式本地源码覆盖。


2026-11-03 验证：Windows Qt 6.11.2 主程序 Release 编译、15 组 QML 检查、跨官邸生命周期和三任务回归 7/7 通过。接口联调使用相邻源码覆盖，新依赖固定为本地提交，尚未推送；未连接实物设备或更新板卡。

## 官邸自有的仿真 Handle（2026-11-03）

Handle、内部协议及其测试由 HandleCore 原样迁回；头文件名与目标名保持，运行、重连、取消及关闭逻辑不变。`handle/` 可独立构建，仅需 Qt Core >= 6.8.3、C++20 与 HandleCore，不依赖 QML。完整官邸仍需上面的 Qt Quick 依赖。

```sh
cmake -S handle -B build-handle -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="<Qt前缀>"
cmake --build build-handle --config Release --parallel 4
ctest --test-dir build-handle -C Release --output-on-failure
```

本仓库提供 `Lidar::SimCard`；完整官邸构建自动包含该目标及 `tests/handle`。HandleCore 不再提供仿真模块开关。仿真协议仍只用于进程内部，不作为网络协议。

- `Generator` 提供 `using Input = ...` 和 `QByteArray synthesize(quint64 requestId, RxTime begin, RxTime end, const Input &)`。concept 要求默认构造及准确返回类型；Input 可移动即可，合成器无需可复制或移动。合成器按值放在连接中，在工作线程构造、连续使用、销毁，不能每次请求重建；随机数等算法状态随连接保持。重连会建立新的合成器。
- `SimCardParams<Input>`：`sourceKey` 表示数据源身份，`capture(begin,end)` 在所属线程同步返回 `optional<Input>`。相等比较只看 sourceKey；已连接且同 key 的 start 不替换查询函数，换源用新 key 或先 stop。缺少 capture 在打开时失败；回调所借用的对象必须存活到 stop 返回，输入须自持快照，后台不能回访 UI。
- 收到 Accumulate 即固定 system_clock 起止窗口，用所属线程单发 PreciseTimer 等待，到点取数；界面忙导致迟到时仍查询原窗口。累积秒数须为 1..INT_MAX/1000。快照移动进绑定原连接 QObject 的排队闭包，worker 调用合成器，非空结果按原请求窗口结束时刻交付。Handle 不认识风场、角度、采样算法或输出谱布局；请求号与具体输出字节的关联由合成器落实。
- `nullopt` 不启动合成，空 QByteArray 不交付，两者均静默。Stop 仅撤销请求号匹配的待计时请求，旧 Stop 不影响新请求。已经进入后台的工作保持原请求号，可完成交付，由应用 Collector 拒绝过期结果；不新增取消令牌、阻塞取数、超时或排空。
- 同步关闭先撤 timer/pending，再向原连接队列投递退出并等待工作线程；排队闭包不强持连接、不借新连接。HandleBase 的首连失败、重连、RX/TX 与关闭机制未改。`SimCardWire::Command` 保留原生 POD 布局和 Accumulate/Stop，编解码仅接受 Command 和结果头的 quint64 请求号；它是进程内部协议，不作为跨 ABI 网络协议。

本轮验证：Windows/MSVC/Qt 6.11.2 完整官邸 Release 与独立头编译通过，页面及 Handle CTest 2/2；Qt Core 独立入口 1/1。Linux/GCC 16.2.1/Qt Core 6.8.3 独立入口 1/1，未测 Linux QML 页面或 ARM。主程序生命周期与三任务回归 7/7、Collector 验证 2/2、八秒冒烟通过，两官邸 qmllint 完成并保留既有静态分析提示。证据 build-migration、build-handle 及 Linux ~/.cache/lidar-sim-handle-move-20261103。固定本地 HandleCore 与 TaskCore 提交，联调使用源码覆盖；未推送。

## 源码目录（2026-11-03）

公开文件直接放在 `include/`，引用时使用文件名，不再携带原单仓库的业务目录前缀。CMake 目标名称、C++ 类型和 QML 模块名保持不变；使用方须同步更新头文件路径及固定依赖版本。

目录整理验证（2026-11-03）：Windows：公开头独立编译、页面和 Handle 测试 2/2 通过；Linux Qt Core 6.8.3：独立 Handle 构建、CTest 1/1 通过。本轮通过本地源码覆盖验证，固定依赖同步更新到本地提交；尚未推送，不代表已验证远端拉取。

## 2026-11-04：设备日志直接接线（用户定）

删除具体设备的 logSource 自引用属性，QML 直接监听现有设备对象的 logMessage/connectionChanged；设备失败日志直接调用继承自 Handle 的信号。协议、收发、重连和关闭顺序不变。 本轮仅本地整理，未推送；Windows 集成验证记录见主程序维护操作。

## 2026-11-04：设备身份与占用查询（用户定）

设备名称/副标题由构造传入 DeviceBase 的公开 const 成员，Qt 通过 MEMBER CONSTANT 直接暴露；占用查询只保留 holder，Qt 用无效 QVariant 表示空闲、字符串表示占用，删除 isLocked 属性。既有连接、重连、收发和取消逻辑保持。

本轮仅本地整理；集成验证记录见主程序 docs/maintenance/validation.md，不推送。


## 2026-11-04：Handle 连接入口统一（用户定）

仿真 Handle 验证同步使用 open/close 连接入口；定时器、合成、采集任务及重连关闭行为不变。

Windows 独立 Handle 构建与 CTest 1/1 通过，主程序增量构建和八秒离屏冒烟通过。 依赖固定到相邻本地提交，尚未推送，联调使用源码覆盖。

## 2026-11-04：进料在消费端取值（用户定）

Collector 的 onFeed 接收 optional<QByteArray> 的 const 引用，由本型号解析端取出字节。空输入由 DeviceCore 公共 feed 拦截；请求号、解析及收齐规则不变。

本轮仅本地整理，不推送；集成验证见主程序维护记录。

2026-11-05 表单统一（用户定）：舒适区双输入列采用 FieldStrip 权重，范围和输入值仍由官邸管理。 公共视觉规格由 UICore 提供，不增加业务状态。Windows 主程序增量构建、八秒离屏冒烟通过；固定依赖在本地更新，暂不推送。


### 2026-11-05 公共视觉与连接布局

说明与小标题使用 UICore HintText/Subheading，当前折减使用 ReadoutValue；风场配置、布局和采样行为不变。 本轮仅本地整理，未推送；Windows 集成验证记录见主程序维护操作。

### 2026-11-05 表单行距补齐

SimWindFields 与 SimDetectorFields 的普通行距明确使用 UICore FormStyle.rowSpacing，已有组间距、字段布局和业务参数保持。主程序 Windows 增量构建及八秒冒烟通过；仅本地提交，未推送。


### 2026-11-05 连接间距、累积默认值与径向风页面整理

虚拟卡默认累积时间统一为1秒；显式输入及仿真采样行为保持。

主程序 Windows Release 增量构建、八秒桌面冒烟及四窗口装配检查通过；运行 stderr 为空，保留既有 CDL5/Qt 生成代码 C4702 编译警告。仅本地验证，未连接硬件、未推送。


## 2026-11-13：不可变墙钟风廓线（用户定）

虚拟风场使用独立的 WindField::Frame：const 墙钟时间及 const 高度网格，生成结束后一次性构造；与实际采集通道的 VerticalWindProfileUnit<Spec> 区分。场景历史和真值图共享保活原帧的只读份额，固定累积窗口、历史抽取和合成行为保持。

本轮使用本地源码覆盖验证，尚未推送；具体集成验证见主程序维护操作。

## 2026-11-13：大数组固定对象与只读传输

功率谱、径向风和 CNR 信号改传只读共享数组份额。WindFieldSource 直接发布工厂构建的只读风场帧，取消临时 Frame 的整体移动；场景历史、采样、取消和仿真数值不变。

本轮使用本地源码依赖验证；上游及本库暂不推送，远端固定版本未更新。

2026-11-13 本轮验证：Windows/MSVC Release 构建及公开头独立编译通过；build-params 中 CTest 2/2 通过。使用本地源码依赖，未验证 Linux 或远端拉取；暂不推送。

