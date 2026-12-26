// files.cpp - See files.h
// Copyleft 2026 The Mojon Twins

#include "files.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>

#ifdef _WIN32
	#include <windows.h>
#endif

namespace fs = std::filesystem;

static fs::path path (const std::string &s) {
	// If it isn't UTF-8 it throws. Then, a name which won't be found
	try { return fs::u8path (s); } catch (const std::exception &) { return fs::path (); }
}

bool readFile (const std::string &file, std::string &text) {
	std::ifstream f (path (file), std::ios::binary);
	if (!f) return false;
	text.assign ((std::istreambuf_iterator<char> (f)), std::istreambuf_iterator<char> ());
	return true;
}

bool writeFile (const std::string &file, const std::string &text, std::string &err) {
	std::error_code e;
	fs::path to = path (file), tmp = path (file + ".new");
	{
		std::ofstream f (tmp, std::ios::binary);
		f << text;
		f.close ();
		if (!f) { fs::remove (tmp, e); err = "can't write it"; return false; }
	}
	fs::rename (tmp, to, e);
	if (e) { err = "can't replace it. What you have is in " + file + ".new"; return false; }
	return true;
}

bool fileExists (const std::string &file) {
	std::error_code e;
	return fs::exists (path (file), e);
}

std::vector<std::string> subfolders (const std::string &folder) {
	std::vector<std::string> v;
	std::error_code e;
	for (fs::directory_iterator i (path (folder), e), end; !e && i != end; i.increment (e))
		if (i->is_directory (e)) v.push_back (i->path ().filename ().u8string ());
	std::sort (v.begin (), v.end ());
	return v;
}

std::string programFolder () {
	std::error_code e;
	#ifdef _WIN32
		wchar_t b [4096];
		DWORD n = GetModuleFileNameW (nullptr, b, 4096);
		return fs::path (std::wstring (b, n)).parent_path ().generic_u8string ();
	#else
		return fs::read_symlink ("/proc/self/exe", e).parent_path ().u8string ();
	#endif
}

// What a build makes again
static bool made (const std::string &r) {
	auto ends = [&] (const char *x) { std::string s = x; return r.size () >= s.size () && r.compare (r.size () - s.size (), s.size (), s) == 0; };
	if (r == "utils/linux" || r == "dev/system/linux" || r == "dev/game.map" || r == "dev/rooms.h" || r == "dev/msc.h" || r == "dev/msc4.txt") return true;
	return ends (".bin") || r == "game.p";
}

bool newGame (const std::string &skeleton, const std::string &folder, std::string &err) {
	std::error_code e;
	fs::path from = path (skeleton), to = path (folder);
	if (fs::exists (to, e)) { err = "There is already something called\n" + folder; return false; }
	fs::create_directories (to, e);
	if (e) { err = "This folder can't be made:\n" + folder; return false; }

	for (fs::recursive_directory_iterator i (from, e), end; !e && i != end; i.increment (e)) {
		fs::path rel = i->path ().lexically_relative (from);
		bool dir = i->is_directory (e);
		if (made (rel.generic_u8string ())) { if (dir) i.disable_recursion_pending (); continue; }
		if (dir) fs::create_directories (to / rel, e);
		else fs::copy_file (i->path (), to / rel, e);
		if (e) break;
	}
	if (e) { err = "Not everything could be copied to\n" + folder; return false; }
	return true;
}
