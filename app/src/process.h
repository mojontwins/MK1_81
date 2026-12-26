// process.h - Running other programs (from Churrera)
// Copyleft 2026 The Mojon Twins

#pragma once

#include <functional>
#include <string>
#include <utility>
#include <vector>

// One that is left alone: it stays open when this program ends
class Child {
public:
	bool start (const std::string &exe, const std::vector<std::string> &args, const std::string &cwd, std::string &err);
	bool running ();
private:
	void *handle = nullptr;
	long pid = -1;
};

// One that runs in the background: what it writes, and the code it ends with,
// arrive to the main loop of FLTK
class Process {
public:
	std::function<void (const std::string &)> onOutput;
	std::function<void (int)> onExit;

	~Process ();
	bool start (const std::vector<std::string> &argv, const std::string &cwd,
		const std::vector<std::pair<std::string, std::string>> &env, std::string &err);
	bool running () const { return running_; }
	void stop ();						// onExit still comes

private:
	struct Impl;
	Impl *impl = nullptr;
	bool running_ = false;
	static void poll (void *self);
};
