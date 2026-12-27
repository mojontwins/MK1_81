// scripteditor.cpp - See scripteditor.h
// Copyleft 2026 The Mojon Twins
//
// From Churrera, for the language, the rooms and the tiles of MK1_81

#include "scripteditor.h"
#include "codetext.h"
#include "json.h"
#include "pane.h"
#include "tileview.h"
#include "util.h"

#include <FL/Fl.H>
#include <FL/Fl_Box.H>
#include <FL/Fl_Button.H>
#include <FL/Fl_Group.H>
#include <FL/Fl_Hold_Browser.H>
#include <FL/Fl_PNG_Image.H>
#include <FL/Fl_RGB_Image.H>
#include <FL/Fl_Select_Browser.H>
#include <FL/Fl_Spinner.H>
#include <FL/Fl_Tabs.H>
#include <FL/Fl_Text_Buffer.H>
#include <FL/Fl_Text_Editor.H>
#include <FL/Fl_Tile.H>
#include <FL/Fl_Window.H>
#include <FL/fl_ask.H>
#include <FL/fl_draw.H>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <regex>
#include <set>
#include <sstream>

// codeeditor.cpp has others with these names
#define Doc ScriptDoc
#define Page ScriptPage

// --- The language (from msc4) -------------------------------------------------------

struct GEntry { std::string syntax, help; };
struct GVar { std::string name, help; int flag = 0; bool writable = false; };

struct Grammar {
	bool ok = false;
	std::string err;
	std::vector<GEntry> directives, sections, conditions, commands, expressions;
	std::vector<GVar> vars;
	// The words of each kind (capitals), for the colours
	std::set<std::string> dirWords, secWords, condWords, cmdWords, exprWords, varNames;
	// Blocks of lines in a clause (DECOS: x, y, t lines, and END)
	std::set<std::string> blockStart, blockEnd;
};

static std::string upper (std::string s) {
	for (auto &c : s) c = (char) toupper ((unsigned char) c);
	return s;
}

static bool isWordChar (char c) { return isalnum ((unsigned char) c) || c == '_'; }

// The words of a syntax that are written as they are (not the arguments,
// in small letters, nor IF / THEN / END)
static void wordsOf (const std::string &syn, std::set<std::string> &out) {
	size_t i = 0;
	while (i < syn.size ()) {
		if (syn [i] == '"') { size_t j = syn.find ('"', i + 1); i = j == std::string::npos ? syn.size () : j + 1; continue; }
		if (isWordChar (syn [i])) {
			size_t j = i;
			while (j < syn.size () && isWordChar (syn [j])) j ++;
			std::string w = syn.substr (i, j - i);
			if (isupper ((unsigned char) w [0]) && w != "IF" && w != "THEN" && w != "END") out.insert (w);
			i = j;
		} else i ++;
	}
}

// msc4's grammar, from its JSON
static void parseGrammar (const Json &j, Grammar &g) {
	auto list = [&] (const char *k, std::vector<GEntry> &v, std::set<std::string> &words) {
		if (const Json *l = j.get (k))
			for (auto &e : l->a) {
				v.push_back ({e.getString ("syntax"), e.getString ("help")});
				wordsOf (v.back ().syntax, words);
			}
	};
	list ("directives", g.directives, g.dirWords);
	list ("sections", g.sections, g.secWords);
	list ("conditions", g.conditions, g.condWords);
	list ("commands", g.commands, g.cmdWords);
	list ("expressions", g.expressions, g.exprWords);
	if (const Json *l = j.get ("variables"))
		for (auto &e : l->a) {
			GVar v;
			v.name = e.getString ("name");
			v.help = e.getString ("help");
			v.flag = e.getInt ("flag");
			v.writable = e.getBool ("writable");
			g.vars.push_back (v);
			g.varNames.insert (v.name);
		}
	if (const Json *l = j.get ("blocks"))
		for (auto &b : l->a) {
			if (const Json *st = b.get ("start")) for (auto &w : st->a) { g.blockStart.insert (upper (w.s)); g.cmdWords.insert (upper (w.s)); }
			if (const Json *en = b.get ("end")) for (auto &w : en->a) {
				g.blockEnd.insert (upper (w.s));
				std::set<std::string> ws; wordsOf (w.s, ws);
				for (auto &x : ws) g.cmdWords.insert (x);
			}
		}
	// (other spellings msc4 takes)
	for (auto *w : {"N_PANT", "O_PANT"}) g.varNames.insert (w);
	g.secWords.insert ({"PRESS", "FIRE", "ON"});
	g.ok = true;
}

// The grammar: asked to msc4 in the background (on Windows, starting it can
// take a few seconds), once
static struct GrammarLoad {
	Grammar g;
	bool loading = false, done = false;
	std::unique_ptr<Process> proc;
	std::string out;
} grammar;
static void grammarArrived ();

static std::string mscExe (const std::string &tools) {
#ifdef _WIN32
	return tools + "/msc4.exe";
#else
	return tools + "/msc4";
#endif
}

void scriptPreload (const std::string &tools) {
	GrammarLoad &l = grammar;
	if (l.loading || l.done) return;
	l.loading = true;
	l.proc = std::make_unique<Process> ();
	l.proc->onOutput = [] (const std::string &o) { grammar.out += o; };
	l.proc->onExit = [] (int code) {
		GrammarLoad &l = grammar;
		std::string text, err, tmp = S (fs::temp_directory_path () / "churrera81_grammar.json");
		Json j;
		if (code != 0 || !readText (tmp, text) || !jsonParse (text, j, err)) {
			if (err.empty ()) err = l.out.empty () ? std::string (tr ("msc4 didn't write it")) : l.out;
			l.g.err = tr ("No grammar from msc4: ") + err;
		} else parseGrammar (j, l.g);
		removeFile (tmp);
		l.loading = false;
		l.done = true;
		grammarArrived ();
	};
	std::string err;
	// (in the folder, so that msc4 doesn't have to understand its name)
	if (!l.proc->start ({mscExe (tools), "v=3", "target=zx81", "grammar=churrera81_grammar.json"}, S (fs::temp_directory_path ()), {}, err)) {
		l.loading = false; l.done = true;
		l.g.err = tr ("No grammar from msc4: ") + err;
	}
}

// The grammar (while it loads, one that knows nothing: ok false)
static const Grammar &grammarFor (const std::string &tools) {
	scriptPreload (tools);
	return grammar.g;
}

// --- The script, read line by line -----------------------------------------------------

enum LineKind { L_BLANK, L_SECTION, L_SECEND, L_IF, L_THEN, L_COMMAND, L_CLEND, L_WRONG, L_DECOSTART, L_DECO, L_DECOEND, L_DIRECTIVE };

// The lines msc4 takes outside the sections: ALIAS %name = n, TEXT WIDTH = n...
static bool isDirective (const std::string &w) {
	return w == "ALIAS" || w == "TEXT" || w == "ITEM" || w == "ROOMS";
}
enum State { S_TOP, S_SEC, S_COND, S_CMD, S_DECO };

struct SLine {
	int start = 0, end = 0;				// in the text (end: the \n)
	LineKind kind = L_BLANK;
	State state = S_TOP;				// where the line is
	int section = -1, clause = -1, deco = -1;
};

struct SClause { int line = 0, thenLine = -1, endLine = -1, section = -1; };
struct SSection { int line = 0, endLine = -1; std::string header; std::vector<int> screens, clauses; };
struct SDeco { int line = 0, endLine = -1, clause = -1; };

struct Analysis {
	std::vector<SLine> lines;
	std::vector<SSection> sections;
	std::vector<SClause> clauses;
	std::vector<SDeco> decos;
	std::string styles;					// one per character

	int lineOf (int pos) const {
		int lo = 0, hi = (int) lines.size () - 1;
		while (lo < hi) {
			int mid = (lo + hi + 1) / 2;
			if (lines [mid].start <= pos) lo = mid; else hi = mid - 1;
		}
		return lo;
	}
};

// The code of a line: up to a # outside quotes
static std::string codeOf (const std::string &t, int a, int b) {
	bool q = false;
	for (int i = a; i < b; i ++) {
		if (t [i] == '"') q = !q;
		else if (t [i] == '#' && !q) { b = i; break; }
	}
	while (a < b && isspace ((unsigned char) t [a])) a ++;
	while (b > a && isspace ((unsigned char) t [b - 1])) b --;
	return t.substr (a, b - a);
}

static std::string firstWord (const std::string &code) {
	size_t i = 0;
	while (i < code.size () && isWordChar (code [i])) i ++;
	return upper (code.substr (0, i));
}

enum Style { ST_PLAIN = 'A', ST_COMMENT, ST_SECTION, ST_KEYWORD, ST_COND, ST_CMD, ST_NUMBER, ST_FLAG, ST_ALIAS, ST_VAR, ST_STRING, ST_WRONG };

static void styleLine (const std::string &t, const SLine &L, const Grammar &g, std::string &st) {
	bool afterFlag = false, afterCall = false;	// (what follows: a flag, the name of a SUB)
	int i = L.start, e = L.end;
	while (i < e) {
		char c = t [i];
		if (c == '#') { for (; i < e; i ++) st [i] = ST_COMMENT; break; }
		if (c == '"') {
			int j = i + 1;
			while (j < e && t [j] != '"') j ++;
			if (j < e) j ++;
			for (; i < j; i ++) st [i] = ST_STRING;
			continue;
		}
		if (L.kind == L_WRONG && !isspace ((unsigned char) c)) { st [i ++] = ST_WRONG; continue; }
		if (c == '$' || c == '%') {
			int j = i + 1;
			while (j < e && (t [j] == '$' || t [j] == '%')) j ++;
			bool alias = t [j - 1] == '%' || c == '%';
			while (j < e && isWordChar (t [j])) j ++;
			for (; i < j; i ++) st [i] = alias ? ST_ALIAS : ST_FLAG;
			continue;
		}
		if (isdigit ((unsigned char) c)) {
			int j = i;
			while (j < e && isWordChar (t [j])) j ++;
			for (; i < j; i ++) st [i] = afterFlag ? ST_FLAG : ST_NUMBER;
			afterFlag = false;
			continue;
		}
		if (isWordChar (c)) {
			int j = i;
			while (j < e && isWordChar (t [j])) j ++;
			std::string w = upper (t.substr (i, j - i));
			char s = ST_PLAIN;
			if (afterCall) { afterCall = false; for (; i < j; i ++) st [i] = ST_ALIAS; continue; }
			afterCall = w == "CALL";
			if (w == "IF" || w == "THEN" || w == "END") s = ST_KEYWORD;
			else if (L.kind == L_DIRECTIVE) s = g.dirWords.count (w) || isDirective (w) ? ST_KEYWORD : ST_PLAIN;
			else if (L.kind == L_SECTION) s = ST_SECTION;
			else if (w == "FLAG") { s = ST_FLAG; afterFlag = true; }
			else if (g.varNames.count (w)) s = ST_VAR;
			else if (L.kind == L_IF && g.condWords.count (w)) s = ST_COND;
			else if ((L.kind == L_COMMAND || L.kind == L_DECOSTART || L.kind == L_DECOEND) && g.cmdWords.count (w)) s = ST_CMD;
			else if (g.exprWords.count (w)) s = ST_VAR;
			else if (w == "TRUE" || w == "EMPTY" || w == "ITEM") s = L.kind == L_COMMAND ? ST_CMD : ST_COND;
			else if (g.ok) s = ST_WRONG;
			for (; i < j; i ++) st [i] = s;
			continue;
		}
		st [i ++] = ST_PLAIN;
	}
}

static void analyse (const std::string &t, const Grammar &g, Analysis &a) {
	a = Analysis ();
	a.styles.assign (t.size (), ST_PLAIN);
	State s = S_TOP;
	int sec = -1, cl = -1;
	size_t p = 0;
	while (true) {
		SLine L;
		L.start = (int) p;
		size_t nl = t.find ('\n', p);
		L.end = (int) (nl == std::string::npos ? t.size () : nl);
		std::string code = codeOf (t, L.start, L.end);
		std::string w = firstWord (code);
		int ln = (int) a.lines.size ();
		L.state = s;
		if (code.empty ()) L.kind = L_BLANK;
		else switch (s) {
		case S_TOP:
			if (w == "END") L.kind = L_WRONG;
			else if (isDirective (w)) L.kind = L_DIRECTIVE;
			else {
				L.kind = L_SECTION;
				SSection S;
				S.line = ln;
				S.header = code;
				std::smatch m;
				std::string uc = upper (code);
				static const std::regex scr ("^(?:ON\\s+)?(?:ENTERING|PRESS[_ ]FIRE)\\s+(?:AT\\s+)?SCREEN\\s+([\\d\\s,]+)");
				static const std::regex num ("\\d+");
				if (std::regex_search (uc, m, scr)) {
					std::string l = m [1];
					for (std::sregex_iterator it (l.begin (), l.end (), num), e; it != e; ++ it) S.screens.push_back (atoi (it->str ().c_str ()));
				}
				a.sections.push_back (S);
				sec = (int) a.sections.size () - 1;
				s = S_SEC;
			}
			break;
		case S_SEC:
			if (w == "END") { L.kind = L_SECEND; if (sec >= 0) a.sections [sec].endLine = ln; s = S_TOP; }
			else if (w == "IF") {
				L.kind = L_IF;
				SClause C; C.line = ln; C.section = sec;
				a.clauses.push_back (C);
				cl = (int) a.clauses.size () - 1;
				if (sec >= 0) a.sections [sec].clauses.push_back (cl);
				s = S_COND;
			}
			else L.kind = L_WRONG;
			break;
		case S_COND:
			if (w == "IF") L.kind = L_IF;
			else if (w == "THEN") { L.kind = L_THEN; if (cl >= 0) a.clauses [cl].thenLine = ln; s = S_CMD; }
			else L.kind = L_WRONG;
			break;
		case S_CMD:
			if (w == "END") { L.kind = L_CLEND; if (cl >= 0) a.clauses [cl].endLine = ln; s = S_SEC; }
			else if (g.blockStart.count (upper (code))) {
				L.kind = L_DECOSTART;
				SDeco D; D.line = ln; D.clause = cl;
				a.decos.push_back (D);
				s = S_DECO;
			}
			else L.kind = L_COMMAND;
			break;
		case S_DECO: {
			std::string uc = upper (code);
			// (spaces, as one)
			static const std::regex sp ("\\s+");
			uc = std::regex_replace (uc, sp, " ");
			if (g.blockEnd.count (uc)) { L.kind = L_DECOEND; if (!a.decos.empty ()) a.decos.back ().endLine = ln; s = S_CMD; }
			else L.kind = L_DECO;
			break;
		}
		}
		if (L.kind == L_DECOSTART || L.kind == L_DECO || L.kind == L_DECOEND || (L.kind == L_BLANK && s == S_DECO)) L.deco = (int) a.decos.size () - 1;
		L.section = (s == S_TOP && L.kind != L_SECEND) ? -1 : sec;
		L.clause = (L.kind == L_IF || L.kind == L_THEN || L.kind == L_COMMAND || L.kind == L_CLEND ||
			L.kind == L_DECOSTART || L.kind == L_DECO || L.kind == L_DECOEND) ? cl : -1;
		a.lines.push_back (L);
		styleLine (t, a.lines.back (), g, a.styles);
		if (nl == std::string::npos) break;
		p = nl + 1;
	}
}

// --- The document (it outlives the page) ----------------------------------------------

static struct Doc {
	std::string path;
	Fl_Text_Buffer *buf = nullptr;
	bool dirty = false, loading = false, crlf = false;
	fs::file_time_type mtime {};
	std::function<void ()> onDirtyChange;
	int cursor = 0, topLine = 1;		// where the page was left
} doc;

static void docSetDirty (bool d) {
	if (doc.dirty == d) return;
	doc.dirty = d;
	if (doc.onDirtyChange) doc.onDirtyChange ();
}

static fs::file_time_type mtimeOf (const std::string &f) {
	std::error_code ec;
	auto t = fs::last_write_time (P (f), ec);
	return ec ? fs::file_time_type {} : t;
}

static void docLoad (const std::string &f) {
	std::string t;
	readText (f, t);
	doc.crlf = t.find ("\r\n") != std::string::npos;
	t.erase (std::remove (t.begin (), t.end (), '\r'), t.end ());
	doc.loading = true;
	doc.buf->text (t.c_str ());
	doc.loading = false;
	doc.path = f;
	doc.mtime = mtimeOf (f);
	doc.cursor = 0; doc.topLine = 1;
	docSetDirty (false);
}

bool scriptDirty () { return doc.buf && doc.dirty; }

bool scriptSave (std::string &err) {
	if (!scriptDirty ()) return true;
	char *t = doc.buf->text ();
	std::string s = t;
	free (t);
	if (doc.crlf) {
		std::string w;
		for (char c : s) { if (c == '\n') w += '\r'; w += c; }
		s = w;
	}
	if (!writeText (doc.path, s)) { err = tr ("Can't write ") + doc.path; return false; }
	doc.mtime = mtimeOf (doc.path);
	docSetDirty (false);
	return true;
}

void scriptForget () {
	scriptPageClosed ();
	if (doc.buf) { doc.loading = true; doc.buf->text (""); doc.loading = false; }
	doc.path.clear ();
	doc.dirty = false;
}

// --- The page -----------------------------------------------------------------------------

class ScriptText;
class ScreenView;

static struct Page {
	bool on = false;
	int gen = 0;						// changes with every page (late callbacks)
	ScriptContext c;
	const Grammar *g = nullptr;
	Analysis a;
	Fl_Text_Buffer *style = nullptr;
	ScriptText *ed = nullptr;
	Fl_Hold_Browser *msgs = nullptr, *outline = nullptr, *flags = nullptr;
	Fl_Select_Browser *pop = nullptr;
	Fl_Box *status = nullptr, *scrInfo = nullptr, *hover = nullptr;
	Fl_Spinner *scrPick = nullptr;
	ScreenView *screen = nullptr;
	TileView *tiles = nullptr;
	bool mapOk = false;
	std::set<int> errLines;
	int lastPos = -1;
	bool screenChosen = false;			// the spinner, by hand
	// Completion
	std::vector<std::pair<std::string, std::string>> cands;	// insert, label
	int popFrom = 0;					// what the completion replaces: from here to the cursor
	// The flags list: lines of each entry
	std::vector<std::vector<int>> uses;
	Process proc;
} pg;

static void pageAnalyse ();
static void updateScreen ();
static void complete (bool forced);
static void popHide ();
static void runCheck ();
static bool nextArgument ();

// The styles
static Fl_Text_Display::Style_Table_Entry styleTable [12];

// The colours: light and dark; 0 regular, 1 bold, 2 italic
struct StyleDef { unsigned char l [3], d [3]; int face; };
static const StyleDef styleDefs [12] = {
	{ {0, 0, 0},       {220, 220, 220}, 0 },	// A plain
	{ {120, 120, 120}, {130, 145, 130}, 2 },	// B comment
	{ {0, 90, 170},    {100, 175, 255}, 1 },	// C section
	{ {150, 0, 150},   {225, 130, 225}, 1 },	// D IF THEN END
	{ {0, 120, 60},    {120, 205, 130}, 0 },	// E condition
	{ {170, 80, 0},    {240, 170, 80},  0 },	// F command
	{ {0, 0, 200},     {150, 175, 255}, 0 },	// G number
	{ {160, 40, 40},   {255, 120, 120}, 1 },	// H flag
	{ {200, 0, 120},   {255, 125, 200}, 1 },	// I alias
	{ {0, 130, 140},   {95, 215, 215},  1 },	// J variable
	{ {110, 90, 0},    {225, 205, 125}, 0 },	// K string
	{ {230, 0, 0},     {255, 70, 70},   1 },	// L wrong
};

static Fl_Color rgb (const unsigned char *c) { return fl_rgb_color (c [0], c [1], c [2]); }

static void makeStyles (const ScriptContext &c) {
	for (int i = 0; i < 12; i ++) {
		const StyleDef &d = styleDefs [i];
		styleTable [i].color = rgb (c.dark ? d.d : d.l);
		styleTable [i].font = d.face == 1 ? c.fontBold : d.face == 2 ? c.fontItalic : c.font;
		styleTable [i].size = c.fontSize;
		styleTable [i].attr = 0;
		styleTable [i].bgcolor = 0;
	}
}

// The marks in the margin
static Fl_Color sectionMark () { return pg.c.dark ? fl_rgb_color (100, 175, 255) : fl_rgb_color (0, 90, 170); }
static Fl_Color decoMark () { return pg.c.dark ? fl_rgb_color (240, 170, 80) : fl_rgb_color (170, 80, 0); }
static Fl_Color clauseMark () { return pg.c.dark ? fl_rgb_color (225, 130, 225) : fl_rgb_color (150, 0, 150); }

// --- The editor widget ----------------------------------------------------------------------

static const int GUTTER = 72;

class ScriptText : public Code<Fl_Text_Editor> {
public:
	ScriptText (int x, int y, int w, int h) : Code (x, y, w, h) {}

	int lineStartPos (int line) const { return line < (int) pg.a.lines.size () ? pg.a.lines [line].start : buffer ()->length (); }
	void gotoLine (int line, bool top = true) {
		int p = lineStartPos (line);
		insert_position (p);
		if (top) scroll (std::max (1, line + 1 - 3), 0);
		show_insert_position ();
		take_focus ();
	}
	int curLine () const { return pg.a.lineOf (insert_position ()); }

	void draw () override {
		Code::draw ();
		if (!mLineStarts || pg.a.lines.empty ()) return;
		// The nesting marks, right of the line numbers
		fl_push_clip (text_area.x - GUTTER, text_area.y, GUTTER, text_area.h);
		int gx = text_area.x - GUTTER;
		int c1 = gx + 46, c2 = gx + 56, c3 = gx + 65;
		for (int i = 0; i < mNVisibleLines; i ++) {
			int ln = mTopLineNum - 1 + i;
			if (ln < 0 || ln >= (int) pg.a.lines.size () || mLineStarts [i] < 0) break;
			const SLine &L = pg.a.lines [ln];
			int y0 = text_area.y + i * mMaxsize, y1 = y0 + mMaxsize, ym = y0 + mMaxsize / 2;
			if (pg.errLines.count (ln)) {
				fl_color (FL_RED);
				fl_rectf (gx + 34, y0 + 1, 5, mMaxsize - 2);
			}
			fl_color (sectionMark ());
			if (L.kind == L_SECTION) {
				fl_polygon (c1 - 4, ym - 2, c1 + 4, ym - 2, c1, ym + 3);
				if (pg.a.sections [L.section].endLine != ln) fl_line (c1, ym + 3, c1, y1);
			} else if (L.kind == L_SECEND) {
				fl_line (c1, y0, c1, ym); fl_line (c1, ym, c1 + 5, ym);
			} else if (L.section >= 0 && L.state != S_TOP) fl_line (c1, y0, c1, y1);
			fl_color (clauseMark ());
			if (L.clause >= 0) {
				const SClause &C = pg.a.clauses [L.clause];
				if (C.line == ln) {
					fl_polygon (c2 - 3, ym - 2, c2 + 3, ym - 2, c2, ym + 2);
					if (C.endLine != ln) fl_line (c2, ym + 2, c2, y1);
				} else if (L.kind == L_CLEND) {
					fl_line (c2, y0, c2, ym); fl_line (c2, ym, c2 + 4, ym);
				} else fl_line (c2, y0, c2, y1);
			} else if (L.kind == L_BLANK && (L.state == S_CMD || L.state == S_COND || L.state == S_DECO)) {
				fl_line (c2, y0, c2, y1);
			}
			// DECOS blocks
			if (L.deco >= 0) {
				const SDeco &D = pg.a.decos [L.deco];
				fl_color (decoMark ());
				if (D.line == ln) { fl_rectf (c3 - 2, ym - 2, 5, 5); if (D.endLine != ln) fl_line (c3, ym + 2, c3, y1); }
				else if (L.kind == L_DECOEND) { fl_line (c3, y0, c3, ym); fl_line (c3, ym, c3 + 4, ym); }
				else fl_line (c3, y0, c3, y1);
			}
		}
		fl_pop_clip ();
	}

	void alignEnd () {
		int ln = curLine ();
		const SLine &L = pg.a.lines [ln];
		int open = -1;
		if (L.kind == L_CLEND && L.clause >= 0) open = pg.a.clauses [L.clause].line;
		else if (L.kind == L_DECOEND && L.deco >= 0) open = pg.a.decos [L.deco].line;
		else if (L.kind == L_SECEND && L.section >= 0) open = pg.a.sections [L.section].line;
		if (open < 0) return;
		char *t = buffer ()->text_range (L.start, L.end);
		std::string line = t;
		free (t);
		size_t a = line.find_first_not_of (" \t");
		if (a == std::string::npos || upper (line.substr (a, 3)) != "END" || insert_position () != L.start + (int) a + 3) return;
		const SLine &O = pg.a.lines [open];
		t = buffer ()->text_range (O.start, O.end);
		std::string ol = t;
		free (t);
		std::string ind = ol.substr (0, ol.find_first_not_of (" \t"));
		if (ind == line.substr (0, a)) return;
		buffer ()->replace (L.start, L.start + (int) a, ind.c_str ());
		insert_position (L.start + (int) ind.size () + 3);
	}

	// Ctrl+PgUp / PgDn: the clause before or after; with Shift, the section
	void jump (int dir, bool section) {
		int cur = curLine ();
		std::vector<int> starts;
		if (section) for (auto &s : pg.a.sections) starts.push_back (s.line);
		else for (auto &c : pg.a.clauses) starts.push_back (c.line);
		int to = -1;
		if (dir > 0) { for (int s : starts) if (s > cur) { to = s; break; } }
		else for (auto it = starts.rbegin (); it != starts.rend (); ++ it) if (*it < cur) { to = *it; break; }
		if (to >= 0) gotoLine (to);
	}

	int handle (int e) override {
		if (e == FL_PUSH) popHide ();
		if (e == FL_KEYBOARD) {
			int k = Fl::event_key ();
			bool ctrl = Fl::event_state (FL_CTRL), shift = Fl::event_state (FL_SHIFT);
			if (pg.pop && pg.pop->Fl_Widget::visible ()) {
				int n = pg.pop->size (), v = pg.pop->value ();
				if (k == FL_Down) { pg.pop->value (v < n ? v + 1 : 1); pg.pop->make_visible (pg.pop->value ()); return 1; }
				if (k == FL_Up) { pg.pop->value (v > 1 ? v - 1 : n); pg.pop->make_visible (pg.pop->value ()); return 1; }
				if (k == FL_Enter || k == FL_KP_Enter || k == FL_Tab) { pg.pop->do_callback (); return 1; }
				if (k == FL_Escape) { popHide (); return 1; }
			}
			if (ctrl && k == ' ') { complete (true); return 1; }
			if (k == FL_Tab && !ctrl && !shift && nextArgument ()) return 1;
			if (ctrl && k == FL_F + 7) { runCheck (); return 1; }
			if (ctrl && (k == FL_Page_Up || k == FL_Page_Down)) { jump (k == FL_Page_Down ? 1 : -1, shift); return 1; }
			if ((k == FL_Enter || k == FL_KP_Enter) && !ctrl) {
				// The same indentation, one more after a section or THEN
				int ln = curLine ();
				const SLine &L = pg.a.lines [ln];
				std::string ind;
				char *t = buffer ()->text_range (L.start, L.end);
				for (char *q = t; *q == ' ' || *q == '\t'; q ++) ind += *q;
				free (t);
				if (L.kind == L_SECTION || L.kind == L_THEN || L.kind == L_DECOSTART) ind += '\t';
				if (buffer ()->selected ()) buffer ()->remove_selection ();
				insert (("\n" + ind).c_str ());
				show_insert_position ();
				return 1;
			}
			int r = Fl_Text_Editor::handle (e);
			// END, typed: under what it closes (the IF of its clause, or the
			// section)
			if (r && !ctrl && Fl::event_text () && (Fl::event_text () [0] == 'D' || Fl::event_text () [0] == 'd')) alignEnd ();
			// Typing a word: completion
			const char *et = Fl::event_text ();
			if (r && !ctrl && et && et [0] && (isWordChar (et [0]) || et [0] == '%')) complete (false);
			else if (r && pg.pop && pg.pop->Fl_Widget::visible () && (k == FL_BackSpace || k == FL_Left || k == FL_Right)) complete (false);
			return r;
		}
		return Fl_Text_Editor::handle (e);
	}
};

// --- The screen ------------------------------------------------------------------------------

class ScreenView : public Fl_Widget {
public:
	int scr = -1;
	std::vector<std::pair<int, int>> marks;
	std::vector<std::array<int, 3>> overrides;	// x, y, tile: what the code puts there
	std::function<void (int, int)> onClick, onHover;
	std::function<bool ()> painting;				// in a block of DECOS
	std::function<void (int, int, bool)> onPaint;	// x, y, remove
	ScreenView (int x, int y, int w, int h) : Fl_Widget (x, y, w, h) {}

	void setScreen (int s, const std::vector<std::array<int, 3>> &ov) {
		scr = pg.mapOk && s < pg.c.map.screens () ? s : -1;
		overrides = ov;
		redraw ();
	}

	// Where the picture goes, and how many pixels a tile has
	void geom (int &px, int &ox, int &oy) const {
		const ScriptMap &p = pg.c.map;
		px = std::max (4, std::min ((w () - 4) / p.scrW, (h () - 4) / p.scrH));
		ox = x () + (w () - p.scrW * px) / 2;
		oy = y () + (h () - p.scrH * px) / 2;
	}
	bool tileAt (int mx, int my, int &tx, int &ty) const {
		if (scr < 0) return false;
		int px, ox, oy;
		geom (px, ox, oy);
		if (mx < ox || my < oy) return false;
		tx = (mx - ox) / px;
		ty = (my - oy) / px;
		return tx < pg.c.map.scrW && ty < pg.c.map.scrH;
	}
	// The tile in a place of this screen, with what the code does
	int tileIn (int tx, int ty) const {
		const ScriptMap &p = pg.c.map;
		int t = p.tile ((scr % p.mapW) * p.scrW + tx, (scr / p.mapW) * p.scrH + ty);
		for (auto &o : overrides) if (o [0] == tx && o [1] == ty) t = o [2];
		return t;
	}

	void draw () override {
		fl_color (fl_rgb_color (120, 120, 120));
		fl_rectf (x (), y (), w (), h ());
		if (scr < 0) {
			fl_color (FL_WHITE);
			fl_font (FL_HELVETICA, 13);
			fl_draw (pg.mapOk ? tr ("No room here: choose one above") : tr ("No map"), x (), y (), w (), h (), FL_ALIGN_CENTER | FL_ALIGN_WRAP);
			return;
		}
		const ScriptMap &p = pg.c.map;
		int px, ox, oy;
		geom (px, ox, oy);
		int W = p.scrW * px, H = p.scrH * px;
		img.resize (px * px);
		for (int ty = 0; ty < p.scrH; ty ++) for (int tx = 0; tx < p.scrW; tx ++) {
			int t = tileIn (tx, ty);
			for (int j = 0; j < px; j ++) for (int i = 0; i < px; i ++) {
				// (the average of what falls in this pixel)
				int n = 0, black = 0;
				if (t < 0 || t >= (int) p.pixels.size ()) { img [j * px + i] = (i ^ j) & 4 ? 90 : 160; continue; }
				for (int v = j * 32 / px; v < std::max (j * 32 / px + 1, (j + 1) * 32 / px); v ++)
					for (int u = i * 32 / px; u < std::max (i * 32 / px + 1, (i + 1) * 32 / px); u ++, n ++) black += p.pixels [t][v * 32 + u];
				img [j * px + i] = (unsigned char) (255 - 255 * black / n);
			}
			fl_draw_image_mono (img.data (), ox + tx * px, oy + ty * px, px, px);
		}
		fl_push_clip (ox, oy, W, H);
		// The grid
		fl_color (fl_rgb_color (100, 150, 210));
		for (int i = 1; i < p.scrW; i ++) fl_yxline (ox + i * px, oy, oy + H);
		for (int i = 1; i < p.scrH; i ++) fl_xyline (ox, oy + i * px, ox + W);
		fl_font (FL_HELVETICA_BOLD, 11);
		// Hotspot
		const ScriptMap::Hotspot &hs = p.hotspots [scr];
		if (hs.type) {
			int hx = ox + hs.x * px, hy = oy + hs.y * px;
			fl_color (fl_rgb_color (30, 140, 60));
			fl_line_style (FL_SOLID, 2);
			fl_rect (hx + 2, hy + 2, px - 3, px - 3);
			fl_line_style (0);
			fl_rectf (hx + 1, hy + 1, 11, 13);
			fl_color (FL_WHITE);
			fl_draw (hs.type == 1 ? "O" : hs.type == 2 ? "K" : "R", hx + 2, hy + 12);
		}
		// Enemies: where they start, and their way
		for (auto &e : p.enemies [scr]) {
			int ex = ox + e.x * px, ey = oy + e.y * px;
			fl_color (e.type == 4 ? fl_rgb_color (30, 90, 200) : fl_rgb_color (200, 30, 30));
			fl_line_style (FL_SOLID, 2);
			fl_line (ex + px / 2, ey + px / 2, ox + e.x2 * px + px / 2, oy + e.y2 * px + px / 2);
			fl_rect (ex + 2, ey + 2, px - 3, px - 3);
			fl_line_style (0);
			fl_rectf (ex + 1, ey + 1, 11, 13);
			fl_color (FL_WHITE);
			fl_draw (std::to_string (e.type).c_str (), ex + 3, ey + 12);
		}
		// What the script says
		fl_color (fl_rgb_color (255, 140, 0));
		fl_line_style (FL_SOLID, 3);
		for (auto &m : marks)
			if (m.first >= 0 && m.second >= 0 && m.first < p.scrW && m.second < p.scrH)
				fl_rect (ox + m.first * px + 1, oy + m.second * px + 1, px - 1, px - 1);
		fl_line_style (0);
		// The tile under the pointer
		if (hx >= 0) {
			fl_color (FL_RED);
			fl_rect (ox + hx * px, oy + hy * px, px + 1, px + 1);
		}
		fl_pop_clip ();
	}

	int handle (int e) override {
		int tx, ty;
		switch (e) {
		case FL_ENTER: return 1;
		case FL_MOVE:
			if (tileAt (Fl::event_x (), Fl::event_y (), tx, ty)) {
				if (tx != hx || ty != hy) { hx = tx; hy = ty; redraw (); if (onHover) onHover (tx, ty); }
			} else if (hx >= 0) { hx = hy = -1; redraw (); if (onHover) onHover (-1, -1); }
			return 1;
		case FL_LEAVE:
			hx = hy = -1; redraw ();
			if (onHover) onHover (-1, -1);
			return 1;
		case FL_PUSH:
			lastPaint = -1;
			if (!tileAt (Fl::event_x (), Fl::event_y (), tx, ty)) return 1;
			if (painting && painting () && onPaint) {
				lastPaint = ty * 16 + tx;
				onPaint (tx, ty, Fl::event_button () == FL_RIGHT_MOUSE);
			} else if (Fl::event_button () == FL_LEFT_MOUSE && onClick) onClick (tx, ty);
			return 1;
		case FL_DRAG:
			// Painting: every tile the pointer goes over
			if (lastPaint >= 0 && tileAt (Fl::event_x (), Fl::event_y (), tx, ty) && ty * 16 + tx != lastPaint && onPaint) {
				lastPaint = ty * 16 + tx;
				hx = tx; hy = ty;
				onPaint (tx, ty, Fl::event_button () == FL_RIGHT_MOUSE || (Fl::event_state () & FL_BUTTON3));
			}
			return 1;
		case FL_RELEASE:
			lastPaint = -1;
			return 1;
		}
		return Fl_Widget::handle (e);
	}

private:
	std::vector<unsigned char> img;
	int hx = -1, hy = -1, lastPaint = -1;
};

// --- Bits --------------------------------------------------------------------------------------

static std::string bufText () {
	char *t = doc.buf->text ();
	std::string s = t;
	free (t);
	return s;
}

static std::string lineText (int ln) {
	if (ln < 0 || ln >= (int) pg.a.lines.size ()) return "";
	const SLine &L = pg.a.lines [ln];
	char *t = doc.buf->text_range (L.start, L.end);
	std::string s = t;
	free (t);
	return s;
}

static void insertText (const std::string &s) {
	if (!pg.ed) return;
	if (doc.buf->selected ()) doc.buf->remove_selection ();
	pg.ed->insert (s.c_str ());
	pg.ed->show_insert_position ();
	pg.ed->take_focus ();
}

// x, y from the screen: if the selection is an argument followed by
// another ("x, y" of a completion), both go
static void insertCoords (int tx, int ty) {
	if (!pg.ed) return;
	int a, b;
	if (doc.buf->selection_position (&a, &b)) {
		char *sel = doc.buf->text_range (a, b);
		char *after = doc.buf->text_range (b, std::min (doc.buf->length (), b + 12));
		static const std::regex arg ("^[a-z][a-z0-9]*$"), next ("^\\s*,\\s*([a-z][a-z0-9]*)");
		std::cmatch m;
		if (std::regex_match (sel, arg) && std::regex_search (after, m, next)) doc.buf->select (a, b + (int) m.length (0));
		free (sel); free (after);
	}
	insertText (std::to_string (tx) + ", " + std::to_string (ty));
}

// Tab: the next argument still to fill in this line (small letters), if any
static bool nextArgument () {
	int pos = pg.ed->insert_position ();
	int ln = pg.a.lineOf (pos);
	const SLine &L = pg.a.lines [ln];
	char *t = doc.buf->text_range (pos, L.end);
	std::string rest = t;
	free (t);
	static const std::regex arg ("\\b[a-z][a-z0-9]*\\b|\\.\\.\\.");
	std::smatch m;
	if (!std::regex_search (rest, m, arg)) return false;
	int a = pos + (int) m.position (0);
	doc.buf->select (a, a + (int) m.length (0));
	pg.ed->insert_position (a + (int) m.length (0));
	return true;
}

static std::string behNames (int b) {
	std::string s;
	for (auto &bit : pg.c.behaviours)
		if (b & bit.first) s += (s.empty () ? "" : " + ") + bit.second;
	return s.empty () ? "nothing" : s;
}

static void setStatus (const std::string &s, Fl_Color c = FL_FOREGROUND_COLOR) {
	if (!pg.status) return;
	pg.status->copy_label (s.c_str ());
	pg.status->labelcolor (c);
	pg.status->redraw ();
}

// --- Completion -----------------------------------------------------------------------------------

static int gpW () { return pg.pop && pg.pop->parent () ? pg.pop->parent ()->w () - 20 : 420; }

static void popHide () {
	if (pg.pop && pg.pop->Fl_Widget::visible ()) { pg.pop->hide (); pg.pop->parent ()->redraw (); }
}

static void popAccept () {
	int v = pg.pop->value ();
	if (v < 1 || v > (int) pg.cands.size ()) { popHide (); return; }
	std::string ins = pg.cands [v - 1].first;
	popHide ();
	int to = pg.ed->insert_position ();
	doc.buf->replace (pg.popFrom, to, ins.c_str ());
	int end = pg.popFrom + (int) ins.size ();
	pg.ed->insert_position (end);
	// The first argument (a word in small letters, or "..."), selected
	static const std::regex arg ("\\b[a-z][a-z0-9]*\\b|\\.\\.\\.");
	std::smatch m;
	if (std::regex_search (ins, m, arg)) {
		int a = pg.popFrom + (int) m.position (0);
		doc.buf->select (a, a + (int) m.length (0));
		pg.ed->insert_position (a + (int) m.length (0));
	}
	pg.ed->show_insert_position ();
	pg.ed->take_focus ();
}

// What can go at the cursor: whole lines (from the start of the code) or a
// value (the word under the cursor)
static void complete (bool forced) {
	if (!pg.ed || !pg.g) return;
	const Grammar &g = *pg.g;
	int pos = pg.ed->insert_position ();
	int ln = pg.a.lineOf (pos);
	const SLine &L = pg.a.lines [ln];
	std::string line = lineText (ln);
	int col = pos - L.start;
	if (col > (int) line.size ()) col = (int) line.size ();
	int ind = 0;
	while (ind < col && (line [ind] == ' ' || line [ind] == '\t')) ind ++;
	std::string typed = line.substr (ind, col - ind);
	if (typed.find ('#') != std::string::npos || std::count (typed.begin (), typed.end (), '"') % 2) { popHide (); return; }
	std::string ut = upper (typed);
	// The word being typed
	int w0 = col;
	while (w0 > ind && (isWordChar (line [w0 - 1]) || line [w0 - 1] == '%' || line [w0 - 1] == '$')) w0 --;
	std::string word = upper (line.substr (w0, col - w0));

	pg.cands.clear ();
	auto addLine = [&] (const std::string &syn, const std::string &help) {
		if (upper (syn).compare (0, ut.size (), ut) == 0 && upper (syn) != ut)
			pg.cands.push_back ({syn, syn + (help.empty () ? "" : "   - " + help)});
	};
	// The state this line is in: what a line here can be
	State s = L.state;
	if (s == S_DECO) { popHide (); return; }
	if (s == S_TOP) {
		for (auto &e : g.sections) addLine (e.syntax, tr (e.help));
		for (auto &e : g.directives) addLine (e.syntax, tr (e.help));
	}
	else if (s == S_SEC || s == S_COND) {
		for (auto &e : g.conditions) addLine (e.syntax, tr (e.help));
		if (s == S_COND) addLine ("THEN", tr ("Then the commands, and END"));
		else addLine ("END", tr ("The end of the section"));
	} else {
		for (auto &e : g.commands) addLine (e.syntax, tr (e.help));
		addLine ("END", tr ("The end of the clause"));
	}
	pg.popFrom = L.start + ind;
	// A value
	if (pg.cands.empty () && !word.empty () && w0 > ind) {
		auto addWord = [&] (const std::string &w, const std::string &help) {
			if (upper (w).compare (0, word.size (), word) == 0 && upper (w) != word)
				pg.cands.push_back ({w, w + (help.empty () ? "" : "   - " + help)});
		};
		for (auto &v : g.vars) addWord (v.name, tr (v.help) + (v.writable ? "" : tr (" (read only)")));
		for (auto &e : g.expressions) addWord (e.syntax, tr (e.help));
		addWord ("FLAG", tr ("FLAG n: flag n"));
		// The aliases of the script
		static const std::regex al ("%([A-Za-z_][A-Za-z0-9_]*)");
		std::set<std::string> seen;
		std::string t = bufText ();
		for (std::sregex_iterator it (t.begin (), t.end (), al), e; it != e; ++ it) {
			std::string a = "%" + (*it) [1].str ();
			if (seen.insert (upper (a)).second) addWord (a, tr ("an alias"));
		}
		pg.popFrom = L.start + w0;
	}
	if (pg.cands.empty () || (!forced && (int) (word.size ()) < 2)) { popHide (); return; }
	// The list, under the cursor
	pg.pop->clear ();
	for (auto &c : pg.cands) pg.pop->add (("@." + c.second).c_str ());
	pg.pop->value (1);
	int X, Y;
	pg.ed->position_to_xy (pos, &X, &Y);
	int pw = std::min (560, gpW ()), ph = std::min (8, (int) pg.cands.size ()) * 16 + 8;
	Fl_Group *gp = pg.pop->parent ();
	if (X + pw > gp->x () + gp->w ()) X = gp->x () + gp->w () - pw;
	Y += 18;
	if (Y + ph > gp->y () + gp->h ()) Y -= ph + 20;
	pg.pop->resize (X, Y, pw, ph);
	pg.pop->show ();
	gp->redraw ();
}

// --- DECOS: painting on the screen -------------------------------------------------------------

// The block the cursor is in, or -1
static int curDeco () {
	if (!pg.ed || pg.a.lines.empty ()) return -1;
	return pg.a.lines [pg.a.lineOf (pg.ed->insert_position ())].deco;
}
static bool inDecoBlock () { return curDeco () >= 0; }

// Puts tile t (the tileset's) at (x, y) in the block: a new line, or the
// line of that tile changed; remove: that line goes
static void paintDeco (int tx, int ty, bool remove) {
	int d = curDeco ();
	if (d < 0) return;
	const SDeco D = pg.a.decos [d];
	int t = pg.tiles ? pg.tiles->selected : -1;
	if (!remove && t < 0) { setStatus (tr ("Pick a tile in the tileset first"), FL_RED); return; }
	static const std::regex decoLine ("^(\\s*)(\\d+)\\s*,\\s*(\\d+)\\s*,\\s*(\\d+)\\s*$");
	int end = D.endLine >= 0 ? D.endLine : (int) pg.a.lines.size ();
	std::string ind;
	{	// The lines' indentation: the block's, one more
		std::string h = lineText (D.line);
		ind = h.substr (0, h.find_first_not_of (" \t")) + "\t";
	}
	int cur = pg.ed->insert_position ();
	for (int i = D.line + 1; i < end; i ++) {
		std::string l = lineText (i);
		std::smatch m;
		if (!std::regex_match (l, m, decoLine) || std::stoi (m [2]) != tx || std::stoi (m [3]) != ty) continue;
		const SLine &L = pg.a.lines [i];
		if (remove) {
			int to = std::min (L.end + 1, doc.buf->length ());
			doc.buf->remove (L.start, to);
			if (cur > L.start) cur = std::max (L.start, cur - (to - L.start));
		} else {
			std::string nl = m [1].str () + std::to_string (tx) + ", " + std::to_string (ty) + ", " + std::to_string (t);
			int len = L.end - L.start;
			doc.buf->replace (L.start, L.end, nl.c_str ());
			if (cur > L.end) cur += (int) nl.size () - len;
		}
		pg.ed->insert_position (std::min (cur, doc.buf->length ()));
		updateScreen ();
		return;
	}
	if (remove) return;
	// A new line, at the end of the block
	int at = end < (int) pg.a.lines.size () ? pg.a.lines [end].start : doc.buf->length ();
	std::string nl = ind + std::to_string (tx) + ", " + std::to_string (ty) + ", " + std::to_string (t) + "\n";
	if (end >= (int) pg.a.lines.size ()) nl = "\n" + nl.substr (0, nl.size () - 1);
	doc.buf->insert (at, nl.c_str ());
	if (cur >= at) cur += (int) nl.size ();
	pg.ed->insert_position (cur);
	updateScreen ();
}

// --- What the cursor is on: the screen, and the tiles the code names --------------------------

static void updateScreen () {
	if (!pg.screen || !pg.ed || pg.a.lines.empty ()) return;
	int ln = pg.a.lineOf (pg.ed->insert_position ());
	const SLine &L = pg.a.lines [ln];
	int scr = -1;
	std::vector<int> lines;				// the code to look at
	if (L.section >= 0) {
		const SSection &S = pg.a.sections [L.section];
		// (of several rooms, the one chosen above)
		if (!S.screens.empty ()) scr = S.screens [0];
		for (int n : S.screens) if (n == (int) pg.scrPick->value ()) scr = n;
		if (L.clause >= 0) {
			const SClause &C = pg.a.clauses [L.clause];
			int e = C.endLine >= 0 ? C.endLine : (int) pg.a.lines.size () - 1;
			for (int i = C.line; i <= e; i ++) lines.push_back (i);
		} else {
			int e = S.endLine >= 0 ? S.endLine : (int) pg.a.lines.size () - 1;
			for (int i = S.line; i <= e; i ++) lines.push_back (i);
		}
	}
	static const std::regex npant ("^\\s*IF\\s+(?:NPANT|N_PANT|\\$254)\\s*=\\s*(\\d+)", std::regex::icase);
	static const std::regex xy ("TOUCHES\\s+(\\d+)\\s*,\\s*(\\d+)|(?:TILE|BEH)\\s*(?:AT\\s*)?\\(?\\s*(\\d+)\\s*,\\s*(\\d+)", std::regex::icase);
	static const std::regex warp ("WARP\\s+TO\\s+(\\d+)\\s*,\\s*(\\d+)\\s*,\\s*(\\d+)", std::regex::icase);
	std::smatch m;
	if (scr < 0 && L.clause >= 0)
		for (int i : lines) {
			std::string t = lineText (i);
			if (pg.a.lines [i].kind == L_IF && std::regex_search (t, m, npant)) { scr = std::stoi (m [1]); break; }
		}
	std::string why;
	if (scr >= 0) { pg.screenChosen = false; why = tr ("from the script"); }
	else if (pg.screenChosen) { scr = (int) pg.scrPick->value (); why = "chosen"; }
	else why = tr ("not named here");
	std::vector<std::pair<int, int>> marks;
	std::vector<std::array<int, 3>> ov;
	static const std::regex decoLine ("^\\s*(\\d+)\\s*,\\s*(\\d+)\\s*,\\s*(\\d+)\\s*$");
	static const std::regex setTile ("(?:SET|PRINT)\\s+TILE\\s*\\(?\\s*(\\d+)\\s*,\\s*(\\d+)\\s*\\)?\\s*=\\s*(\\d+)\\s*$", std::regex::icase);
	for (int i : lines) {
		std::string t = lineText (i);
		size_t h = t.find ('#');
		if (h != std::string::npos) t = t.substr (0, h);
		std::smatch dm;
		if (pg.a.lines [i].kind == L_DECO && std::regex_match (t, dm, decoLine)) {
			int x = std::stoi (dm [1]), y = std::stoi (dm [2]);
			ov.push_back ({x, y, std::stoi (dm [3])});
			marks.push_back ({x, y});
			continue;
		}
		if (pg.a.lines [i].kind == L_COMMAND && std::regex_search (t, dm, setTile))
			ov.push_back ({std::stoi (dm [1]), std::stoi (dm [2]), std::stoi (dm [3])});
		for (std::sregex_iterator it (t.begin (), t.end (), xy), e; it != e; ++ it) {
			auto &mm = *it;
			if (mm [1].matched) marks.push_back ({std::stoi (mm [1]), std::stoi (mm [2])});
			else marks.push_back ({std::stoi (mm [3]), std::stoi (mm [4])});
		}
		for (std::sregex_iterator it (t.begin (), t.end (), warp), e; it != e; ++ it)
			if (std::stoi ((*it) [1]) == scr) marks.push_back ({std::stoi ((*it) [2]), std::stoi ((*it) [3])});
	}
	pg.screen->marks = marks;
	if (scr >= 0 && !pg.screenChosen) pg.scrPick->value (scr);
	pg.screen->setScreen (scr, ov);
	std::string info = why;
	if (scr >= 0 && inDecoBlock ()) info += tr (" - DECOS: pick a tile, then click / drag here (right: remove)");
	else if (scr >= 0 && !marks.empty ()) info += tr (" - orange: the tiles the code names");
	pg.scrInfo->copy_label (info.c_str ());
	pg.scrInfo->redraw ();
}

// --- The outline, and the flags ---------------------------------------------------------

static void fillOutline () {
	if (!pg.outline) return;
	int top = pg.outline->topline ();
	pg.outline->clear ();
	for (auto &S : pg.a.sections) {
		pg.outline->add (("@b@." + S.header).c_str (), (void *) (intptr_t) (S.line + 1));
		for (int ci : S.clauses) {
			const SClause &C = pg.a.clauses [ci];
			std::string t = lineText (C.line);
			size_t a = t.find_first_not_of (" \t");
			t = a == std::string::npos ? "" : t.substr (a);
			int n = (C.thenLine >= 0 ? C.thenLine : C.line + 1) - C.line;
			if (n > 1) t += "  (+" + std::to_string (n - 1) + ")";
			pg.outline->add (("@.    " + t).c_str (), (void *) (intptr_t) (C.line + 1));
		}
	}
	pg.outline->topline (top);
}

struct Use { int line; bool set; };

static void fillFlags () {
	if (!pg.flags) return;
	int top = pg.flags->topline ();
	pg.flags->clear ();
	pg.uses.clear ();
	std::map<int, std::vector<Use>> flags;
	int itemSlot = 0;
	std::map<int, std::string> names;
	std::map<std::string, int> aliases;			// ALIAS %name = n; the others, in the order they appear, the first free: 0, 1...
	std::set<int> pinned;
	{
		static const std::regex aliasLine ("^\\s*ALIAS\\s+%?([A-Za-z_][A-Za-z0-9_]*)\\s*=\\s*(\\d+)", std::regex::icase);
		static const std::regex slotLine ("^\\s*ITEM\\s+SLOT\\s*=\\s*(\\d+)", std::regex::icase);
		for (size_t i = 0; i < pg.a.lines.size (); i ++) {
			if (pg.a.lines [i].kind != L_DIRECTIVE) continue;
			std::string t = lineText ((int) i);
			std::smatch m;
			if (std::regex_search (t, m, slotLine)) { itemSlot = std::stoi (m [1]); names.emplace (itemSlot, tr ("item slot")); }
			if (std::regex_search (t, m, aliasLine)) {
				int n = std::stoi (m [2]);
				aliases [upper (m [1])] = n;
				pinned.insert (n);
				names [n] = "%" + m [1].str ();
			}
		}
	}
	static const std::regex named ("^\\s*#\\s*(?:FLAG\\s+|\\$)?(\\d+)\\s*[-:=]\\s*(\\S.*)$", std::regex::icase);
	static const std::regex ref ("FLAG\\s+(\\d+)|\\$(\\d+)|%([A-Za-z_][A-Za-z0-9_]*)", std::regex::icase);
	static const std::regex target ("^\\s*(?:GET\\s+ITEM\\s+SET\\s+|(?:SET|INC|DEC|ADD|SUB)\\s+)?(?:FLAG\\s+\\d|\\$\\d|%[A-Za-z_])", std::regex::icase);
	static const std::regex getItem ("^\\s*GET\\s+ITEM", std::regex::icase);
	for (size_t i = 0; i < pg.a.lines.size (); i ++) {
		std::string t = lineText ((int) i);
		std::smatch m;
		if (std::regex_search (t, m, named)) { int n = std::stoi (m [1]); if (!names.count (n)) names [n] = m [2]; }
		const SLine &L = pg.a.lines [i];
		if (L.kind != L_IF && L.kind != L_COMMAND) continue;
		std::string code = codeOf (t, 0, (int) t.size ());
		// strings out
		static const std::regex str ("\"[^\"]*\"");
		code = std::regex_replace (code, str, "\"\"");
		int setFlag = -1;
		auto flagOf = [&] (const std::smatch &mm, int a) {
			if (mm [a].matched) return std::stoi (mm [a]);
			if (mm [a + 1].matched) return std::stoi (mm [a + 1]);
			std::string al = upper (mm [a + 2]);
			auto it = aliases.find (al);
			if (it == aliases.end ()) {
				int n = 0;
				for (auto &x : aliases) pinned.insert (x.second);
				while (pinned.count (n)) n ++;
				aliases [al] = n;
				pinned.insert (n);
				names.emplace (n, "%" + mm [a + 2].str ());
				return n;
			}
			return it->second;
		};
		bool first = true;
		if (L.kind == L_COMMAND && std::regex_search (code, m, target)) setFlag = 0;
		for (std::sregex_iterator it (code.begin (), code.end (), ref), e; it != e; ++ it) {
			int f = flagOf (*it, 1);
			bool s = setFlag == 0 && first;
			flags [f].push_back ({(int) i, s});
			first = false;
		}
		if (L.kind == L_COMMAND && std::regex_search (code, getItem)) flags [itemSlot].push_back ({(int) i, true});
	}
	auto add = [&] (const std::string &label, const std::vector<Use> &u, const std::string &warn) {
		std::vector<int> ls;
		for (auto &x : u) ls.push_back (x.line);
		pg.uses.push_back (ls);
		std::string l = (warn.empty () ? "@." : "@C1@.") + label + (warn.empty () ? "" : "  - " + warn);
		pg.flags->add (l.c_str (), (void *) (intptr_t) pg.uses.size ());
	};
	pg.flags->add (tr ("@bClick: next place it is used"));
	for (auto &f : flags) {
		int sets = 0, reads = 0;
		for (auto &u : f.second) (u.set ? sets : reads) ++;
		std::string name = names.count (f.first) ? names [f.first] : "";
		std::string label = "$" + std::to_string (f.first) + (name.empty () ? "" : " " + name) +
			tr (": set ") + std::to_string (sets) + tr (", read ") + std::to_string (reads);
		std::string warn;
		if (f.first >= pg.c.maxFlags) warn = tr ("over MAX_FLAGS (") + std::to_string (pg.c.maxFlags) + ")";
		else if (!sets) warn = tr ("read, never set");
		else if (!reads) warn = tr ("set, never read");
		add (label, f.second, warn);
	}
	if (flags.empty ()) pg.flags->add (tr ("@i    (none)"));
	pg.flags->topline (top);
}

static void flagsClick (Fl_Widget *, void *) {
	int v = pg.flags->value ();
	intptr_t k = (intptr_t) pg.flags->data (v);
	if (k <= 0 || k > (intptr_t) pg.uses.size ()) return;
	auto &ls = pg.uses [k - 1];
	if (ls.empty ()) return;
	int cur = pg.ed->curLine (), to = ls [0];
	for (int l : ls) if (l > cur) { to = l; break; }
	pg.ed->gotoLine (to);
}

// --- Analysis (after typing) ------------------------------------------------------------------------

static void analyseLater (void *gen) {
	if ((intptr_t) gen != pg.gen || !pg.on) return;
	fillOutline ();
	fillFlags ();
	updateScreen ();
}

static void pageAnalyse () {
	if (!pg.on) return;
	std::string t = bufText ();
	analyse (t, *pg.g, pg.a);
	pg.style->text (pg.a.styles.c_str ());
	pg.ed->redraw ();
	Fl::remove_timeout (analyseLater);
	Fl::add_timeout (0.3, analyseLater, (void *) (intptr_t) pg.gen);
}

// The grammar is here: the page (if it is open) knows the language now
static void grammarArrived () {
	if (!pg.on || !pg.status) return;
	pg.g = &grammar.g;
	if (pg.g->ok) { pg.status->copy_label (tr ("Ctrl+Space: complete")); pg.status->labelcolor (FL_FOREGROUND_COLOR); }
	else { pg.status->copy_label (pg.g->err.c_str ()); pg.status->labelcolor (FL_RED); }
	pg.status->redraw ();
	pageAnalyse ();
	fillOutline ();
	fillFlags ();
}

static void bufModified (int, int nIns, int nDel, int, const char *, void *) {
	if (doc.loading && !pg.on) return;
	if (!doc.loading && (nIns || nDel)) docSetDirty (true);
	if (pg.on && (nIns || nDel)) {
		pageAnalyse ();
		pg.errLines.clear ();
		if (pg.pop && pg.pop->Fl_Widget::visible () && doc.loading) popHide ();
	}
}

// The cursor moved; the file changed outside
static void tick (void *gen) {
	if ((intptr_t) gen != pg.gen || !pg.on) return;
	int p = pg.ed->insert_position ();
	if (p != pg.lastPos) {
		bool lineChanged = pg.lastPos < 0 || pg.a.lineOf (p) != pg.a.lineOf (pg.lastPos);
		pg.lastPos = p;
		if (lineChanged) updateScreen ();
	}
	static int n = 0;
	if (++ n % 10 == 0 && !doc.path.empty ()) {
		auto mt = mtimeOf (doc.path);
		if (mt != doc.mtime && mt != fs::file_time_type {}) {
			doc.mtime = mt;
			if (!doc.dirty || fl_choice (tr ("%s has changed on the disk. Read it again (and lose the changes made here)?"),
				tr ("Keep mine"), tr ("Read it"), nullptr, pg.c.relName.c_str ()) == 1) {
				int ln = pg.ed->curLine ();
				docLoad (doc.path);
				pg.ed->gotoLine (std::min (ln, (int) pg.a.lines.size () - 1), false);
				setStatus (tr ("Read again: it changed on the disk."));
			}
		}
	}
	Fl::repeat_timeout (0.2, tick, gen);
}

// --- The check (msc4, in the background) ---------------------------------------------------------------

static void runCheck () {
	if (!pg.on || pg.proc.running ()) return;
	fs::path tmp = fs::temp_directory_path () / "churrera81_check";
	std::error_code ec;
	fs::create_directories (tmp, ec);
	writeText (S (tmp / "script.spt"), bufText ());
	std::vector<std::string> argv = {mscExe (pg.c.toolsDir), "in=script.spt", "v=3", "target=zx81", "interpreter=msc.h", "text=text.bin"};
	auto out = std::make_shared<std::string> ();
	int gen = pg.gen;
	pg.proc.onOutput = [out] (const std::string &s) { *out += s; };
	pg.proc.onExit = [out, gen] (int code) {
		if (gen != pg.gen || !pg.on) return;
		pg.msgs->clear ();
		pg.errLines.clear ();
		static const std::regex lineNo ("(?:line |@ )(\\d+)", std::regex::icase);
		std::istringstream is (*out);
		std::string l;
		int errs = 0;
		while (std::getline (is, l)) {
			if (!l.empty () && l.back () == '\r') l.pop_back ();
			if (l.find ("ERROR") == std::string::npos && l.find ("rror") == std::string::npos && l.find ("Nameless sub") == std::string::npos) continue;
			if (l.find ("ERROR(S) FOUND") != std::string::npos || l.find ("NOT writing") != std::string::npos) continue;
			std::smatch m;
			int ln = std::regex_search (l, m, lineNo) ? std::stoi (m [1]) : 0;
			if (ln > 0) pg.errLines.insert (ln - 1);
			size_t k = l.find ("ERROR: ");
			std::string msg = k != std::string::npos ? l.substr (k + 7) : l;
			static const std::regex atLine ("\\s*(?:@?\\s*(?:at\\s+)?line|@)\\s+\\d+\\s*:?", std::regex::icase);
			msg = std::regex_replace (msg, atLine, ": ");
			while (!msg.empty () && (msg.back () == ' ' || msg.back () == ':')) msg.pop_back ();
			pg.msgs->add (("@C1@." + (ln > 0 ? tr ("line ") + std::to_string (ln) + ": " : std::string ()) + msg).c_str (), (void *) (intptr_t) ln);
			errs ++;
		}
		if (code == 0 && !errs) {
			static const std::regex wrote ("Wrote (\\d+) bytes");
			int bytes = 0;
			for (std::sregex_iterator it (out->begin (), out->end (), wrote), e; it != e; ++ it) bytes += std::stoi ((*it) [1]);
			pg.msgs->add ((tr ("@.No errors: ") + std::to_string (bytes) + tr (" bytes, with its texts and without the interpreter")).c_str ());
			setStatus (tr ("msc4: no errors"), pg.c.dark ? fl_rgb_color (120, 220, 120) : fl_rgb_color (0, 120, 0));
		} else {
			if (!errs) pg.msgs->add ((tr ("@C1@.msc4 failed: ") + *out).c_str ());
			setStatus (tr ("msc4: ") + std::to_string (std::max (1, errs)) + tr (" error(s)"), FL_RED);
		}
		pg.ed->redraw ();
		std::error_code ec2;
		fs::remove_all (fs::temp_directory_path () / "churrera81_check", ec2);
	};
	std::string err;
	setStatus (tr ("Checking..."));
	if (!pg.proc.start (argv, S (tmp), {}, err)) setStatus (tr ("Can't run msc4: ") + err, FL_RED);
}

// --- Building the page ---------------------------------------------------------------------------------

void scriptPageClosed () {
	if (!pg.on) return;
	if (pg.ed) { doc.cursor = pg.ed->insert_position (); doc.topLine = pg.ed->scroll_row (); }
	pg.on = false;
	pg.gen ++;
	Fl::remove_timeout (tick);
	Fl::remove_timeout (analyseLater);
	pg.ed = nullptr; pg.msgs = pg.outline = pg.flags = nullptr; pg.pop = nullptr;
	pg.status = pg.scrInfo = pg.hover = nullptr; pg.scrPick = nullptr; pg.screen = nullptr; pg.tiles = nullptr;
	// (the widgets are gone; the style buffer was the editor's)
	pg.style = nullptr;
}

void scriptGoto (int line) { if (pg.on && pg.ed) pg.ed->gotoLine (std::max (0, std::min (line, (int) pg.a.lines.size ()) - 1)); }

void scriptPageCreate (const ScriptContext &c, int X, int Y, int W, int H) {
	scriptPageClosed ();
	pg.c = c;
	pg.gen ++;
	pg.g = &grammarFor (c.toolsDir);
	if (!doc.buf) {
		doc.buf = new Fl_Text_Buffer ();
		doc.buf->tab_distance (4);
		doc.buf->add_modify_callback (bufModified, nullptr);
	}
	doc.onDirtyChange = c.onDirtyChange;
	if (doc.path != c.scriptFile) docLoad (c.scriptFile);
	else if (!doc.dirty && mtimeOf (c.scriptFile) != doc.mtime) docLoad (c.scriptFile);
	pg.mapOk = c.map.screens () > 0;
	pg.errLines.clear ();
	pg.screenChosen = false;
	pg.lastPos = -1;

	// The top line: the file, the buttons, the state
	int y = Y;
	Fl_Group *top = new Fl_Group (X, y, W, 28);
	Fl_Box *t = new Fl_Box (X, y, 200, 28);
	t->copy_label (c.relName.c_str ());
	t->labelfont (FL_HELVETICA_BOLD);
	t->align (FL_ALIGN_INSIDE | FL_ALIGN_LEFT);
	int bx = X + 205;
	Fl_Button *bs = new Fl_Button (bx, y + 1, 70, 26, tr ("Save"));
	bs->tooltip (tr ("Save the script (Ctrl+S saves everything, and building does it too)"));
	bs->callback ([] (Fl_Widget *, void *) {
		std::string e;
		if (!scriptSave (e)) fl_alert ("%s", e.c_str ());
		else setStatus (tr ("Saved."));
	});
	bx += fitWidth (bs) + 6;
	Fl_Button *bc = new Fl_Button (bx, y + 1, 110, 26, tr ("Check"));
	bc->tooltip (tr ("Compile it with msc4 to find its errors (Ctrl+F7). It runs in the background."));
	bc->callback ([] (Fl_Widget *, void *) { runCheck (); });
	bx += fitWidth (bc) + 6;
	pg.status = new Fl_Box (bx, y, X + W - bx, 28);
	pg.status->align (FL_ALIGN_INSIDE | FL_ALIGN_LEFT | FL_ALIGN_CLIP);
	pg.status->labelsize (13);
	if (grammar.loading) pg.status->copy_label (tr ("Loading the language..."));
	else if (!pg.g->ok) { pg.status->copy_label (pg.g->err.c_str ()); pg.status->labelcolor (FL_RED); }
	else pg.status->copy_label (tr ("Ctrl+Space: complete"));
	pg.status->tooltip (tr ("Ctrl+Space: complete. Ctrl+PgUp / PgDn: the clause before / after (with Shift: the section). Ctrl+F7: check."));
	top->resizable (pg.status);
	top->end ();
	y += 32;

	// Editor (and the check's messages) | screen, tileset, outline and flags
	int H2 = Y + H - y;
	int rw = std::max (300, W * 42 / 100), lw = W - rw;
	ScaleTile *tile = new ScaleTile (X, y, W, H2, "script");
	ScaleTile *left = new ScaleTile (X, y, lw, H2, "script_left");
	int mh = 70;
	Pane *pe = new Pane (X, y, lw, H2 - mh, true, true);
	pg.ed = new ScriptText (X, y, lw - GRIP, H2 - mh - GRIP);
	pg.style = new Fl_Text_Buffer ();
	pg.ed->buffer (doc.buf);
	makeStyles (c);
	pg.ed->highlight_data (pg.style, styleTable, sizeof styleTable / sizeof styleTable [0], 'A', nullptr, nullptr);
	pg.ed->textfont (c.font);
	pg.ed->textsize (c.fontSize);
	pg.ed->cursor_color (c.dark ? fl_rgb_color (240, 240, 240) : FL_BLACK);
	pg.ed->linenumber_bgcolor (c.dark ? fl_rgb_color (40, 40, 44) : fl_rgb_color (228, 228, 228));
	pg.ed->linenumber_fgcolor (c.dark ? fl_rgb_color (140, 140, 140) : fl_rgb_color (110, 110, 110));
	pg.ed->linenumber_font (c.font);
	pg.ed->linenumber_width (GUTTER);
	pg.ed->linenumber_align (FL_ALIGN_LEFT);
	pg.ed->linenumber_size (12);
	pg.ed->linenumber_format ("%d");
	pg.ed->cursor_style (Fl_Text_Display::SIMPLE_CURSOR);
	pe->resizable (pg.ed);
	pe->end ();
	Pane *pm = new Pane (X, y + H2 - mh, lw, mh, false, true);
	pg.msgs = new Fl_Hold_Browser (X, y + H2 - mh, lw - GRIP, mh);
	pg.msgs->textsize (13);
	pg.msgs->add (tr ("@i@.Check (Ctrl+F7): msc4's errors come here (click one: its line)."));
	pg.msgs->callback ([] (Fl_Widget *, void *) {
		int ln = (int) (intptr_t) pg.msgs->data (pg.msgs->value ());
		if (ln > 0) pg.ed->gotoLine (ln - 1);
	});
	pm->resizable (pg.msgs);
	pm->end ();
	left->end ();
	left->init_size_range (100, 40);

	ScaleTile *right = new ScaleTile (X + lw, y, rw, H2, "script_right");
	int x2 = X + lw;

	// The tileset: as many in a row as fit
	int count = (int) c.map.pixels.size (), cols = std::max (1, std::min (count, (rw - 16) / 33)), lines = (count + cols - 1) / std::max (1, cols);
	int th = (count ? lines * 33 + 8 + 20 : 30) + GRIP;
	Pane *tg = new Pane (x2, y, rw, th, true, false);
	if (count) {
		int iw = cols * 32, ih = lines * 32;
		std::vector<unsigned char> rgb ((size_t) iw * ih * 3, 60);
		for (int n = 0; n < count; n ++) for (int k = 0; k < 1024; k ++) {
			unsigned char *o = &rgb [((size_t) (n / cols * 32 + k / 32) * iw + n % cols * 32 + k % 32) * 3];
			o [0] = o [1] = o [2] = c.map.pixels [n][k] ? 0 : 255;
		}
		pg.tiles = new TileView (x2 + 4, y, std::min (rw - 8, cols * 33 + 8), th - 20 - GRIP);
		pg.tiles->setImage (rgb, iw, ih, 32, 1);
		pg.tiles->canDrag = false;
		pg.tiles->behs = c.map.behs;
		pg.tiles->behs.resize (count);
		pg.tiles->onSelect = [] (int t) {
			if (t >= (int) pg.c.map.pixels.size ()) { pg.tiles->selected = -1; pg.tiles->redraw (); return; }
			// In a block of DECOS, the tile to paint with; elsewhere, its number
			if (inDecoBlock ()) setStatus (tr ("Painting with tile ") + std::to_string (t) + tr (": click or drag on the room (right: remove)"));
			else insertText (std::to_string (t));
		};
		Fl_Box *tl = new Fl_Box (x2 + 4, y + th - 20 - GRIP, rw - 8, 20, tr ("Click a tile: its number goes into the script. In red, its behaviour"));
		tl->labelsize (12);
		tl->align (FL_ALIGN_INSIDE | FL_ALIGN_LEFT | FL_ALIGN_CLIP);
		Fl_Box *rz = new Fl_Box (x2 + rw - 2, y, 1, 1);
		tg->resizable (rz);
	} else new Fl_Box (x2 + 4, y, rw - 8, th - GRIP, tr ("No tiles"));
	tg->end ();

	// The room, which is tall, and on its right the outline and the flags
	int ry = y + th, rh = H2 - th, sw = rw * 55 / 100;
	Pane *sg = new Pane (x2, ry, sw, rh, false, true);
	pg.scrPick = new Fl_Spinner (x2 + 46, ry + 3, 52, 24, tr ("Room"));
	pg.scrPick->range (0, std::max (0, pg.mapOk ? c.map.screens () - 1 : 0));
	pg.scrPick->step (1);
	pg.scrPick->value (0);
	pg.scrPick->callback ([] (Fl_Widget *, void *) { pg.screenChosen = true; updateScreen (); });
	pg.scrInfo = new Fl_Box (x2 + 102, ry + 3, sw - 106 - GRIP, 24);
	pg.scrInfo->align (FL_ALIGN_INSIDE | FL_ALIGN_LEFT | FL_ALIGN_CLIP);
	pg.scrInfo->labelsize (12);
	pg.screen = new ScreenView (x2 + 4, ry + 30, sw - 4 - GRIP, rh - 30 - 40);
	pg.hover = new Fl_Box (x2 + 4, ry + rh - 38, sw - 4 - GRIP, 36);
	pg.hover->align (FL_ALIGN_INSIDE | FL_ALIGN_LEFT | FL_ALIGN_WRAP | FL_ALIGN_CLIP);
	pg.hover->labelsize (12);
	pg.hover->label (tr ("Click a tile: its x, y goes into the script."));
	pg.screen->onClick = [] (int tx, int ty) { insertCoords (tx, ty); };
	pg.screen->painting = [] { return inDecoBlock (); };
	pg.screen->onPaint = [] (int tx, int ty, bool rm) { paintDeco (tx, ty, rm); };
	pg.screen->onHover = [] (int tx, int ty) {
		if (tx < 0) { pg.hover->label (tr ("Click a tile: its x, y goes into the script.")); pg.hover->redraw (); return; }
		int t = pg.screen->tileIn (tx, ty), b = pg.c.map.behOf (t);
		std::string l = std::to_string (tx) + ", " + std::to_string (ty) + tr (" (characters ") + std::to_string (tx * 4) + ", " + std::to_string (ty * 4) +
			tr (")\nTile ") + std::to_string (t) + ": " + behNames (b);
		pg.hover->copy_label (l.c_str ());
		pg.hover->redraw ();
	};
	sg->resizable (pg.screen);
	sg->end ();

	// Outline | flags
	int oy = ry, oh = rh, x3 = x2 + sw, w3 = rw - sw;
	// (in a pane: Fl_Tabs doesn't paint the strip right of its tabs)
	Pane *pt = new Pane (x3, oy, w3, oh, false, false);
	Fl_Tabs *tabs = new Fl_Tabs (x3, oy, w3, oh);
	{
		Fl_Group *g1 = new Fl_Group (x3, oy + 24, w3, oh - 24, tr ("Outline"));
		pg.outline = new Fl_Hold_Browser (x3 + 2, oy + 26, w3 - 4, oh - 28);
		pg.outline->textsize (12);
		pg.outline->callback ([] (Fl_Widget *, void *) {
			int ln = (int) (intptr_t) pg.outline->data (pg.outline->value ());
			if (ln > 0) pg.ed->gotoLine (ln - 1);
		});
		g1->end ();
		Fl_Group *g2 = new Fl_Group (x3, oy + 24, w3, oh - 24, tr ("Flags"));
		pg.flags = new Fl_Hold_Browser (x3 + 2, oy + 26, w3 - 4, oh - 28);
		pg.flags->textsize (12);
		pg.flags->callback (flagsClick);
		g2->end ();
		tabs->resizable (g1);			// (the tabs keep their height)
	}
	tabs->end ();
	pt->resizable (tabs);
	pt->end ();
	right->end ();
	right->init_size_range (100, 60);
	right->size_range (tg, 100, th);			// the tiles, whole
	right->fixedH.push_back (tg);
	tile->end ();
	tile->init_size_range (200, 100);
	// When the window changes size, the panes do (the top line keeps its height)
	if (tile->parent ()) tile->parent ()->resizable (tile);
	// The borders where the user left them (the last time)
	tile->restore ();
	left->restore ();
	right->restore ();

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
	pageAnalyse ();
	fillOutline ();
	fillFlags ();
	updateScreen ();
	Fl::add_timeout (0.2, tick, (void *) (intptr_t) pg.gen);
	pg.ed->insert_position (std::min (doc.cursor, doc.buf->length ()));
	pg.ed->scroll (doc.topLine, 0);
	updateScreen ();
	pg.ed->take_focus ();
}
