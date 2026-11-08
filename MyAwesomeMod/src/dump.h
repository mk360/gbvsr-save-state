#pragma once

#include <string>

// Writes up to `size` bytes starting at `address` to a binary file at `path`.
// Stops early at the first page that isn't committed and readable, so a size
// that overshoots the object only shortens the file instead of crashing.
// Call from the game thread so the memory isn't changing or freed mid-copy.
// Returns the number of bytes written (0 if nothing was readable or the file couldn't be opened).
std::size_t dump_memory(const void* address, std::size_t size, const std::string& path);