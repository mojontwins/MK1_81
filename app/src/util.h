// util.h - What the editors of Churrera (codeeditor, scripteditor) need, made
// with files.h and process.h
// Copyleft 2026 The Mojon Twins

#pragma once

#include "files.h"
#include "i18n.h"
#include "process.h"

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace fs = std::filesystem;

// UTF-8 string <-> path
fs::path P (const std::string &s);
std::string S (const fs::path &p);

inline bool readText (const std::string &file, std::string &out) { return readFile (file, out); }
inline bool writeText (const std::string &file, const std::string &text) { std::string e; return writeFile (file, text, e); }
