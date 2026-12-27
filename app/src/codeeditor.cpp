// codeeditor.cpp - See codeeditor.h
// Copyleft 2026 The Mojon Twins
//
// From Churrera. What changes here: generatedPatterns, codetext.h, and some texts

#include "codeeditor.h"
#include "codetext.h"
#include "pane.h"
#include "util.h"

#include <FL/Fl.H>
#include <FL/Fl_Box.H>
#include <FL/Fl_Browser.H>
#include <FL/Fl_Button.H>
#include <FL/Fl_Check_Button.H>
#include <FL/Fl_Choice.H>
#include <FL/Fl_Double_Window.H>
#include <FL/Fl_Group.H>
#include <FL/Fl_Hold_Browser.H>
#include <FL/Fl_Native_File_Chooser.H>
#include <FL/Fl_Input.H>
#include <FL/Fl_Menu_Item.H>
#include <FL/Fl_Select_Browser.H>
#include <FL/Fl_Text_Buffer.H>
#include <FL/Fl_Text_Editor.H>
#include <FL/Fl_Tile.H>
#include <FL/Fl_Window.H>
#include <FL/fl_ask.H>
#include <FL/fl_draw.H>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <regex>
#include <set>

// --- Bits -------------------------------------------------------------------------------

static bool isWordChar (char c) { return isalnum ((unsigned char) c) || c == '_'; }

static std::vector<std::string> splitLines (const std::string &t) {
	std::vector<std::string> v;
	size_t p = 0;
	while (true) {
		size_t e = t.find ('\n', p);
		if (e == std::string::npos) { v.push_back (t.substr (p)); break; }
		v.push_back (t.substr (p, e - p));
		p = e + 1;
	}
	return v;
}

static std::string trim (const std::string &s) {
	size_t a = s.find_first_not_of (" \t\r");
	if (a == std::string::npos) return "";
	size_t b = s.find_last_not_of (" \t\r");
	return s.substr (a, b - a + 1);
}

static std::string leadingWs (const std::string &s) {
	return s.substr (0, s.find_first_not_of (" \t") == std::string::npos ? s.size () : s.find_first_not_of (" \t"));
}

// Text files: UTF-8 in the editor; files that aren't UTF-8 are Latin-1
static bool validUtf8 (const std::string &s) {
	size_t i = 0;
	while (i < s.size ()) {
		unsigned char c = s [i];
		int n = c < 0x80 ? 0 : (c >> 5) == 6 ? 1 : (c >> 4) == 14 ? 2 : (c >> 3) == 30 ? 3 : -1;
		if (n < 0 || i + n >= s.size () + (n ? 0 : 1)) return false;
		for (int k = 1; k <= n; k ++) if ((s [i + k] & 0xC0) != 0x80) return false;
		i += n + 1;
	}
	return true;
}

static std::string latin1ToUtf8 (const std::string &s) {
	std::string o;
	for (unsigned char c : s) {
		if (c < 0x80) o += (char) c;
		else { o += (char) (0xC0 | (c >> 6)); o += (char) (0x80 | (c & 0x3F)); }
	}
	return o;
}

static std::string utf8ToLatin1 (const std::string &s) {
	std::string o;
	for (size_t i = 0; i < s.size (); i ++) {
		unsigned char c = s [i];
		if (c < 0x80) o += (char) c;
		else if ((c >> 5) == 6 && i + 1 < s.size ()) { o += (char) (((c & 0x1F) << 6) | (s [i + 1] & 0x3F)); i ++; }
		else o += '?';
	}
	return o;
}

static fs::file_time_type mtimeOf (const std::string &f) {
	std::error_code ec;
	auto t = fs::last_write_time (P (f), ec);
	return ec ? fs::file_time_type {} : t;
}

static bool isAsmFile (const std::string &rel) {
	std::string e = S (P (rel).extension ());
	for (auto &c : e) c = (char) tolower ((unsigned char) c);
	return e == ".asm" || e == ".inc" || e == ".s" || e == ".z80";
}

static bool isCFile (const std::string &rel) {
	std::string e = S (P (rel).extension ());
	for (auto &c : e) c = (char) tolower ((unsigned char) c);
	return e == ".c" || e == ".h" || e == ".asm" || e == ".inc" || e == ".s" || e == ".z80";
}

static std::vector<std::string> generatedPatterns = {"config.h", "rooms.h", "msc.h"};
static std::string configRel = "config.h";

void codeSetConfig (const std::string &rel) { configRel = rel; }

void codeSetGenerated (const std::vector<std::string> &patterns) { generatedPatterns = patterns; }

static bool globMatch (const char *p, const char *s) {
	if (!*p) return !*s;
	if (*p == '*') return globMatch (p + 1, s) || (*s && globMatch (p, s + 1));
	if (!*s) return false;
	if (*p == '?' || tolower ((unsigned char) *p) == tolower ((unsigned char) *s)) return globMatch (p + 1, s + 1);
	return false;
}

bool codeReadOnly (const std::string &rel) {
	for (auto &p : generatedPatterns) {
		std::string q = p;
		while (!q.empty () && q.back () == '/') q.pop_back ();
		if (globMatch (q.c_str (), rel.c_str ())) return true;
		if (rel.size () > q.size () && rel [q.size ()] == '/' && globMatch (q.c_str (), rel.substr (0, q.size ()).c_str ())) return true;
	}
	return false;
}

std::vector<std::string> codeFiles (const std::string &devDir) {
	std::vector<std::string> v;
	std::error_code ec;
	static const std::set<std::string> exts = {".c", ".h", ".asm", ".inc", ".s", ".z80", ".sh", ".bat"};
	for (auto it = fs::recursive_directory_iterator (P (devDir), ec); !ec && it != fs::recursive_directory_iterator (); it.increment (ec)) {
		if (!it->is_regular_file (ec)) continue;
		std::string e = S (it->path ().extension ());
		for (auto &c : e) c = (char) tolower ((unsigned char) c);
		if (!exts.count (e)) continue;
		std::string rel = S (fs::relative (it->path (), P (devDir), ec));
		std::replace (rel.begin (), rel.end (), '\\', '/');
		v.push_back (rel);
	}
	// Folders first, then by name
	std::sort (v.begin (), v.end (), [] (const std::string &a, const std::string &b) {
		size_t i = 0;
		while (true) {
			size_t ea = a.find ('/', i), eb = b.find ('/', i);
			std::string ca = a.substr (i, ea == std::string::npos ? std::string::npos : ea - i);
			std::string cb = b.substr (i, eb == std::string::npos ? std::string::npos : eb - i);
			bool da = ea != std::string::npos, db = eb != std::string::npos;
			if (ca != cb || da != db) {
				if (da != db) return da;
				return ca < cb;
			}
			if (!da) return false;
			i = ea + 1;
		}
	});
	return v;
}

// --- The files open --------------------------------------------------------------------

struct Doc {
	std::string rel;
	Fl_Text_Buffer *buf = nullptr;
	Fl_Text_Buffer *style = nullptr;
	std::string styles;					// what style has
	bool dirty = false, loading = false, readOnly = false, c = true;
	bool asmFile = false;				// assembly only (.asm...): no C
	bool crlf = false, latin1 = false;
	fs::file_time_type mtime {};
};

static std::map<std::string, std::unique_ptr<Doc>> docs;
static std::string devDir;
static std::function<void ()> onDirty;
static std::function<std::string ()> configTextFn;
static std::function<std::vector<std::string> ()> machineDefinesFn;
static std::vector<std::string> lastMachineDefines;
static std::vector<CodeError> buildErrors;
static std::function<void ()> onSavedFn;

static std::string docText (Doc *d) {
	char *t = d->buf->text ();
	std::string s = t;
	free (t);
	return s;
}

static std::string fullPath (const std::string &rel) { return S (P (devDir) / P (rel)); }

static void docModified (int pos, int nIns, int nDel, int, const char *, void *arg);

static void redrawBars ();

static void docSetDirty (Doc *d, bool v) {
	if (d->dirty == v) return;
	d->dirty = v;
	if (onDirty) onDirty ();
	redrawBars ();				// (the tabs' *)
}

static void restyle (Doc *d);

// Reads the file (config.h: the app's)
static void docLoad (Doc *d) {
	std::string t;
	if (d->rel == configRel && configTextFn) t = configTextFn ();
	else readText (fullPath (d->rel), t);
	d->crlf = t.find ("\r\n") != std::string::npos;
	t.erase (std::remove (t.begin (), t.end (), '\r'), t.end ());
	d->latin1 = !validUtf8 (t);
	if (d->latin1) t = latin1ToUtf8 (t);
	d->loading = true;
	d->buf->text (t.c_str ());
	d->loading = false;
	d->mtime = mtimeOf (fullPath (d->rel));
	docSetDirty (d, false);
	restyle (d);
}

static Doc *docGet (const std::string &rel) {
	auto it = docs.find (rel);
	if (it != docs.end ()) return it->second.get ();
	Doc *d = new Doc ();
	d->rel = rel;
	d->readOnly = codeReadOnly (rel);
	d->c = isCFile (rel);
	d->asmFile = isAsmFile (rel);
	d->buf = new Fl_Text_Buffer ();
	d->buf->tab_distance (4);
	d->style = new Fl_Text_Buffer ();
	d->buf->add_modify_callback (docModified, d);
	docs [rel].reset (d);
	docLoad (d);
	return d;
}

static bool docSave (Doc *d, std::string &err) {
	if (!d->dirty || d->readOnly) return true;
	std::string s = docText (d);
	if (d->latin1) s = utf8ToLatin1 (s);
	if (d->crlf) {
		std::string w;
		for (char c : s) { if (c == '\n') w += '\r'; w += c; }
		s = w;
	}
	if (!writeText (fullPath (d->rel), s)) { err = tr ("Can't write ") + fullPath (d->rel); return false; }
	d->mtime = mtimeOf (fullPath (d->rel));
	docSetDirty (d, false);
	if (onSavedFn) onSavedFn ();
	return true;
}

bool codeDirty () {
	for (auto &d : docs) if (d.second->dirty) return true;
	return false;
}

std::vector<std::string> codeDirtyFiles () {
	std::vector<std::string> v;
	for (auto &d : docs) if (d.second->dirty) v.push_back (d.first);
	return v;
}

bool codeSave (std::string &err) {
	for (auto &d : docs) if (!docSave (d.second.get (), err)) return false;
	return true;
}

// --- What the configuration leaves out: the preprocessor, from churromain.c ----------

// For each file: its lines, 1 if the compiler sees them (0: an #if leaves
// them out). Files that churromain.c doesn't include aren't here.
static std::map<std::string, std::vector<char>> actives;

static std::string fileText (const std::string &rel) {
	auto it = docs.find (rel);
	if (it != docs.end ()) return docText (it->second.get ());
	std::string t;
	if (rel == configRel && configTextFn) return configTextFn ();
	if (!readText (fullPath (rel), t)) return "";
	t.erase (std::remove (t.begin (), t.end (), '\r'), t.end ());
	return t;
}

// The code of a line, without its comments (// and /* */ that start and
// end in it)
static std::string stripComments (const std::string &s) {
	std::string o;
	for (size_t i = 0; i < s.size (); i ++) {
		if (s.compare (i, 2, "//") == 0) break;
		if (s.compare (i, 2, "/*") == 0) {
			size_t e = s.find ("*/", i + 2);
			if (e == std::string::npos) break;
			i = e + 1;
			o += ' ';
			continue;
		}
		o += s [i];
	}
	return o;
}

// #if expressions
class PPExpr {
public:
	PPExpr (const std::string &s, const std::map<std::string, std::string> &d, int depth = 0) : defs (d), depth (depth) { lex (s); }
	long eval () { long v = ternary (); return v; }

private:
	const std::map<std::string, std::string> &defs;
	int depth;
	std::vector<std::string> toks;
	size_t p = 0;

	void lex (const std::string &s) {
		size_t i = 0;
		while (i < s.size ()) {
			char c = s [i];
			if (isspace ((unsigned char) c)) { i ++; continue; }
			if (isWordChar (c)) {
				size_t j = i;
				while (j < s.size () && isWordChar (s [j])) j ++;
				toks.push_back (s.substr (i, j - i));
				i = j;
				continue;
			}
			static const char *two [] = {"&&", "||", "==", "!=", "<=", ">=", "<<", ">>"};
			bool done = false;
			for (auto t : two) if (s.compare (i, 2, t) == 0) { toks.push_back (t); i += 2; done = true; break; }
			if (done) continue;
			toks.push_back (std::string (1, c));
			i ++;
		}
	}
	const std::string &peek () { static const std::string none; return p < toks.size () ? toks [p] : none; }
	bool take (const char *t) { if (peek () == t) { p ++; return true; } return false; }

	long ternary () {
		long c = lor ();
		if (take ("?")) { long a = ternary (); take (":"); long b = ternary (); return c ? a : b; }
		return c;
	}
	long lor () { long v = land (); while (take ("||")) { long r = land (); v = v || r; } return v; }
	long land () { long v = bor (); while (take ("&&")) { long r = bor (); v = v && r; } return v; }
	long bor () { long v = bxor (); while (take ("|")) v |= bxor (); return v; }
	long bxor () { long v = band (); while (take ("^")) v ^= band (); return v; }
	long band () { long v = eq (); while (take ("&")) v &= eq (); return v; }
	long eq () {
		long v = rel ();
		while (true) {
			if (take ("==")) v = v == rel ();
			else if (take ("!=")) v = v != rel ();
			else return v;
		}
	}
	long rel () {
		long v = shift ();
		while (true) {
			if (take ("<=")) v = v <= shift ();
			else if (take (">=")) v = v >= shift ();
			else if (take ("<")) v = v < shift ();
			else if (take (">")) v = v > shift ();
			else return v;
		}
	}
	long shift () {
		long v = add ();
		while (true) {
			if (take ("<<")) v <<= add () & 31;
			else if (take (">>")) v >>= add () & 31;
			else return v;
		}
	}
	long add () {
		long v = mul ();
		while (true) {
			if (take ("+")) v += mul ();
			else if (take ("-")) v -= mul ();
			else return v;
		}
	}
	long mul () {
		long v = unary ();
		while (true) {
			if (take ("*")) v *= unary ();
			else if (take ("/")) { long r = unary (); v = r ? v / r : 0; }
			else if (take ("%")) { long r = unary (); v = r ? v % r : 0; }
			else return v;
		}
	}
	long unary () {
		if (take ("!")) return !unary ();
		if (take ("-")) return -unary ();
		if (take ("~")) return ~unary ();
		if (take ("+")) return unary ();
		return primary ();
	}
	long primary () {
		if (take ("(")) { long v = ternary (); take (")"); return v; }
		std::string t = peek ();
		if (t.empty ()) return 0;
		p ++;
		if (t == "defined") {
			bool par = take ("(");
			std::string n = peek ();
			p ++;
			if (par) take (")");
			return defs.count (n) ? 1 : 0;
		}
		if (isdigit ((unsigned char) t [0])) {
			std::string n = t;
			while (!n.empty () && strchr ("uUlL", n.back ())) n.pop_back ();
			return strtol (n.c_str (), nullptr, 0);
		}
		auto it = defs.find (t);
		if (it == defs.end () || depth > 8) return 0;
		return PPExpr (it->second, defs, depth + 1).eval ();
	}
};

struct PPRun {
	std::map<std::string, std::string> defs;
	std::set<std::string> inside;		// the files being read (no loops)

	void file (const std::string &rel) {
		if (inside.count (rel)) return;
		std::string t = fileText (rel);
		if (t.empty () && !fs::exists (P (fullPath (rel)))) return;
		inside.insert (rel);
		auto lines = splitLines (t);
		std::vector<char> &act = actives [rel];
		if (act.size () != lines.size ()) act.assign (lines.size (), 0);
		struct Cond { bool parent, taken; };
		std::vector<Cond> st;
		bool on = true, comment = false;
		for (size_t i = 0; i < lines.size (); i ++) {
			const std::string &L = lines [i];
			// (a /* comment that goes on: its lines are not directives)
			std::string s = trim (L);
			bool wasComment = comment;
			for (size_t k = 0; k < L.size (); k ++) {
				if (!comment && L.compare (k, 2, "//") == 0) break;
				if (!comment && L.compare (k, 2, "/*") == 0) { comment = true; k ++; }
				else if (comment && L.compare (k, 2, "*/") == 0) { comment = false; k ++; }
			}
			if (wasComment || s.empty () || s [0] != '#') { if (on) act [i] = 1; continue; }
			std::string d = stripComments (s.substr (1));
			size_t a = d.find_first_not_of (" \t");
			if (a == std::string::npos) { if (on) act [i] = 1; continue; }
			size_t b = a;
			while (b < d.size () && isalpha ((unsigned char) d [b])) b ++;
			std::string kw = d.substr (a, b - a), rest = trim (d.substr (b));
			if (kw == "if" || kw == "ifdef" || kw == "ifndef") {
				if (on) act [i] = 1;
				bool c = false;
				if (on) {
					if (kw == "if") c = PPExpr (rest, defs).eval () != 0;
					else {
						std::string n = rest.substr (0, rest.find_first_of (" \t("));
						c = defs.count (n) ? kw == "ifdef" : kw == "ifndef";
					}
				}
				st.push_back ({on, c});
				on = on && c;
			} else if (kw == "elif" || kw == "else") {
				if (st.empty ()) continue;
				Cond &c = st.back ();
				if (c.parent) act [i] = 1;
				if (c.taken || !c.parent) on = false;
				else {
					on = kw == "else" || PPExpr (rest, defs).eval () != 0;
					c.taken = on;
				}
			} else if (kw == "endif") {
				if (st.empty ()) continue;
				on = st.back ().parent;
				st.pop_back ();
				if (on) act [i] = 1;
			} else {
				if (!on) continue;
				act [i] = 1;
				if (kw == "define") {
					size_t e = 0;
					while (e < rest.size () && isWordChar (rest [e])) e ++;
					std::string n = rest.substr (0, e);
					if (e < rest.size () && rest [e] == '(') defs [n] = "";		// (a macro with parameters)
					else defs [n] = trim (rest.substr (e));
				} else if (kw == "undef") {
					defs.erase (trim (rest));
				} else if (kw == "include") {
					size_t q = rest.find ('"');
					if (q != std::string::npos) {
						size_t q2 = rest.find ('"', q + 1);
						if (q2 != std::string::npos) file (rest.substr (q + 1, q2 - q - 1));
					}
				}
			}
		}
		inside.erase (rel);
	}
};

// Every .c file in dev/ is compiled on its own (MK1: churromain.c, which
// includes the rest)
static void computeActives () {
	actives.clear ();
	lastMachineDefines.clear ();
	if (machineDefinesFn) lastMachineDefines = machineDefinesFn ();
	for (auto &f : codeFiles (devDir)) {
		std::string e = S (P (f).extension ());
		if ((e != ".c" && e != ".C") || codeReadOnly (f)) continue;
		PPRun r;
		for (auto &m : lastMachineDefines) r.defs [m] = "1";
		r.file (f);
	}
}

// --- Highlighting -------------------------------------------------------------------------

// A plain, B comment, C preprocessor, D keyword, E type, F number, G string,
// H asm instruction, I asm label, J asm register, K left out by the
// configuration
static const int NSTYLES = 11;
static Fl_Text_Display::Style_Table_Entry styleTable [NSTYLES];

struct StyleDef { unsigned char l [3], d [3]; int face; };
static const StyleDef styleDefs [NSTYLES] = {
	{ {0, 0, 0},       {220, 220, 220}, 0 },	// A plain
	{ {120, 120, 120}, {130, 145, 130}, 2 },	// B comment
	{ {150, 0, 150},   {225, 130, 225}, 0 },	// C preprocessor
	{ {0, 90, 170},    {100, 175, 255}, 1 },	// D keyword
	{ {0, 120, 140},   {95, 215, 215},  0 },	// E type
	{ {0, 0, 200},     {150, 175, 255}, 0 },	// F number
	{ {130, 90, 0},    {225, 205, 125}, 0 },	// G string
	{ {170, 80, 0},    {240, 170, 80},  0 },	// H asm instruction
	{ {200, 0, 120},   {255, 125, 200}, 1 },	// I asm label
	{ {0, 120, 60},    {120, 205, 130}, 0 },	// J asm register
	{ {175, 175, 175}, {95, 95, 102},   0 },	// K left out
};

static const std::set<std::string> cKeywords = {
	"if", "else", "while", "for", "do", "switch", "case", "default", "break", "continue", "return", "goto",
	"sizeof", "typedef", "struct", "union", "enum", "static", "extern", "const", "volatile", "register", "auto", "inline"
};
static const std::set<std::string> cTypes = {
	"void", "char", "int", "short", "long", "unsigned", "signed", "float", "double"
};
static const std::set<std::string> asmRegs = {
	"a", "b", "c", "d", "e", "h", "l", "af", "bc", "de", "hl", "ix", "iy", "sp", "ixh", "ixl", "iyh", "iyl",
	"i", "r", "nz", "z", "nc", "po", "pe", "p", "m"
};

static std::string lower (std::string s) { for (auto &c : s) c = (char) tolower ((unsigned char) c); return s; }

// A number at s [i] (C, or z80asm's $FF, #FF, %0101, 0FFh): its length
static size_t numberAt (const std::string &s, size_t i, bool asmCode) {
	size_t j = i;
	if (asmCode && (s [i] == '$' || s [i] == '#' || s [i] == '%')) {
		j ++;
		while (j < s.size () && isxdigit ((unsigned char) s [j])) j ++;
		return j - i > 1 ? j - i : 0;
	}
	if (!isdigit ((unsigned char) s [i])) return 0;
	while (j < s.size () && (isalnum ((unsigned char) s [j]))) j ++;
	return j - i;
}

static void styleCLine (const std::string &L, std::string &st, bool &comment, size_t from = 0) {
	size_t i = from;
	while (i < L.size ()) {
		char c = L [i];
		if (comment) {
			size_t e = L.find ("*/", i);
			size_t to = e == std::string::npos ? L.size () : e + 2;
			for (size_t k = i; k < to; k ++) st [k] = 'B';
			if (e != std::string::npos) comment = false;
			i = to;
			continue;
		}
		if (L.compare (i, 2, "//") == 0) { for (size_t k = i; k < L.size (); k ++) st [k] = 'B'; return; }
		if (L.compare (i, 2, "/*") == 0) { comment = true; st [i] = st [i + 1] = 'B'; i += 2; continue; }
		if (c == '"' || c == '\'') {
			size_t j = i + 1;
			while (j < L.size () && L [j] != c) j += L [j] == '\\' ? 2 : 1;
			j = std::min (L.size (), j + 1);
			for (size_t k = i; k < j; k ++) st [k] = 'G';
			i = j;
			continue;
		}
		if (isdigit ((unsigned char) c) && (i == 0 || !isWordChar (L [i - 1]))) {
			size_t n = numberAt (L, i, false);
			for (size_t k = i; k < i + n; k ++) st [k] = 'F';
			i += n;
			continue;
		}
		if (isWordChar (c)) {
			size_t j = i;
			while (j < L.size () && isWordChar (L [j])) j ++;
			std::string w = L.substr (i, j - i);
			char s = cKeywords.count (w) ? 'D' : cTypes.count (w) ? 'E' : 'A';
			for (size_t k = i; k < j; k ++) st [k] = s;
			i = j;
			continue;
		}
		i ++;
	}
}

// Assemblers' directives that start with a dot (sdas, others): not labels
static const std::set<std::string> asmDotDirectives = {
	"area", "globl", "module", "db", "dw", "ds", "byte", "word", "ascii", "asciz", "ascis", "str", "blkb", "blkw",
	"equ", "org", "include", "if", "ifdef", "ifndef", "else", "endif", "macro", "endm", "rept", "local", "optsdcc",
	"defb", "defw", "defs", "defm", "align", "even", "odd", "bndry", "radix", "title", "sbttl", "list", "nlist", "page"
};

static bool asmDirectiveAt (const std::string &L, size_t i) {
	if (L [i] != '.') return false;
	size_t j = i + 1;
	while (j < L.size () && isWordChar (L [j])) j ++;
	std::string w = L.substr (i + 1, j - i - 1);
	for (auto &c : w) c = (char) tolower ((unsigned char) c);
	return asmDotDirectives.count (w) > 0;
}

static void styleAsmLine (const std::string &L, std::string &st) {
	size_t i = L.find_first_not_of (" \t");
	if (i == std::string::npos) return;
	// The label
	if ((L [i] == '.' && !asmDirectiveAt (L, i)) || (isWordChar (L [i]) && L.find (':') != std::string::npos)) {
		size_t j = i + (L [i] == '.' ? 1 : 0);
		while (j < L.size () && isWordChar (L [j])) j ++;
		if (L [i] == '.' || (j < L.size () && L [j] == ':')) {
			if (j < L.size () && L [j] == ':') j ++;
			for (size_t k = i; k < j; k ++) st [k] = 'I';
			i = j;
		}
	}
	bool first = true;
	while (i < L.size ()) {
		char c = L [i];
		if (c == ';') { for (size_t k = i; k < L.size (); k ++) st [k] = 'B'; return; }
		if (c == '"') {
			size_t j = L.find ('"', i + 1);
			j = j == std::string::npos ? L.size () : j + 1;
			for (size_t k = i; k < j; k ++) st [k] = 'G';
			i = j;
			continue;
		}
		if ((i == 0 || !isWordChar (L [i - 1])) && (isdigit ((unsigned char) c) || c == '$' || c == '#' || c == '%')) {
			size_t n = numberAt (L, i, true);
			if (n) { for (size_t k = i; k < i + n; k ++) st [k] = 'F'; i += n; continue; }
		}
		if (isWordChar (c) || (first && c == '.')) {
			size_t j = i + 1;
			while (j < L.size () && isWordChar (L [j])) j ++;
			std::string w = L.substr (i, j - i);
			std::string lw = lower (w);
			char s = first || lw == "equ" || lw == "defl" ? 'H' : asmRegs.count (lw) ? 'J' : 'A';
			// (name equ value, name = value: name is a label)
			if (first && c != '.') {
				size_t k = j;
				while (k < L.size () && (L [k] == ' ' || L [k] == '\t')) k ++;
				std::string nx = lower (L.substr (k, 5));
				if ((k < L.size () && L [k] == '=') || nx.compare (0, 4, "equ ") == 0 || nx.compare (0, 4, "equ\t") == 0 ||
					nx.compare (0, 5, ".equ ") == 0 || nx.compare (0, 5, "defl ") == 0) s = 'I';
			}
			first = false;
			for (size_t k = i; k < j; k ++) st [k] = s;
			i = j;
			continue;
		}
		i ++;
	}
}

static void computeStyles (Doc *d, const std::string &t, std::string &st) {
	st.assign (t.size (), 'A');
	if (!d->c) {
		// Scripts: their comments
		size_t p = 0;
		while (p < t.size ()) {
			size_t e = t.find ('\n', p);
			if (e == std::string::npos) e = t.size ();
			std::string s = lower (trim (t.substr (p, e - p)));
			if ((!s.empty () && s [0] == '#') || s.compare (0, 4, "rem ") == 0 || s.compare (0, 2, "::") == 0 || s == "rem")
				for (size_t k = p; k < e; k ++) st [k] = 'B';
			p = e + 1;
		}
		return;
	}
	auto ait = actives.find (d->rel);
	const std::vector<char> *act = ait == actives.end () ? nullptr : &ait->second;
	bool comment = false, inAsm = d->asmFile;
	size_t p = 0;
	int ln = 0;
	while (p <= t.size ()) {
		size_t e = t.find ('\n', p);
		if (e == std::string::npos) e = t.size ();
		std::string L = t.substr (p, e - p);
		std::string ls (L.size (), 'A');
		std::string s = trim (L);
		if (!comment && !s.empty () && s [0] == '#') {
			size_t h = L.find ('#'), j = h + 1;
			while (j < L.size () && (L [j] == ' ' || L [j] == '\t')) j ++;
			while (j < L.size () && isalpha ((unsigned char) L [j])) j ++;
			for (size_t k = h; k < j; k ++) ls [k] = 'C';
			std::string kw = lower (trim (L.substr (h + 1, j - h - 1)));
			if (kw == "asm") inAsm = true;
			else if (kw == "endasm" && !d->asmFile) inAsm = false;
			styleCLine (L, ls, comment, j);
			// (#include "file" is a string)
		} else if (inAsm) styleAsmLine (L, ls);
		else styleCLine (L, ls, comment);
		if (act && ln < (int) act->size () && !(*act) [ln]) ls.assign (L.size (), 'K');
		for (size_t k = 0; k < L.size (); k ++) st [p + k] = ls [k];
		ln ++;
		p = e + 1;
	}
}

static std::vector<class CodeText *> editorsOf (Doc *d);

// Styles the text again: only what changed goes to the style buffer
static void restyle (Doc *d) {
	std::string t = docText (d), st;
	computeStyles (d, t, st);
	const std::string &old = d->styles;
	if (d->style->length () != (int) old.size ()) { d->style->text (st.c_str ()); d->styles = st; }
	else {
		size_t a = 0, n = std::min (old.size (), st.size ());
		while (a < n && old [a] == st [a]) a ++;
		if (a == old.size () && a == st.size ()) return;
		size_t eo = old.size (), en = st.size ();
		while (eo > a && en > a && old [eo - 1] == st [en - 1]) { eo --; en --; }
		d->style->replace ((int) a, (int) eo, st.substr (a, en - a).c_str ());
		d->styles = st;
	}
	for (auto *e : editorsOf (d)) ((Fl_Widget *) e)->redraw ();
}

// --- The names of the engine (for completion and go to definition) -------------------

struct Symbol {
	std::string name, file, text;
	int line;							// from 0
	char kind;							// f function, v variable, d #define, l asm label, t type, p prototype / extern
};
static std::vector<Symbol> symbols;

static const char *kindName (char k) {
	switch (k) {
	case 'f': return "function";
	case 'v': return "variable";
	case 'd': return "#define";
	case 'l': return "label";
	case 't': return "type";
	default: return "declaration";
	}
}

static void indexFile (const std::string &rel) {
	std::string t = fileText (rel);
	auto lines = splitLines (t);
	int depth = 0;
	bool asmOnly = isAsmFile (rel), comment = false, inAsm = asmOnly;
	static const std::regex fn ("^\\s*(?:[A-Za-z_]\\w*[\\s\\*]+)+\\**([A-Za-z_]\\w*)\\s*\\(");
	static const std::regex structName ("^\\s*(?:typedef\\s+)?struct\\s+([A-Za-z_]\\w*)\\s*\\{?");
	static const std::regex structEnd ("^\\s*\\}\\s*([A-Za-z_]\\w*)\\s*;");
	for (size_t i = 0; i < lines.size (); i ++) {
		const std::string &L = lines [i];
		std::string s = trim (L);
		int startDepth = depth;
		// The code (no comments or strings), and the braces
		std::string code;
		for (size_t k = 0; k < L.size (); k ++) {
			if (comment) { if (L.compare (k, 2, "*/") == 0) { comment = false; k ++; } continue; }
			if (L.compare (k, 2, "//") == 0) break;
			if (L.compare (k, 2, "/*") == 0) { comment = true; k ++; continue; }
			if (inAsm && L [k] == ';') break;
			char c = L [k];
			if ((c == '"' || c == '\'') && !inAsm) {
				size_t j = k + 1;
				while (j < L.size () && L [j] != c) j += L [j] == '\\' ? 2 : 1;
				code += "\"\"";
				k = j;
				continue;
			}
			if (!inAsm) { if (c == '{') depth ++; else if (c == '}') depth = std::max (0, depth - 1); }
			code += c;
		}
		std::string cs = trim (code);
		if (cs.empty ()) continue;
		auto add = [&] (const std::string &n, char k) { symbols.push_back ({n, rel, s, (int) i, k}); };
		if (cs [0] == '#') {
			std::string d = trim (cs.substr (1));
			if (d.compare (0, 3, "asm") == 0 && (d.size () == 3 || !isWordChar (d [3]))) inAsm = true;
			else if (d.compare (0, 6, "endasm") == 0 && !asmOnly) inAsm = false;
			else if (d.compare (0, 6, "define") == 0) {
				std::string r = trim (d.substr (6));
				size_t e = 0;
				while (e < r.size () && isWordChar (r [e])) e ++;
				if (e) add (r.substr (0, e), 'd');
			}
			continue;
		}
		if (inAsm) {
			if (asmDirectiveAt (cs, 0)) continue;
			size_t e = cs [0] == '.' ? 1 : 0;
			size_t b = e;
			while (e < cs.size () && isWordChar (cs [e])) e ++;
			if (e > b && (cs [0] == '.' || (e < cs.size () && cs [e] == ':'))) { add (cs.substr (b, e - b), 'l'); continue; }
			// name equ value (name = value)
			size_t w = e;
			while (w < cs.size () && (cs [w] == ' ' || cs [w] == '\t')) w ++;
			std::string nx = lower (cs.substr (w, 5));
			if (e > b && (nx.compare (0, 4, "equ ") == 0 || nx.compare (0, 5, ".equ ") == 0 || nx.compare (0, 5, "defl ") == 0 || (w < cs.size () && cs [w] == '=')))
				add (cs.substr (b, e - b), 'd');
			continue;
		}
		if (startDepth > 0) continue;
		std::smatch m;
		if (std::regex_search (cs, m, structEnd)) { add (m [1], 't'); continue; }
		if (cs [0] == '}') continue;
		if (std::regex_search (cs, m, structName) && cs.find (';') == std::string::npos) { add (m [1], 't'); continue; }
		bool isExtern = cs.compare (0, 7, "extern ") == 0;
		if (std::regex_search (cs, m, fn)) {
			static const std::set<std::string> notNames = {"if", "while", "for", "switch", "return", "sizeof"};
			std::string n = m [1];
			if (notNames.count (n)) continue;
			// A body here or in the next lines: a function; a ; first: its prototype
			bool body = false;
			for (size_t k = i; k < lines.size () && k < i + 4; k ++) {
				size_t sc = lines [k].find (';'), br = lines [k].find ('{');
				if (br != std::string::npos && (sc == std::string::npos || br < sc)) { body = true; break; }
				if (sc != std::string::npos) break;
			}
			add (n, body && !isExtern ? 'f' : 'p');
			continue;
		}
		// Variables: "type name [n] = ..., name2;"
		{
			size_t e = cs.find_first_of ("[=;,(");
			if (e == std::string::npos || cs [e] == '(') continue;
			std::string head = cs.substr (0, e);
			std::vector<std::string> words;
			for (size_t k = 0; k < head.size ();) {
				if (isWordChar (head [k])) {
					size_t j = k;
					while (j < head.size () && isWordChar (head [j])) j ++;
					words.push_back (head.substr (k, j - k));
					k = j;
				} else k ++;
			}
			if (words.size () < 2 || cKeywords.count (words.back ()) || cTypes.count (words.back ())) continue;
			if (!cTypes.count (words [0]) && !cKeywords.count (words [0]) && words.size () > 3) continue;
			char k = isExtern ? 'p' : 'v';
			add (words.back (), k);
			// The others, after commas at the top level
			int nest = 0;
			for (size_t q = e; q < cs.size (); q ++) {
				char c = cs [q];
				if (c == '(' || c == '[' || c == '{') nest ++;
				else if (c == ')' || c == ']' || c == '}') nest --;
				else if (c == ';' && nest == 0) break;
				else if (c == ',' && nest == 0) {
					size_t j = q + 1;
					while (j < cs.size () && (cs [j] == ' ' || cs [j] == '\t' || cs [j] == '*')) j ++;
					size_t b2 = j;
					while (j < cs.size () && isWordChar (cs [j])) j ++;
					if (j > b2 && !isdigit ((unsigned char) cs [b2])) add (cs.substr (b2, j - b2), k);
				}
			}
		}
	}
}

static void buildIndex () {
	symbols.clear ();
	for (auto &f : codeFiles (devDir)) if (isCFile (f)) indexFile (f);
}
// --- The Mojon Twins' indentation (as tools/indent_engine.py) ------------------------------

struct Braces {
	int depth = 0, parens = 0;
	bool inComment = false;
	char last = ';';

	void scan (const std::string &s) {
		size_t i = 0;
		while (i < s.size ()) {
			char c = s [i];
			if (inComment) {
				if (s.compare (i, 2, "*/") == 0) { inComment = false; i += 2; continue; }
				i ++;
				continue;
			}
			if (s.compare (i, 2, "//") == 0) break;
			if (s.compare (i, 2, "/*") == 0) { inComment = true; i += 2; continue; }
			if (c == '"' || c == '\'') {
				size_t j = i + 1;
				while (j < s.size () && s [j] != c) j += s [j] == '\\' ? 2 : 1;
				i = j + 1;
				continue;
			}
			if (c == '{') depth ++;
			else if (c == '}') depth --;
			else if (c == '(') parens ++;
			else if (c == ')') parens --;
			if (!isspace ((unsigned char) c)) last = c;
			i ++;
		}
	}
	bool goesOn () const { return parens > 0 || !strchr (";{}:", last); }
};

static int widthOf (const std::string &line) {
	int n = 0;
	for (char c : line) {
		if (c == '\t') n = (n / 4 + 1) * 4;
		else if (c == ' ') n ++;
		else break;
	}
	return n;
}

static bool directive (const std::string &s, const char *const *words) {
	if (s.empty () || s [0] != '#') return false;
	size_t a = s.find_first_not_of (" \t", 1);
	if (a == std::string::npos) return false;
	for (int i = 0; words [i]; i ++) {
		size_t n = strlen (words [i]);
		if (s.compare (a, n, words [i]) == 0 && (a + n == s.size () || !isWordChar (s [a + n]))) return true;
	}
	return false;
}
static const char *const W_OPEN [] = {"if", "ifdef", "ifndef", nullptr};
static const char *const W_MID [] = {"else", "elif", nullptr};
static const char *const W_END [] = {"endif", nullptr};
static const char *const W_ASM [] = {"asm", nullptr};
static const char *const W_ENDASM [] = {"endasm", nullptr};

// The indentation of each line: keep (as it is: blank lines, comments in a
// column) or the tabs (and a space before the * of a /* comment going on)
struct Indent { bool keep = false; std::string ws; };

static std::vector<Indent> mojonIndent (const std::vector<std::string> &lines) {
	std::vector<Indent> out;
	Braces br;
	struct St { int start, after; };
	std::vector<St> stack;
	int asmLv = -1, asmCond = 0, cCond = 0;
	auto tabs = [] (int n) { Indent i; i.ws.assign (std::max (0, n), '\t'); return i; };
	auto isComment = [] (const std::string &s) { return s.compare (0, 2, "//") == 0 || s [0] == ';'; };
	auto keepAligned = [&] (const std::string &line, const std::string &s, int lv) {
		return isComment (s) && widthOf (line) > (lv + 2) * 4;
	};
	Indent keep;
	keep.keep = true;
	for (auto &line : lines) {
		std::string s = trim (line);
		if (s.empty ()) { out.push_back (keep); continue; }
		if (br.inComment && asmLv < 0) {
			Indent i = tabs (br.depth + cCond);
			if (s [0] == '*') i.ws += ' ';
			out.push_back (i);
			br.scan (s);
			continue;
		}
		if (asmLv >= 0) {
			if (directive (s, W_ENDASM)) { out.push_back (tabs (asmLv - 1)); asmLv = -1; continue; }
			if (directive (s, W_OPEN)) { out.push_back (tabs (asmLv + asmCond)); asmCond ++; continue; }
			if (directive (s, W_MID)) { out.push_back (tabs (asmLv + asmCond - 1)); continue; }
			if (directive (s, W_END)) { asmCond --; out.push_back (tabs (asmLv + asmCond)); continue; }
			if (s [0] == '#' || s [0] == '.') out.push_back (tabs (asmLv + asmCond));
			else if (keepAligned (line, s, asmLv + asmCond + 1)) out.push_back (keep);
			else out.push_back (tabs (asmLv + asmCond + 1));
			continue;
		}
		int level = br.depth + cCond;
		if (directive (s, W_ASM)) { out.push_back (tabs (level)); asmLv = level + 1; asmCond = 0; continue; }
		if (directive (s, W_OPEN)) { out.push_back (tabs (level)); stack.push_back ({br.depth, -1000}); cCond ++; continue; }
		if (directive (s, W_MID)) {
			if (!stack.empty ()) {
				St &st = stack.back ();
				if (st.after == -1000) st.after = br.depth;
				br.depth = st.start;
			}
			out.push_back (tabs (br.depth + cCond - 1));
			continue;
		}
		if (directive (s, W_END)) {
			cCond --;
			if (!stack.empty ()) {
				St st = stack.back ();
				stack.pop_back ();
				if (st.after != -1000) br.depth = st.after;
			}
			out.push_back (tabs (br.depth + cCond));
			continue;
		}
		if (s [0] == '#') { out.push_back (tabs (level)); continue; }
		int lv = br.depth + cCond;
		if (keepAligned (line, s, lv)) { out.push_back (keep); continue; }
		if (s [0] == '}') lv --;
		else if (br.goesOn () && s.compare (0, 2, "//") != 0 && s.compare (0, 2, "/*") != 0) lv ++;
		out.push_back (tabs (lv));
		br.scan (s);
	}
	return out;
}

// Inside #asm at the end of these lines?
static bool inAsmAfter (const std::vector<std::string> &lines) {
	bool a = false;
	for (auto &l : lines) {
		std::string s = trim (l);
		if (directive (s, W_ASM)) a = true;
		else if (directive (s, W_ENDASM)) a = false;
	}
	return a;
}

// --- The page ------------------------------------------------------------------------------

class CodeText;
class TabBar;

struct Tab { std::string rel; int cursor = 0, top = 1; };

// What stays when the page is left: the tabs, the active pane, the split
static struct State {
	std::vector<Tab> tabs [2];
	int cur [2] = {-1, -1};
	int active = 0;
	int split = 50;						// the left pane's width, %
	bool findShown = false;
	std::string findText, replText;
	bool fCase = false, fRegex = false, fWord = false;
} st;

static struct Page {
	bool on = false;
	int gen = 0;
	CodeContext c;
	CodeText *ed [2] = {nullptr, nullptr};
	TabBar *bar [2] = {nullptr, nullptr};
	Fl_Choice *funcs [2] = {nullptr, nullptr};
	Pane *pane [2] = {nullptr, nullptr};
	ScaleTile *tile = nullptr;
	Fl_Group *findBar = nullptr;
	Fl_Input *findIn = nullptr, *replIn = nullptr;
	Fl_Check_Button *fCase = nullptr, *fRegex = nullptr, *fWord = nullptr;
	Fl_Box *status = nullptr;
	Fl_Select_Browser *pop = nullptr;
	std::vector<std::string> cands;
	int popFrom = 0;
	std::string msg;					// the status's message (for a while)
	int msgTicks = 0;
	std::vector<std::pair<std::string, int>> back;	// where go to definition came from
	int X = 0, Y = 0, W = 0, H = 0;
	int tileY = 0;
} pg;

static Fl_Text_Buffer *emptyBuf = nullptr, *emptyStyle = nullptr;
static const int TOPH = 32, TABH = 24, FINDH = 32, FUNCW = 230;

static void setStatus (const std::string &s) { pg.msg = s; pg.msgTicks = 12; }

// The find bar: the two inputs share the room left by the rest (it lays its
// widgets out again when it changes size)
class FindBar : public Fl_Group {
public:
	FindBar (int x, int y, int w, int h) : Fl_Group (x, y, w, h) {}
	void resize (int X, int Y, int W, int H) override {
		Fl_Widget::resize (X, Y, W, H);
		layout ();
	}
	void layout () {
		if (children () < 11) return;
		// The children, in order: find, case, word, regex, next, prev, all files, replace input, replace, all, close
		static const int gapAfter [11] = {4, 2, 2, 2, 2, 2, 8, 4, 2, 2, 0};
		static const int labels [11] = {40, 0, 0, 0, 0, 0, 0, 60, 0, 0, 0};
		int fixed = 4 + 28 + 4;
		for (int i = 0; i < 11; i ++) {
			Fl_Widget *c = child (i);
			bool input = i == 0 || i == 7;
			fixed += labels [i] + gapAfter [i] + (input || i == 10 ? 0 : c->w ());
		}
		int iw = std::max (80, (w () - fixed) / 2);
		int fx = x () + 4, fy = y () + 4;
		for (int i = 0; i < 10 && i < children (); i ++) {
			Fl_Widget *c = child (i);
			bool input = i == 0 || i == 7;
			fx += labels [i];
			c->resize (fx, fy, input ? iw : c->w (), 24);
			fx += (input ? iw : c->w ()) + gapAfter [i];
		}
		child (10)->resize (x () + w () - 28, fy, 24, 24);
		redraw ();
	}
};

// The panes and the find bar under them: the bar keeps its height, the panes
// take the rest (in proportion, when the window changes size)
class CodeBody : public Fl_Group {
public:
	CodeBody (int x, int y, int w, int h) : Fl_Group (x, y, w, h) {}
	void resize (int X, int Y, int W, int H) override {
		Fl_Widget::resize (X, Y, W, H);
		layout ();
	}
	void layout () {
		if (pg.findBar) pg.findBar->resize (x (), y () + h () - FINDH, w (), FINDH);
		if (pg.tile) pg.tile->resize (x (), y (), w (), h () - (pg.findBar && pg.findBar->visible () ? FINDH : 0));
		redraw ();
	}
};
static void showTab (int p, int t);
static void scheduleAnalysis ();
static void popHide ();
static void complete (bool forced);
static void findNext (bool backward);
static void showFind (bool replace);
static void updateFuncs (int p);

static Doc *curDoc (int p) {
	if (st.cur [p] < 0 || st.cur [p] >= (int) st.tabs [p].size ()) return nullptr;
	return docGet (st.tabs [p][st.cur [p]].rel);
}

static void redrawBars ();

static void setActive (int p) {
	if (st.active == p) return;
	st.active = p;
	redrawBars ();
	Doc *d = curDoc (p);
	if (d && pg.c.onFileShown) pg.c.onFileShown (d->rel);
}

// --- The editor widget ---------------------------------------------------------------------

static const int GUTTER = 58;

class CodeText : public Code<Fl_Text_Editor> {
public:
	int idx;
	CodeText (int x, int y, int w, int h, int i) : Code (x, y, w, h), idx (i) {}

	Doc *doc () const { return curDoc (idx); }
	int lineOf (int pos) { return buffer ()->count_lines (0, pos); }
	int curLine () { return lineOf (insert_position ()); }
	std::string lineText (int pos) {
		char *t = buffer ()->line_text (pos);
		std::string s = t;
		free (t);
		return s;
	}
	void gotoLine (int line) {			// from 0
		int p = buffer ()->skip_lines (0, std::max (0, line));
		insert_position (p);
		scroll (std::max (1, line + 1 - 4), 0);
		show_insert_position ();
	}

	void draw () override {
		Code::draw ();
		Doc *d = doc ();
		if (!d) {
			fl_push_clip (text_area.x, text_area.y, text_area.w, text_area.h);
			fl_color (fl_color_average (FL_FOREGROUND_COLOR, FL_BACKGROUND2_COLOR, 0.5f));
			fl_font (FL_HELVETICA, 14);
			fl_draw (idx == st.active ? tr ("Click a file in the tree to open it here.") :
				tr ("Click this pane, then a file in the tree, to open it here."), text_area.x, text_area.y,
				text_area.w, text_area.h / 2, FL_ALIGN_CENTER | FL_ALIGN_WRAP);
			fl_pop_clip ();
			return;
		}
		if (buildErrors.empty () || !mLineStarts) return;
		fl_push_clip (text_area.x - GUTTER, text_area.y, GUTTER, text_area.h);
		fl_color (FL_RED);
		for (int i = 0; i < mNVisibleLines; i ++) {
			if (mLineStarts [i] < 0) break;
			int ln = mTopLineNum + i;		// from 1
			for (auto &e : buildErrors)
				if (e.line == ln && e.file == d->rel) { fl_rectf (text_area.x - GUTTER + 1, text_area.y + i * mMaxsize + 1, 5, mMaxsize - 2); break; }
		}
		fl_pop_clip ();
	}

	// What can't be done to a file that can only be read
	bool changes (int k, bool ctrl, bool shift) {
		if (ctrl && (k == 'x' || k == 'v' || k == 'z' || k == 'y' || k == FL_Delete || k == FL_BackSpace)) return true;
		if (shift && (k == FL_Insert || k == FL_Delete)) return true;
		if (k == FL_BackSpace || k == FL_Delete || k == FL_Enter || k == FL_KP_Enter || k == FL_Tab) return true;
		const char *t = Fl::event_text ();
		return !ctrl && !Fl::event_state (FL_ALT | FL_META) && t && t [0] && (unsigned char) t [0] >= 32 && t [0] != 127;
	}

	// The new line: the indentation it needs
	void newLine () {
		Doc *d = doc ();
		if (buffer ()->selected ()) buffer ()->remove_selection ();
		int pos = insert_position ();
		int ls = buffer ()->line_start (pos), le = buffer ()->line_end (pos);
		char *t = buffer ()->text_range (pos, le);
		std::string rest = t;
		free (t);
		t = buffer ()->text_range (ls, pos);
		std::string before = t;
		free (t);
		std::string ws;
		if (d->c && !d->asmFile && pg.c.autoIndent) {
			t = buffer ()->text_range (0, pos);
			auto lines = splitLines (t);
			free (t);
			std::string r = trim (rest);
			lines.push_back (r.empty () ? "x" : r);
			Indent in = mojonIndent (lines).back ();
			ws = in.keep ? leadingWs (lines [lines.size () - 2]) : in.ws;
		} else ws = leadingWs (before);
		int restWs = (int) leadingWs (rest).size ();
		// (a line with only its indentation is left empty)
		int from = trim (before).empty () ? ls : pos;
		buffer ()->replace (from, pos + restWs, ((from == ls ? "" : "") + std::string ("\n") + ws).c_str ());
		insert_position (from + 1 + (int) ws.size ());
		show_insert_position ();
	}

	// Lines starting with }, # or a label: where they go
	void electric () {
		Doc *d = doc ();
		if (!d->c || d->asmFile || !pg.c.autoIndent) return;
		int pos = insert_position ();
		int ls = buffer ()->line_start (pos), le = buffer ()->line_end (pos);
		std::string line = lineText (pos);
		std::string s = trim (line);
		if (s.empty () || (s [0] != '}' && s [0] != '#' && s [0] != '.')) return;
		char *t = buffer ()->text_range (0, le);
		auto lines = splitLines (t);
		free (t);
		Indent in = mojonIndent (lines).back ();
		std::string ws = leadingWs (line);
		if (in.keep || in.ws == ws) return;
		buffer ()->replace (ls, ls + (int) ws.size (), in.ws.c_str ());
		insert_position (std::max (ls + (int) in.ws.size (), pos + (int) in.ws.size () - (int) ws.size ()));
	}

	// Tab / Shift+Tab on lines selected: one tab in or out
	bool shiftLines (bool out) {
		int a, b;
		if (!buffer ()->selection_position (&a, &b)) return false;
		int la = buffer ()->line_start (a), lb = buffer ()->line_start (b);
		if (la == lb) return false;
		if (lb == b) lb = buffer ()->line_start (b - 1);
		int end = buffer ()->line_end (lb);
		char *t = buffer ()->text_range (la, end);
		auto lines = splitLines (t);
		free (t);
		std::string o;
		for (size_t i = 0; i < lines.size (); i ++) {
			std::string l = lines [i];
			if (out) {
				if (!l.empty () && l [0] == '\t') l.erase (0, 1);
				else { size_t n = 0; while (n < 4 && n < l.size () && l [n] == ' ') n ++; l.erase (0, n); }
			} else if (!trim (l).empty ()) l = "\t" + l;
			o += l + (i + 1 < lines.size () ? "\n" : "");
		}
		buffer ()->replace (la, end, o.c_str ());
		buffer ()->select (la, la + (int) o.size ());
		insert_position (la + (int) o.size ());
		return true;
	}

	int handle (int e) override;
};

// --- The tabs -----------------------------------------------------------------------------

class TabBar : public Fl_Widget {
public:
	int idx;
	TabBar (int x, int y, int w, int h, int i) : Fl_Widget (x, y, w, h), idx (i) {}
	struct R { int x, w; };
	std::vector<R> rects;

	std::string labelOf (const Tab &t) {
		auto it = docs.find (t.rel);
		return t.rel + (it != docs.end () && it->second->dirty ? " *" : "");
	}

	void draw () override {
		fl_push_clip (x (), y (), w (), h ());
		fl_color (FL_BACKGROUND_COLOR);
		fl_rectf (x (), y (), w (), h ());
		fl_font (FL_HELVETICA, 12);
		rects.clear ();
		int tx = x () + 2;
		auto &tabs = st.tabs [idx];
		Fl_Color fg = FL_FOREGROUND_COLOR, dim = fl_color_average (FL_FOREGROUND_COLOR, FL_BACKGROUND_COLOR, 0.55f);
		for (int i = 0; i < (int) tabs.size (); i ++) {
			std::string l = labelOf (tabs [i]);
			int tw = (int) fl_width (l.c_str ()) + 34;
			bool cur = i == st.cur [idx];
			fl_color (cur ? FL_BACKGROUND2_COLOR : fl_color_average (FL_BACKGROUND_COLOR, FL_FOREGROUND_COLOR, 0.88f));
			fl_rectf (tx, y () + 3, tw, h () - 3);
			if (cur && idx == st.active) { fl_color (FL_SELECTION_COLOR); fl_rectf (tx, y () + 1, tw, 3); }
			bool ro = codeReadOnly (tabs [i].rel);
			fl_font (ro ? FL_HELVETICA_ITALIC : FL_HELVETICA, 12);
			fl_color (cur ? fg : dim);
			fl_draw (l.c_str (), tx + 8, y () + h () - 8);
			// The close cross
			int cx = tx + tw - 15, cy = y () + h () / 2 + 1;
			fl_color (dim);
			fl_line (cx - 3, cy - 3, cx + 3, cy + 3);
			fl_line (cx - 3, cy + 3, cx + 3, cy - 3);
			rects.push_back ({tx, tw});
			tx += tw + 2;
		}
		if (tabs.empty ()) {
			fl_color (dim);
			fl_font (FL_HELVETICA_ITALIC, 12);
			fl_draw (tr ("(no files open)"), x () + 8, y () + h () - 8);
		}
		fl_color (fl_color_average (FL_FOREGROUND_COLOR, FL_BACKGROUND_COLOR, 0.25f));
		fl_xyline (x (), y () + h () - 1, x () + w () - 1);
		fl_pop_clip ();
	}

	int at (int ex) { for (int i = 0; i < (int) rects.size (); i ++) if (ex >= rects [i].x && ex < rects [i].x + rects [i].w) return i; return -1; }

	int handle (int e) override;
};

static void redrawBars () { for (int p = 0; p < 2; p ++) if (pg.bar [p]) { pg.bar [p]->redraw (); if (pg.ed [p]) pg.ed [p]->redraw (); } }

static std::vector<CodeText *> editorsOf (Doc *d) {
	std::vector<CodeText *> v;
	if (!pg.on) return v;
	for (int p = 0; p < 2; p ++) if (pg.ed [p] && curDoc (p) == d) v.push_back (pg.ed [p]);
	return v;
}

// --- Tabs: showing, opening, closing ------------------------------------------------------------

static void makeStyles () {
	for (int i = 0; i < NSTYLES; i ++) {
		const StyleDef &d = styleDefs [i];
		styleTable [i].color = fl_rgb_color (pg.c.dark ? d.d [0] : d.l [0], pg.c.dark ? d.d [1] : d.l [1], pg.c.dark ? d.d [2] : d.l [2]);
		styleTable [i].font = d.face == 1 ? pg.c.fontBold : d.face == 2 ? pg.c.fontItalic : pg.c.font;
		styleTable [i].size = pg.c.fontSize;
		styleTable [i].attr = 0;
		styleTable [i].bgcolor = 0;
	}
}

static void keepCursor (int p) {
	if (!pg.ed [p] || st.cur [p] < 0 || st.cur [p] >= (int) st.tabs [p].size ()) return;
	Tab &t = st.tabs [p][st.cur [p]];
	t.cursor = pg.ed [p]->insert_position ();
	t.top = pg.ed [p]->scroll_row ();
}

static void showTab (int p, int t) {
	keepCursor (p);
	if (t >= (int) st.tabs [p].size ()) t = (int) st.tabs [p].size () - 1;
	st.cur [p] = t;
	CodeText *ed = pg.ed [p];
	if (!ed) return;
	popHide ();
	Doc *d = curDoc (p);
	ed->linenumber_width (d ? GUTTER : 0);
	if (!d) {
		ed->buffer (emptyBuf);
		ed->highlight_data (emptyStyle, styleTable, NSTYLES, 'A', nullptr, nullptr);
	} else {
		ed->buffer (d->buf);
		ed->highlight_data (d->style, styleTable, NSTYLES, 'A', nullptr, nullptr);
		Tab &tb = st.tabs [p][t];
		ed->insert_position (std::min (tb.cursor, d->buf->length ()));
		ed->scroll (tb.top, 0);
		if (pg.c.onFileShown && p == st.active) pg.c.onFileShown (d->rel);
	}
	updateFuncs (p);
	redrawBars ();
}

// Opens the file in pane p (or shows its tab); line from 1 (0: as it was)
static void openIn (int p, const std::string &rel, int line) {
	if (!fs::exists (P (fullPath (rel))) && rel != configRel) { fl_alert (tr ("%s is not there."), fullPath (rel).c_str ()); return; }
	docGet (rel);
	auto &tabs = st.tabs [p];
	int t = -1;
	for (int i = 0; i < (int) tabs.size (); i ++) if (tabs [i].rel == rel) t = i;
	if (t < 0) {
		Tab nt;
		nt.rel = rel;
		// (where the other pane has it)
		for (auto &o : st.tabs [1 - p]) if (o.rel == rel) { nt.cursor = o.cursor; nt.top = o.top; }
		tabs.insert (tabs.begin () + (st.cur [p] + 1), nt);
		if (st.cur [p] >= 0) keepCursor (p);
		t = st.cur [p] + 1;
		st.cur [p] = -1;
	}
	if (st.cur [p] != t) showTab (p, t);
	if (line > 0 && pg.ed [p]) pg.ed [p]->gotoLine (line - 1);
	setActive (p);
	if (pg.ed [p]) pg.ed [p]->take_focus ();
}

void codeOpen (const std::string &rel, int line) {
	if (!pg.on) return;
	openIn (st.active, rel, line);
}

static void closeTab (int p, int t) {
	auto &tabs = st.tabs [p];
	if (t < 0 || t >= (int) tabs.size ()) return;
	std::string rel = tabs [t].rel;
	bool elsewhere = false;
	for (auto &o : st.tabs [1 - p]) if (o.rel == rel) elsewhere = true;
	Doc *d = docs.count (rel) ? docs [rel].get () : nullptr;
	if (d && d->dirty && !elsewhere) {
		int r = fl_choice (tr ("%s has changes. Save them?"), tr ("Cancel"), tr ("Save"), tr ("Don't save"), rel.c_str ());
		if (r == 0) return;
		std::string err;
		if (r == 1 && !docSave (d, err)) { fl_alert ("%s", err.c_str ()); return; }
		if (r == 2) docLoad (d);
	}
	keepCursor (p);
	tabs.erase (tabs.begin () + t);
	int c = st.cur [p];
	if (t < c) c --;
	else if (t == c) c = std::min (c, (int) tabs.size () - 1);
	st.cur [p] = -1;					// (showTab: nothing to keep)
	showTab (p, c);
}

// --- Functions (the list above the editor) ----------------------------------------------------------

static void updateFuncs (int p) {
	Fl_Choice *ch = pg.funcs [p];
	if (!ch) return;
	ch->clear ();
	Doc *d = curDoc (p);
	if (!d) { ch->deactivate (); return; }
	ch->activate ();
	std::vector<const Symbol *> fs;
	for (auto &s : symbols) if (s.file == d->rel && s.kind == 'f') fs.push_back (&s);
	std::sort (fs.begin (), fs.end (), [] (const Symbol *a, const Symbol *b) { return a->line < b->line; });
	for (auto *s : fs) {
		std::string l = s->name;
		std::string esc;
		for (char c : l) { if (c == '/' || c == '\\' || c == '&' || c == '_') esc += '\\'; esc += c; }
		ch->add (esc.c_str (), 0, nullptr, (void *) (intptr_t) s->line);
	}
	if (fs.empty ()) { ch->add (tr ("(no functions)")); ch->deactivate (); }
	ch->value (-1);
	ch->redraw ();
}

// The function the cursor is in
static void funcsFollow (int p) {
	Fl_Choice *ch = pg.funcs [p];
	if (!ch || !ch->active () || !pg.ed [p]) return;
	int ln = pg.ed [p]->curLine ();
	int v = -1;
	for (int i = 0; i < ch->size () - 1; i ++) {
		const Fl_Menu_Item &m = ch->menu () [i];
		if (!m.label ()) break;
		if ((int) (intptr_t) m.user_data () <= ln) v = i;
	}
	if (v != ch->value ()) { if (v < 0) ch->value (-1); else ch->value (v); ch->redraw (); }
}

// --- Completion ------------------------------------------------------------------------------

static void popHide () {
	if (pg.pop && pg.pop->Fl_Widget::visible ()) { pg.pop->hide (); pg.pop->parent ()->redraw (); }
}

static void popAccept () {
	CodeText *ed = pg.ed [st.active];
	int v = pg.pop->value ();
	if (!ed || v < 1 || v > (int) pg.cands.size ()) { popHide (); return; }
	std::string ins = pg.cands [v - 1];
	popHide ();
	int to = ed->insert_position ();
	ed->buffer ()->replace (pg.popFrom, to, ins.c_str ());
	ed->insert_position (pg.popFrom + (int) ins.size ());
	ed->show_insert_position ();
	ed->take_focus ();
}

static void complete (bool forced) {
	CodeText *ed = pg.ed [st.active];
	Doc *d = curDoc (st.active);
	if (!ed || !d || !d->c || d->readOnly) { popHide (); return; }
	int pos = ed->insert_position ();
	int w0 = pos;
	Fl_Text_Buffer *b = ed->buffer ();
	while (w0 > 0 && isWordChar ((char) b->byte_at (w0 - 1))) w0 --;
	char *t = b->text_range (w0, pos);
	std::string word = t;
	free (t);
	if ((!forced && word.size () < 3) || (word.empty () && !forced)) { popHide (); return; }
	// In a comment or a string: nothing
	char sc = (char) d->style->byte_at (std::max (0, w0 - 1));
	if (pos > 0 && (sc == 'B' || sc == 'G') && !word.empty ()) { popHide (); return; }
	std::string lw = lower (word);
	std::map<std::string, std::string> found;		// name -> label
	auto add = [&] (const std::string &n, const std::string &label) {
		if (n.size () < word.size () || n == word || lower (n.substr (0, word.size ())) != lw) return;
		if (!found.count (n)) found [n] = label;
	};
	// (in #asm, C names are _name)
	char *all = b->text_range (b->line_start (0), pos);
	bool inAsm = d->asmFile || (d->c && inAsmAfter (splitLines (all)));
	free (all);
	for (auto &s : symbols) {
		std::string n = inAsm && s.kind != 'l' && s.kind != 'd' ? "_" + s.name : s.name;
		add (n, n + "   " + kindName (s.kind) + ", " + s.file + ":" + std::to_string (s.line + 1));
	}
	if (!inAsm) {
		for (auto &k : cKeywords) add (k, k);
		for (auto &k : cTypes) add (k, k);
	}
	// The words of the file
	if (forced) {
		std::string txt = docText (d);
		for (size_t i = 0; i < txt.size ();) {
			if (isWordChar (txt [i]) && (i == 0 || !isWordChar (txt [i - 1]))) {
				size_t j = i;
				while (j < txt.size () && isWordChar (txt [j])) j ++;
				if (j - i >= 3 && !isdigit ((unsigned char) txt [i])) add (txt.substr (i, j - i), txt.substr (i, j - i));
				i = j;
			} else i ++;
		}
	}
	if (found.empty ()) { popHide (); return; }
	pg.cands.clear ();
	pg.pop->clear ();
	for (auto &f : found) {
		if (pg.cands.size () >= 300) break;
		pg.cands.push_back (f.first);
		pg.pop->add (("@." + f.second).c_str ());
	}
	pg.popFrom = w0;
	pg.pop->value (1);
	int X, Y;
	ed->position_to_xy (pos, &X, &Y);
	Fl_Group *gp = pg.pop->parent ();
	int pw = std::min (520, gp->w () - 20), ph = std::min (10, (int) pg.cands.size ()) * 16 + 8;
	if (X + pw > gp->x () + gp->w ()) X = gp->x () + gp->w () - pw;
	Y += pg.c.fontSize + 6;
	if (Y + ph > gp->y () + gp->h ()) Y -= ph + pg.c.fontSize + 10;
	pg.pop->resize (X, Y, pw, ph);
	pg.pop->show ();
	gp->redraw ();
}

// --- Go to definition, and back --------------------------------------------------------------------

static std::string wordAt (Fl_Text_Buffer *b, int pos) {
	int a = pos, e = pos;
	while (a > 0 && isWordChar ((char) b->byte_at (a - 1))) a --;
	while (e < b->length () && isWordChar ((char) b->byte_at (e))) e ++;
	char *t = b->text_range (a, e);
	std::string w = t;
	free (t);
	return w;
}

static void jumpTo (const std::string &rel, int line) {
	CodeText *ed = pg.ed [st.active];
	Doc *d = curDoc (st.active);
	if (ed && d) pg.back.push_back ({d->rel, ed->insert_position ()});
	if (pg.back.size () > 50) pg.back.erase (pg.back.begin ());
	openIn (st.active, rel, line + 1);
}

static void goBack () {
	if (pg.back.empty ()) { setStatus (tr ("Nothing to go back to.")); return; }
	auto b = pg.back.back ();
	pg.back.pop_back ();
	openIn (st.active, b.first, 0);
	CodeText *ed = pg.ed [st.active];
	if (ed) { ed->insert_position (std::min (b.second, ed->buffer ()->length ())); ed->show_insert_position (); }
}

static void gotoDefinition (int pos) {
	CodeText *ed = pg.ed [st.active];
	if (!ed || !curDoc (st.active)) return;
	Fl_Text_Buffer *b = ed->buffer ();
	// #include "file": the file
	std::string line = ed->lineText (pos);
	std::string s = trim (line);
	static const char *const W_INC [] = {"include", nullptr};
	if (directive (s, W_INC)) {
		size_t q = s.find ('"'), q2 = q == std::string::npos ? q : s.find ('"', q + 1);
		if (q2 != std::string::npos) {
			std::string f = s.substr (q + 1, q2 - q - 1);
			if (fs::exists (P (fullPath (f)))) { jumpTo (f, 0); return; }
		}
	}
	std::string w = wordAt (b, pos);
	if (w.empty ()) return;
	std::vector<const Symbol *> found;
	auto look = [&] (const std::string &n) {
		for (auto &sy : symbols) if (sy.name == n && sy.kind != 'p') found.push_back (&sy);
		if (found.empty ()) for (auto &sy : symbols) if (sy.name == n) found.push_back (&sy);
	};
	look (w);
	// (_name in assembly is name in C)
	if (found.empty () && w [0] == '_') look (w.substr (1));
	// (a C name: _name in an assembly file)
	if (found.empty ()) look ("_" + w);
	if (found.empty ()) { setStatus (tr ("No definition of ") + w + tr (" in the engine.")); return; }
	const Symbol *to = found [0];
	if (found.size () > 1) {
		std::vector<Fl_Menu_Item> items (found.size () + 1);
		std::vector<std::string> labels;
		for (auto *f : found) {
			std::string l = f->file + ":" + std::to_string (f->line + 1) + "   " + f->text;
			if (l.size () > 90) l = l.substr (0, 87) + "...";
			std::string esc;
			for (char c : l) { if (c == '&' || c == '@') esc += c; esc += c; }
			labels.push_back (esc);
		}
		for (size_t i = 0; i < found.size (); i ++) { memset (&items [i], 0, sizeof (Fl_Menu_Item)); items [i].text = labels [i].c_str (); }
		memset (&items [found.size ()], 0, sizeof (Fl_Menu_Item));
		int X, Y;
		ed->position_to_xy (pos, &X, &Y);
		const Fl_Menu_Item *m = items [0].popup (X, Y + pg.c.fontSize + 4, (tr ("Where ") + w + tr (" is")).c_str ());
		if (!m) return;
		to = found [m - &items [0]];
	}
	jumpTo (to->file, to->line);
}

// --- Ctrl+M: the other end -----------------------------------------------------------------------

static void matchPair () {
	CodeText *ed = pg.ed [st.active];
	Doc *d = curDoc (st.active);
	if (!ed || !d) return;
	Fl_Text_Buffer *b = ed->buffer ();
	std::string t = docText (d);
	int pos = ed->insert_position ();
	static const std::string open = "({[", close = ")}]";
	// A bracket at the cursor (or just before it)
	for (int at : {pos, pos - 1}) {
		if (at < 0 || at >= (int) t.size ()) continue;
		char c = t [at];
		size_t o = open.find (c), cl = close.find (c);
		if (o == std::string::npos && cl == std::string::npos) continue;
		char sa = (char) d->style->byte_at (at);
		if (sa == 'B' || sa == 'G') continue;
		bool fwd = o != std::string::npos;
		char want = fwd ? close [o] : open [cl];
		int n = 0;
		for (int i = at; i >= 0 && i < (int) t.size (); i += fwd ? 1 : -1) {
			char s = (char) d->style->byte_at (i);
			if (s == 'B' || s == 'G') continue;
			if (t [i] == c) n ++;
			else if (t [i] == want && -- n == 0) {
				ed->insert_position (fwd ? i + 1 : i);
				ed->show_insert_position ();
				return;
			}
		}
		setStatus (tr ("No match for it."));
		return;
	}
	// #if / #else / #endif: the next one of the same #if
	auto lines = splitLines (t);
	int cur = ed->curLine ();
	auto kind = [&] (int i) {
		std::string s = trim (lines [i]);
		return directive (s, W_OPEN) ? 1 : directive (s, W_MID) ? 2 : directive (s, W_END) ? 3 : 0;
	};
	if (cur >= (int) lines.size () || !kind (cur)) { setStatus (tr ("Ctrl+M: put the cursor on a bracket, or on an #if, #else or #endif.")); return; }
	// The #if of this line
	int start = cur, n = 0;
	if (kind (cur) != 1) {
		for (int i = cur - (kind (cur) == 3 ? 1 : 1); i >= 0; i --) {
			int k = kind (i);
			if (k == 3) n ++;
			else if (k == 1) { if (n == 0) { start = i; break; } n --; }
		}
	}
	std::vector<int> chain {start};
	n = 0;
	for (int i = start + 1; i < (int) lines.size (); i ++) {
		int k = kind (i);
		if (k == 1) n ++;
		else if (k == 2 && n == 0) chain.push_back (i);
		else if (k == 3) { if (n == 0) { chain.push_back (i); break; } n --; }
	}
	size_t ci = std::find (chain.begin (), chain.end (), cur) - chain.begin ();
	int to = chain [(ci + 1) % chain.size ()];
	int p = b->skip_lines (0, to);
	ed->insert_position (p + (int) leadingWs (lines [to]).size ());
	ed->show_insert_position ();
}

// --- Reindent ------------------------------------------------------------------------------------------

static void reindent () {
	CodeText *ed = pg.ed [st.active];
	Doc *d = curDoc (st.active);
	if (!ed || !d) return;
	if (d->readOnly) { setStatus (tr ("This file can only be read.")); return; }
	if (!d->c || d->asmFile) { setStatus (tr ("Reindent: only for C files (and their #asm).")); return; }
	Fl_Text_Buffer *b = ed->buffer ();
	std::string t = docText (d);
	auto lines = splitLines (t);
	auto ind = mojonIndent (lines);
	int la = 0, lb = (int) lines.size () - 1, a, e;
	if (b->selection_position (&a, &e) && a != e) {
		la = b->count_lines (0, a);
		lb = b->count_lines (0, e);
		if (b->line_start (e) == e && lb > la) lb --;
	}
	int curLine = ed->curLine (), curCol = ed->insert_position () - b->line_start (ed->insert_position ());
	std::string o;
	int changed = 0;
	for (int i = la; i <= lb; i ++) {
		std::string s = lines [i];
		std::string n;
		if (trim (s).empty ()) n = "";
		else if (ind [i].keep) n = s.substr (0, s.find_last_not_of (" \t") + 1);
		else n = ind [i].ws + trim (s);
		if (n != s) changed ++;
		if (i == curLine) curCol = std::max (0, curCol + (int) n.size () - (int) s.size ());
		o += n + (i < lb ? "\n" : "");
	}
	if (!changed) { setStatus (tr ("The indentation was right already.")); return; }
	int pa = b->skip_lines (0, la), pb = b->line_end (b->skip_lines (0, lb));
	b->replace (pa, pb, o.c_str ());
	int p = b->skip_lines (0, curLine);
	ed->insert_position (std::min (b->line_end (p), p + curCol));
	ed->show_insert_position ();
	setStatus (tr ("Reindented ") + std::to_string (changed) + tr (" line") + (changed == 1 ? "" : "s") + ".");
}

// --- Find and replace ------------------------------------------------------------------------------------

struct Match { int a, b; };

static bool findOptions (std::string &what, std::regex &re, std::string &err) {
	if (!pg.findIn) return false;
	what = pg.findIn->value ();
	st.findText = what;
	st.fCase = pg.fCase->value (); st.fRegex = pg.fRegex->value (); st.fWord = pg.fWord->value ();
	if (what.empty ()) return false;
	if (st.fRegex) {
		try {
			auto f = std::regex::ECMAScript;
			if (!st.fCase) f |= std::regex::icase;
			re = std::regex (what, f);
		} catch (std::regex_error &e) { err = std::string (tr ("Bad regular expression: ")) + e.what (); return false; }
	}
	return true;
}

// Every match in the text (a line at a time)
static std::vector<Match> findAll (const std::string &t, const std::string &what, const std::regex &re) {
	std::vector<Match> v;
	size_t p = 0;
	std::string lw = lower (what);
	while (p <= t.size ()) {
		size_t e = t.find ('\n', p);
		if (e == std::string::npos) e = t.size ();
		std::string L = t.substr (p, e - p);
		if (st.fRegex) {
			for (std::sregex_iterator it (L.begin (), L.end (), re), end; it != end; ++ it) {
				if (it->length (0) == 0) continue;
				int a = (int) it->position (0), b = a + (int) it->length (0);
				if (st.fWord && ((a > 0 && isWordChar (L [a - 1])) || (b < (int) L.size () && isWordChar (L [b])))) continue;
				v.push_back ({(int) p + a, (int) p + b});
			}
		} else {
			std::string hay = st.fCase ? L : lower (L);
			const std::string &nd = st.fCase ? what : lw;
			size_t f = 0;
			while ((f = hay.find (nd, f)) != std::string::npos) {
				size_t b = f + nd.size ();
				if (!st.fWord || !((f > 0 && isWordChar (L [f - 1])) || (b < L.size () && isWordChar (L [b]))))
					v.push_back ({(int) (p + f), (int) (p + b)});
				f = b;
			}
		}
		p = e + 1;
	}
	return v;
}

static void findNext (bool backward) {
	CodeText *ed = pg.ed [st.active];
	Doc *d = curDoc (st.active);
	if (!ed || !d) return;
	std::string what, err;
	std::regex re;
	if (!findOptions (what, re, err)) { if (!err.empty ()) setStatus (err); else showFind (false); return; }
	auto all = findAll (docText (d), what, re);
	if (all.empty ()) { setStatus (tr ("Not found: ") + what); return; }
	int a, b;
	int from = ed->insert_position ();
	if (ed->buffer ()->selection_position (&a, &b)) from = backward ? a : b;
	int k = -1;
	if (!backward) { for (int i = 0; i < (int) all.size (); i ++) if (all [i].a >= from) { k = i; break; } if (k < 0) k = 0; }
	else { for (int i = (int) all.size () - 1; i >= 0; i --) if (all [i].b <= from && all [i].a < from) { k = i; break; } if (k < 0) k = (int) all.size () - 1; }
	ed->buffer ()->select (all [k].a, all [k].b);
	// (from the start of the line: not scrolled to the right if it fits)
	ed->insert_position (ed->buffer ()->line_start (all [k].a));
	ed->show_insert_position ();
	ed->insert_position (all [k].b);
	ed->show_insert_position ();
	setStatus (std::to_string (k + 1) + tr (" of ") + std::to_string (all.size ()));
}

static std::string replacementFor (const std::string &found, const std::regex &re) {
	std::string r = pg.replIn->value ();
	if (!st.fRegex) return r;
	return std::regex_replace (found, re, r, std::regex_constants::format_first_only);
}

static void replaceOne () {
	CodeText *ed = pg.ed [st.active];
	Doc *d = curDoc (st.active);
	if (!ed || !d) return;
	if (d->readOnly) { setStatus (tr ("This file can only be read.")); return; }
	std::string what, err;
	std::regex re;
	if (!findOptions (what, re, err)) { if (!err.empty ()) setStatus (err); return; }
	st.replText = pg.replIn->value ();
	int a, b;
	if (ed->buffer ()->selection_position (&a, &b)) {
		for (auto &m : findAll (docText (d), what, re))
			if (m.a == a && m.b == b) {
				char *t = ed->buffer ()->text_range (a, b);
				std::string r = replacementFor (t, re);
				free (t);
				ed->buffer ()->replace (a, b, r.c_str ());
				ed->insert_position (a + (int) r.size ());
				break;
			}
	}
	findNext (false);
}

static void replaceAll () {
	CodeText *ed = pg.ed [st.active];
	Doc *d = curDoc (st.active);
	if (!ed || !d) return;
	if (d->readOnly) { setStatus (tr ("This file can only be read.")); return; }
	std::string what, err;
	std::regex re;
	if (!findOptions (what, re, err)) { if (!err.empty ()) setStatus (err); return; }
	st.replText = pg.replIn->value ();
	std::string t = docText (d);
	auto all = findAll (t, what, re);
	if (all.empty ()) { setStatus (tr ("Not found: ") + what); return; }
	std::string o;
	int p = 0;
	for (auto &m : all) {
		o += t.substr (p, m.a - p);
		o += replacementFor (t.substr (m.a, m.b - m.a), re);
		p = m.b;
	}
	o += t.substr (p);
	int pos = ed->insert_position ();
	ed->buffer ()->replace (0, ed->buffer ()->length (), o.c_str ());
	ed->insert_position (std::min (pos, ed->buffer ()->length ()));
	ed->show_insert_position ();
	setStatus (tr ("Replaced ") + std::to_string (all.size ()) + ".");
}

// Every file: the lines with it, in the log (click one: there)
static void findInFiles () {
	std::string what, err;
	std::regex re;
	if (!findOptions (what, re, err)) { if (!err.empty ()) setStatus (err); else showFind (false); return; }
	std::string out = "### Find in files: " + what + (st.fRegex ? " (regex)" : "") + "\n";
	int lines = 0, files = 0;
	for (auto &f : codeFiles (devDir)) {
		std::string t = fileText (f);
		auto all = findAll (t, what, re);
		if (all.empty ()) continue;
		files ++;
		int ln = 0, lastLn = -1;
		size_t p = 0, k = 0;
		while (k < all.size ()) {
			size_t e = t.find ('\n', p);
			if (e == std::string::npos) e = t.size ();
			if ((size_t) all [k].a <= e) {
				if (ln != lastLn) {
					std::string l = trim (t.substr (p, e - p));
					if (l.size () > 160) l = l.substr (0, 157) + "...";
					out += f + ":" + std::to_string (ln + 1) + ": " + l + "\n";
					lines ++;
					lastLn = ln;
				}
				k ++;
				continue;
			}
			p = e + 1;
			ln ++;
		}
	}
	out += "*** " + std::to_string (lines) + " line" + (lines == 1 ? "" : "s") + " in " + std::to_string (files) + " file" + (files == 1 ? "" : "s") + "\n";
	if (pg.c.onLog) pg.c.onLog (out);
	setStatus (lines ? tr ("Found in ") + std::to_string (files) + tr (" file") + (files == 1 ? "" : "s") + tr (": click a line to go there.") : tr ("Not found in any file: ") + what);
}

static void layoutFind () {
	if (!pg.tile) return;
	if (st.findShown) pg.findBar->show (); else pg.findBar->hide ();
	((CodeBody *) pg.tile->parent ())->layout ();
}

static void showFind (bool replace) {
	if (!pg.findBar) return;
	CodeText *ed = pg.ed [st.active];
	// The selection (one line) is what to find
	if (ed && ed->buffer ()->selected ()) {
		char *t = ed->buffer ()->selection_text ();
		if (!strchr (t, '\n') && t [0]) pg.findIn->value (t);
		free (t);
	}
	st.findShown = true;
	layoutFind ();
	Fl_Input *in = replace ? pg.replIn : pg.findIn;
	in->take_focus ();
	in->insert_position (0, in->size ());
}

static void hideFind () {
	st.findShown = false;
	layoutFind ();
	if (pg.ed [st.active]) pg.ed [st.active]->take_focus ();
}

class FindInput : public Fl_Input {
public:
	bool repl;
	FindInput (int x, int y, int w, int h, const char *l, bool r) : Fl_Input (x, y, w, h, l), repl (r) {}
	int handle (int e) override {
		if (e == FL_KEYBOARD) {
			int k = Fl::event_key ();
			bool shift = Fl::event_state (FL_SHIFT);
			if (k == FL_Escape) { hideFind (); return 1; }
			if (k == FL_Enter || k == FL_KP_Enter) {
				if (repl) { if (Fl::event_state (FL_CTRL)) replaceAll (); else replaceOne (); }
				else findNext (shift);
				return 1;
			}
			if (k == FL_F + 3) { findNext (shift); return 1; }
			if (Fl::event_state (FL_CTRL) && shift && k == 'f') { findInFiles (); return 1; }
			if (Fl::event_state (FL_CTRL) && (k == 'f' || k == 'h')) {
				Fl_Input *in = k == 'f' ? pg.findIn : pg.replIn;
				in->take_focus ();
				in->insert_position (0, in->size ());
				return 1;
			}
		}
		return Fl_Input::handle (e);
	}
};

// --- Keys and mouse ----------------------------------------------------------------------------------------

static void gotoLineAsk () {
	CodeText *ed = pg.ed [st.active];
	if (!ed || !curDoc (st.active)) return;
	int n = ed->buffer ()->count_lines (0, ed->buffer ()->length ()) + 1;
	char q [64];
	snprintf (q, sizeof q, tr ("Go to line (1 to %d):"), n);
	const char *r = fl_input ("%s", "", q);
	if (!r || !atoi (r)) return;
	ed->gotoLine (std::min (n, std::max (1, atoi (r))) - 1);
	ed->take_focus ();
}

int CodeText::handle (int e) {
	Doc *d = doc ();
	if (e == FL_FOCUS) setActive (idx);
	if (e == FL_PUSH) {
		popHide ();
		setActive (idx);
		if (d && Fl::event_button () == FL_LEFT_MOUSE && Fl::event_state (FL_CTRL)) {
			int r = Fl_Text_Editor::handle (e);
			int pos = xy_to_position (Fl::event_x (), Fl::event_y (), CURSOR_POS);
			gotoDefinition (pos);
			return r;
		}
		// The right button: a menu (the definition of the word clicked, back,
		// and the clipboard). The cursor goes there, unless it is in the text
		// selected
		if (d && Fl::event_button () == FL_RIGHT_MOUSE) {
			take_focus ();
			int pos = xy_to_position (Fl::event_x (), Fl::event_y (), CURSOR_POS);
			int sa, se;
			bool inSel = buffer ()->selection_position (&sa, &se) && pos >= sa && pos <= se;
			if (!inSel) { buffer ()->unselect (); insert_position (pos); }
			std::string w = wordAt (buffer (), pos);
			bool sel = buffer ()->selected () != 0;
			std::string def = w.empty () ? std::string (tr ("Go to the definition")) :
				tr ("Go to the definition of ") + w;
			std::string esc;
			for (char c : def) { if (c == '&' || c == '@') esc += c; esc += c; }
			Fl_Menu_Item items [] = {
				{esc.c_str (), FL_F + 12, nullptr, nullptr, w.empty () ? FL_MENU_INACTIVE : 0},
				{tr ("Go back"), FL_ALT + FL_Left, nullptr, nullptr, (pg.back.empty () ? FL_MENU_INACTIVE : 0) | FL_MENU_DIVIDER},
				{tr ("Cut"), FL_CTRL + 'x', nullptr, nullptr, sel && !d->readOnly ? 0 : FL_MENU_INACTIVE},
				{tr ("Copy"), FL_CTRL + 'c', nullptr, nullptr, sel ? 0 : FL_MENU_INACTIVE},
				{tr ("Paste"), FL_CTRL + 'v', nullptr, nullptr, d->readOnly ? FL_MENU_INACTIVE : 0},
				{nullptr}
			};
			const Fl_Menu_Item *m = items [0].popup (Fl::event_x (), Fl::event_y ());
			if (!m) return 1;
			int k = (int) (m - items);
			if (k == 0) gotoDefinition (pos);
			else if (k == 1) goBack ();
			else if (k == 2) Fl_Text_Editor::kf_cut (0, this);
			else if (k == 3) Fl_Text_Editor::kf_copy (0, this);
			else if (k == 4) Fl_Text_Editor::kf_paste (0, this);
			return 1;
		}
	}
	// No file: only the shortcuts of the page
	if (!d && (e == FL_PASTE || e == FL_DND_ENTER || e == FL_DND_DRAG || e == FL_DND_RELEASE)) return 0;
	if (d && d->readOnly && (e == FL_PASTE || e == FL_DND_RELEASE)) { setStatus (tr ("This file can only be read: the build or the app's pages make it.")); return 1; }
	if (e == FL_KEYBOARD) {
		int k = Fl::event_key ();
		bool ctrl = Fl::event_state (FL_CTRL) != 0, shift = Fl::event_state (FL_SHIFT) != 0, alt = Fl::event_state (FL_ALT) != 0;
		// The completion list
		if (pg.pop && pg.pop->Fl_Widget::visible ()) {
			int n = pg.pop->size (), v = pg.pop->value ();
			if (k == FL_Down) { pg.pop->value (v < n ? v + 1 : 1); pg.pop->make_visible (pg.pop->value ()); return 1; }
			if (k == FL_Up) { pg.pop->value (v > 1 ? v - 1 : n); pg.pop->make_visible (pg.pop->value ()); return 1; }
			if (k == FL_Enter || k == FL_KP_Enter || k == FL_Tab) { popAccept (); return 1; }
			if (k == FL_Escape) { popHide (); return 1; }
		}
		// The tabs
		if (ctrl && k == FL_Tab) {
			int n = (int) st.tabs [idx].size ();
			if (n > 1) showTab (idx, (st.cur [idx] + (shift ? n - 1 : 1)) % n);
			return 1;
		}
		if (ctrl && k == 'w') { closeTab (idx, st.cur [idx]); return 1; }
		if (k == FL_Escape && st.findShown) { hideFind (); return 1; }
		if (ctrl && !shift && k == 'f') { showFind (false); return 1; }
		if (ctrl && k == 'h') { showFind (true); return 1; }
		if (k == FL_F + 3) { findNext (shift); return 1; }
		if (ctrl && shift && k == 'f') { showFind (false); findInFiles (); return 1; }
		if (ctrl && k == 'g') { gotoLineAsk (); return 1; }
		if (!d) return 0;
		if (ctrl && k == 'm') { matchPair (); return 1; }
		if (k == FL_F + 12) { gotoDefinition (insert_position ()); return 1; }
		if (alt && k == FL_Left) { goBack (); return 1; }
		if (ctrl && k == ' ') { complete (true); return 1; }
		if (d->readOnly) {
			if (changes (k, ctrl, shift)) { setStatus (tr ("This file can only be read: ") + std::string (d->rel == configRel ?
				tr ("the app's configuration pages change it.") : tr ("the build makes it."))); return 1; }
			return Fl_Text_Editor::handle (e);
		}
		if ((k == FL_Tab) && !ctrl && shiftLines (shift)) return 1;
		if (k == FL_Tab && shift) return 1;
		if ((k == FL_Enter || k == FL_KP_Enter) && !ctrl) { newLine (); return 1; }
		int r = Fl_Text_Editor::handle (e);
		const char *et = Fl::event_text ();
		if (r && !ctrl && et && et [0] && (unsigned char) et [0] >= 32) electric ();
		if (r && !ctrl && et && et [0] && isWordChar (et [0])) complete (false);
		else if (r && pg.pop && pg.pop->Fl_Widget::visible () && (k == FL_BackSpace || k == FL_Left || k == FL_Right)) complete (false);
		else if (r && et && et [0] && !isWordChar (et [0])) popHide ();
		return r;
	}
	return Fl_Text_Editor::handle (e);
}

int TabBar::handle (int e) {
	if (e != FL_PUSH) return Fl_Widget::handle (e);
	int t = at (Fl::event_x ());
	setActive (idx);
	if (t < 0) { if (pg.ed [idx]) pg.ed [idx]->take_focus (); return 1; }
	int b = Fl::event_button ();
	if (b == FL_MIDDLE_MOUSE || (b == FL_LEFT_MOUSE && Fl::event_x () >= rects [t].x + rects [t].w - 22)) { closeTab (idx, t); return 1; }
	if (b == FL_RIGHT_MOUSE) {
		std::string rel = st.tabs [idx][t].rel;
		Fl_Menu_Item items [] = {
			{tr ("Open it in the other pane"), 0, nullptr, nullptr, 0, 0, 0, 0, 0},
			{tr ("Move it to the other pane"), 0, nullptr, nullptr, 0, 0, 0, 0, 0},
			{tr ("Close"), 0, nullptr, nullptr, 0, 0, 0, 0, 0},
			{tr ("Close the others"), 0, nullptr, nullptr, 0, 0, 0, 0, 0},
			{nullptr, 0, nullptr, nullptr, 0, 0, 0, 0, 0}
		};
		const Fl_Menu_Item *m = items [0].popup (Fl::event_x (), Fl::event_y ());
		if (!m) return 1;
		int c = (int) (m - items);
		if (c == 0 || c == 1) {
			if (c == 1) closeTab (idx, t);
			openIn (1 - idx, rel, 0);
		} else if (c == 2) closeTab (idx, t);
		else if (c == 3) {
			for (int i = (int) st.tabs [idx].size () - 1; i >= 0; i --)
				if (st.tabs [idx][i].rel != rel) closeTab (idx, i);
		}
		return 1;
	}
	if (t != st.cur [idx]) showTab (idx, t);
	if (pg.ed [idx]) pg.ed [idx]->take_focus ();
	return 1;
}

// --- Keeping up: what changed, the files on the disk ----------------------------------------------------------

static void analyseNow (void *gen) {
	if ((intptr_t) gen != pg.gen || !pg.on) return;
	computeActives ();
	for (auto &d : docs) restyle (d.second.get ());
	buildIndex ();
	for (int p = 0; p < 2; p ++) updateFuncs (p);
}

static void scheduleAnalysis () {
	if (!pg.on) return;
	Fl::remove_timeout (analyseNow);
	Fl::add_timeout (0.6, analyseNow, (void *) (intptr_t) pg.gen);
}

static void docModified (int pos, int nIns, int nDel, int, const char *deleted, void *arg) {
	Doc *d = (Doc *) arg;
	if (!nIns && !nDel) return;
	if (!d->loading) docSetDirty (d, true);
	// The lines left out move with the text (until the next analysis)
	auto ait = actives.find (d->rel);
	if (ait != actives.end () && !d->loading) {
		std::vector<char> &a = ait->second;
		int ln = d->buf->count_lines (0, pos);
		int del = deleted ? (int) std::count (deleted, deleted + strlen (deleted), '\n') : 0;
		int ins = nIns ? d->buf->count_lines (pos, pos + nIns) : 0;
		if (ln < (int) a.size ()) {
			char v = a [ln];
			a.erase (a.begin () + std::min ((int) a.size (), ln + 1), a.begin () + std::min ((int) a.size (), ln + 1 + del));
			a.insert (a.begin () + std::min ((int) a.size (), ln + 1), ins, v);
		}
	}
	restyle (d);
	if (pg.on) {
		if (!d->loading) scheduleAnalysis ();
		redrawBars ();
	}
}

static void tick (void *gen) {
	if ((intptr_t) gen != pg.gen || !pg.on) return;
	static int n = 0;
	n ++;
	// The files changed on the disk (the build's, another editor), and
	// config.h changed in the app's pages
	if (n % 5 == 0) {
		bool changed = false;
		for (auto &it : docs) {
			Doc *d = it.second.get ();
			if (d->rel == configRel) {
				if (configTextFn && configTextFn () != docText (d)) { docLoad (d); changed = true; }
				continue;
			}
			auto mt = mtimeOf (fullPath (d->rel));
			if (mt == d->mtime || mt == fs::file_time_type {}) continue;
			d->mtime = mt;
			if (!d->dirty || fl_choice (tr ("%s has changed on the disk. Read it again (and lose the changes made here)?"),
				tr ("Keep mine"), tr ("Read it"), nullptr, d->rel.c_str ()) == 1) {
				std::vector<int> pos;
				for (auto *e : editorsOf (d)) pos.push_back (e->insert_position ());
				docLoad (d);
				int i = 0;
				for (auto *e : editorsOf (d)) e->insert_position (std::min (pos [i ++], d->buf->length ()));
				changed = true;
			}
		}
		// The machine changed in the toolbar (#ifdef CPC...)
		if (machineDefinesFn && machineDefinesFn () != lastMachineDefines) changed = true;
		if (changed) analyseNow ((void *) (intptr_t) pg.gen);
	}
	// The status: a message for a while, or where the cursor is
	CodeText *ed = pg.ed [st.active];
	Doc *d = curDoc (st.active);
	std::string s;
	if (pg.msgTicks > 0) { pg.msgTicks --; s = pg.msg; }
	else if (ed && d) {
		int pos = ed->insert_position (), ls = ed->buffer ()->line_start (pos);
		char *t = ed->buffer ()->text_range (ls, pos);
		int col = 0;
		for (char *q = t; *q; q ++) col = *q == '\t' ? (col / 4 + 1) * 4 : col + ((*q & 0xC0) != 0x80);
		free (t);
		int ln = ed->curLine () + 1;
		s = tr ("Line ") + std::to_string (ln) + tr (", column ") + std::to_string (col + 1);
		for (auto &er : buildErrors) if (er.file == d->rel && er.line == ln) { s += "   " + er.msg; break; }
		if (d->readOnly) s += d->rel == configRel ? tr ("   (read only: it is changed in the configuration)") : tr ("   (read only: the build makes it)");
		else {
			auto ait = actives.find (d->rel);
			if (ait != actives.end () && ln - 1 < (int) ait->second.size () && !ait->second [ln - 1]) s += tr ("   (left out by the configuration)");
		}
	}
	if (pg.status && s != (pg.status->label () ? pg.status->label () : "")) { pg.status->copy_label (s.c_str ()); pg.status->redraw (); }
	for (int p = 0; p < 2; p ++) funcsFollow (p);
	Fl::repeat_timeout (0.25, tick, gen);
}

// --- The page: making it, leaving it -----------------------------------------------------------------------

void codePageClosed () {
	if (!pg.on) return;
	for (int p = 0; p < 2; p ++) keepCursor (p);
	if (pg.tile && pg.pane [0] && pg.tile->w () > 0) st.split = std::max (10, std::min (90, pg.pane [0]->w () * 100 / pg.tile->w ()));
	if (pg.findIn) st.findText = pg.findIn->value ();
	if (pg.replIn) st.replText = pg.replIn->value ();
	pg.on = false;
	pg.gen ++;
	Fl::remove_timeout (tick);
	Fl::remove_timeout (analyseNow);
	// (the widgets are the app's: they go with the page)
	for (int p = 0; p < 2; p ++) { pg.ed [p] = nullptr; pg.bar [p] = nullptr; pg.funcs [p] = nullptr; pg.pane [p] = nullptr; }
	pg.tile = nullptr; pg.findBar = nullptr; pg.findIn = pg.replIn = nullptr;
	pg.fCase = pg.fRegex = pg.fWord = nullptr; pg.status = nullptr; pg.pop = nullptr;
}

void codeForget () {
	// (an editor still on the screen lets go of the files first)
	for (int p = 0; p < 2; p ++)
		if (pg.ed [p]) { pg.ed [p]->buffer (emptyBuf); pg.ed [p]->highlight_data (emptyStyle, styleTable, NSTYLES, 'A', nullptr, nullptr); }
	for (int p = 0; p < 2; p ++) { st.tabs [p].clear (); st.cur [p] = -1; }
	docs.clear ();
	actives.clear ();
	symbols.clear ();
	buildErrors.clear ();
	pg.back.clear ();
	redrawBars ();
}

void codeSetErrors (const std::vector<CodeError> &errors) {
	buildErrors = errors;
	redrawBars ();
}

bool codeParseError (const std::string &line, CodeError &e) {
	static const std::regex sccz80 ("sccz80:\"([^\"]+)\" L:(\\d+)\\s*(.*)");
	static const std::regex gcc ("^\\s*([A-Za-z0-9_./\\\\-]+\\.(?:c|h|asm|inc|sh|bat)):(\\d+):?\\s*(.*)");
	std::smatch m;
	if (!std::regex_search (line, m, sccz80) && !std::regex_search (line, m, gcc)) return false;
	e.file = m [1];
	std::replace (e.file.begin (), e.file.end (), '\\', '/');
	if (e.file.compare (0, 2, "./") == 0) e.file.erase (0, 2);
	e.line = atoi (m [2].str ().c_str ());
	e.msg = trim (m [3]);
	return e.line > 0;
}

void codePageCreate (const CodeContext &c, int X, int Y, int W, int H) {
	codePageClosed ();
	if (c.devDir != devDir) { codeForget (); devDir = c.devDir; }
	pg.c = c;
	pg.gen ++;
	pg.X = X; pg.Y = Y; pg.W = W; pg.H = H;
	onDirty = c.onDirtyChange;
	onSavedFn = c.onSaved;
	configTextFn = c.configText;
	machineDefinesFn = c.machineDefines;
	if (!emptyBuf) { emptyBuf = new Fl_Text_Buffer (); emptyStyle = new Fl_Text_Buffer (); }
	makeStyles ();
	// (files gone from the disk: their tabs go)
	for (int p = 0; p < 2; p ++)
		for (int i = (int) st.tabs [p].size () - 1; i >= 0; i --)
			if (st.tabs [p][i].rel != configRel && !fs::exists (P (fullPath (st.tabs [p][i].rel)))) {
				st.tabs [p].erase (st.tabs [p].begin () + i);
				if (st.cur [p] >= (int) st.tabs [p].size ()) st.cur [p] = (int) st.tabs [p].size () - 1;
			}

	// The top line
	int y = Y;
	Fl_Group *top = new Fl_Group (X, y, W, 28);
	Fl_Box *t = new Fl_Box (X, y, 60, 28, tr ("Code"));
	t->labelfont (FL_HELVETICA_BOLD);
	t->align (FL_ALIGN_INSIDE | FL_ALIGN_LEFT);
	int bx = X + 60;
	Fl_Button *bs = new Fl_Button (bx, y + 1, 80, 26, tr ("Save all"));
	bs->tooltip (tr ("Save the files with changes (Ctrl+S saves everything, and building does it too)"));
	bs->callback ([] (Fl_Widget *, void *) {
		std::string e;
		if (!codeSave (e)) fl_alert ("%s", e.c_str ());
		else setStatus (tr ("Saved."));
		redrawBars ();
	});
	bx += fitWidth (bs) + 4;
	Fl_Button *br = new Fl_Button (bx, y + 1, 84, 26, tr ("Reindent"));
	br->tooltip (tr ("The Mojon Twins' indentation, on the lines selected (or the whole file)"));
	br->callback ([] (Fl_Widget *, void *) { reindent (); });
	bx += fitWidth (br) + 4;
	Fl_Button *bf = new Fl_Button (bx, y + 1, 60, 26, tr ("Find"));
	bf->tooltip (tr ("Find (Ctrl+F) and replace (Ctrl+H)"));
	bf->callback ([] (Fl_Widget *, void *) { showFind (false); });
	bx += fitWidth (bf) + 6;
	Fl_Button *bc = new Fl_Button (bx, y + 1, 84, 26, tr ("Changes"));
	bc->tooltip (tr ("Your changes to the engine, against src: see them, copy them or save them as a patch"));
	bc->callback ([] (Fl_Widget *, void *) {
		codeShowChanges (devDir, pg.c.origDir, tr ("Your changes to the engine (dev/), against the one in ") + pg.c.origDir +
			tr (". config.h and what the build makes are not counted. Changes not saved yet are in too."),
			pg.c.gameName + "-engine.diff", [] (const std::string &rel) { codeOpen (rel); });
	});
	bx += fitWidth (bc) + 4;
	Fl_Check_Button *ai = new Fl_Check_Button (bx, y + 1, 104, 26, tr ("Auto-indent"));
	ai->value (c.autoIndent);
	ai->tooltip (tr ("Indent the Mojon Twins' way as you type: new lines, and lines starting with }, # or a label"));
	ai->callback ([] (Fl_Widget *w, void *) {
		pg.c.autoIndent = ((Fl_Check_Button *) w)->value ();
		if (pg.c.onOptions) pg.c.onOptions (pg.c.autoIndent, pg.c.functionList);
	});
	bx += fitWidth (ai) + 2;
	Fl_Check_Button *fl = new Fl_Check_Button (bx, y + 1, 96, 26, tr ("Functions"));
	fl->value (c.functionList);
	fl->tooltip (tr ("A list of the file's functions above each pane"));
	fl->callback ([] (Fl_Widget *w, void *) {
		pg.c.functionList = ((Fl_Check_Button *) w)->value ();
		if (pg.c.onOptions) pg.c.onOptions (pg.c.autoIndent, pg.c.functionList);
		// (the app makes the page again, with or without the lists)
	});
	bx += fitWidth (fl) + 4;
	Fl_Button *bk = new Fl_Button (X + W - 28, y + 1, 26, 26, "?");
	bk->tooltip (tr ("The keys"));
	bk->callback ([] (Fl_Widget *, void *) {
		const char *keys [] = {
			tr ("Ctrl+S\tSave everything"),
			tr ("Ctrl+Space\tComplete the name (three letters do it too)"),
			tr ("F12, Ctrl+click, right click\tGo to the definition (on an #include: the file)"),
			tr ("Alt+Left\tBack to where you were"),
			tr ("Ctrl+M\tThe other bracket; the next #else / #endif of an #if"),
			tr ("Ctrl+G\tGo to a line"),
			tr ("Ctrl+F, Ctrl+H\tFind, replace (Esc closes the bar)"),
			tr ("F3, Shift+F3\tThe next one, the one before"),
			tr ("Ctrl+Shift+F\tFind in every file (the lines go to Build and memory)"),
			tr ("Tab, Shift+Tab\tThe lines selected: in or out"),
			tr ("Ctrl+Tab\tThe next tab (with Shift: the one before)"),
			tr ("Ctrl+W\tClose the tab"),
			tr ("Right click a tab\tOpen it (or move it) in the other pane"),
			"",
			tr ("Build and memory\tClick an error (or a line found) to go there"),
			nullptr
		};
		Fl_Double_Window w (560, 330, tr ("The code editor's keys"));
		w.set_modal ();
		Fl_Browser b (10, 10, 540, 274);
		static int cols [] = {150, 0};
		b.column_widths (cols);
		b.column_char ('\t');
		b.textsize (13);
		for (int i = 0; keys [i]; i ++) b.add (keys [i]);
		Fl_Button ok (460, 292, 90, 28, "OK");
		ok.callback ([] (Fl_Widget *o, void *) { o->window ()->hide (); });
		w.end ();
		w.show ();
		while (w.shown ()) Fl::wait ();
	});
	pg.status = new Fl_Box (bx, y, X + W - 30 - bx, 28);
	pg.status->align (FL_ALIGN_INSIDE | FL_ALIGN_LEFT | FL_ALIGN_CLIP);
	pg.status->labelsize (12);
	pg.status->tooltip (tr ("Ctrl+Space: complete. F12 or Ctrl+click: go to the definition (Alt+Left: back). Ctrl+M: the other bracket, "
		"or the next #else / #endif. Ctrl+G: go to a line. Ctrl+F / Ctrl+H: find / replace, F3: again. Ctrl+Tab: the next tab, Ctrl+W: close it. "
		"Tab / Shift+Tab on lines selected: in or out."));
	top->resizable (pg.status);
	top->end ();
	y += TOPH;

	// The panes
	pg.tileY = y;
	int th = H - TOPH - (st.findShown ? FINDH : 0);
	CodeBody *body = new CodeBody (X, y, W, H - TOPH);
	pg.tile = new ScaleTile (X, y, W, th, "code");
	int lw = W * st.split / 100;
	for (int p = 0; p < 2; p ++) {
		int px = p == 0 ? X : X + lw, pw = p == 0 ? lw : W - lw;
		int ew = pw - (p == 0 ? GRIP : 0);
		pg.pane [p] = new Pane (px, y, pw, th, false, p == 0);
		Fl_Group *head = new Fl_Group (px, y, ew, TABH);
		int fw = c.functionList ? std::min (FUNCW, ew / 2) : 0;
		pg.bar [p] = new TabBar (px, y, ew - fw, TABH, p);
		if (fw) {
			pg.funcs [p] = new Fl_Choice (px + ew - fw, y + 1, fw - 2, TABH - 2);
			pg.funcs [p]->textsize (12);
			pg.funcs [p]->tooltip (tr ("The file's functions: choose one to go to it"));
			pg.funcs [p]->callback ([] (Fl_Widget *w, void *pp) {
				int p = (int) (intptr_t) pp;
				Fl_Choice *ch = (Fl_Choice *) w;
				if (ch->value () < 0 || !pg.ed [p]) return;
				pg.ed [p]->gotoLine ((int) (intptr_t) ch->mvalue ()->user_data ());
				pg.ed [p]->take_focus ();
			}, (void *) (intptr_t) p);
		}
		head->resizable (pg.bar [p]);
		head->end ();
		CodeText *ed = pg.ed [p] = new CodeText (px, y + TABH, ew, th - TABH, p);
		ed->textfont (c.font);
		ed->textsize (c.fontSize);
		ed->cursor_color (c.dark ? fl_rgb_color (240, 240, 240) : FL_BLACK);
		ed->linenumber_bgcolor (c.dark ? fl_rgb_color (40, 40, 44) : fl_rgb_color (228, 228, 228));
		ed->linenumber_fgcolor (c.dark ? fl_rgb_color (140, 140, 140) : fl_rgb_color (110, 110, 110));
		ed->linenumber_font (c.font);
		ed->linenumber_width (GUTTER);
		ed->linenumber_align (FL_ALIGN_RIGHT);
		ed->linenumber_size (std::max (9, c.fontSize - 2));
		ed->linenumber_format ("%d ");
		ed->cursor_style (Fl_Text_Display::SIMPLE_CURSOR);
		ed->buffer (emptyBuf);
		pg.pane [p]->resizable (ed);
		pg.pane [p]->end ();
	}
	pg.tile->end ();
	pg.tile->init_size_range (160, 60);
	pg.tile->restore ();						// (where the user left the border)

	// Find and replace
	int fy = Y + H - FINDH;
	FindBar *fb = new FindBar (X, fy, W, FINDH);
	pg.findBar = fb;
	{
		pg.findIn = new FindInput (0, fy + 4, 100, 24, tr ("Find"), false);
		pg.findIn->value (st.findText.c_str ());
		pg.findIn->tooltip (tr ("Enter: the next one, Shift+Enter: the one before. Esc: close."));
		pg.fCase = new Fl_Check_Button (0, fy + 4, 60, 24, tr ("Case"));
		pg.fCase->value (st.fCase);
		pg.fCase->tooltip (tr ("Capitals and small letters are different"));
		pg.fWord = new Fl_Check_Button (0, fy + 4, 60, 24, tr ("Word"));
		pg.fWord->value (st.fWord);
		pg.fWord->tooltip (tr ("Whole words only"));
		pg.fRegex = new Fl_Check_Button (0, fy + 4, 60, 24, tr ("Regex"));
		pg.fRegex->value (st.fRegex);
		pg.fRegex->tooltip (tr ("A regular expression (ECMAScript), a line at a time; in the replacement, $1 $2... are its groups"));
		Fl_Button *bn = new Fl_Button (0, fy + 4, 48, 24, tr ("Next"));
		bn->tooltip ("F3");
		bn->callback ([] (Fl_Widget *, void *) { findNext (false); });
		Fl_Button *bp = new Fl_Button (0, fy + 4, 48, 24, tr ("Prev"));
		bp->tooltip (tr ("Shift+F3"));
		bp->callback ([] (Fl_Widget *, void *) { findNext (true); });
		Fl_Button *ba = new Fl_Button (0, fy + 4, 86, 24, tr ("All files"));
		ba->tooltip (tr ("Find it in every file of dev/ (Ctrl+Shift+F): the lines go to Build and memory, click one to go there"));
		ba->callback ([] (Fl_Widget *, void *) { findInFiles (); });
		pg.replIn = new FindInput (0, fy + 4, 100, 24, tr ("Replace"), true);
		pg.replIn->value (st.replText.c_str ());
		pg.replIn->tooltip (tr ("Enter: replace this one and find the next; Ctrl+Enter: all of them"));
		Fl_Button *b1 = new Fl_Button (0, fy + 4, 70, 24, tr ("Replace"));
		b1->callback ([] (Fl_Widget *, void *) { replaceOne (); });
		Fl_Button *b2 = new Fl_Button (0, fy + 4, 38, 24, tr ("All"));
		b2->callback ([] (Fl_Widget *, void *) { replaceAll (); });
		Fl_Button *bx2 = new Fl_Button (0, fy + 4, 24, 24, "@-21+");
		bx2->tooltip (tr ("Close (Esc)"));
		bx2->callback ([] (Fl_Widget *, void *) { hideFind (); });
		for (int i = 0; i < fb->children (); i ++) if (i != 0 && i != 7 && i != 10) fitWidth (fb->child (i));
		fb->layout ();
	}
	pg.findBar->end ();
	if (!st.findShown) pg.findBar->hide ();
	body->end ();
	// When the window changes size, the panes do (the top line keeps its height)
	if (body->parent ()) body->parent ()->resizable (body);

	// The completion list (over everything)
	pg.pop = new Fl_Select_Browser (X, Y, 420, 100);
	pg.pop->textfont (c.font);
	pg.pop->textsize (12);
	pg.pop->has_scrollbar (Fl_Browser_::VERTICAL);
	pg.pop->color (c.dark ? fl_rgb_color (55, 55, 45) : fl_rgb_color (255, 255, 225));
	pg.pop->callback ([] (Fl_Widget *, void *) { popAccept (); });
	pg.pop->when (FL_WHEN_RELEASE_ALWAYS);
	pg.pop->hide ();
	pg.pop->clear_visible_focus ();

	pg.on = true;
	// The files (config.h as the app has it now)
	for (auto &d : docs) if (d.first == configRel && configTextFn && configTextFn () != docText (d.second.get ())) docLoad (d.second.get ());
	analyseNow ((void *) (intptr_t) pg.gen);
	for (int p = 0; p < 2; p ++) {
		int cur = st.cur [p];
		st.cur [p] = -1;
		showTab (p, cur);
	}
	Fl::add_timeout (0.25, tick, (void *) (intptr_t) pg.gen);
	if (pg.ed [st.active]) pg.ed [st.active]->take_focus ();
}

// --- Your changes to the engine: against the version's original ---------------------------------------

// A file's text as the editor sees it (\n, UTF-8): open in the editor
// (unsaved changes too) or from the disk
static std::string diskText (const std::string &path) {
	std::string t;
	if (!readText (path, t)) return "";
	t.erase (std::remove (t.begin (), t.end (), '\r'), t.end ());
	if (!validUtf8 (t)) t = latin1ToUtf8 (t);
	return t;
}

static std::string gameText (const std::string &dev, const std::string &rel) {
	if (dev == devDir) {
		auto it = docs.find (rel);
		if (it != docs.end ()) return docText (it->second.get ());
	}
	return diskText (S (P (dev) / P (rel)));
}

static bool engineFile (const std::string &rel) { return !codeReadOnly (rel); }

std::vector<CodeChange> codeChanges (const std::string &dev, const std::string &orig) {
	std::vector<CodeChange> v;
	std::set<std::string> all;
	for (auto &f : codeFiles (dev)) if (engineFile (f)) all.insert (f);
	std::set<std::string> theirs;
	for (auto &f : codeFiles (orig)) if (engineFile (f)) { all.insert (f); theirs.insert (f); }
	for (auto &f : all) {
		bool mine = fs::exists (P (dev) / P (f));
		if (!theirs.count (f)) v.push_back ({f, 'A'});
		else if (!mine) v.push_back ({f, 'D'});
		else if (gameText (dev, f) != diskText (S (P (orig) / P (f)))) v.push_back ({f, 'M'});
	}
	return v;
}

// The lines of a text; nl: it ends with a new line
static std::vector<std::string> diffLines (const std::string &t, bool &nl) {
	auto v = splitLines (t);
	nl = !t.empty () && t.back () == '\n';
	if (nl || t.empty ()) v.pop_back ();
	return v;
}

// Myers' diff: the edit script, '=' '-' '+' with the line (in a, or in b for +)
struct Op { char op; int a, b; };

static std::vector<Op> myers (const std::vector<std::string> &A, const std::vector<std::string> &B) {
	std::vector<Op> ops;
	int pre = 0;
	while (pre < (int) A.size () && pre < (int) B.size () && A [pre] == B [pre]) pre ++;
	int suf = 0;
	while (suf < (int) A.size () - pre && suf < (int) B.size () - pre && A [A.size () - 1 - suf] == B [B.size () - 1 - suf]) suf ++;
	for (int i = 0; i < pre; i ++) ops.push_back ({'=', i, i});
	int N = (int) A.size () - pre - suf, M = (int) B.size () - pre - suf;
	auto a = [&] (int i) -> const std::string & { return A [pre + i]; };
	auto b = [&] (int i) -> const std::string & { return B [pre + i]; };
	std::vector<Op> mid;
	int MAX = N + M;
	bool done = MAX == 0;
	if (!done) {
		std::vector<int> V (2 * MAX + 3, 0);
		int off = MAX + 1;
		std::vector<std::vector<int>> trace;			// V [-d..d] before step d
		int D = 0;
		for (D = 0; D <= MAX && D <= 3000; D ++) {
			trace.emplace_back (V.begin () + off - D, V.begin () + off + D + 1);
			for (int k = -D; k <= D; k += 2) {
				int x = (k == -D || (k != D && V [off + k - 1] < V [off + k + 1])) ? V [off + k + 1] : V [off + k - 1] + 1;
				int y = x - k;
				while (x < N && y < M && a (x) == b (y)) { x ++; y ++; }
				V [off + k] = x;
				if (x >= N && y >= M) { done = true; break; }
			}
			if (done) break;
		}
		if (done) {
			int x = N, y = M;
			for (int d = D; d > 0; d --) {
				const std::vector<int> &v = trace [d];
				auto at = [&] (int k) { return v [k + d]; };
				int k = x - y;
				int pk = (k == -d || (k != d && at (k - 1) < at (k + 1))) ? k + 1 : k - 1;
				int px = at (pk), py = px - pk;
				while (x > px && y > py) { x --; y --; mid.push_back ({'=', x, y}); }
				if (x == px) mid.push_back ({'+', x, py});
				else mid.push_back ({'-', px, y});
				x = px; y = py;
			}
			while (x > 0 && y > 0) { x --; y --; mid.push_back ({'=', x, y}); }
			std::reverse (mid.begin (), mid.end ());
		} else {
			// (too different: all of it out, all of it in)
			for (int i = 0; i < N; i ++) mid.push_back ({'-', i, 0});
			for (int i = 0; i < M; i ++) mid.push_back ({'+', N, i});
		}
	}
	for (auto &o : mid) ops.push_back ({o.op, o.a + pre, o.b + pre});
	for (int i = 0; i < suf; i ++) ops.push_back ({'=', (int) A.size () - suf + i, (int) B.size () - suf + i});
	return ops;
}

// A unified diff of a file (patch -p1, in dev/)
static std::string unified (const std::string &rel, const std::string &ta, const std::string &tb, bool hasA, bool hasB) {
	bool nla, nlb;
	auto A = diffLines (ta, nla), B = diffLines (tb, nlb);
	auto ops = myers (A, B);
	// (no new line at the end: that last line is different)
	if (hasA && hasB && nla != nlb) {
		for (auto &o : ops)
			if (o.op == '=' && (o.a == (int) A.size () - 1 || o.b == (int) B.size () - 1)) {
				Op d = {'-', o.a, o.b}, i = {'+', o.a + 1, o.b};
				size_t at = &o - &ops [0];
				ops [at] = d;
				ops.insert (ops.begin () + at + 1, i);
				break;
			}
	}
	bool any = false;
	for (auto &o : ops) if (o.op != '=') any = true;
	if (!any) return "";
	std::string out = "--- " + (hasA ? "a/" + rel : std::string ("/dev/null")) + "\n+++ " + (hasB ? "b/" + rel : std::string ("/dev/null")) + "\n";
	const size_t CTX = 3;
	std::vector<size_t> ch;
	for (size_t k = 0; k < ops.size (); k ++) if (ops [k].op != '=') ch.push_back (k);
	size_t h = 0;
	while (h < ch.size ()) {
		// A hunk: the changes with less than 2 * CTX lines between them
		size_t s = ch [h] >= CTX ? ch [h] - CTX : 0;
		size_t last = ch [h], g = h + 1;
		while (g < ch.size () && ch [g] - last - 1 <= 2 * CTX) { last = ch [g]; g ++; }
		size_t e = std::min (ops.size (), last + 1 + CTX);
		h = g;
		int fa = -1, fb = -1, na = 0, nb = 0;
		std::string body;
		auto mark = [&] (bool isA, int idx) {
			bool last = isA ? idx == (int) A.size () - 1 && !nla : idx == (int) B.size () - 1 && !nlb;
			if (last) body += "\\ No newline at end of file\n";
		};
		for (size_t k = s; k < e; k ++) {
			const Op &o = ops [k];
			if (o.op == '=') {
				if (fa < 0) fa = o.a; if (fb < 0) fb = o.b;
				na ++; nb ++;
				body += " " + A [o.a] + "\n";
				if (o.a == (int) A.size () - 1 && !nla) mark (true, o.a);
			} else if (o.op == '-') {
				if (fa < 0) fa = o.a; if (fb < 0) fb = o.b;
				na ++;
				body += "-" + A [o.a] + "\n";
				mark (true, o.a);
			} else {
				if (fa < 0) fa = o.a; if (fb < 0) fb = o.b;
				nb ++;
				body += "+" + B [o.b] + "\n";
				mark (false, o.b);
			}
		}
		auto range = [] (int f, int n) { return std::to_string (n ? f + 1 : f) + (n == 1 ? "" : "," + std::to_string (n)); };
		out += "@@ -" + range (fa, na) + " +" + range (fb, nb) + " @@\n" + body;
	}
	return out;
}

std::string codeDiff (const std::string &dev, const std::string &orig, const std::string &rel) {
	std::string out;
	for (auto &c : codeChanges (dev, orig)) {
		if (!rel.empty () && c.rel != rel) continue;
		std::string ta = c.what == 'A' ? "" : diskText (S (P (orig) / P (c.rel)));
		std::string tb = c.what == 'D' ? "" : gameText (dev, c.rel);
		out += unified (c.rel, ta, tb, c.what != 'A', c.what != 'D');
	}
	return out;
}

static bool darkNow () {
	uchar r, g, b;
	Fl::get_color (FL_BACKGROUND2_COLOR, r, g, b);
	return r * 3 + g * 6 + b < 1280;
}

void codeShowChanges (const std::string &dev, const std::string &orig, const std::string &what,
	const std::string &saveName, std::function<void (const std::string &rel)> open) {
	auto changes = codeChanges (dev, orig);
	Fl_Double_Window w (960, 640, tr ("Your changes to the engine"));
	w.set_modal ();
	Fl_Box head (14, 8, 932, 46);
	head.copy_label (what.c_str ());
	head.align (FL_ALIGN_INSIDE | FL_ALIGN_LEFT | FL_ALIGN_WRAP);
	head.labelsize (13);
	Fl_Hold_Browser files (14, 60, 230, 526);
	files.textsize (13);
	static int cols [] = {66, 0};
	files.column_widths (cols);
	files.column_char ('\t');
	std::string summary = changes.empty () ? tr ("(no changes)") : tr ("All (") + std::to_string (changes.size ()) + tr (" file") + (changes.size () == 1 ? ")" : "s)");
	files.add (summary.c_str ());
	for (auto &c : changes) {
		std::string l = std::string (c.what == 'M' ? "changed\t" : c.what == 'A' ? "new\t" : "removed\t") + c.rel;
		files.add (l.c_str ());
	}
	files.value (1);
	Fl_Text_Buffer buf, sty;
	Fl_Text_Display view (252, 60, 694, 526);
	view.buffer (&buf);
	bool dark = darkNow ();
	int font = pg.c.font, size = pg.c.fontSize;
	Fl_Text_Display::Style_Table_Entry stt [5] = {
		{ dark ? fl_rgb_color (215, 215, 215) : FL_BLACK, font, size, 0, 0 },
		{ dark ? fl_rgb_color (255, 110, 110) : fl_rgb_color (190, 0, 0), font, size, 0, 0 },
		{ dark ? fl_rgb_color (120, 220, 120) : fl_rgb_color (0, 130, 0), font, size, 0, 0 },
		{ dark ? fl_rgb_color (100, 175, 255) : fl_rgb_color (0, 70, 170), font, size, 0, 0 },
		{ dark ? fl_rgb_color (235, 235, 235) : FL_BLACK, pg.c.fontBold, size, 0, 0 },
	};
	view.highlight_data (&sty, stt, 5, 'A', nullptr, nullptr);
	view.textfont (font);
	view.textsize (size);
	view.linenumber_width (0);
	std::string text;
	struct Ctx {
		std::vector<CodeChange> *ch; const std::string *dev, *orig; Fl_Hold_Browser *files;
		Fl_Text_Buffer *buf, *sty; std::string *text; Fl_Button *openB;
	};
	Fl_Button openB (14, 598, 130, 28, tr ("Open the file"));
	openB.tooltip (tr ("Open it in the code editor"));
	if (!open) openB.hide ();
	Ctx ctx {&changes, &dev, &orig, &files, &buf, &sty, &text, &openB};
	auto show = [] (Fl_Widget *, void *d) {
		Ctx *c = (Ctx *) d;
		int v = c->files->value ();
		std::string rel = v >= 2 ? (*c->ch) [v - 2].rel : "";
		*c->text = c->ch->empty () ? "" : codeDiff (*c->dev, *c->orig, rel);
		std::string shown = c->ch->empty () ? tr ("No changes: the engine's files are as the version's.") : *c->text;
		std::string st (shown.size (), 'A');
		size_t p = 0;
		while (p < shown.size ()) {
			size_t e = shown.find ('\n', p);
			if (e == std::string::npos) e = shown.size ();
			char k = 'A';
			if (shown.compare (p, 4, "--- ") == 0 || shown.compare (p, 4, "+++ ") == 0) k = 'E';
			else if (shown [p] == '-') k = 'B';
			else if (shown [p] == '+') k = 'C';
			else if (shown.compare (p, 2, "@@") == 0 || shown [p] == '\\') k = 'D';
			for (size_t q = p; q < e; q ++) st [q] = k;
			p = e + 1;
		}
		c->buf->text (shown.c_str ());
		c->sty->text (st.c_str ());
		if (v >= 2 && (*c->ch) [v - 2].what != 'D') c->openB->activate (); else c->openB->deactivate ();
	};
	files.callback (show, &ctx);
	show (nullptr, &ctx);
	Fl_Button copyB (640, 598, 90, 28, tr ("Copy"));
	copyB.tooltip (tr ("Copy the diff shown (to paste it somewhere)"));
	copyB.callback ([] (Fl_Widget *, void *d) {
		std::string *t = (std::string *) d;
		if (!t->empty ()) Fl::copy (t->c_str (), (int) t->size (), 1);
	}, &text);
	Fl_Button saveB (736, 598, 110, 28, tr ("Save as..."));
	saveB.tooltip (tr ("Save the diff shown, as a patch: patch -p1 < it, in dev/, makes the changes again"));
	struct SaveCtx { std::string *text; std::string name; } sctx {&text, saveName};
	saveB.callback ([] (Fl_Widget *, void *d) {
		SaveCtx *s = (SaveCtx *) d;
		if (s->text->empty ()) return;
		Fl_Native_File_Chooser fc;
		fc.type (Fl_Native_File_Chooser::BROWSE_SAVE_FILE);
		fc.title (tr ("Save the changes"));
		fc.filter (tr ("Diff\t*.{diff,patch}"));
		fc.preset_file (s->name.c_str ());
		fc.options (Fl_Native_File_Chooser::SAVEAS_CONFIRM | Fl_Native_File_Chooser::NEW_FOLDER);
		if (fc.show () != 0) return;
		if (!writeText (fc.filename (), *s->text)) fl_alert (tr ("Can't write %s"), fc.filename ());
	}, &sctx);
	Fl_Button closeB (856, 598, 90, 28, tr ("Close"));
	int result = 0;
	closeB.callback ([] (Fl_Widget *, void *d) { *(int *) d = 1; }, &result);
	struct OpenCtx { int *result; } octx {&result};
	openB.callback ([] (Fl_Widget *, void *d) { *((OpenCtx *) d)->result = 2; }, &octx);
	if (changes.empty ()) { copyB.deactivate (); saveB.deactivate (); }
	w.resizable (view);
	w.end ();
	w.show ();
	while (w.shown () && !result) Fl::wait ();
	w.hide ();
	if (result == 2 && open && files.value () >= 2) open (changes [files.value () - 2].rel);
}
