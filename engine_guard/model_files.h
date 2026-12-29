// A model file that is nothing but its header can lie right before memory that cannot be read.
#pragma once

#include <windows.h>

namespace nl::engine_guard::model_files {

// The model cache looks behind a file's header for the mark of compressed data, also when nothing follows. The vertex file
// of the game's own hands (models/weapons/c_arms) is 64 bytes, all of them header, so each time it is loaded the game reads
// the four bytes after it. Where these begin a page without memory, the game ends. A renderer switch loads the files of all
// models again and met it once in some hundred switches (28 December 2026). The x86-64 branch compares sizes first.
//
// Has that look answer "not compressed" at the start of a page without reading there. Says what came of it.
const char* install(HMODULE datacache) noexcept;

}  // namespace nl::engine_guard::model_files
