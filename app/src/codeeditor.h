// codeeditor.h - The code editor: the engine's source (dev/) in the app
// Copyleft 2026 The Mojon Twins
//
// Two panes side by side, each with its tabs; a file open in both is the
// same text (what changes in one changes in the other). C with inline
// assembly highlighting, the code that config.h leaves out greyed, the
// Mojon Twins' indentation as you type (and Reindent), completion of the
// engine's names, go to definition, #if / #else / #endif and brace
// matching, find and replace, and the build's errors on their lines.
//
// config.h (the app's pages edit it) and what the build makes (rooms.h, msc.h)
// can be read here but not changed.
//
// The files stay open (and their changes) when the page is left: the app
// saves them with the configuration (codeSave) and forgets them when the
// project closes (codeForget).

#pragma once

#include <functional>
#include <string>
#include <vector>

struct CodeContext {
	std::string devDir;						// the project's dev/
	std::function<std::string ()> configText;	// config.h as the app has it (unsaved changes too)
	std::function<std::vector<std::string> ()> machineDefines;	// what the build defines for the machine (CPC...)
	// How it looks (the app's settings)
	bool dark = false;
	int font = 4, fontBold = 5, fontItalic = 6, fontSize = 14;	// FL_COURIER...
	// The page's options (the app keeps them; when functionList changes,
	// it makes the page again, later: not in the callback)
	bool autoIndent = true, functionList = false;
	std::function<void (bool autoIndent, bool functionList)> onOptions;
	std::function<void ()> onDirtyChange;	// the title shows "*"
	std::function<void (const std::string &rel)> onFileShown;	// the tree shows it
	std::string origDir;					// the version's dev/ (for "Changes")
	std::string gameName, versionName;
	std::function<void (const std::string &text)> onLog;	// find in files: the results, in the log
	std::function<void ()> onSaved;			// a file was saved (the tree marks your changes)
};

// The files the editor can open, relative to dev/ ("engine.h",
// "assets/mapa.h"): folders first
std::vector<std::string> codeFiles (const std::string &devDir);
// What the code editor can read but not change (and what isn't the engine,
// for codeChanges): config.h and what the build makes. Patterns relative to
// dev/, with * and ?; a folder is everything in it. By default: config.h,
// rooms.h and msc.h.
void codeSetGenerated (const std::vector<std::string> &patterns);
// The configuration file (relative to dev/): read only, and the app's
// (unsaved) text of it is used. By default config.h.
void codeSetConfig (const std::string &rel);
bool codeReadOnly (const std::string &rel);

// Fills the area with the editor (in the current group: call it between
// begin () and end ()). When the page's widgets are gone, call
// codePageClosed.
void codePageCreate (const CodeContext &c, int x, int y, int w, int h);
void codePageClosed ();
// Opens a file in the active pane (line: from 1; 0 keeps where it was)
void codeOpen (const std::string &rel, int line = 0);

bool codeDirty ();
std::vector<std::string> codeDirtyFiles ();
// Saves the files with changes; false (and err) if one can't be
bool codeSave (std::string &err);
// The project closes (or its dev/ is replaced): the files are forgotten
// (save them first)
void codeForget ();

// Your changes to the engine: dev/'s files against the version's (orig:
// versions/<id>/dev). config.h and assets/ are not the engine.
struct CodeChange { std::string rel; char what; };	// M changed, A only yours, D only the original's
std::vector<CodeChange> codeChanges (const std::string &devDir, const std::string &origDir);
// A unified diff (for patch -p1 in dev/): every file, or rel's
std::string codeDiff (const std::string &devDir, const std::string &origDir, const std::string &rel = "");
// A window with them: the files, each one's diff, Copy and Save
void codeShowChanges (const std::string &devDir, const std::string &origDir, const std::string &what,
	const std::string &saveName, std::function<void (const std::string &rel)> open = nullptr);

// The last build's errors (the files relative to dev/, lines from 1)
struct CodeError { std::string file; int line; std::string msg; };
void codeSetErrors (const std::vector<CodeError> &errors);
// An error in a line of the build's output ("sccz80:"engine.h" L:190
// Error:..."): false if it isn't one
bool codeParseError (const std::string &line, CodeError &e);
