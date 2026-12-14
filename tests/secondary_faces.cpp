#include "render/walls/primary_walls.h"
#include "render/level_renderer.h"
#include "render/grid_resources.h"
#include "world/level.h"
#include "resources/rsc_archive.h"
#include "resources/normal_palette.h"
#include <vortex/core/graphics/color.h>

#include <filesystem>
#include <vector>

// Independent reference for the two fixed +Y centre rays and host 660Eh.
int main(int argc, char** argv) {
    if (argc != 2) return 1;
    using namespace woe;
    using namespace vortex;
    const std::filesystem::path dir(argv[1]);
    RscArchive archive(dir/"WOE.RSC");
    TextureLibrary lib(dir/"WOE.LIB");
    const auto level = Level::load(archive,0,lib.size());
    const auto palette = NormalPalette::load(archive,dir/"WOE.EXE");
    const auto profile=wall_profile(Viewport{});
    const auto map=wall_policy(level);
    for (int x : {79,25}) {
        const int y = x==79 ? 3 : 19;
        const int far_y = x==79 ? 17 : 38;
        const woe::CameraPose pose{unsigned(x*65536+32768),unsigned(y*65536+32768),1024};
        const GridRay ray{{x+.5,y+.5},{0,1}};
        GridRayTraversal cursor({{0,0},128,128,1},ray.origin,ray.direction);
        RayCellInterval cell;
        std::vector<first_person::GridBandHit> col;
        int boundary = 0;
        while (cursor.next(cell)) {
            if (auto hit=gridBandCrossing(profile,map,cell,{int(65536*cell.enter),0x8000},boundary))
                col.push_back(*hit);
            if (level.attribute(cell.x,cell.y,4)) break;
        }
        if (col.size() != 2 || col[0].cell != (y+2)*128+x ||
            col[1].cell != far_y*128+x || col[0].depth != 98304 ||
            col[1].depth != (far_y-y)*65536-32768 ||
            col[0].boundary != (x==79 ? 32768 : 0) || col[1].boundary != 229376 ||
            col[0].column != 32 || face_offset(col[0].face) != 6) return 1;
        const auto one = render_level_zero(dir,1,pose,Shading::unshaded);
        const auto four = render_level_zero(dir,4,pose,Shading::unshaded);
        if (one.pixels!=four.pixels || one.ceiling_zero!=four.ceiling_zero) return 2;
        const unsigned selector = x==79 ? 913 : 712;
        const auto tex = lib.read(level.library_offset(selector/4)).value();
        TextureSlots slots(256);
        slots[selector/4] = tex;
        const auto& near = col[0];
        const GridResources resources{level,slots};
        const auto style=GridResources::walls(Shading::unshaded);
        const first_person::GridWallMaterials materials{&resources,GridResources::image,
            style.bandMaterial,{},style.shaded,style.maskZero};
        const auto surface = projectGridBand(profile,materials,near,{});
        if (!surface || surface->slot != selector/4 ||
            materials.image(materials.context,surface->slot).indices!=slots[selector/4]->indices.data() ||
            surface->span.offset != (selector%4)*1024+32*16 || surface->shade.table) return 10;
        // A primary at the same depth supplies the scale. This override makes
        // the secondary too small to draw, independently of its material.
        WallHit tied{};
        tied.depth = near.depth;
        tied.scale = 1;
        if (projectGridBand(profile,materials,near,tied)) return 11;
        auto pixel = [&](unsigned index) {
            const auto rgb = palette.rgb8(index);
            return packOpaqueRgb(rgb[0],rgb[1],rgb[2]);
        };
        // H=59, first destination y=22. Step the DOS accumulator independently.
        int source=0, accumulator=0;
        for (int dest=22;dest>=0;--dest) {
            accumulator += 32;
            if (accumulator>59) { ++source; accumulator-=59; }
            const auto index = tex.indices[(selector%4)*1024+32*16+15-source];
            if (one.pixels[dest*256+128]!=pixel(index)) return 3;
        }
        const auto& wall=one.hits[128];
        if (wall.y!=far_y || wall.depth!=col[1].depth) return 4;
        const auto wall_tex=lib.read(level.library_offset(wall.slot)).value();
        for (int r=0;r<=wall.scale;++r) {
            const int height = wall.scale + 1;
            const int displacement = height < 32 ? 32 * (r + 1) / (height + 1)
                                                 : (32 * (r + 1) - 1) / height;
            const auto v = 31 - displacement;
            if (one.pixels[(81-r)*256+128]!=pixel(wall_tex.wall(wall.column,v))) return 5;
        }
    }
    // Execute the two host row-generator loops for every secondary dispatch.
    // Compare the destination interval and source phase to the supplied span.
    for (int h=1;h<=81;++h) {
        std::vector<int> offsets;
        if (h<32) {
            int accumulator=h+1-32;
            for (int source=1;int(offsets.size())<h;++source) {
                accumulator+=h+1;
                if (accumulator>0) {
                    offsets.push_back(source);
                    accumulator-=32;
                }
            }
        } else {
            int accumulator=0,source=0;
            for (int r=0;r<h;++r) {
                accumulator+=32;
                if (accumulator>h) { accumulator-=h; ++source; }
                offsets.push_back(source);
            }
        }
        const auto span=profile.band(h+1,0,0);
        for (int y=0;y<82;++y) {
            const int r=81-h-y;
            const bool emitted=r>=0 && r<h && offsets[r]<16;
            if (emitted != (span && y>=span->begin && y<span->end)) return 8;
            if (emitted && (span->phase+(y-span->origin)*span->step)/span->divisor
                           != 15-offsets[r]) return 9;
        }
    }
    const auto full=profile.band(10,0,0);
    const auto clipped=profile.band(10,0x5b0000/10,0);
    if (!full || !clipped || full->begin!=69 || clipped->begin!=71 ||
        full->end!=73 || clipped->end!=73 || full->origin!=clipped->origin ||
        full->phase!=clipped->phase || full->divisor!=clipped->divisor ||
        full->step!=clipped->step) return 6;
    if (profile.band(2,0,0) || profile.band(83,0,0)) return 7;
}
