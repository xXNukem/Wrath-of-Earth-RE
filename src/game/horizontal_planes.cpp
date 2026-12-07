#include "game/horizontal_planes.h"
#include "game/primary_walls.h"
#include "resources/level.h"
#include "resources/shade_tables.h"
#include "resources/panorama.h"
#include "resources/rsc_archive.h"
#include "resources/normal_palette.h"
#include <vortex/core/graphics/color.h>
#include <vortex/render/first_person/render_workers.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace woe {
namespace {
constexpr int rows = scene_height / 2;
struct Scanline { int x, y, dx, dy; };
struct PlaneBatch {
    const Level& level;
    const TextureSlots& textures;
    const VisitedCells& visited;
    WallFrame& frame;
    const Panorama& sky;
    unsigned heading;
    PlaneVisitor visitor;
    void* context;
    const ShadeTables* shades;
    Viewport view;
    std::vector<Scanline> lines;
    const std::array<std::uint32_t, 256>& colors;
};

// Signed IMUL followed by SHRD 16, including downward rounding for negative products.
int multiply_fixed(int a, int b) {
    const auto product = std::int64_t(a) * b;
    return int((product - (product < 0 ? 65535 : 0)) / 65536);
}

void draw_row(void* context, std::size_t row, vortex::GridRayTraversal& cursor) {
    auto& batch = *static_cast<PlaneBatch*>(context);
    const auto view=batch.view;
    const int stride=view.scale==1 ? 2 : 1;
    const auto line = batch.lines[row];
    vortex::RayCellInterval cell;
    while (cursor.next(cell) && cell.enter < view.width()) {
        const int begin = int(std::ceil(cell.enter / stride)) * stride;
        const int end = int(std::ceil(std::min(cell.leave, double(view.width()))));
        if (begin >= end) continue;
        const bool visited = batch.visited[cell.y * 128 + cell.x].load(std::memory_order_relaxed);
        const int floorSlot=batch.level.attribute(cell.x,cell.y,1);
        const int ceilingSlot=batch.level.attribute(cell.x,cell.y,2);
        const auto table = visited && batch.shades
            ? batch.shades->plane_table(batch.level.attribute(cell.x, cell.y, 0), row / view.scale)
            : std::nullopt;
        if (batch.visitor) {
            batch.visitor(batch.context,{int(row),begin,end,line.x,line.y,line.dx,line.dy,
                                        visited ? floorSlot : -1,visited ? ceilingSlot : -1,table});
            continue;
        }
        auto translate = [&](std::uint8_t index) {
            return table ? batch.shades->translate(*table, index) : index;
        };
        const auto& floor=batch.textures[floorSlot];
        const auto& ceiling=batch.textures[ceilingSlot];
        for (int x = begin; x < end; x += stride) {
            const auto si = std::uint16_t(line.x + x * line.dx);
            const auto di = std::uint16_t(line.y + x * line.dy);
            for (int col = x; col < x + stride; ++col) {
                const auto& hit = batch.frame.hits[col];
                if (hit.kind && int(row) < hit.scale+view.scale) continue;
                if (visited && (!floor || !ceiling))
                    throw std::runtime_error("Plane refers to absent LIB slot");
                const int lower = visited ? floor->plane(si, di) : 255;
                const int upper = visited ? ceiling->plane(si, di) : 255;
                const int top = (view.horizon() - 1 - int(row)) * view.width() + col;
                batch.frame.ceiling_zero[top] = visited && upper == 0;
                const auto visible = batch.frame.ceiling_zero[top]
                    ? batch.sky.sample(batch.heading, col/view.scale, (view.horizon() - 1 - row)/view.scale) : translate(upper);
                batch.frame.pixels[top] = batch.colors[visible];
                batch.frame.pixels[(view.horizon() + row) * view.width() + col] = batch.colors[translate(lower)];
            }
        }
    }
}
}

PlaneTables load_plane_tables(RscArchive& archive, const NormalPalette& palette) {
    PlaneTables tables;
    const auto distances = archive.read("N_SETUP.DRV", 0x82db, rows * 4);
    for (int i = 0; i < 256; ++i) {
        const auto rgb = palette.rgb8(i);
        tables.colors[i] = vortex::packOpaqueRgb(rgb[0], rgb[1], rgb[2]);
    }
    for (int r = 0; r < rows; ++r) {
        const auto* p = distances.data() + r * 4;
        const auto value = p[0] | (p[1] << 8) | (p[2] << 16) | (std::uint32_t(p[3]) << 24);
        if (!value || value > 0x5b0000) throw std::runtime_error("Invalid plane row distance");
        tables.distances[r] = int(value);
    }
    return tables;
}

void render_horizontal_planes(RscArchive& archive, const Level& level, const NormalPalette& palette,
                              const TextureSlots& textures, const Panorama& sky, CameraPose pose, ColumnRay forward,
                              const VisitedCells& visited, vortex::first_person::RenderWorkers& workers,
                              WallFrame& frame) {
    render_horizontal_planes(load_plane_tables(archive,palette),level,textures,sky,pose,forward,visited,workers,frame);
}

void render_horizontal_planes(const PlaneTables& tables, const Level& level,
                              const TextureSlots& textures, const Panorama& sky, CameraPose pose, ColumnRay forward,
                              const VisitedCells& visited, vortex::first_person::RenderWorkers& workers,
                              WallFrame& frame, PlaneVisitor visitor, void* context, const ShadeTables* shades) {
    const Viewport view(int(frame.hits.size())/scene_width);
    PlaneBatch batch{level, textures, visited, frame, sky, pose.heading, visitor, context, shades, view, std::vector<Scanline>(view.horizon()), tables.colors};
    std::vector<vortex::GridRay> rays(view.horizon());
    for (int r = 0; r < view.horizon(); ++r) {
        const int depth=(r+1)%view.scale==0 ? tables.distances[(r+1)/view.scale-1] :
            (tables.distances[0]*view.scale+(r+1)/2)/(r+1);
        const int dx = multiply_fixed(depth / (176*view.scale), forward.dy);
        const int dy = -multiply_fixed(depth / (176*view.scale), forward.dx);
        const int x = int(pose.x) + multiply_fixed(depth, forward.dx) - (view.width()/2) * dx;
        const int y = int(pose.y) + multiply_fixed(depth, forward.dy) - (view.width()/2) * dy;
        batch.lines[r] = {x, y, dx, dy};
        // Half a fixed-point unit assigns exact boundaries to the positive cell
        // in either traversal direction without changing any DOS sample cell.
        rays[r] = {{(x + .5) / 65536, (y + .5) / 65536}, {dx / 65536., dy / 65536.}};
    }
    workers.visitGridRays({{0,0},128,128,1}, rays.data(), rays.size(), draw_row, &batch);
}
}
