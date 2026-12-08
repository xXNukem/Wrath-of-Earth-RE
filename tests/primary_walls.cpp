#include "render/level_renderer.h"
#include "render/level_assets.h"
#include "render/walls/primary_walls.h"
#include "render/walls/wall_pass.h"
#include "render/sprites/sprite_raster.h"
#include "world/level.h"
#include "resources/rsc_archive.h"
#include "resources/normal_palette.h"
#include "resources/texture_library.h"
#include <vortex/core/graphics/color.h>
#include <iostream>
#include <tuple>

namespace {
auto fields(const woe::WallHit& h) {
    return std::tie(h.x,h.y,h.kind,h.slot,h.column,h.depth,h.scale,h.face);
}
}

int main(int argc, char** argv) {
    using namespace vortex;
    const auto primary_contact=[](int kind,const vortex::GridRay& ray,const vortex::RayCellInterval& cell) {
        const auto shape=woe::cell_shape(kind);
        return shape ? vortex::first_person::gridCellContact(*shape,ray,cell) : std::nullopt;
    };
    const RayCellInterval cell{1,0,1,2,gridMinX,gridMaxX};
    const GridRay ray{{0,.5},{1,0}};
    if (primary_contact(0,ray,cell)) return 1;
    for (int kind : {1,3}) {
        const auto h = primary_contact(kind,ray,cell);
        if (!h || h->face != gridMinX || h->distance != 1 || h->u != .5) return 2;
    }
    const auto inset = primary_contact(2,ray,cell);
    if (!inset || inset->distance != 1.25 || inset->u != .5) return 3;
    if (primary_contact(2,{{0,.75},{1,0}},cell)) return 4;
    const auto edge = primary_contact(2,{{0,.25},{1,0}},cell);
    if (!edge || edge->u != 0) return 5;
    // Enter at X, miss the near X face, then reach the inset's near Y face.
    const auto side = primary_contact(2,{{0,-.5},{1,.5}},cell);
    if (!side || side->face != gridMinY || side->distance != 1.5 || side->u != .5) return 6;
    const auto corner = primary_contact(2,{{0,0},{1,1}},{1,1,1,2,gridMinX|gridMinY,0});
    if (!corner || corner->face != gridMinY || corner->distance != 1.25 || corner->u != 0) return 14;
    // Check the 6501h accumulator across the 32-row transition and viewport clipping.
    for (int height = 32; height < 280; ++height) {
        woe::WallHit hit{};
        hit.scale = height - 1;
        std::vector<first_person::VerticalSpan> spans;
        woe::append_primary_spans(hit, woe::Viewport{}, {}, false, 0, spans);
        const auto& lower = spans.at(1);
        int accumulator = 0;
        int source = 0;
        for (int row = 0; row < height && row < 82; ++row) {
            accumulator += 32;
            if (accumulator > height) {
                accumulator -= height;
                ++source;
            }
            if (first_person::spanNumerator(lower, 82 + row) / lower.divisor != source) return 15;
        }
    }
    if (argc == 1) return 0;
    const auto assets = woe::LevelAssets::load(argv[1]);
    woe::LevelRenderer serial_scene(assets,1), pooled_scene(assets,4);
    const vortex::sprites::Bank bank;
    const std::vector<woe::WorldSprite> objects;
    const woe::SpriteBatch pre_sprite{bank, objects};
    const auto serial = serial_scene.render(std::nullopt,woe::Shading::unshaded,&pre_sprite);
    const auto parallel = pooled_scene.render(std::nullopt,woe::Shading::unshaded,&pre_sprite);
    if (serial.pixels != parallel.pixels || serial.ceiling_zero != parallel.ceiling_zero) return 7;
    for (int i = 0; i < 256; ++i) {
        const auto& h = serial.hits[i];
        if (!h.kind || fields(h) != fields(parallel.hits[i])) return 8;
        if (argc == 3)
            std::cout << i << ' ' << h.x << ' ' << h.y << ' ' << h.kind << ' ' << h.face
                      << ' ' << h.slot << ' ' << h.column << ' ' << h.depth << ' ' << h.scale << '\n';
    }
    // FNV-1a fingerprints of DOS GS:E012 records and the pre-sprite VGA page.
    // RGB references use the captured DAC with identity and original shading tables.
    struct SceneReference {
        std::optional<woe::CameraPose> pose;
        std::uint64_t records, rgb, shaded_rgb;
    };
    const SceneReference references[] = {
        {std::nullopt, 0x927d4320e472d1aaULL, 0x8ec5f8b056d082f9ULL, 0x247579ae3437aaa4ULL},
        {woe::CameraPose{0x4f8000,0x038000,1024}, 0x88da0e483802ad18ULL, 0x3ee9505b87b20c27ULL, 0xc5de78ed8b76b1c8ULL},
        {woe::CameraPose{0x198000,0x138000,1024}, 0xf7cefc1dff703805ULL, 0xd6bf92a3805b82f7ULL, 0xf4b12ede89f51958ULL},
        {woe::CameraPose{0x398000,0x6d8000,512}, 0xafe9f87b26aaa945ULL, 0, 0}
    };
    for (const auto& reference : references) {
        const auto frame = serial_scene.render(reference.pose,woe::Shading::unshaded,&pre_sprite);
        const auto pooled = pooled_scene.render(reference.pose,woe::Shading::unshaded,&pre_sprite);
        if (frame.pixels != pooled.pixels || frame.ceiling_zero != pooled.ceiling_zero) return 17;
        std::uint64_t records = 14695981039346656037ULL, rgb = records;
        auto feed = [](std::uint64_t& hash, unsigned byte) {
            hash = (hash ^ (byte & 255)) * 1099511628211ULL;
        };
        if (reference.shaded_rgb) {
            const auto shaded = pooled_scene.render(reference.pose,woe::Shading::original_static,&pre_sprite);
            std::uint64_t shaded_hash = 14695981039346656037ULL;
            for (auto pixel : shaded.pixels)
                for (int shift : {24,16,8}) feed(shaded_hash, pixel >> shift);
            if (shaded_hash != reference.shaded_rgb) return 21;
        }
        for (const auto& hit : frame.hits)
            for (int field : {hit.x + 256*hit.y,hit.depth,hit.scale,hit.slot,hit.column})
                for (int shift : {0,8,16,24}) feed(records,unsigned(field) >> shift);
        for (auto pixel : frame.pixels)
            for (int shift : {24,16,8}) feed(rgb,pixel >> shift);
        if (records != reference.records || (reference.rgb && rgb != reference.rgb)) {
            std::cerr << "DOS record/RGB fingerprints " << std::hex << records << ' ' << rgb << '\n';
            return 18;
        }
    }
    // Check a selector that changes with both route and face, from the level bytes.
    woe::RscArchive archive(std::filesystem::path(argv[1]) / "WOE.RSC");
    woe::TextureLibrary library(std::filesystem::path(argv[1]) / "WOE.LIB");
    const auto level = woe::Level::load(archive, 0, library.size());
    const auto camera=woe::CameraProjection::load(archive);
    const auto pose=woe::initial_camera_pose(level);
    const auto native=camera.rays(pose);
    for (int factor=2;factor<=5;++factor) {
        const woe::Viewport viewport(factor);
        const auto rays=camera.rays(pose,viewport);
        if (int(rays.size())!=viewport.width() || rays.front().heading!=native.front().heading ||
            rays.back().heading!=native.back().heading ||
            rays[rays.size()/2].heading!=native[native.size()/2].heading) return 19;
        bool intermediate=false;
        for (int x=1;x<viewport.width()/2;++x)
            if (rays[x].heading!=native[x/factor].heading) intermediate=true;
        if (!intermediate) return 20;
    }
    const auto palette = woe::NormalPalette::load(archive, std::filesystem::path(argv[1]) / "WOE.EXE");
    const unsigned faces[] = {gridMinX, gridMaxY, gridMaxX, gridMinY};
    for (int kind : {1,2,3}) {
        for (int side = 0; side < 4; ++side) {
            const int address = (kind == 1 ? 0x28060 : 0x28818) + 2 * side;
            const auto& data = level.decoded();
            const int expected = data.at(address) + 256 * data.at(address + 1);
            if (woe::primary_wall_slot(level,kind,3,faces[side]) != expected) return 9;
        }
    }
    // Primary hit records captured from GS:E012 at the DOS plane-pass return.
    struct Reference { int column, x, y, face, dosDepth; };
    for (auto r : {Reference{0,50,127,gridMinY,942751},
                   Reference{128,54,114,gridMinX,1476299},
                   Reference{137,58,110,gridMinX,1826023},
                   Reference{255,38,114,gridMaxY,518576}}) {
        const auto& h = serial.hits[r.column];
        if (h.x != r.x || h.y != r.y || h.face != unsigned(r.face) ||
            h.depth != r.dosDepth || h.scale != 0x5b0000 / h.depth) return 10;
        // Run the small-size row generator at WOE.EXE 1042:64C9 independently.
        const auto texture = library.read(level.library_offset(h.slot));
        if (!texture) return 11;
        const int limit = h.scale + 2;
        int accumulator = limit - 32;
        int rows = 0;
        for (int source = 1; rows < limit-1; ++source) {
            accumulator += limit;
            if (accumulator <= 0) continue;
            accumulator -= 32;
            for (int half : {-1,1}) {
                const int y = half < 0 ? 81-rows : 82+rows;
                const int v = half < 0 ? 31-source : 32+source;
                const auto rgb = palette.rgb8(texture->wall(h.column,v));
                if (serial.pixels[y*256+r.column] != vortex::packOpaqueRgb(rgb[0],rgb[1],rgb[2])) return 12;
            }
            ++rows;
        }
        for (int row = 0; row < rows; ++row)
            if (serial.ceiling_zero[(81-row)*256+r.column]) return 13;
    }
    // Independent level-000 vectors from the row distance table, signed basis,
    // map bytes and LIB offsets. Check each pixel in the original VGA pair.
    struct PlaneSample { int row, x, floorSlot, ceilingSlot, offset; };
    for (auto sample : {PlaneSample{81,0,7,0,3190}, PlaneSample{81,254,7,0,1291},
                        PlaneSample{9,234,227,23,3040}, PlaneSample{8,234,12,22,3147}}) {
        const auto floor = library.read(level.library_offset(sample.floorSlot)).value().indices[sample.offset];
        const auto ceiling = library.read(level.library_offset(sample.ceilingSlot)).value().indices[sample.offset];
        auto color = [&](int index) {
            const auto rgb = palette.rgb8(index);
            return vortex::packOpaqueRgb(rgb[0],rgb[1],rgb[2]);
        };
        for (int x = sample.x; x < sample.x + 2; ++x) {
            const int top = (81-sample.row)*256+x;
            // Both transparent vectors address the first (zero-filled) pre-roll row.
            // Captured DOS wall pass at r=9 overlays x=234/235 with indices 41/38.
            const int composite = sample.row == 9 ? (x == 234 ? 41 : 38) : ceiling;
            if (serial.pixels[top] != color(composite) ||
                serial.ceiling_zero[top] != (ceiling == 0) ||
                serial.pixels[(82+sample.row)*256+x] != color(floor)) return 16;
        }
    }
}
