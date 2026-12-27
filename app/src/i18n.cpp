// i18n.cpp - See i18n.h
// Copyleft 2026 The Mojon Twins

#include "i18n.h"

#include <unordered_map>

extern const char *const I18N_ES [][2];		// English, Spanish. It ends with a nullptr

static bool spanish = false;

static const std::unordered_map<std::string, std::string> &table () {
	static const std::unordered_map<std::string, std::string> t = [] {
		std::unordered_map<std::string, std::string> t;
		for (int i = 0; I18N_ES [i][0]; i ++) t.emplace (I18N_ES [i][0], I18N_ES [i][1]);
		return t;
	} ();
	return t;
}

void setLanguage (bool s) { spanish = s; }
bool inSpanish () { return spanish; }

// What it returns lasts as long as the program: labels keep it
const char *tr (const char *en) {
	if (!spanish || !en) return en;
	auto i = table ().find (en);
	return i == table ().end () ? en : i->second.c_str ();
}

std::string tr (const std::string &en) {
	if (!spanish) return en;
	auto i = table ().find (en);
	return i == table ().end () ? en : i->second;
}

std::string trPath (const std::string &en) {
	std::string o, part;
	for (size_t i = 0; i <= en.size (); i ++) {
		if (i < en.size () && en [i] != '/') { part += en [i]; continue; }
		o += tr (part);
		part.clear ();
		if (i < en.size ()) o += '/';
	}
	return o;
}
