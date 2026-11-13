#include "SimSpectrumGenerator.h"
#include "WindField.h"
#include "WallClockHistory.h"
#include <type_traits>
#include <QDebug>

static void require(bool ok, const char *why) { if (!ok) qFatal("%s", why); }

inline SimSamplingInput samplingInput(RxTime begin)
{
    LidarForward::Detector detector{2, 16, 0, 60, 1, -8, 10, 0.2, 500, 2, 1, 0, 65535};
    auto profile = std::make_shared<const WindField::Frame>(begin, 0, 60, std::vector<std::optional<LinAlg::Vec3>>{LinAlg::Vec3{5, 0, 0}, LinAlg::Vec3{5, 0, 0}});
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
    auto changedProfile = std::make_shared<const WindField::Frame>(begin + std::chrono::milliseconds(500), 0, 60, std::vector<std::optional<LinAlg::Vec3>>{LinAlg::Vec3{0, 5, 0}, LinAlg::Vec3{0, 5, 0}});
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
    static_assert(std::same_as<decltype(SimSceneStamp::profile), std::shared_ptr<const WindField::Frame>>);
    const auto at = RxTime{};
    auto frame = std::make_shared<const WindField::Frame>(at, 0, 60,
        std::vector<std::optional<LinAlg::Vec3>>{LinAlg::Vec3{2, 0, 0}, LinAlg::Vec3{6, 0, 0}});
    const auto *data = frame->winds.data();
    std::weak_ptr<const WindField::Frame> weak = frame;
    auto input = samplingInput(at);
    input.scenes.front().profile = frame;
    WallClockHistory<SimSceneStamp, [](const SimSceneStamp &scene) { return scene.profile->at; }> history(1);
    history.append(input.scenes.front());
    auto chart = shareWindProfile(frame); // 仅对照既有绘图边界，不进入采样输入。
    frame.reset();
    history.append({std::make_shared<const WindField::Frame>(at + std::chrono::seconds(1), 0, 60,
        std::vector<std::optional<LinAlg::Vec3>>{LinAlg::Vec3{9, 0, 0}}), input.scenes.front().settings});
    require(!weak.expired() && input.scenes.front().profile->winds.data() == data,
        "history replacement copied or released the sampling frame");
    const auto &field = *input.scenes.front().profile;
    require(field.hasValidGrid() && field.windAt(30)->x() == 4,
        "direct field interpolation changed");
    auto detector = input.scenes.front().settings.detector;
    detector.accumFrames = 10;
    std::mt19937 directRng(7), viewRng(7);
    require(LidarForward::synthesize(detector, 0, field, WorldModel(90, 30), directRng)
        == LidarForward::synthesize(detector, 0, *chart, WorldModel(90, 30), viewRng),
        "direct field and former view produced different spectra");
    chart.reset();
    require(!weak.expired(), "sampling input did not retain the original field");
    input.scenes.clear();
    require(weak.expired(), "original field remained alive after its last owner released it");

    auto invalid = samplingInput(at);
    invalid.scenes.front().profile = std::make_shared<const WindField::Frame>(at, 0, 0,
        std::vector<std::optional<LinAlg::Vec3>>{LinAlg::Vec3{1, 0, 0}});
    SimSpectrumGenerator generator;
    require(generator.synthesize(1, at, at + std::chrono::seconds(1), invalid).isEmpty(),
        "invalid field grid produced a spectrum");
    invalid.scenes.front().profile.reset();
    require(generator.synthesize(1, at, at + std::chrono::seconds(1), invalid).isEmpty(),
        "null field produced a spectrum");
    qInfo("PASS: original field ownership, interpolation, spectrum equivalence and invalid grid");
}

int main() { synthesisHistory(); fieldOwnershipAndSampling(); }
