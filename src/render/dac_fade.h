#pragma once
#include <vortex/core/graphics/integer_line.h>
#include <array>
#include <cstdint>

namespace woe {
// 3B78h emits the first point in each column of an integer line.
template<unsigned Steps>
unsigned dac_step(unsigned distance,unsigned column) {
    static const auto lines=[] {
        std::array<std::array<std::uint8_t,Steps+1>,64> result{};
        for (int d=0;d<64;++d) {
            int last=-1;
            vortex::visitIntegerLine(0,0,Steps,d,vortex::VerticalEndpoint::Include,[&](int x,int y) {
                if (x!=last) result[d][x]=y;
                last=x;
            });
            result[d][Steps]=d;
        }
        return result;
    }();
    return lines[distance][column];
}
}
