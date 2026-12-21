#include "app/video_settings.h"
#include "resources/menu_art.h"
#include "resources/hud_resources.h"
#include "localization/catalog.h"
#include "player/collision.h"
#include "render/lighting/scene.h"
#include "render/level_assets.h"
#include "render/level_renderer.h"
#include "render/panels/level_panels.h"
#include "render/walls/primary_walls.h"
#include "resources/hud_bank.h"
#include "world/doors.h"

#include <vortex/render/first_person/raycast/grid_traversal.h>

#include <algorithm>
#include <array>
#include <map>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
namespace fs = std::filesystem;
using namespace woe;

std::ofstream output(const fs::path& path) {
    std::ofstream out(path, std::ios::binary);
    out.exceptions(std::ios::badbit | std::ios::failbit);
    return out;
}

using Clock = std::chrono::steady_clock;

bool valid(const Level& level, int x, int y) {
    if (x < 0 || y < 0 || x >= 128 || y >= 128 || cell_shape(level.attribute(x, y, 4))) return false;
    const auto a = x * 65536 + 32768, b = y * 65536 + 32768;
    for (int d : {-1, 1})
        if (!player_passage(level, false, a, b, d) || !player_passage(level, true, b, a, d)) return false;
    return true;
}

// Pair only equal, oriented coplanar edges. Compare one-sided limits and
// the gradient at an interior control one 64th of a cell from each edge.
void continuity(const vdl::Scene& scene, const fs::path& dir) {
    auto outputEdges = output(dir / "edges.txt");
    auto grid = output(dir / "samples.bin");
    auto faces = output(dir / "faces.txt");
    const auto& map = scene.radiance();
    using Key = std::array<double, 9>;
    struct Edge { unsigned face, axis; };
    std::map<Key, Edge> low;
    const auto& batch = scene.receivers();
    const auto gap = [](unsigned a, unsigned b) {
        int result = 0;
        for (auto shift : {0, 8, 16})
            result = std::max(result, std::abs(int(a >> shift & 255) - int(b >> shift & 255)));
        return result;
    };
    for (unsigned end : {0, 1})
        for (unsigned face = 0; face < batch.size(); ++face) {
            const auto& c = batch[face].corners;
            const auto a = c[0].position, b = c[1].position, d = c[3].position;
            const auto u = b - a, v = d - a;
            const int type = v.z == 0 ? (v.y > 0 ? 0 : 1) : (a.z > 1 ? 3 : 2);
            if (!end) {
                faces << face << ' ' << type << ' ' << a.x << ' ' << a.y << ' ' << a.z << ' ' << u.x
                      << ' ' << u.y << ' ' << v.y << ' ' << v.z << '\n';
                for (int j = 0; j <= 4; ++j)
                    for (int i = 0; i <= 4; ++i) {
                        auto value = map.radiance(face, i * .25, j * .25);
                        for (int shift : {16, 8, 0}) grid.put(char(value >> shift));
                    }
            }
            for (unsigned axis : {0, 1}) {
                const auto p = c[end * (axis ? 3 : 1)].position;
                const Key key{p.x, p.y, p.z, u.x, u.y, v.y, v.z, double(type), double(axis)};
                if (!end) {
                    low.emplace(key, Edge{face, axis});
                    continue;
                }
                const auto entry = low.find(key);
                if (entry == low.end()) continue;
                const auto next = entry->second.face;
                int jump = 0, interior = 0;
                for (double t : {.125, .375, .625, .875}) {
                    const auto read = [&](unsigned f, double x) {
                        return map.radiance(f, axis ? t : x, axis ? x : t);
                    };
                    const auto l = read(face, 1), r = read(next, 0);
                    jump = std::max(jump, gap(l, r));
                    interior = std::max({interior, gap(l, read(face, 63. / 64)), gap(r, read(next, 1. / 64))});
                }
                outputEdges << type << ' ' << face << ' ' << next << ' ' << axis << ' ' << jump << ' '
                            << interior << '\n';
            }
        }
}

void emitters(const vdl::Scene& scene, const fs::path& dir) {
    auto out = output(dir / "emitters.txt");
    for (unsigned i = 0; i < scene.lights().size(); ++i) {
        const auto& l = scene.lights()[i];
        const auto& s = scene.sources()[i];
        out << l.id << ' ' << s.type << ' ' << s.family << ' ' << s.resource << ' ' << s.instance << ' '
            << s.animated << ' ' << l.position.x << ' ' << l.position.y << ' ' << l.position.z << ' ' << l.yaw
            << ' ' << l.radius << ' ' << l.intensity << ' ' << l.color.r << ' ' << l.color.g << ' '
            << l.color.b << ' ' << s.followsCell << '\n';
    }
}

void environment(const LevelAssets& assets, const vdl::Scene& scene, const fs::path& dir) {
    auto info = output(dir / "environment.txt");
    const auto& grid = scene.environment();
    for (unsigned i = 0; i < grid.cells.size(); ++i) {
        const auto& c = grid.cells[i];
        if (!c.enabled) continue;
        const auto row = i / 128;
        const double x = i % 128 + .5, y = row + .5;
        info << i << ' ' << unsigned(assets.level.ambient_light(i % 128, row)) << ' ' << c.exposure << ' '
             << c.ambient.rgb() << ' ' << scene.incident(x, y, .5) << ' ' << c.reflectance.rgb() << '\n';
    }
}

// One explicit experiment per line. Coordinates name cell centres. The
// tool owns this policy so command line multipliers cannot affect play.
void diagnose(const fs::path& dir, LevelRenderer& renderer) {
    std::ifstream input(dir / "layers.txt");
    if (!input) throw std::runtime_error("Missing layers.txt");
    auto log = output(dir / "diagnostics.txt");
    auto frames = output(dir / "layers.rgb");
    std::string layers;
    unsigned x, y, h;
    double intensity, radius;
    std::uint64_t id;
    while (input >> x >> y >> h >> layers >> intensity >> radius >> id) {
        if (x >= 128 || y >= 128 || h >= 4096 ||
            !(intensity >= 0 && intensity <= 10 && radius > 0 && radius <= 4))
            throw std::runtime_error("Invalid lighting diagnostics");
        vdl::Diagnostics d;
        const auto has = [&](char c) {
            return layers.find(c) != std::string::npos;
        };
        d.ambient = has('a');
        d.sky = has('s');
        d.fixtures = has('f');
        d.combat = has('c');
        d.shadows = !has('x');
        d.testSource = has('t');
        d.indirectOnly = has('i');
        d.occlusionOnly = has('o');
        d.intensity = intensity;
        d.radius = radius;
        d.isolate = id;
        using M = vortex::lighting::Mode;
        d.mode = has('v') ? M::Visibility : has('p') ? M::Pending : M::Normal;
        renderer.inspect_lighting(d);
        const auto frame =
            renderer.render(CameraPose{x * 65536 + 32768, y * 65536 + 32768, std::uint16_t(h)});
        for (auto pixel : frame.pixels)
            for (auto shift : {24, 16, 8})
                frames.put(char(pixel >> shift));
        const auto& s = *renderer.lighting_scene();
        const auto& stats = s.statistics();
        log << s.incident(x + .5, y + .5, .5) << ' ' << stats.hits << ' ' << stats.misses << ' ' << stats.rays
            << ' ' << stats.pending << ' ' << stats.transferred << ' ' << stats.bytes << '\n';
    }
    if (!input.eof()) throw std::runtime_error("Malformed layers.txt");
}

void review(const LevelAssets& assets, const fs::path& dir, LevelRenderer& renderer, bool fixed = false) {
    const auto& scene = *renderer.lighting_scene();
    std::ifstream input(dir / "cameras.txt");
    if (!input) throw std::runtime_error("Missing cameras.txt");
    auto file = output(dir / "frames.rgb");
    auto log = output(dir / "views.txt");
    SonarCells seen;
    const auto capture = [&](int x, int y, int heading) {
        if (!valid(assets.level, x, y) || heading < 0 || heading >= 4096)
            throw std::runtime_error("Invalid review pose");
        const CameraPose pose{unsigned(x * 65536 + 32768), unsigned(y * 65536 + 32768),
                              std::uint16_t(heading)};
        const auto& cells = renderer.sonar_visibility(pose);
        log << x << ' ' << y << ' ' << heading;
        for (int cy = std::max(0, y - 12); cy <= std::min(127, y + 12); ++cy)
            for (int cx = std::max(0, x - 12); cx <= std::min(127, x + 12); ++cx) {
                const int index = cy * 128 + cx;
                if (!cells[index] || seen[index] || (x - cx) * (x - cx) + (y - cy) * (y - cy) > 144 ||
                    !valid(assets.level, cx, cy))
                    continue;
                if ((x != cx || y != cy) && !scene.visible({x + .5, y + .5, .5}, {cx + .5, cy + .5, .5}))
                    continue;
                seen.set(index);
                log << ' ' << index;
            }
        log << '\n';
        for (const bool enabled : {false, true}) {
            renderer.set_dynamic_lighting(enabled);
            const auto frame = renderer.render(pose);
            for (const auto pixel : frame.pixels) {
                file.put(char(pixel >> 24));
                file.put(char(pixel >> 16));
                file.put(char(pixel >> 8));
            }
        }
    };
    int x, y, heading;
    while (input >> x >> y >> heading)
        capture(x, y, heading);
    if (!input.eof()) throw std::runtime_error("Malformed camera list");
    if (fixed) return;
    // A second pass targets unseen centres from adjacent valid cells.
    // Isolated cells with no such viewpoint remain explicit coverage gaps.
    for (int i = 0; i < 128 * 128; ++i) {
        const int a = i % 128, b = i / 128;
        if (seen[i] || !valid(assets.level, a, b)) continue;
        for (int h : {0, 1024, 2048, 3072}) {
            const int cx = a - (h == 0) + (h == 2048), cy = b - (h == 1024) + (h == 3072);
            if (!valid(assets.level, cx, cy)) continue;
            capture(cx, cy, h);
            break;
        }
    }
}

void menus(const fs::path& root, const fs::path& dir) {
    RscArchive archive(root / "WOE.RSC");
    const auto executable = root / "WOE.EXE";
    MenuArt art(archive, executable, HudResources::load(archive, executable).cursors[6]);
    auto pixels = output(dir / "menus.rgb");
    VideoSettings settings;
    settings.scale = 1;
    for (auto language : {Language::english, Language::spanish})
        for (bool enabled : {false, true}) {
            settings.dynamicLighting = enabled;
            auto labels = video_labels(settings, Viewport{}, true, language);
            for (auto pixel : art.draw(labels, 7, MenuPage::list, 268, 187))
                for (auto shift : {24, 16, 8})
                    pixels.put(char(pixel >> shift));
        }
}

void inventory(const LevelAssets& assets, const fs::path& dir) {
    const auto& level = assets.level;
    const auto code = level.script_stream();
    output(dir / "script.bin").write(reinterpret_cast<const char*>(code.data()), code.size());
    auto data = output(dir / "inventory.txt");
    auto pixels = output(dir / "indexed.bin");
    const auto title = level.map_legend().title;
    data << "title ";
    for (auto code : title)
        data << (code < localization::alphabet.size() ? localization::alphabet[code] : ' ');
    data << '\n';
    for (unsigned i = 0; i < 32; ++i)
        data << "row " << i << ' ' << assets.shade_tables.wall_table(i, 127).value() << ' '
             << assets.shade_tables.wall_table(i, 40).value() << '\n';
    for (unsigned i = 0; i < 256; ++i) {
        const auto color = assets.planes.colors[i];
        for (auto shift : {24, 16, 8})
            pixels.put(char(color >> shift));
    }
    const auto image = [&](const auto& indices) {
        pixels.write(reinterpret_cast<const char*>(indices.data()), indices.size());
    };
    for (unsigned slot = 0; slot < assets.textures.size(); ++slot) {
        if (!assets.textures[slot]) continue;
        data << "texture " << slot << ' ' << level.library_offset(slot).value() / 4096 << '\n';
        image(assets.textures[slot]->indices);
    }
    const auto bank = [&](const char* name, const auto& sprites) {
        data << name << ' ' << sprites.size() << '\n';
        for (const auto& sprite : sprites)
            image(sprite);
    };
    bank("sprites", level.sprites());
    bank("common", assets.commonBank->sprites);
    for (unsigned i = 0; i < 128 * 128; ++i) {
        const auto at = [&](unsigned a) {
            return unsigned(level.attribute(i % 128, i / 128, a));
        };
        if (valid(level, i % 128, i / 128)) data << "open " << i << '\n';
        data << "cell";
        for (unsigned a = 0; a < 10; ++a)
            data << ' ' << at(a);
        for (auto face : {vortex::gridMinY, vortex::gridMinX, vortex::gridMaxY, vortex::gridMaxX}) {
            data << ' ' << (cell_shape(at(4)) ? primary_wall_slot(level, at(4), at(3), face) : -1);
            data << ' ' << ((at(6) & 1) ? int(level.secondary_material(at(8), face_offset(face))) : -1);
        }
        data << '\n';
    }
    for (const auto& panel : level.panels()) {
        data << "panel";
        for (auto byte : panel.raw)
            data << ' ' << unsigned(byte);
        data << '\n';
    }
    for (const auto& obj : level.instances().cells)
        data << "placement " << obj.x() << ' ' << obj.y() << ' ' << obj.base() << ' ' << unsigned(obj.group())
             << ' ' << obj.frame_count() << ' ' << obj.random_frame() << '\n';
    for (const auto& obj : level.instances().entities)
        data << "actor " << obj.x() << ' ' << obj.y() << ' ' << obj.base() << ' '
             << obj.current_frames().first << ' ' << unsigned(obj.group()) << ' '
             << obj.current_frames().count << '\n';
    for (const auto& obj : level.ground_objects()) {
        const auto& item = assets.items.items.at(obj.id());
        data << "item " << obj.x() << ' ' << obj.y() << ' ' << obj.id() << ' ' << unsigned(item.spriteBase)
             << ' ' << unsigned(item.frameCount) << '\n';
    }
}
}

int main(int argc, char** argv) try {
    if (argc != 5)
        throw std::invalid_argument("woe_lighting audit|review|fixed|diagnose|continuity ORIGINAL LEVEL OUTPUT");
    const auto dir = fs::u8path(argv[4]);
    const auto begin = Clock::now();
    auto assets = LevelAssets::load(fs::u8path(argv[2]), std::stoul(argv[3]));
    assets.level.initialize_script(assets.level.start_pose());
    LevelRenderer renderer(assets, 4);
    renderer.set_dynamic_lighting(true);
    const auto loaded = Clock::now();
    renderer.render();
    const auto ready = Clock::now();
    const auto& scene = *renderer.lighting_scene();
    fs::create_directories(dir);
    emitters(scene, dir);
    environment(assets, scene, dir);
    const auto& stats = scene.statistics();
    auto times = output(dir / "cache.txt");
    times << std::chrono::duration<double, std::milli>(loaded - begin).count() << ' '
          << std::chrono::duration<double, std::milli>(ready - loaded).count() << ' ' << stats.bytes << ' '
          << stats.rays << ' ' << stats.misses << '\n';
    if (std::string(argv[1]) == "audit") {
        inventory(assets, dir);
        menus(fs::u8path(argv[2]), dir);
    } else if (std::string(argv[1]) == "review")
        review(assets, dir, renderer);
    else if (std::string(argv[1]) == "fixed")
        review(assets, dir, renderer, true);
    else if (std::string(argv[1]) == "diagnose")
        diagnose(dir, renderer);
    else if (std::string(argv[1]) == "continuity") {
        continuity(scene, dir);
        vdl::Diagnostics options;
        options.combat = options.fixtures = false;
        renderer.inspect_lighting(options);
        renderer.render();
        fs::create_directories(dir / "ambient");
        continuity(*renderer.lighting_scene(), dir / "ambient");
    }
    else
        throw std::invalid_argument("Unknown mode");
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
