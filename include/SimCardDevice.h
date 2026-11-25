#pragma once
#include <QDir>
#include <filesystem>
#include <string>
#include <format>
#include "WindBarbItem.h"
#include "ChartTypes.h"
#include "SurfaceItem.h"
#include "Wind2DItem.h"
#include <QtQml/qqmlregistration.h>
#include "DAQChartSpecification.h"
#include "DAQFamily/AcqSaver.h"
#include "DAQFamily/DAQFrames.h"
#include "WallClockHistory.h"
#include <boost/circular_buffer.hpp>
#include <algorithm>
#include <chrono>
#include <functional>
#include <memory>
#include <optional>
#include <utility>
#include <vector>
#include <QObject>
#include <QString>
#include <QVariant>
#include <QVariantMap>
#include <QTimer>
#include <QUrl>
#include <QVector>

#include "LidarForward.h"     // Detector / Environment / Degradation
#include "DAQFamily/DAQDevice.h"           // 采集卡族两层
#include "SimCardRunSide.h"  // 宪法 + 收集器
#include "WindFieldSource.h" // 虚拟风场源
#include "GMBFamily/GMBDevice.h"           // GMBFamily：所架云台的连接、身份与退场通知
#include "LidarSimCardHandle.h"    // 连接机制：钟 + 采样器

// Qt 只登记具体结果元组；各项仍指向算法生成的原帧。
using SimCardProfiles = std::tuple<AcqSaver::ProfileChannel::Data<SimCardRange>>;
using SimCardChannels = std::shared_ptr<const SimCardCollector::Frame>;
struct SimCardChannelsQml {
    Q_GADGET
    QML_FOREIGN(SimCardChannels)
    QML_ANONYMOUS
};
struct SimCardProfilesQml
{
    Q_GADGET
    QML_FOREIGN(SimCardProfiles)
    QML_ANONYMOUS
};

using SimTruthFrame = std::shared_ptr<const WindProfileFrame<SimCardRange>>;
struct SimTruthFrameQml
{
    Q_GADGET
    QML_FOREIGN(SimTruthFrame)
    QML_ANONYMOUS
};
// 虚拟采集卡：主线程维护场景历史和页面设置，Handle 主线程按固定累积窗取数。
// 风廓线与真值图共享 const 帧；角度由 QML 创建的 AngleChartItem 独持历史。
// 交给 Handle 工作线程的计算输入仅含值与只读帧份额，不捕获页面或设备。
// Qt 元对象末端：Handle、Device 与采集卡族共用这一个 QObject；析构首句先停节拍再拆派生状态。
class SimCardDevice final
#ifdef Q_MOC_RUN
    : public LidarSimCardHandle // 元对象基类：唯一 QObject 来自 Handle，模板层不加 Q_OBJECT。
#else
    : public DAQDevice<LidarSimCardHandle, SimCardCollector>
#endif
{
    Q_OBJECT
    Q_PROPERTY(std::string displayName MEMBER displayName CONSTANT)
    Q_PROPERTY(std::string subtitle MEMBER subtitle CONSTANT)
    Q_PROPERTY(bool isOpen READ isOpen)
    Q_PROPERTY(QVariant holder READ qmlHolder)
    QML_ELEMENT
    QML_ATTACHED(SimCardDevice)
    QML_UNCREATABLE("由对应 QML 官邸创建和拥有")
    // 采集设置的型号范围与初值；可编辑值由 QML 官邸持有。
    Q_PROPERTY(QVariantMap acquisitionParameters READ acquisitionParameters CONSTANT)
    // ── 架在哪台云台上：名单（主名称、副名称）+ 选中的下标；QML 组合显示 ──
    Q_PROPERTY(QVariantList mountOptions READ mountOptions NOTIFY mountOptionsChanged)
    Q_PROPERTY(int mount READ mount WRITE setMount NOTIFY mountChanged)
    // ── 场景：风场源是对象（页面直接编辑它），其余是数 ──
    Q_PROPERTY(WindFieldSource *field READ fieldSource CONSTANT)
    Q_PROPERTY(double cnrAt1km READ cnrAt1km WRITE setCnrAt1km NOTIFY sceneChanged)
    Q_PROPERTY(double extinction READ extinction WRITE setExtinction NOTIFY sceneChanged)
    Q_PROPERTY(double overlapRange READ overlapRange WRITE setOverlapRange NOTIFY sceneChanged)
    Q_PROPERTY(double floorCounts READ floorCounts WRITE setFloorCounts NOTIFY sceneChanged)
    Q_PROPERTY(double peakWidth READ peakWidth WRITE setPeakWidth NOTIFY sceneChanged)
    Q_PROPERTY(double temperature READ temperature WRITE setTemperature NOTIFY sceneChanged)
    Q_PROPERTY(double lowC READ lowC WRITE setLowC NOTIFY sceneChanged)
    Q_PROPERTY(double highC READ highC WRITE setHighC NOTIFY sceneChanged)
    Q_PROPERTY(double dbPerDegBelow READ dbPerDegBelow WRITE setDbPerDegBelow NOTIFY sceneChanged)
    Q_PROPERTY(double dbPerDegAbove READ dbPerDegAbove WRITE setDbPerDegAbove NOTIFY sceneChanged)
    Q_PROPERTY(double penaltyDb READ penaltyDb NOTIFY sceneChanged) // 只读：当前环境折减，页面回显
    Q_PROPERTY(int seed READ seed WRITE setSeed NOTIFY sceneChanged)
    Q_PROPERTY(int rows READ rows CONSTANT)
    Q_PROPERTY(int cols READ cols CONSTANT)
    Q_PROPERTY(double gateSpacing READ gateSpacing CONSTANT)

public:
    static SimCardDevice *qmlAttachedProperties(QObject *owner) { return new SimCardDevice({}, owner); }
    // 页面初建时复用最新帧；时间、层数组和周期通知完全相同。
    Q_INVOKABLE void publishTruth()
    {
        if (!scenes_.empty()) Q_EMIT truthReady(scenes_.back().profile);
    }
    // JSON 配置一次写完后，立即把完整场景纳入采样历史。
    Q_INVOKABLE void captureScene() { onTick(); }
    using Mounts = std::vector<std::reference_wrapper<GMBFamily>>;

    // mounts = 可以架上去的云台（装配根交，次序即页面次序）；出生选中虚拟云台（没有就选第一台），连接时才架上去起采样器。
    explicit SimCardDevice(Mounts mounts, QObject *parent = nullptr)
        : DAQDevice("采集·仿真", "450×200", parent)
    {
        setObjectName(QStringLiteral("SimCard")); // ASCII 标识：落盘会话目录名用
        for (GMBFamily &gimbal : mounts) addGimbal(dynamic_cast<QObject *>(&gimbal));
        tick_.setInterval(SimCardConfig::fieldTick);
        connect(&tick_, &QTimer::timeout, this, &SimCardDevice::onTick);
        onTick(); // 出生先出业务快照；页面初建经 publishTruth 取得同一拍的真值列
        tick_.start();
        connect(&field_, &WindFieldSource::changed, this, &SimCardDevice::onFieldChanged);
    }

    ~SimCardDevice() override { PreDestruction(); }

    [[nodiscard]] QVariantMap acquisitionParameters() const { return {{"accumMin", SimCardConfig::AccumSecMin}, {"accumMax", SimCardConfig::AccumSecMax},
                 {"accumDefault", SimCardConfig::AccumSecDefault}, {"saveDirDefault", QUrl::fromLocalFile(QDir::currentPath())}}; }

    // 型号判据：累积时间须在 仿真卡 的范围内，越界记录原因并返回空；不造 Collector、不发令。
    [[nodiscard]] std::optional<DAQParameters> paramsFor(int accumSec, std::optional<WorldModel> pose,
        std::optional<std::filesystem::path> saveRoot, std::string sessionDir, bool sync) const override
    {
        if (accumSec < SimCardConfig::AccumSecMin || accumSec > SimCardConfig::AccumSecMax)
        {
            Q_EMIT this->logMessage(std::format("累积时间 {} 秒超出本型号范围（{}~{} 秒），未启动", accumSec, SimCardConfig::AccumSecMin, SimCardConfig::AccumSecMax));
            return std::nullopt;
        }
        return DAQParameters(*this, accumSec, std::move(pose), std::move(saveRoot), std::move(sessionDir), sync);
    }
    // 仿真卡的停机命令只撤指定请求号的请求；没有 run 时无可停。
    std::vector<std::vector<unsigned char>> stopCommands() const override { return {}; }
    Q_INVOKABLE [[nodiscard]] QVariantMap chartParameters() const
    {
        const QVariantMap truthConfiguration{
            {"heightBins", rows()}, {"maxHeight", rows() * gateSpacing()},
            {"windowSeconds", SimCardConfig::truthWindowSec},
            {"columnSeconds", std::chrono::duration<double>(SimCardConfig::fieldTick).count()}};
        const auto plotConfiguration = DAQChartSpecification::make<SimCardRange, SimCardFrequency>(
            -static_cast<int>(SimCardConfig::geometry.wsAbsMax()),
            static_cast<int>(SimCardConfig::geometry.wsAbsMax()), SimCardConfig::maxCounts);
        return {{"truthConfiguration", truthConfiguration},
                 {"plotConfiguration", plotConfiguration}};
    }

    // 云台 QML 官邸逐台登记；设备退场先断开当前采样链，再撤销借用。
    Q_INVOKABLE void addGimbal(QObject *object)
    {
        auto *gimbal = dynamic_cast<GMBFamily *>(object);
        if (!gimbal || std::ranges::any_of(mounts_, [&](const auto &m) { return &m.get() == gimbal; })) return;
        mounts_.emplace_back(*gimbal);
        if (object->objectName() == QStringLiteral("SimGimbal")) mount_ = static_cast<int>(mounts_.size()) - 1;
        Q_EMIT mountOptionsChanged();
        Q_EMIT mountChanged();
    }

    // QML 在 AboutToRelease/Released 阶段调用；先停当前采样，再撤销借用。
    Q_INVOKABLE void removeGimbal(QObject *object)
    {
        auto *gimbal = dynamic_cast<GMBFamily *>(object);
        if (!gimbal) return;
        const auto it = std::ranges::find_if(mounts_, [&](const auto &m) { return &m.get() == gimbal; });
        if (it == mounts_.end()) return;
        const auto *selected = &mounts_[mount_].get();
        if (selected == gimbal) close();
        mounts_.erase(it);
        mount_ = 0;
        for (int i = 0; i < static_cast<int>(mounts_.size()); ++i)
            if (&mounts_[i].get() == selected) mount_ = i;
        Q_EMIT mountOptionsChanged();
        Q_EMIT mountChanged();
    }

    // ── QML 的读口 ──
    [[nodiscard]] QVariantList mountOptions() const
    {
        QVariantList options;
        for (const auto &m : mounts_)
        {
            const auto &device = m.get().device();
            options << QVariantMap{{"name", QString::fromStdString(device.displayName)}, {"subtitle", QString::fromStdString(device.subtitle)}};
        }
        return options;
    }
    [[nodiscard]] int mount() const noexcept { return mount_; }
    // 换云台：连着就即刻重架，没连就记下、下次连接生效；设备被占用（任务或单卡测试）时（锁着）拒绝，界面按 value 弹回；没变 / 越界也不动。
    void setMount(const int i)
    {
        if (i == mount_ || i < 0 || i >= static_cast<int>(mounts_.size()))
            return;
        if (!this->lockMatches({}))
        {
            Q_EMIT this->logMessage(std::format("设备正被「{}」占用，不能换转台", this->holder().value()));
            return;
        }
        mount_ = i;
        if (this->isOpen())
            open();
        else
            Q_EMIT this->logMessage(std::format("架在：{} · {}（连接时生效）", mounts_[i].get().device().displayName, mounts_[i].get().device().subtitle));
        Q_EMIT mountChanged();
    }
    [[nodiscard]] WindFieldSource *fieldSource() { return &field_; }
    [[nodiscard]] double cnrAt1km() const noexcept { return det_.cnrAt1kmDb; }
    [[nodiscard]] double extinction() const noexcept { return det_.extinctionDbPerKm; }
    [[nodiscard]] double overlapRange() const noexcept { return det_.overlapRangeM; }
    [[nodiscard]] double floorCounts() const noexcept { return det_.floorCounts; }
    [[nodiscard]] double peakWidth() const noexcept { return det_.peakWidthBins; }
    [[nodiscard]] double temperature() const noexcept { return env_.temperatureC; }
    [[nodiscard]] double lowC() const noexcept { return deg_.lowC; }
    [[nodiscard]] double highC() const noexcept { return deg_.highC; }
    [[nodiscard]] double dbPerDegBelow() const noexcept { return deg_.dbPerDegBelow; }
    [[nodiscard]] double dbPerDegAbove() const noexcept { return deg_.dbPerDegAbove; }
    [[nodiscard]] double penaltyDb() const { return deg_.penaltyDb(env_); }
    [[nodiscard]] int seed() const noexcept { return static_cast<int>(seed_); }
    [[nodiscard]] static int rows() { return SimCardConfig::geometry.row; }
    [[nodiscard]] static int cols() { return SimCardConfig::geometry.col; }
    [[nodiscard]] static double gateSpacing() { return SimCardConfig::gateSpacingM; }
    void setCnrAt1km(const double v) { assignScene(det_.cnrAt1kmDb, v, "1 km 处 CNR（dB）"); }
    void setExtinction(const double v) { assignScene(det_.extinctionDbPerKm, v, "消光（dB/km）"); }
    void setOverlapRange(const double v) { assignScene(det_.overlapRangeM, v, "重叠距离（m）"); }
    void setFloorCounts(const double v) { assignScene(det_.floorCounts, v, "单帧噪声底（计数）"); }
    void setPeakWidth(const double v) { assignScene(det_.peakWidthBins, v, "谱峰宽（频点）"); }
    void setTemperature(const double v) { assignScene(env_.temperatureC, v, "温度（℃）"); }
    void setLowC(const double v) { assignScene(deg_.lowC, v, "舒适区下限（℃）"); }
    void setHighC(const double v) { assignScene(deg_.highC, v, "舒适区上限（℃）"); }
    void setDbPerDegBelow(const double v) { assignScene(deg_.dbPerDegBelow, v, "低温折减（dB/℃）"); }
    void setDbPerDegAbove(const double v) { assignScene(deg_.dbPerDegAbove, v, "高温折减（dB/℃）"); }
    void setSeed(const int v)
    {
        const auto s = static_cast<unsigned>(v);
        if (s == seed_)
            return;
        seed_ = s;
        Q_EMIT this->logMessage(std::format("随机种子：{}", v));
        Q_EMIT sceneChanged();
    }

Q_SIGNALS:
    void truthReady(SimTruthFrame profile);
    // 结果元组按通道下标排列；本卡只有 0 = SIM。
    void lockChanged(HandleCore::ResourcePhase phase) override;
    void channelsReady(const SimCardChannels &channels);
    void profilesReady(const SimCardProfiles &profiles);
    void mountChanged();
    void mountOptionsChanged();
    void sceneChanged();

public Q_SLOTS:
    // 连接固定所选云台；查询在主线程同步执行，QML 图表消失即缺数据。
    bool open()
    {
        if (mounts_.empty())
        {
            Q_EMIT this->logMessage("没有可架的转台，虚拟采集卡起不来");
            return false;
        }
        GMBFamily &g = mounts_[mount_].get();
        SimCardParams<SimSpectrumGenerator::Input> p;
        p.sourceKey = &g;
        p.capture = [this, &g](const RxTime begin, const RxTime end) -> std::optional<SimSamplingInput> {
            if (end <= begin) return std::nullopt;
            SimSamplingInput input{readAngles(g, begin, end), {}};
            // 场景按 [begin, end) 积分；保留覆盖 begin 的前值，不纳入恰好在 end 改变的配置。
            for (const auto &scene : scenes_.extract(begin, end)) {
                if (scene.profile->at == end) break;
                input.scenes.push_back(scene);
            }
            if (!input.poses || input.scenes.empty()) return std::nullopt;
            return input;
        };
        const bool accepted = LidarSimCardHandle::open(p); // 本槽按名遮住 Handle::open
        if (accepted)
            Q_EMIT this->logMessage(std::format("架在：{} · {}", g.device().displayName, g.device().subtitle));
        else
            Q_EMIT this->logMessage("虚拟采集卡已在运行"); // 已连接时不改当前请求。
        return accepted;
    }
    void close() { LidarSimCardHandle::close(); }
    void startTest(const int accumSec, const bool save, const QUrl &folder)
    {
        DAQDevice::startTest(accumSec, save, QDir(folder.toLocalFile()).filesystemPath(), AcqSaver::sessionDir(
            std::chrono::system_clock::now(), this->objectName().toStdString() + "Test"));
    }
    void cancelTest() noexcept { DAQDevice::cancelTest(); }

private:
    void onConsume(const std::shared_ptr<const SimCardCollector> &frame) override
    {
        Q_EMIT this->channelsReady(std::make_shared<const SimCardCollector::Frame>(frame->channels()));
        const auto card = this->objectName().toStdString();
        AcqSaver::saveWind(AcqSaver::channelArray(frame->channels()), frame->frameTime(), card, frame->parameters);
        beams_.push_back(frame);
        if (!frame->parameters.sync || !beams_.full()) return;
        std::array<WindProfile::Input<SimCardRange>, WindProfile::kBeams> inputs;
        for (std::size_t beam = 0; beam < inputs.size(); ++beam)
            inputs[beam] = {beams_[beam]->parameters.pose, std::get<0>(beams_[beam]->channels()).radialWind};
        SimCardProfiles profiles{AcqSaver::ProfileChannel::Data<SimCardRange>{std::get<0>(frame->channels()).name,
            WindProfile::Calc<SimCardRange>(inputs, frame->frameTime())}};
        Q_EMIT this->profilesReady(profiles);
        AcqSaver::saveProfile(AcqSaver::channelArray(profiles), frame->frameTime(), card, frame->parameters);
    }

    boost::circular_buffer<std::shared_ptr<const SimCardCollector>> beams_{WindProfile::kBeams};

    void PreDestruction() noexcept final
    {
        static_assert(FinalDevice<SimCardDevice, decltype(&SimCardDevice::PreDestruction)>);
        tick_.stop(); // 主线程定时器；预析构不泵事件，不会在等待期间调用历史查询。
        DAQDevice::PreDestruction();
    }

    // 探测器与折减的出生值：页面初值从这两口取，一份账。
    [[nodiscard]] static LidarForward::Detector defaultDetector()
    {
        const auto &g = SimCardConfig::geometry;
        return {.rows = g.row,
                .cols = g.col,
                .gateStartM = SimCardConfig::rangeStartM,
                .gateSpacingM = SimCardConfig::gateSpacingM,
                .freq2WsSlope = SimCardConfig::freq2WsSlope,
                .freq2WsIntercept = g.freq2WsIntercept(),
                .cnrAt1kmDb = SimCardConfig::cnrAt1kmDefault,
                .extinctionDbPerKm = SimCardConfig::extinctionDefault,
                .overlapRangeM = SimCardConfig::overlapRangeDefault,
                .floorCounts = SimCardConfig::floorCountsDefault,
                .peakWidthBins = SimCardConfig::peakWidthDefault,
                .accumFrames = 0, // 句柄按每次的累积秒数填
                .maxCounts = SimCardConfig::maxCounts};
    }
    [[nodiscard]] static LidarForward::Degradation defaultDegradation()
    {
        return {.lowC = SimCardConfig::lowCDefault,
                .highC = SimCardConfig::highCDefault,
                .dbPerDegBelow = SimCardConfig::dbPerDegBelowDefault,
                .dbPerDegAbove = SimCardConfig::dbPerDegAboveDefault};
    }
    // 场景参数的写口只改值、记日志：下一拍进快照。
    void assignScene(double &slot, const double v, const std::string &what)
    {
        if (slot == v)
            return;
        slot = v;
        Q_EMIT this->logMessage(std::format("{}：{}", what, v));
        Q_EMIT sceneChanged();
    }
    void onFieldChanged() { Q_EMIT this->logMessage(std::format("风场：{}", field_.describe())); }

    // [主] 场景历史与真值绘图直接共享同一标准风廓线原帧。
    void onTick()
    {
        const RxTime time = std::chrono::system_clock::now();
        const auto at = std::chrono::steady_clock::now();
        const auto profile = field_.field<SimCardRange>(time, at, seed_);
        scenes_.append({profile, {det_, penaltyDb(), SimCardConfig::framesPerSec, seed_}});
        Q_EMIT truthReady(profile);
    }

    // [主] 后端由各自 QML 官邸直接拥有；只向自己的官邸请求数据，不接触云台图窗。
    [[nodiscard]] WorldPoseHistoryPtr readAngles(GMBFamily &g, const RxTime begin, const RxTime end) const
    {
        Q_ASSERT(QThread::currentThread() == thread());
        QObject *const page = dynamic_cast<QObject &>(g).parent();
        if (!parent() || !page || !g.device().isOpen()) return {};
        QVariant result;
        if (!QMetaObject::invokeMethod(parent(), "worldHistory", Qt::DirectConnection,
                                      Q_RETURN_ARG(QVariant, result),
                                      Q_ARG(QVariant, QVariant::fromValue(page)),
                                      Q_ARG(QVariant, QVariant::fromValue(begin)),
                                      Q_ARG(QVariant, QVariant::fromValue(end)))) return {};
        return result.value<WorldPoseHistoryPtr>();
    }

    // ── 可架的云台与选中项 ──
    Mounts mounts_;
    int mount_ = 0;

    // ── 场景设置与主线程历史 ──
    WindFieldSource field_{nullptr};
    LidarForward::Detector det_ = defaultDetector();
    LidarForward::Environment env_{SimCardConfig::temperatureDefault};
    LidarForward::Degradation deg_ = defaultDegradation();
    unsigned seed_ = SimCardConfig::seedDefault;
    // 风廓线份额与对应参数作为同一个元素入环，不再按物理槽号关联两个数组。
    WallClockHistory<SimSceneStamp,
        [](const SimSceneStamp &scene) { return scene.profile->at; }> scenes_{static_cast<std::size_t>(
            std::chrono::seconds(SimCardConfig::AccumSecMax) / SimCardConfig::fieldTick) + 2};
    QTimer tick_; // [主] 风场节拍（SimCardConfig::fieldTick）：出生即跑；声明在最末，最先亡
};

// 末端仅提供 Qt 入口；历史和绘制由 ChartCore 的模板实现。
class SimCardWindBarb
#ifdef Q_MOC_RUN
    : public WindBarbChart
#else
    : public WindBarbItem<WindProfileFrame<SimCardRange>>
#endif
{
    Q_OBJECT
    QML_ELEMENT
public:
    explicit SimCardWindBarb(QQuickItem *parent = nullptr) : WindBarbItem(parent) {}
    Q_INVOKABLE void appendProfiles(const SimCardProfiles &profiles)
    { appendColumn(std::get<0>(profiles).profile); }
};

class SimTruthWindBarb
#ifdef Q_MOC_RUN
    : public WindBarbChart
#else
    : public WindBarbItem<WindProfileFrame<SimCardRange>>
#endif
{
    Q_OBJECT
    QML_ELEMENT
public:
    explicit SimTruthWindBarb(QQuickItem *parent = nullptr) : WindBarbItem(parent) {}
    Q_INVOKABLE void appendFrame(SimTruthFrame frame) { appendColumn(std::move(frame)); }
};

// 仅适配 Qt 元对象；类型与只读份额直达绘图数值入口。
class SimCardSpectrum : public SurfaceItem
{
    Q_OBJECT
    QML_ELEMENT
public:
    explicit SimCardSpectrum(QQuickItem *parent = nullptr) : SurfaceItem(parent) {}
    Q_INVOKABLE bool setData(const SimCardChannels &channels, double low, double high)
    {
        if (!channels) return false;
        return setSpectrum(std::get<0>(*channels).spectrum, low, high);
    }
};

// 仅适配 Qt 元对象；类型与只读份额直达绘图数值入口。
class SimCardRadialWind : public Wind2DItem
{
    Q_OBJECT
    QML_ELEMENT
public:
    explicit SimCardRadialWind(QQuickItem *parent = nullptr) : Wind2DItem(parent) {}
    Q_INVOKABLE void setData(const SimCardChannels &channels)
    {
        if (!channels) return;
        setRadialWind(std::get<0>(*channels).radialWind);
    }
};

// 仅适配 Qt 元对象；类型与只读份额直达绘图数值入口。
class SimCardCNR : public Wind2DItem
{
    Q_OBJECT
    QML_ELEMENT
public:
    explicit SimCardCNR(QQuickItem *parent = nullptr) : Wind2DItem(parent) {}
    Q_INVOKABLE void setData(const SimCardChannels &channels)
    {
        if (!channels) return;
        setCNR(std::get<0>(*channels).cnr);
    }
};
