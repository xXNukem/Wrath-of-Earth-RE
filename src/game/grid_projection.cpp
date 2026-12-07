#include "game/grid_projection.h"
#include "resources/rsc_archive.h"
#include <algorithm>
#include <stdexcept>

namespace woe {
namespace {
int multiply(int value, int slope) {
    const auto product=std::int64_t(value)*slope;
    return int((product-(product<0 ? 65535 : 0))/65536);
}
CrossingAxis axis(unsigned position, unsigned along, int sign, int along_sign,
                  int basis, int along_basis, int slope) {
    const int step=sign*basis+along_sign*multiply(along_basis,slope);
    if (step<=0) throw std::runtime_error("Invalid DOS crossing depth increment");
    // The positive direction subtracts the truncated product from the full step.
    auto first = [&](int increment) {
        const int part=multiply(position & 65535,increment);
        return sign>0 ? increment-part : part;
    };
    return {int(position>>16),sign,first(step),step,
            int(along & 65535)+along_sign*first(slope),along_sign*slope};
}
}
int CrossingAxis::depth(int entered_cell) const {
    return first_depth + (sign*(entered_cell-cell)-1)*depth_step;
}
std::uint16_t CrossingAxis::coordinate(int entered_cell) const {
    return std::uint16_t(first_coordinate + std::int64_t(sign*(entered_cell-cell)-1)*coordinate_step);
}
vortex::GridRay GridProjection::traversal_ray() const {
    // Parameterize the engine DDA by forward depth. The integer sequences
    // are evaluated separately for sampling, including inset quarter steps.
    auto start=[](const CrossingAxis& a) {
        const double fraction=double(a.first_depth)/a.depth_step;
        return a.cell+(a.sign>0 ? 1-fraction : fraction);
    };
    return {{start(x),start(y)},{x.sign*65536./x.depth_step,y.sign*65536./y.depth_step}};
}
GridSlopes load_grid_slopes(RscArchive& archive) {
    const auto bytes=archive.read("N_SETUP.DRV",0x72db,4096);
    if (bytes.size()!=4096) throw std::runtime_error("Incomplete grid slope table");
    std::array<int,1024> slopes;
    for (unsigned i=0;i<slopes.size();++i) {
        const auto* p=bytes.data()+4*i;
        const unsigned slope=p[0] | p[1]<<8 | p[2]<<16 | std::uint32_t(p[3])<<24;
        if (slope>0x28bea34) throw std::runtime_error("Invalid grid slope");
        slopes[i]=int(slope);
    }
    return slopes;
}
std::vector<GridProjection> grid_projections(
    RscArchive& archive, CameraPose pose, const std::vector<ColumnRay>& rays) {
    return grid_projections(load_grid_slopes(archive),pose,rays);
}
std::vector<GridProjection> grid_projections(
    const GridSlopes& slopes, CameraPose pose, const std::vector<ColumnRay>& rays) {
    const auto forward=rays[rays.size()/2];
    std::vector<GridProjection> result(rays.size());
    for (unsigned i=0;i<rays.size();++i) {
        const int heading=rays[i].heading, quadrant=heading/1024, index=heading%1024;
        const int tangent=slopes[index], complement=slopes[std::min(1023,1024-index)];
        const int sx=(quadrant==1 || quadrant==2) ? -1 : 1;
        const int sy=quadrant>=2 ? -1 : 1;
        result[i]={axis(pose.x,pose.y,sx,sy,forward.dx,forward.dy,quadrant%2 ? complement : tangent),
                   axis(pose.y,pose.x,sy,sx,forward.dy,forward.dx,quadrant%2 ? tangent : complement)};
    }
    return result;
}
}
