#include "resources/rsc_archive.h"

#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace {
using Bytes = std::vector<std::uint8_t>;
// CTest runs in the configuration's build directory.
const std::filesystem::path fixture = "im002-synthetic.rsc";

void check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

void write_fixture(const Bytes& data) {
    std::ofstream out(fixture, std::ios::binary);
    out.write(reinterpret_cast<const char*>(data.data()), data.size());
    out.close();
    check(bool(out), "Cannot write fixture");
}

template<class Error, class F>
void expect_error(F operation) {
    try {
        operation();
    } catch (const Error&) {
        return;
    }
    throw std::runtime_error("Expected error");
}

void invalid(Bytes data) {
    write_fixture(data);
    expect_error<std::runtime_error>([] { woe::RscArchive archive(fixture); });
}

void run() {
    // Two entries, a gap before the payloads and ignored bytes after NUL.
    Bytes data(263, 0);
    data[0] = 2;
    data[2] = 3;
    data[6] = 0x78;
    data[7] = 0x56;
    data[8] = 0x34;
    data[9] = 0xf2;
    data[11] = 1; // offset 256
    data[14] = 'Z';
    data[16] = 'x';
    data[27] = 4;
    data[35] = 3;
    data[36] = 1; // offset 259
    data[39] = 'A';
    for (unsigned i = 0; i < 7; ++i) data[256 + i] = 10 + i;
    write_fixture(data);
    {
        woe::RscArchive archive(fixture);
        check(archive.entries().size() == 2 && archive.entries()[0].name == "Z", "Directory");
        const auto* z = archive.find("Z");
        check(z && z->metadata == 0xf2345678 && z->offset == 256 && z->size == 3, "Fields");
        check(!archive.find("z"), "Case-sensitive lookup");
        expect_error<std::out_of_range>([&] { archive.read("missing"); });
        check(archive.read("A") == Bytes({13, 14, 15, 16}), "Full read");
        check(archive.read("Z", 1, 1) == Bytes({11}), "Partial read");
        check(archive.read("Z", 2, 100) == Bytes({12}), "Clamp at resource end");
        check(archive.read("Z", 3).empty() && archive.read("Z", 0, 0).empty(), "Empty read");
        expect_error<std::out_of_range>([&] { archive.read("Z", UINT64_MAX); });
        std::filesystem::resize_file(fixture, 258);
        expect_error<std::runtime_error>([&] { archive.read("A"); });
        check(archive.read("Z", 0, 2) == Bytes({10, 11}), "Recover after short read");
    }
    invalid({});
    invalid({1});
    invalid({0, 1}); // count 256, directory missing
    auto bad = data;
    bad.resize(262);
    invalid(bad);
    bad = data;
    bad[11] = 0; // payload inside directory
    invalid(bad);
    bad = data;
    std::fill_n(bad.begin() + 10, 4, 0xff);
    invalid(bad);
    bad = data;
    std::fill_n(bad.begin() + 2, 4, 0xff);
    invalid(bad);
    bad = data;
    std::fill_n(bad.begin() + 14, 13, 'N');
    invalid(bad);
    write_fixture({0, 0});
    check(woe::RscArchive(fixture).entries().empty(), "Empty archive");
    data[27] = 0;
    data[35] = 7; // zero-length entry at physical EOF
    write_fixture(data);
    check(woe::RscArchive(fixture).read("A").empty(), "Empty resource");
}
}

int main() try {
    run();
    std::filesystem::remove(fixture);
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
