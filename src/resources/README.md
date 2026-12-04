Link the C++17 target woe_resources and include resources/rsc_archive.h.
Construct woe::RscArchive with the path to the original archive. entries()
returns the directory in on-disk order. find(name) returns a pointer to an
entry, or nullptr for a missing case-sensitive name.

read(name) returns the whole payload. read(name, position, limit) returns up
to limit bytes, stopping at the resource end. A position exactly at the end
returns an empty vector. Missing names and positions past the end throw
std::out_of_range. Invalid directories, failed seeks and incomplete reads
throw std::runtime_error.
