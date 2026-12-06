#include "game/horizontal_planes.h"
#include "game/primary_walls.h"
#include "resources/level.h"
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
    std::array<Scanline, rows> lines;
    std::array<std::uint32_t, 256> colors;
};

// Signed IMUL followed by SHRD 16, including downward rounding for negative products.
int multiply_fixed(int a, int b) {
    const auto product = std::int64_t(a) * b;
    return int((product - (product < 0 ? 65535 : 0)) / 65536);
}

void draw_row(void* context, std::size_t row, vortex::GridRayTraversal& cursor) {
    auto& batch = *static_cast<PlaneBatch*>(context);
    const auto line = batch.lines[row];
    vortex::RayCellInterval cell;
    while (cursor.next(cell) && cell.enter < scene_width) {
        const int begin = int(std::ceil(cell.enter / 2)) * 2;
        const int end = int(std::ceil(std::min(cell.leave, double(scene_width))));
        if (begin >= end) continue;
        const bool visited = batch.visited[cell.y * 128 + cell.x].load(std::memory_order_relaxed);
        const auto& floor = batch.textures[batch.level.attribute(cell.x, cell.y, 1)];
        const auto& ceiling = batch.textures[batch.level.attribute(cell.x, cell.y, 2)];
        for (int x = begin; x < end; x += 2) {
            const auto si = std::uint16_t(line.x + x * line.dx);
            const auto di = std::uint16_t(line.y + x * line.dy);
            for (int col = x; col < x + 2; ++col) {
                const auto& hit = batch.frame.hits[col];
                if (hit.kind && int(row) <= hit.scale) continue;
                if (visited && (!floor || !ceiling))
                    throw std::runtime_error("Plane refers to absent LIB slot");
                const int lower = visited ? floor->plane(si, di) : 255;
                const int upper = visited ? ceiling->plane(si, di) : 255;
                const int top = (rows - 1 - int(row)) * scene_width + col;
                batch.frame.ceiling_zero[top] = visited && upper == 0;
                const auto visible = batch.frame.ceiling_zero[top]
                    ? batch.sky.sample(batch.heading, col, rows - 1 - row) : upper;
                batch.frame.pixels[top] = batch.colors[visible];
                batch.frame.pixels[(rows + row) * scene_width + col] = batch.colors[lower];
            }
        }
    }
}
}

void render_horizontal_planes(RscArchive& archive, const Level& level, const NormalPalette& palette,
                              const TextureSlots& textures, const Panorama& sky, CameraPose pose, ColumnRay forward,
                              const VisitedCells& visited, vortex::first_person::RenderWorkers& workers,
                              WallFrame& frame) {
    const auto distances = archive.read("N_SETUP.DRV", 0x82db, rows * 4);
    PlaneBatch batch{level, textures, visited, frame, sky, pose.heading, {}, {}};
    std::array<vortex::GridRay, rows> rays;
    for (int i = 0; i < 256; ++i) {
        const auto rgb = palette.rgb8(i);
        batch.colors[i] = vortex::packOpaqueRgb(rgb[0], rgb[1], rgb[2]);
    }
    for (int r = 0; r < rows; ++r) {
        const auto* p = distances.data() + r * 4;
        const auto value = p[0] | (p[1] << 8) | (p[2] << 16) | (std::uint32_t(p[3]) << 24);
        if (!value || value > 0x5b0000) throw std::runtime_error("Invalid plane row distance");
        const int depth = int(value);
        const int dx = multiply_fixed(depth / 176, forward.dy);
        const int dy = -multiply_fixed(depth / 176, forward.dx);
        const int x = int(pose.x) + multiply_fixed(depth, forward.dx) - 128 * dx;
        const int y = int(pose.y) + multiply_fixed(depth, forward.dy) - 128 * dy;
        batch.lines[r] = {x, y, dx, dy};
        // Half a fixed-point unit assigns exact boundaries to the positive cell
        // in either traversal direction without changing any DOS sample cell.
        rays[r] = {{(x + .5) / 65536, (y + .5) / 65536}, {dx / 65536., dy / 65536.}};
    }
    workers.visitGridRays({{0,0},128,128,1}, rays.data(), rays.size(), draw_row, &batch);
}
}
