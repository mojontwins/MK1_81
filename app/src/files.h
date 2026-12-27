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

std::vector<std::string> files (const std::string &folder);		// The same
bool newer (const std::string &a, const std::string &b);			// Was a written after b?

std::string programFolder ();			// Where churrera81 is

// Copies the skeleton (src) to a new folder, without what a build leaves there
bool newGame (const std::string &skeleton, const std::string &folder, std::string &err);

bool makeFolders (const std::string &file);	// The ones where the file goes
// To name.old. If there is one already, it is lost
bool toOld (const std::string &file, std::string &err);
void removeFile (const std::string &file);

// Games made before the build could read the project of Aportador
bool oldBuild (const std::string &folder);
// Brings comp.bat, comp.sh and utils from the skeleton. The old comp.* stay as .old
bool updateBuild (const std::string &skeleton, const std::string &folder, std::string &err);
// That, and the engine. Like tools/update_games.sh. The files which were different stay
// as .old, and changed is how many
bool updateEngine (const std::string &skeleton, const std::string &folder, int &changed, std::string &err);
