#include "LidarForward.h"
#include <cmath>
#include <chrono>
using SpecRange = UniformMapping<0.0, 10.0, 3>;
int main() {
    VerticalWindProfileUnit<SpecRange> hole(std::chrono::system_clock::now(), 90);
    hole[0] = LinAlg::Vec3{1, 2, 3}; hole[2] = LinAlg::Vec3{4, 5, 6};
    return std::isnan(LidarForward::radialWind(hole, WorldModel(0, 90), 10, 10, 0)) ? 0 : 1;
}
