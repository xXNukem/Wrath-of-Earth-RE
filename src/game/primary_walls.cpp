#include "game/primary_walls.h"
#include "game/grid_projection.h"
#include "game/secondary_faces.h"
#include "integration/scene_frame.h"
#include "resources/level.h"
#include "resources/panorama.h"
#include "resources/normal_palette.h"
#include "resources/rsc_archive.h"
#include "resources/texture_library.h"

#include <vortex/core/graphics/color.h>
#include <vortex/render/first_person/raycast/raycast_geometry.h>
#include <vortex/render/first_person/render_workers.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace woe {
using namespace vortex;
namespace {
bool vertical(unsigned face) { return face == gridMinX || face == gridMaxX; }

int face_offset(unsigned face) {
    switch (face) {
    case gridMinX: return 0;
    case gridMaxY: return 2;
    case gridMaxX: return 4;
    case gridMinY: return 6;
    default: throw std::logic_error("Invalid wall face");
    }
}

struct Batch {
    const Level& level;
    const std::array<GridProjection,scene_width>& projections;
    std::array<GridRay, scene_width> rays;
    std::vector<WallHit>& hits;
    VisitedCells& visited;
    std::vector<SecondaryColumn>& secondary;
};

void trace(void* context, std::size_t column, GridRayTraversal& cursor) {
    auto& batch = *static_cast<Batch*>(context);
    const auto& ray = batch.rays[column];
    RayCellInterval cell;
    const auto& projection = batch.projections[column];
    int boundary = 0;
    while (cursor.next(cell)) {
        const bool crossed_y = cell.entryFaces & (gridMinY|gridMaxY);
        const auto& axis = crossed_y ? projection.y : projection.x;
        const int entered = crossed_y ? cell.y : cell.x;
        if (cell.entryFaces)
            secondary_crossing(batch.level,cell,axis.coordinate(entered),axis.depth(entered),
                               boundary,batch.secondary[column]);
        const int kind = batch.level.attribute(cell.x, cell.y, 4);
        // Direct wall entries finish with A7=80h. Inset cells retain A7=1.
        if (kind != 1 && kind != 3)
            batch.visited[cell.y * 128 + cell.x].store(true, std::memory_order_relaxed);
        // A DOS depth tie takes the diagonal inset handler (5784h). The
        // floating-point cursor can report the two entry faces separately.
        if (kind == 2 && cell.x != projection.x.cell && cell.y != projection.y.cell &&
            projection.x.depth(cell.x) == projection.y.depth(cell.y)) {
            cell.entryFaces = (projection.x.sign > 0 ? gridMinX : gridMaxX) |
                              (projection.y.sign > 0 ? gridMinY : gridMaxY);
        }
        const auto contact = primary_contact(kind, ray, cell);
        if (!contact) continue;
        const int appearance = batch.level.attribute(cell.x, cell.y, 3);
        const int slot = primary_wall_slot(batch.level, kind, appearance, contact->face);
        const bool on_x = vertical(contact->face);
        const auto& hit_axis = on_x ? projection.x : projection.y;
        const int entered_cell = on_x ? cell.x : cell.y;
        auto fraction = hit_axis.coordinate(entered_cell);
        int depth = hit_axis.depth(entered_cell);
        if (kind == 2) {
            // A perpendicular inset hit steps back three truncated quarters
            // from the next grid line (N_NORM 56C1 and 6D04).
            const int quarter_depth = hit_axis.depth_step/4;
            depth += (cell.entryFaces & contact->face) ? quarter_depth
                       : hit_axis.depth_step - 3*quarter_depth;
            const int step = hit_axis.coordinate_step;
            const int quarter = (step<0 ? -1 : 1)*(std::abs(step)/4);
            fraction = ((cell.entryFaces & (gridMinX|gridMaxX)) && (cell.entryFaces & (gridMinY|gridMaxY)))
                       ? 0 : std::uint16_t(2*(int(fraction)+quarter-0x4000));
        }
        int u = fraction>>10;
        if (contact->face == gridMinX || contact->face == gridMaxY) u = 63-u;
        batch.hits[column] = {cell.x, cell.y, kind, slot, u, depth,
                              0x5b0000 / std::max(depth, 0x54b6), contact->face};
        return;
    }
}
}

int wall_row_offset(int half_height, int row) {
    if (half_height < 32) return 32 * (row + 1) / (half_height + 1);
    return (32 * (row + 1) - 1) / half_height;
}

int primary_wall_slot(const Level& level, int kind, unsigned appearance, unsigned face) {
    // Phase zero for the fixed, load-time view.
    const auto table = kind == 1 ? 32 * appearance : 0x800 + 8 * appearance;
    const auto offset = 0x28000 + table + face_offset(face);
    const auto& data = level.decoded();
    return data.at(offset) | (int(data.at(offset + 1)) << 8);
}

std::optional<WallContact> primary_contact(int kind, const GridRay& ray, const RayCellInterval& c) {
    if (!kind || !c.entryFaces) return {};
    const unsigned xf = ray.direction.x >= 0 ? gridMinX : gridMaxX;
    const unsigned yf = ray.direction.y >= 0 ? gridMinY : gridMaxY;
    if (kind == 1 || kind == 3) {
        const unsigned face = c.entryFaces & yf ? yf : xf;
        const double along = vertical(face) ? ray.origin.y + c.enter * ray.direction.y
                                            : ray.origin.x + c.enter * ray.direction.x;
        return WallContact{c.enter, along - std::floor(along), face};
    }
    if (kind != 2) return {};
    // Dedicated diagonal dispatch (e.g. 5784h / 6D24h): DI=0, Y depth + quarter step.
    if (c.entryFaces == (xf | yf))
        return WallContact{c.enter + .25 / std::abs(ray.direction.y), 0, yf};
    std::optional<WallContact> nearest;
    // Signed word test after subtracting 4000h accepts [1/4,3/4).
    for (const unsigned face : {yf, xf}) {
        const double x = c.x + (face == gridMaxX ? .75 : .25);
        const double y = c.y + (face == gridMaxY ? .75 : .25);
        const Point end = vertical(face) ? Point{x, y + .5} : Point{x + .5, y};
        const auto edge = prepareRaySurface({x,y}, end, ray.origin, 0, 1);
        const auto hit = intersectPreparedRay(edge, ray.direction);
        if (hit && hit->position < 1 && hit->distance >= c.enter && hit->distance < c.leave &&
            (!nearest || hit->distance < nearest->distance))
            nearest = WallContact{hit->distance, hit->position, face};
    }
    return nearest;
}

WallFrame render_level_zero(const std::filesystem::path& directory, unsigned threads,
                            std::optional<CameraPose> view) {
    RscArchive archive(directory / "WOE.RSC");
    TextureLibrary library(directory / "WOE.LIB");
    const auto level = Level::load(archive, 0, library.size());
    const auto palette = NormalPalette::load(archive, directory / "WOE.EXE");
    const auto pose = view.value_or(initial_camera_pose(level));
    const auto columns = CameraProjection::load(archive).rays(pose);
    WallFrame frame{make_scene_frame(), std::vector<WallHit>(scene_width),
                    std::vector<std::uint8_t>(scene_width * scene_height / 2)};
    VisitedCells visited;
    for (auto& cell : visited) cell.store(false, std::memory_order_relaxed);
    std::vector<SecondaryColumn> secondary(scene_width);
    const auto projections = grid_projections(archive,pose,columns);
    Batch batch{level, projections, {}, frame.hits, visited, secondary};
    for (int i=0;i<scene_width;++i) batch.rays[i]=projections[i].traversal_ray();
    first_person::RenderWorkers workers(threads);
    workers.visitGridRays({{0,0},128,128,1}, batch.rays.data(), columns.size(), trace, &batch);

    TextureSlots textures(256);
    for (unsigned slot = 0; slot < textures.size(); ++slot) textures[slot] = library.read(level, slot);
    const auto sky = Panorama::load(level, archive);
    render_horizontal_planes(archive, level, palette, textures, sky, pose, columns[128], visited, workers, frame);
    compose_secondary(level,textures,palette,secondary,workers,frame);
    for (int i = 0; i < scene_width; ++i) {
        const auto& hit = frame.hits[i];
        if (!hit.kind) continue;
        const auto& texture = textures.at(hit.slot);
        if (!texture) throw std::runtime_error("Wall refers to absent LIB slot");
        // Host 6480h builds dispatch entry zero with one row per half.
        const int size = hit.scale + 1;
        for (int r = 0; r < std::min(size, scene_height / 2); ++r) {
            const int sample = wall_row_offset(size, r);
            auto pixel = [&](int row) {
                const auto rgb = palette.rgb8(texture->wall(hit.column, row));
                return packOpaqueRgb(rgb[0], rgb[1], rgb[2]);
            };
            frame.pixels[(81-r)*scene_width+i] = pixel(31-sample);
            frame.pixels[(82+r)*scene_width+i] = pixel(32+sample);
        }
    }
    return frame;
}
}
