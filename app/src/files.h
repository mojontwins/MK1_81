// files.h - Folders and files. All the names are UTF-8, as in FLTK, so that
// accents work on Windows too
// Copyleft 2026 The Mojon Twins

#pragma once

#include <string>
#include <vector>

bool readFile (const std::string &file, std::string &text);
// To another file first: if something fails, the old one is still there
bool writeFile (const std::string &file, const std::string &text, std::string &err);
bool fileExists (const std::string &file);
std::vector<std::string> subfolders (const std::string &folder);	// Names, sorted

std::string programFolder ();			// Where churrera81 is

// Copies the skeleton (src) to a new folder, without what a build leaves there
bool newGame (const std::string &skeleton, const std::string &folder, std::string &err);
