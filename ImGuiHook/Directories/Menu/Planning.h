#pragma once
#include <algorithm>

namespace Planning {
inline int remaining(int units,int cut) {
    if (units<=0) return 0;
    return (std::max)(1,(units*(100-cut)+99)/100);
}
inline int cycleSeconds(int base,int speed) {
    speed=(std::max)(1,speed);
    return (std::max)(1,(base+speed/2)/speed);
}

struct Estimate {
    double demand, output, shortfall;
};

inline Estimate estimate(int factories, int seconds, int goods, int speed,
                         int inputs, int supply, int inputCut=0) {
    double cycles = factories * 60.0 / cycleSeconds(seconds,speed);
    if (inputs<=20) inputs=remaining(inputs,inputCut);
    double demand = cycles * inputs;
    double achievable = inputs ? (std::min)(cycles, double(supply) / inputs) : cycles;
    return {demand, achievable * goods, (std::max)(0.0, demand - supply)};
}
}
