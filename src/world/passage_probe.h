#pragma once
#include <algorithm>
#include <cstdint>

namespace woe {
// CD8Ch and the player/projectile variants probe the leading edge, splitting
// its transverse span at a 64-texel cell boundary. A veto stops the second probe.
template<class Probe>
bool probe_leading_edge(std::int64_t edge,std::int64_t cross,int transverse,int width,Probe probe) {
    const auto first=cross-transverse, last=cross+transverse;
    const int available=64-(static_cast<std::uint16_t>(first)>>10);
    if (available<width)
        return probe(edge,first,available) && probe(edge,last,available-width);
    return probe(edge,last,-width);
}

inline bool crosses_panel_diagonal(int kind,int edge,int side,int span) {
    const int start=(side&0xffff)>>10;
    const int end=start+span;
    int target=(edge&0xffff)>>10;
    if (kind==4 || kind==10) target=63-target;
    return target>=std::min(start,end) && target<=std::max(start,end);
}
}
