#include "LidarForward.h"
#include <cmath>
#include <chrono>
using SpecRange = LinearMapping<0.0, 10.0, 3>;
int main() {
    WindProfileFrame<SpecRange> hole(std::chrono::system_clock::now(), 1.0);
    hole[0] = LinAlg::ColumnVector<3>{1, 2, 3}; hole[2] = LinAlg::ColumnVector<3>{4, 5, 6};
    return std::isnan(LidarForward::radialWind(hole, WorldModel(0, 90), 10, 10, 0)) ? 0 : 1;
}
