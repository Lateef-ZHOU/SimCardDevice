#include "SimSpectrumGenerator.h"
#include "WindField.h"
#include <QDebug>

static void require(bool ok, const char *why) { if (!ok) qFatal("%s", why); }

inline SimSamplingInput samplingInput(RxTime begin)
{
    LidarForward::Detector detector{2, 16, 0, 60, 1, -8, 10, 0.2, 500, 2, 1, 0, 65535};
    auto profile = shareWindProfile(std::make_shared<const WindField::Frame>(begin, 0, 60, std::vector<std::optional<LinAlg::Vec3>>{LinAlg::Vec3{5, 0, 0}, LinAlg::Vec3{5, 0, 0}}));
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
    auto changedProfile = shareWindProfile(std::make_shared<const WindField::Frame>(begin + std::chrono::milliseconds(500), 0, 60, std::vector<std::optional<LinAlg::Vec3>>{LinAlg::Vec3{0, 5, 0}, LinAlg::Vec3{0, 5, 0}}));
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

int main() { synthesisHistory(); }
