#include "SimSpectrumGenerator.h"
#include "DAQFamily/DAQFrames.h"
#include "WindFieldSource.h"
#include <algorithm>
#include <initializer_list>
#include "WallClockHistory.h"
#include <type_traits>
#include <QDebug>

static void require(bool ok, const char *why) { if (!ok) qFatal("%s", why); }

using SceneFrame = WindProfileFrame<SimCardRange>;
static std::shared_ptr<const SceneFrame> sceneFrame(RxTime at,
    std::initializer_list<std::optional<LinAlg::ColumnVector<3>>> values, double elevationDeg = 90)
{
    auto result = std::make_shared<SceneFrame>(at, std::sin(elevationDeg * std::numbers::pi / 180.0));
    if (values.size()) {
        result->fill(*(values.end() - 1));
        std::copy(values.begin(), values.end(), result->begin());
    }
    return result;
}

inline SimSamplingInput samplingInput(RxTime begin)
{
    LidarForward::Detector detector{2, 16, 0, 60, 1, -8, 10, 0.2, 500, 2, 1, 0, 65535};
    auto profile = sceneFrame(begin, {LinAlg::ColumnVector<3>{5, 0, 0}, LinAlg::ColumnVector<3>{5, 0, 0}});
    return {std::make_shared<const WorldPoseHistory>(WorldPoseHistory{{begin, WorldModel(0, 0)}}), {{profile, {detector, 0, 10, 7}}}};
}

inline void synthesisHistory()
{
    const auto begin = std::chrono::system_clock::now();
    const auto end = begin + std::chrono::seconds(1);
    const auto stationary = samplingInput(begin);
    auto moving = stationary;
    auto movingPoses = std::make_shared<WorldPoseHistory>(*stationary.poses);
    movingPoses->emplace_back(begin + std::chrono::milliseconds(500), WorldModel(90, 0));
    moving.poses = std::move(movingPoses);
    SimSpectrumGenerator reference, changed, dense, missing;
    const auto base = reference.synthesize(1, begin, end, stationary);
    require(!base.isEmpty() && changed.synthesize(1, begin, end, moving) != base,
            "synthesis ignored angle history within the accumulation window");
    auto frequent = stationary;
    auto frequentPoses = std::make_shared<WorldPoseHistory>(*stationary.poses);
    for (int i = 1; i < 100; ++i)
        frequentPoses->emplace_back(begin + std::chrono::milliseconds(10 * i), WorldModel(i % 2, 0));
    frequent.poses = std::move(frequentPoses);
    require(!dense.synthesize(1, begin, end, frequent).isEmpty(), "high-frequency angles rounded every subinterval to zero");
    require(missing.synthesize(1, begin, end, {}).isEmpty(), "missing history produced a spectrum");
    auto varying = stationary;
    auto changedProfile = sceneFrame(begin + std::chrono::milliseconds(500), {LinAlg::ColumnVector<3>{0, 5, 0}, LinAlg::ColumnVector<3>{0, 5, 0}});
    varying.scenes.push_back({changedProfile, stationary.scenes.front().settings});
    SimSpectrumGenerator fieldChange;
    require(fieldChange.synthesize(1, begin, end, varying) != base, "synthesis ignored wind history");
    SimSpectrumGenerator sequenceA, sequenceB;
    for (quint64 request = 1; request <= 5; ++request)
        require(sequenceA.synthesize(request, begin, end, moving) == sequenceB.synthesize(request, begin, end, moving),
                "equal connection histories did not reproduce the random sequence");
    require(sequenceA.synthesize(6, begin, end, {}).isEmpty(), "missing input produced output");
    require(sequenceA.synthesize(7, begin, end, moving) == sequenceB.synthesize(7, begin, end, moving),
            "missing input advanced random state");
    auto newSeed = moving;
    newSeed.scenes.back().settings.seed = 123;
    SimSpectrumGenerator freshSeed;
    require(sequenceA.synthesize(8, begin, end, newSeed) == freshSeed.synthesize(8, begin, end, newSeed),
            "changing seed did not reset the sequence");
    SimSpectrumGenerator reconnected;
    require(reconnected.synthesize(1, begin, end, stationary) == base, "new connection did not restart random state");
    qInfo("PASS: time-varying angle/wind integration, fractional frame accumulation and missing input");
}

static void fieldOwnershipAndSampling()
{
    static_assert(std::same_as<decltype(SimSceneStamp::profile), std::shared_ptr<const SceneFrame>>);
    const auto at = RxTime{};
    auto frame = sceneFrame(at, {LinAlg::ColumnVector<3>{2, 0, 0}, LinAlg::ColumnVector<3>{6, 0, 0}});
    const auto *data = frame->data();
    std::weak_ptr<const SceneFrame> weak = frame;
    auto input = samplingInput(at);
    input.scenes.front().profile = frame;
    WallClockHistory<WallClockElement<SimSceneStamp>> history(1);
    history.append({at, input.scenes.front()});
    auto chart = frame; // 绘图与采样均借用同一原帧。
    frame.reset();
    const auto later = at + std::chrono::seconds(1);
    history.append({later, {sceneFrame(later, {LinAlg::ColumnVector<3>{9, 0, 0}}), input.scenes.front().settings}});
    require(!weak.expired() && input.scenes.front().profile->data() == data,
        "history replacement copied or released the sampling frame");
    const auto &field = *input.scenes.front().profile;
    require(LidarForward::hasValidGrid(field) && LidarForward::windAt(field, 30)->operator()(0, 0) == 4,
        "direct field interpolation changed");
    auto detector = input.scenes.front().settings.detector;
    detector.accumFrames = 10;
    std::mt19937 directRng(7), sharedRng(7);
    require(LidarForward::synthesize(detector, 0, field, WorldModel(90, 30), directRng)
        == LidarForward::synthesize(detector, 0, *chart, WorldModel(90, 30), sharedRng),
        "shared original frame produced different spectra");
    chart.reset();
    require(!weak.expired(), "sampling input did not retain the original field");
    input.scenes.clear();
    require(weak.expired(), "original field remained alive after its last owner released it");

    auto invalid = samplingInput(at);
    invalid.scenes.front().profile = sceneFrame(at, {LinAlg::ColumnVector<3>{1, 0, 0}}, 0);
    SimSpectrumGenerator generator;
    require(generator.synthesize(1, at, at + std::chrono::seconds(1), invalid).isEmpty(),
        "invalid field grid produced a spectrum");
    invalid.scenes.front().profile.reset();
    require(generator.synthesize(1, at, at + std::chrono::seconds(1), invalid).isEmpty(),
        "null field produced a spectrum");
    qInfo("PASS: original field ownership, interpolation, spectrum equivalence and invalid grid");
}

static void generatedFields()
{
    WindFieldSource source(nullptr);
    const RxTime at{};
    source.setKind(0); source.setSpeed(10); source.setDirection(350); source.setVertical(2);
    const auto now = WindFieldSource::Clock::now();
    const auto velocity = [](double speed, double direction) {
        const double angle = direction * std::numbers::pi / 180.;
        return LinAlg::ColumnVector<3>{-speed * std::sin(angle), -speed * std::cos(angle), 2};
    };
    const auto low = velocity(10,350);
    const auto uniform = source.field<SimCardRange>(at,now,7);
    require(uniform->size() == 450 && uniform->start() == 0 && uniform->step() == 60
        && *uniform == at && uniform->scale == 1.0, "truth frame changed its grid or time");
    for (const auto &v : *uniform) require(v && LinAlg::norm(*v - low) < 1e-12,"uniform ENU conversion changed");
    source.setKind(1); source.setSpeedGain(5); source.setDirectionGain(30); source.setTop(3000);
    const auto shear = source.field<SimCardRange>(at,now,7);
    const auto high = velocity(25,440);
    auto expected = std::make_shared<SceneFrame>(at, 1.0);
    for (std::size_t i=0; i<shear->size(); ++i) {
        const double f = std::clamp(60.0 * i / 3000.0,0.0,1.0);
        (*expected)[i] = low*(1-f)+high*f;
        require((*shear)[i] && LinAlg::norm(*(*shear)[i] - *(*expected)[i])<1e-12,
            "shear no longer interpolates ENU components across north/top boundary");
    }
    auto input = samplingInput(at);
    auto detector = input.scenes.front().settings.detector;
    std::mt19937 generatedRng(123), referenceRng(123);
    require(LidarForward::synthesize(detector,0,*shear,WorldModel(20,30),generatedRng)
        == LidarForward::synthesize(detector,0,*expected,WorldModel(20,30),referenceRng),
        "generated frame changed synthesis against the independent ENU grid");
    source.setTop(0);
    const auto invalid = source.field<SimCardRange>(at,now,7);
    require(std::none_of(invalid->begin(),invalid->end(),[](const auto &v){return v.has_value();}),
        "invalid shear top produced valid samples");
    source.setTop(3000);
    for(int temporal=1;temporal<=3;++temporal) {
        source.setTemporal(temporal);
        const auto time = WindFieldSource::Clock::now()+std::chrono::seconds(15);
        const auto first = source.field<SimCardRange>(at,time,17);
        const auto repeated = source.field<SimCardRange>(at,time,17);
        const auto later = source.field<SimCardRange>(at,time+std::chrono::seconds(10),17);
        for(std::size_t i=0;i<first->size();++i)
            require(LinAlg::norm2(*(*first)[i] - *(*repeated)[i])==0,"temporal generation retained hidden random state");
        require(LinAlg::norm(*first->front() - *later->front())>1e-6,"temporal generation stopped changing");
    }
    qInfo("PASS: static truth grid, uniform/shear ENU generation, invalid top and all temporal modes");
}
int main() { synthesisHistory(); fieldOwnershipAndSampling(); generatedFields(); }
