#include "LidarForward.h"
#include <cmath>
#include <chrono>
inline constexpr DAQParams<UniformRangeMapping<0.0, 30.0, 3>> Spec{
    .wavelengthM = 1.55e-6, .zeroWindMHz = 80,
    .frequencyStartMHz = 0, .frequencyStepMHz = 1,
    .frequencyBinCount = 1,
};
int main() {
    VerticalWindProfileUnit<Spec> hole(std::chrono::system_clock::now(), 90);
    hole[0] = LinAlg::Vec3{1, 2, 3}; hole[2] = LinAlg::Vec3{4, 5, 6};
    return std::isnan(LidarForward::radialWind(hole, WorldModel(0, 90), 10, 10, 0)) ? 0 : 1;
}
