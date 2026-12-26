// unzip.h - Taking all the files out of a .zip
// Copyleft 2026 The Mojon Twins

#pragma once

#include <string>

// To folder, without the first folder of the names (z88dk10-orig/)
bool unzip (const std::string &zip, const std::string &folder, std::string &err);
