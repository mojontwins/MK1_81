// files.cpp - See files.h
// Copyleft 2026 The Mojon Twins

#include "files.h"
#include "util.h"
#include "i18n.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>

#ifdef _WIN32
	#include <windows.h>
#endif

static fs::path path (const std::string &s) {
	// If it isn't UTF-8 it throws. Then, a name which won't be found
	try { return fs::u8path (s); } catch (const std::exception &) { return fs::path (); }
}

fs::path P (const std::string &s) { return path (s); }
std::string S (const fs::path &p) { return p.u8string (); }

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
		if (!f) { fs::remove (tmp, e); err = tr ("can't write it"); return false; }
	}
	fs::rename (tmp, to, e);
	if (e) { err = tr ("can't replace it. What you have is in ") + file + ".new"; return false; }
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

std::vector<std::string> files (const std::string &folder) {
	std::vector<std::string> v;
	std::error_code e;
	for (fs::directory_iterator i (path (folder), e), end; !e && i != end; i.increment (e))
		if (i->is_regular_file (e)) v.push_back (i->path ().filename ().u8string ());
	std::sort (v.begin (), v.end ());
	return v;
}

bool newer (const std::string &a, const std::string &b) {
	std::error_code e, f;
	auto x = fs::last_write_time (path (a), e), y = fs::last_write_time (path (b), f);
	return !e && !f && x > y;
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
	if (fs::exists (to, e)) { err = tr ("There is already something called\n") + folder; return false; }
	fs::create_directories (to, e);
	if (e) { err = tr ("This folder can't be made:\n") + folder; return false; }

	for (fs::recursive_directory_iterator i (from, e), end; !e && i != end; i.increment (e)) {
		fs::path rel = i->path ().lexically_relative (from);
		bool dir = i->is_directory (e);
		if (made (rel.generic_u8string ())) { if (dir) i.disable_recursion_pending (); continue; }
		if (dir) fs::create_directories (to / rel, e);
		else fs::copy_file (i->path (), to / rel, e);
		if (e) break;
	}
	if (e) { err = tr ("Not everything could be copied to\n") + folder; return false; }
	return true;
}

bool makeFolders (const std::string &file) {
	std::error_code e;
	fs::create_directories (path (file).parent_path (), e);
	return !e;
}

bool toOld (const std::string &file, std::string &err) {
	std::error_code e;
	if (!fs::exists (path (file), e)) return true;
	fs::rename (path (file), path (file + ".old"), e);
	if (e) err = tr ("can't rename ") + file;
	return !e;
}

void removeFile (const std::string &file) {
	std::error_code e;
	fs::remove (path (file), e);
}

bool oldBuild (const std::string &folder) {
	for (const char *n : {"/comp.bat", "/comp.sh"}) {
		std::string t;
		if (readFile (folder + n, t) && t.find ("mapa.apor") == std::string::npos) return true;
	}
	return false;
}

bool updateBuild (const std::string &skeleton, const std::string &folder, std::string &err) {
	std::error_code e;
	for (const char *n : {"/comp.bat", "/comp.sh"}) {
		std::string a, b;
		if (readFile (skeleton + n, a) && readFile (folder + n, b) && a == b) continue;
		if (!toOld (folder + n, err)) return false;
		fs::copy_file (path (skeleton + n), path (folder + n), e);
		if (e) { err = tr ("can't copy ") + skeleton + n; return false; }
	}
	// The games of the repository use the ones in src
	if (!fs::exists (path (folder + "/utils"), e)) return true;
	for (fs::directory_iterator i (path (skeleton + "/utils"), e), end; !e && i != end; i.increment (e))
		if (i->is_regular_file (e)) fs::copy_file (i->path (), path (folder + "/utils") / i->path ().filename (), fs::copy_options::overwrite_existing, e);
	if (e) err = tr ("can't copy ") + skeleton + "/utils";
	return !e;
}

bool updateEngine (const std::string &skeleton, const std::string &folder, int &changed, std::string &err) {
	std::error_code e;
	std::vector<std::string> v;
	changed = 0;
	for (const char *n : {"assets.h", "churromain.c", "definitions.h", "engine.h", "mainloop.h", "scripting.h", "ult81.h", "zx81.h", "zx81_wide.h"}) v.push_back (std::string ("/dev/") + n);
	for (auto &n : files (skeleton + "/dev/system")) if (n.compare (0, 4, "mk81") == 0) v.push_back ("/dev/system/" + n);
	for (auto &n : v) {
		std::string a, b;
		if (!readFile (skeleton + n, a)) { err = tr ("can't open ") + skeleton + n; return false; }
		bool there = readFile (folder + n, b);
		if (there && a == b) continue;
		if (there && !toOld (folder + n, err)) return false;
		if (!makeFolders (folder + n) || !writeFile (folder + n, a, err)) { err = tr ("can't write ") + folder + n; return false; }
		changed ++;
	}
	return updateBuild (skeleton, folder, err);
}
