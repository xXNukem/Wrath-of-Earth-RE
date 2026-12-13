#pragma once

#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>

#ifdef _WIN32
#include <cstdio>
#include <fcntl.h>
#include <io.h>
#endif

namespace probe {
inline void binary_stdout() {
#ifdef _WIN32
    if (_setmode(_fileno(stdout), _O_BINARY) == -1)
        throw std::runtime_error("Cannot switch probe output to binary mode");
#endif
}

inline unsigned level_number(const char* argument) {
    const auto number = std::stoul(argument);
    if (number > std::numeric_limits<unsigned>::max()) throw std::out_of_range("Unknown level number");
    return static_cast<unsigned>(number);
}

template<class Bytes>
void write_bytes(const Bytes& bytes) {
    static_assert(sizeof(typename Bytes::value_type) == 1);
    std::cout.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}
}
