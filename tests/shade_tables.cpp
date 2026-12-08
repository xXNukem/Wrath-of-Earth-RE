#include "resources/rsc_archive.h"
#include "resources/normal_palette.h"
#include "resources/plane_tables.h"
#include "resources/shade_tables.h"

#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace {
void check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

template<class Error, class F>
void expect_error(F operation) {
    try {
        operation();
    } catch (const Error&) {
        return;
    }
    throw std::runtime_error("Expected shading data error");
}

void limits() {
    const std::filesystem::path path = "shade-tables-test.rsc";
    auto write_driver = [&](const std::vector<std::uint8_t>& driver) {
        std::vector<std::uint8_t> header(27);
        header[0] = 1;
        header[2] = driver.size() & 255;
        header[3] = driver.size() >> 8;
        header[10] = header.size();
        std::string name = "N_SETUP.DRV";
        std::copy(name.begin(), name.end(), header.begin() + 14);
        std::ofstream out(path, std::ios::binary);
        out.write(reinterpret_cast<const char*>(header.data()), header.size());
        out.write(reinterpret_cast<const char*>(driver.data()), driver.size());
        out.close();
        check(bool(out), "Cannot write shading fixture");
    };
    auto load = [&] {
        woe::RscArchive archive(path);
        return woe::ShadeTables(archive);
    };
    std::vector<std::uint8_t> driver(0xc623);
    driver[0xa622] = 73;
    write_driver(driver);
    const auto tables = load();
    check(tables.translate(31, 255) == 73, "Last translation byte");
    expect_error<std::out_of_range>([&] { tables.translate(32, 0); });
    expect_error<std::out_of_range>([&] { tables.plane_table(0, 82); });
    for (unsigned a0 : {32u, 47u, 255u}) {
        check(!tables.wall_table(a0, 1) && !tables.plane_table(a0, 81), "Variable selector");
    }
    driver.back() = 16;
    write_driver(driver);
    expect_error<std::runtime_error>(load);
    driver.back() = 0;
    driver[0xa623] = 1;
    write_driver(driver);
    expect_error<std::runtime_error>(load);
    driver[0xa623] = 0;
    driver.pop_back();
    write_driver(driver);
    expect_error<std::runtime_error>(load);
    // 82 original little-endian dwords. Leave the low byte of every
    // distance valid so a missing high byte cannot pass via a value check.
    constexpr unsigned distances = 0x82db;
    driver.assign(distances + 82 * 4, 0);
    for (unsigned row = 0; row < 82; ++row) driver[distances + 4 * row] = row + 1;
    auto load_distances = [&] {
        woe::RscArchive archive(path);
        return woe::load_plane_tables(archive, woe::NormalPalette{});
    };
    write_driver(driver);
    check(load_distances().distances.back() == 82, "Complete plane distance table");
    driver.pop_back();
    write_driver(driver);
    expect_error<std::runtime_error>(load_distances);
    std::filesystem::remove(path);
}

void reference(const char* path) {
    woe::RscArchive archive(path);
    woe::ShadeTables tables(archive);
    // FNV-1a over IM-011 initial.gs [3000h,5000h), then separately
    // over the decoded row indices from the 4096 words at [0,2000h).
    std::uint32_t bank_hash = 2166136261u;
    std::uint32_t selector_hash = 2166136261u;
    for (unsigned row = 0; row < 32; ++row) {
        for (unsigned i = 0; i < 256; ++i)
            bank_hash = (bank_hash ^ tables.translate(row, i)) * 16777619u;
        for (unsigned k = 0; k < 128; ++k) {
            const unsigned selected = tables.wall_table(row, k).value();
            selector_hash = (selector_hash ^ selected) * 16777619u;
            if (k < 82) check(tables.plane_table(row, k) == selected, "Plane selector");
        }
        check(tables.wall_table(row, 273) == tables.wall_table(row, 127), "Scale saturation");
    }
    check(bank_hash == 0x9c9c72c1u, "IM-011 translation banks");
    check(selector_hash == 0x5c742dcbu, "IM-011 static selectors");
    check(tables.translate(0, 0x20) == 0x20 && tables.translate(1, 0x20) == 0x21
        && tables.translate(15, 0x20) == 0x2f, "LIB-005 translations");
}
}

int main(int argc, char** argv) try {
    if (argc == 1) limits();
    else reference(argv[1]);
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
