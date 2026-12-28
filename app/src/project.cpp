// project.cpp - See project.h
// Copyleft 2026 The Mojon Twins

#include "project.h"
#include "base64.h"
#include "files.h"
#include "i18n.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <sstream>

static const int ENEMIES = 3;

bool goodRoomW (int w) { return w == 8 || w == 15 || w == 16; }

static std::string trim (const std::string &s) {
	size_t a = s.find_first_not_of (" \t"), b = s.find_last_not_of (" \t");
	return a == std::string::npos ? "" : s.substr (a, b - a + 1);
}

static std::vector<std::string> splitLines (const std::string &t) {
	std::vector<std::string> v;
	std::string l;
	for (char c : t) {
		if (c == '\n') { v.push_back (l); l.clear (); }
		else if (c != '\r') l += c;
	}
	v.push_back (l);						// Empty, if the last line has an end
	return v;
}

// --- Config --------------------------------------------------------------------

bool Config::load (const std::string &f, std::string &err) {
	std::string t;
	if (!readFile (f, t)) { err = tr ("can't open ") + f; return false; }
	file = f;
	crlf = t.find ("\r\n") != std::string::npos;
	lines = splitLines (t);
	parse ();
	saved = text ();
	return true;
}

std::string Config::text () const {
	std::string t;
	for (size_t i = 0; i < lines.size (); i ++) {
		if (i) t += crlf ? "\r\n" : "\n";
		t += lines [i];
	}
	return t;
}

bool Config::save (std::string &err) {
	std::string t = text ();
	if (t == saved) return true;
	if (!writeFile (file, t, err)) return false;
	saved = t;
	return true;
}

bool Config::changedOutside () const {
	std::string t;
	return readFile (file, t) && t != saved;
}

static bool isRule (const std::string &l, char c) {
	return l.size () > 5 && l.compare (0, 3, "// ") == 0 && l.find_first_not_of (c, 3) == std::string::npos;
}

// These are on in the skeleton, but can be turned off
static bool canBeOff (const std::string &n) {
	for (const char *s : {"ROOM_W", "PLAYER_NUM_OBJETOS", "SCR_FIN", "PLAYER_FIN_X", "PLAYER_FIN_Y", "PLAYER_NUM_PICKUPS", "ENABLE_ANIMATED_TILES", "PLAYER_MIN_KILLABLE"}) if (n == s) return true;
	return false;
}

// The numbers of comportamiento_tiles: calls f (line, position, length)
template <class F> static void eachBehaviour (const std::vector<std::string> &lines, F f) {
	size_t i = 0;
	while (i < lines.size () && (lines [i].find ("comportamiento_tiles") == std::string::npos || lines [i].compare (0, 2, "//") == 0)) i ++;
	bool in = false;
	for (; i < lines.size (); i ++) {
		for (size_t p = 0; p < lines [i].size (); p ++) {
			const std::string &l = lines [i];
			if (l.compare (p, 2, "//") == 0) break;
			if (l [p] == '{') in = true;
			else if (l [p] == '}') return;
			else if (in && isdigit ((unsigned char) l [p])) {
				size_t e = p;
				while (e < l.size () && isalnum ((unsigned char) l [e])) e ++;
				p += f (i, p, e - p) - 1;
			}
		}
	}
}

void Config::parse () {
	items.clear ();
	pages.clear ();
	behaviours.clear ();
	std::string hint, section;
	for (size_t i = 0; i < lines.size (); i ++) {
		const std::string &l = lines [i];
		bool under = i + 1 < lines.size () && isRule (lines [i + 1], '-');
		if (under || (i && i + 1 < lines.size () && isRule (lines [i - 1], '=') && isRule (lines [i + 1], '='))) {
			std::string t = l.size () > 3 ? l.substr (3) : "?";
			size_t dot = t.find (". ");
			if (!under && dot != std::string::npos && t.find_first_not_of ("IVX") == dot) t = t.substr (dot + 2);
			dot = t.find (". ");
			std::string rest = dot == std::string::npos ? "" : t.substr (dot + 2);
			if (dot != std::string::npos) t.resize (dot);
			const std::string tail = " configuration";
			if (t.size () > tail.size () && t.compare (t.size () - tail.size (), tail.size (), tail) == 0) t.resize (t.size () - tail.size ());
			if (!under) section = t;
			pages.push_back ({t, {}, under ? section : ""});
			hint = rest;
			i ++;
			continue;
		}
		size_t p = l.compare (0, 2, "//") == 0 ? 2 : 0;
		if (l.compare (p, 8, "#define ") == 0) {
			Item it;
			it.on = p == 0;
			it.line = i;
			size_t a = l.find_first_not_of (' ', p + 8), b = a;
			if (a == std::string::npos) continue;
			while (b < l.size () && l [b] != ' ' && l [b] != '\t') b ++;
			it.name = l.substr (a, b - a);
			size_t c = l.find ("//", b);
			it.commentCol = c == std::string::npos ? 0 : c;
			if (c != std::string::npos) it.comment = trim (l.substr (c + 2));
			it.value = trim (l.substr (b, c == std::string::npos ? c : c - b));
			it.hasValue = !it.value.empty ();
			it.valueCol = it.hasValue ? l.find_first_not_of (" \t", b) : 0;
			it.optional = !it.hasValue || !it.on || canBeOff (it.name);
			it.hint = hint;
			hint.clear ();
			if (pages.empty ()) pages.push_back ({"Configuration", {}, ""});
			pages.back ().items.push_back ((int) items.size ());
			items.push_back (it);
		} else if (l.compare (0, 3, "// ") == 0 && !isRule (l, '=') && !isRule (l, '-')) {
			hint += (hint.empty () ? "" : " ") + l.substr (3);
		} else if (trim (l).empty ()) hint.clear ();
	}
	pages.erase (std::remove_if (pages.begin (), pages.end (), [] (const Page &p) { return p.items.empty (); }), pages.end ());
	eachBehaviour (lines, [&] (size_t l, size_t p, size_t n) {
		behaviours.push_back ((int) strtol (lines [l].c_str () + p, nullptr, 0));
		return n;
	});
}

bool Config::isOn (const std::string &n) const {
	for (auto &i : items) if (i.name == n && i.on) return true;
	return false;
}

int Config::number (const std::string &n, int def) const {
	for (auto &i : items) if (i.name == n && i.on && !i.value.empty ()) return (int) strtol (i.value.c_str (), nullptr, 0);
	return def;
}

void Config::set (int k, bool on, const std::string &value) {
	Item &i = items [k];
	std::string v = trim (value);
	if (!i.hasValue) v.clear ();
	else if (v.empty ()) v = i.value;			// It needs one
	if (i.on == on && i.value == v) return;
	i.on = on;
	i.value = v;
	std::string l = std::string (on ? "" : "//") + "#define " + i.name;
	auto to = [&] (size_t col) { l += ' '; while (l.size () < col) l += ' '; };
	if (i.hasValue) { to (i.valueCol); l += v; }
	if (!i.comment.empty ()) { to (i.commentCol); l += "// " + i.comment; }
	lines [i.line] = l;
}

bool Config::setNumber (const std::string &n, int v) {
	if (number (n, v - 1) == v) return false;
	for (size_t i = 0; i < items.size (); i ++) if (items [i].name == n && items [i].on) { set ((int) i, true, std::to_string (v)); return true; }
	return false;
}

void Config::setRoomW (int v) {
	if (number ("ROOM_W", 8) == v) return;
	for (size_t i = 0; i < items.size (); i ++) if (items [i].name == "ROOM_W") { set ((int) i, v != 8, v == 8 ? items [i].value : std::to_string (v)); return; }
}

void Config::setBehaviour (int tile, int v) {
	if (tile < 0 || tile >= (int) behaviours.size () || behaviours [tile] == v) return;
	int n = 0;
	behaviours [tile] = v;
	eachBehaviour (lines, [&] (size_t l, size_t p, size_t len) {
		if (n ++ == tile) { std::string s = std::to_string (v); lines [l].replace (p, len, s); return s.size (); }
		return len;
	});
}

// --- Map -----------------------------------------------------------------------

static Json list (std::initializer_list<int> v) {
	Json a = Json::array ();
	for (int i : v) a.push (i);
	return a;
}

static Json *member (Json &j, const char *k) { return const_cast<Json *> (j.get (k)); }

static Json emptyRoom () {
	Json r = Json::object ();
	r.set ("hotspot", list ({0, 0, 0}));
	r.set ("enemies", Json::array ());
	return r;
}

static std::string error (const std::string &file, size_t line, const std::string &what) {
	return file + tr (", line ") + std::to_string (line + 1) + ": " + what;
}

// map/mapa.txt and enems/enems.txt, as utils/rooms81.c reads them
bool Map::fromText (const Config &c, std::string &err) {
	std::string mf = folder + "/map/mapa.txt", ef = folder + "/enems/enems.txt", t;
	w = c.number ("MAP_W"); h = c.number ("MAP_H"); roomH = c.number ("ROOM_H"); roomW = c.number ("ROOM_W", 8);
	if (!goodRoomW (roomW)) { err = tr ("ROOM_W has to be 8, 15 or 16"); return false; }
	if (w < 1 || h < 1 || roomH < 1) { err = tr ("MAP_W, MAP_H or ROOM_H are missing in config.h"); return false; }
	if (!readFile (mf, t)) { err = tr ("can't open ") + mf; return false; }

	j = Json::object ();
	Json rows = Json::array (), row = Json::array ();
	auto L = splitLines (t);
	for (size_t l = 0; l < L.size (); l ++) for (char k : L [l]) {
		if (k == ';') break;
		if (k == ' ' || k == '\t' || k == '|' || k == '-') continue;
		k = (char) toupper ((unsigned char) k);
		int v = k >= '0' && k <= '9' ? k - '0' : k >= 'A' && k <= 'V' ? k - 'A' + 10 : -1;
		if (v < 0) { err = error (mf, l, std::string (tr ("what is '")) + k + "'?"); return false; }
		row.push (v);
		if ((int) row.a.size () == w * roomW) { rows.push (row); row.a.clear (); }
	}
	if ((int) rows.a.size () != h * roomH || !row.a.empty ()) { err = mf + tr (" does not have the size in config.h"); return false; }

	Json rooms = Json::array ();
	for (int i = 0; i < w * h; i ++) rooms.push (emptyRoom ());
	if (!readFile (ef, t)) { err = tr ("can't open ") + ef; return false; }
	L = splitLines (t);
	int n = -1;
	for (size_t l = 0; l < L.size (); l ++) {
		std::istringstream s (L [l].substr (0, L [l].find (';')));
		std::string what;
		if (!(s >> what)) continue;
		std::vector<int> v;
		for (int x; s >> x;) v.push_back (x);
		bool ok = s.eof ();
		if (ok && what == "room" && v.size () == 1 && v [0] >= 0 && v [0] < w * h) n = v [0];
		else if (ok && n >= 0 && what == "enemy" && (v.size () == 5 || v.size () == 6)) {
			int steps = v.size () == 6 ? v [5] : 1, speed = steps == 4 ? 1 : steps == 2 ? 2 : 4;
			if (v [1] == v [3] && v [2] == v [4]) speed = 0;
			member (rooms.a [n], "enemies")->push (list ({v [0], v [1], v [2], v [3], v [4], speed, 0, 0}));
		} else if (ok && n >= 0 && v.size () == 2 && (what == "object" || what == "key" || what == "refill"))
			rooms.a [n].set ("hotspot", list ({v [0], v [1], what == "object" ? 1 : what == "key" ? 2 : 3}));
		else { err = error (ef, l, tr ("I don't understand it")); return false; }
	}

	auto size = [] (int a, int b) { Json o = Json::object (); o.set ("w", a); o.set ("h", b); return o; };
	j.set ("aportador", 1);
	j.set ("tile", size (32, 32));
	j.set ("screen", size (roomW, roomH));
	Json m = size (w, h);
	m.set ("rows", rows);
	j.set ("map", m);
	j.set ("enemies_per_screen", ENEMIES);
	j.set ("screens", rooms);
	j.set ("tilesets", Json::array ());
	j.set ("current_tileset", 0);
	Json e = Json::object ();
	e.set ("map", ""); e.set ("ene", ""); e.set ("behs", ""); e.set ("hotspot_bytes", 3);
	j.set ("exports", e);
	return true;
}

bool Map::check (std::string &err) {
	const Json *m = j.get ("map"), *s = j.get ("screen"), *r = j.get ("screens");
	if (!j.getInt ("aportador") || !m || !s || !r || !m->get ("rows")) { err = tr ("it isn't a project of Aportador with its own map"); return false; }
	w = m->getInt ("w"); h = m->getInt ("h"); roomH = s->getInt ("h"); roomW = s->getInt ("w");
	if (!goodRoomW (roomW)) { err = tr ("the rooms have to be 8, 15 or 16 tiles wide, and they are ") + std::to_string (roomW); return false; }
	if (roomH < 6 || roomH > 16) { err = tr ("the rooms have to be 6 to 16 tiles high, and they are ") + std::to_string (roomH); return false; }
	if (w < 1 || h < 1 || w * h > 256) { err = tr ("impossible size"); return false; }
	return true;
}

bool Map::load (const std::string &f, const Config &c, std::string &err) {
	Map n;
	n.folder = f;
	std::string file = f + "/map/mapa.apor";
	n.isApor = readFile (file, n.seen);
	if (!n.isApor) { if (!n.fromText (c, err)) return false; }
	else if (!jsonParse (n.seen, n.j, err) || !n.check (err)) { err = file + ": " + err; return false; }
	*this = n;
	return true;
}

bool Map::changedOutside () const {
	std::string t;
	bool there = readFile (folder + "/map/mapa.apor", t);
	return there ? t != seen : isApor;
}

int Map::tile (int x, int y) const {
	const Json *m = j.get ("map"), *r = m ? m->get ("rows") : nullptr;
	if (!r || y < 0 || y >= (int) r->a.size () || x < 0 || x >= (int) r->a [y].a.size ()) return 0;
	return r->a [y].a [x].asInt ();
}

const Json *Map::room (int n) const {
	const Json *r = j.get ("screens");
	return r && n >= 0 && n < (int) r->a.size () ? &r->a [n] : nullptr;
}

std::vector<Map::Enemy> Map::enemies (int n) const {
	std::vector<Enemy> v;
	const Json *r = room (n), *e = r ? r->get ("enemies") : nullptr;
	if (e) for (auto &x : e->a) if (x.a.size () >= 6 && x.a [0].asInt ()) v.push_back ({x.a [0].asInt (), x.a [1].asInt (), x.a [2].asInt (), x.a [3].asInt (), x.a [4].asInt (), x.a [5].asInt ()});
	return v;
}

Map::Hotspot Map::hotspot (int n) const {
	Hotspot o;
	const Json *r = room (n), *e = r ? r->get ("hotspot") : nullptr;
	if (e && e->a.size () >= 3) { o.x = e->a [0].asInt (); o.y = e->a [1].asInt (); o.type = e->a [2].asInt (); }
	return o;
}

std::vector<int> Map::behaviours () const {
	std::vector<int> v;
	if (const Json *b = j.get ("behaviours")) for (auto &x : b->a) v.push_back (x.asInt ());
	return v;
}

void Map::setTileset (const std::string &png) {
	std::string b = base64Encode (std::vector<uint8_t> (png.begin (), png.end ()));
	Json *t = member (j, "tilesets");
	if (!t || t->type != Json::Array) { j.set ("tilesets", Json::array ()); t = member (j, "tilesets"); }
	// Ours has this name. The others are of whoever put them there
	const char *name = "ZX81";
	Json *mine = nullptr;
	for (auto &o : t->a) if (o.getString ("name") == name) mine = &o;
	if (!mine) {
		Json o = Json::object ();
		o.set ("name", name); o.set ("double_width", false); o.set ("source", "");
		t->a.insert (t->a.begin (), o);
		mine = &t->a [0];
	}
	if (mine->getString ("png") == b) return;
	mine->set ("png", b);
	changed = true;
}

void Map::setBehaviours (const std::vector<int> &b) {
	std::vector<int> now = behaviours ();
	if (now.size () >= b.size () && std::equal (b.begin (), b.end (), now.begin ())) return;
	Json a = Json::array ();
	for (size_t i = 0; i < std::max (b.size (), now.size ()); i ++) a.push (i < b.size () ? b [i] : now [i]);
	j.set ("behaviours", a);
	changed = true;
}

bool Map::wouldLose (int nw, int nh, int nr, int nrw) const {
	for (int y = 0; y < h * roomH; y ++) for (int x = 0; x < w * roomW; x ++)
		if ((x / roomW >= nw || x % roomW >= nrw || y / roomH >= nh || y % roomH >= nr) && tile (x, y)) return true;
	return false;
}

void Map::resize (int nw, int nh, int nr, int nrw) {
	if (!goodRoomW (nrw) || (nw == w && nh == h && nr == roomH && nrw == roomW)) return;
	Json rows = Json::array (), rooms = Json::array ();
	for (int y = 0; y < nh * nr; y ++) {
		Json r = Json::array ();
		for (int x = 0; x < nw * nrw; x ++)
			r.push (x / nrw < w && x % nrw < roomW && y / nr < h && y % nr < roomH ? tile (x / nrw * roomW + x % nrw, y / nr * roomH + y % nr) : 0);
		rows.push (r);
	}
	for (int y = 0; y < nh; y ++) for (int x = 0; x < nw; x ++) {
		const Json *o = x < w && y < h ? room (y * w + x) : nullptr;
		Json r = o ? *o : emptyRoom ();
		// What is now out of the room
		if (hotspot (y * w + x).y >= nr || hotspot (y * w + x).x >= nrw) r.set ("hotspot", list ({0, 0, 0}));
		if (Json *e = member (r, "enemies")) for (auto &k : e->a) if (k.a.size () > 4 && (k.a [2].asInt () >= nr || k.a [4].asInt () >= nr || k.a [1].asInt () >= nrw || k.a [3].asInt () >= nrw)) for (auto &v : k.a) v = Json (0);
		rooms.push (r);
	}
	Json *m = member (j, "map");
	m->set ("w", nw); m->set ("h", nh); m->set ("rows", rows);
	member (j, "screen")->set ("w", nrw);
	member (j, "screen")->set ("h", nr);
	j.set ("screens", rooms);
	w = nw; h = nh; roomH = nr; roomW = nrw;
	changed = true;
}

bool Map::save (std::string &err) {
	if (isApor && !changed) return true;
	std::string t = jsonWrite (j), f = folder + "/map/mapa.apor";
	if (!writeFile (f, t, err)) { err = f + ": " + err; return false; }
	seen = t;
	isApor = true;
	changed = false;
	return true;
}

// --- Memory --------------------------------------------------------------------

Memory memory (const std::string &folder, const Config &c) {
	Memory m;
	std::string dev = folder + "/dev/", t;
	auto size = [&] (const std::string &f) { return readFile (f, t) ? (int) t.size () : 0; };
	int all = size (dev + "game.bin");
	if (!all) return m;
	int tiles = size (dev + "tileset.bin"), sprites = size (dev + "spriteset.bin"), rooms = size (dev + "rooms.bin"),
		screens = size (dev + "title.bin") + size (dev + "ending.bin"), script = 0;
	if (c.isOn ("ACTIVATE_SCRIPTING")) script = size (folder + "/script/script.spt.bin") + size (dev + "text.bin");
	int buffer = c.number ("ROOM_W", 8) == 8 ? 33 * c.number ("ROOM_H") * 4 + 1 : 2 * 796, system = 130 + 192;
	m.parts = {
		{tr ("Engine and variables"), all - tiles - sprites - rooms - screens - script, 0x4a6fa500}, {tr ("Tiles"), tiles, 0x8a5fb000}, {tr ("Sprites"), sprites, 0xb0598f00},
		{tr ("Rooms, enemies"), rooms, 0xc9713c00}, {tr ("Title and ending"), screens, 0xc9a13c00}, {tr ("Script"), script, 0x5f9e6b00},
		{tr ("Room on screen"), buffer, 0x77777700}, {tr ("System and stack"), system, 0xa0a0a000}};
	m.free = 16384 - system - buffer - all;
	m.known = true;
	return m;
}
