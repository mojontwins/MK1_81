// process.cpp - See process.h
// Copyleft 2026 The Mojon Twins

#include "process.h"
#include "i18n.h"

#include <FL/Fl.H>
#include <mutex>
#include <thread>

#ifdef _WIN32
#include <windows.h>
#else
#include <csignal>
#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

#ifdef _WIN32
static std::wstring W (const std::string &s) {
	if (s.empty ()) return L"";
	int n = MultiByteToWideChar (CP_UTF8, 0, s.data (), (int) s.size (), nullptr, 0);
	std::wstring w (n, 0);
	MultiByteToWideChar (CP_UTF8, 0, s.data (), (int) s.size (), &w [0], n);
	return w;
}
#endif

// --- Child -----------------------------------------------------------------------

bool Child::start (const std::string &exe, const std::vector<std::string> &args, const std::string &cwd, std::string &err) {
	err = tr ("can't run ") + exe;
#ifdef _WIN32
	std::wstring cmd = L"\"" + W (exe) + L"\"";
	for (auto &a : args) cmd += L" \"" + W (a) + L"\"";
	STARTUPINFOW si = {};
	si.cb = sizeof si;
	PROCESS_INFORMATION pi;
	if (!CreateProcessW (nullptr, &cmd [0], nullptr, nullptr, FALSE, 0, nullptr, cwd.empty () ? nullptr : W (cwd).c_str (), &si, &pi)) return false;
	CloseHandle (pi.hThread);
	if (handle) CloseHandle ((HANDLE) handle);
	handle = pi.hProcess;
#else
	// A pipe that closes when exec works. If it does not, something comes
	int p [2];
	if (pipe (p)) return false;
	pid_t n = fork ();
	if (n < 0) { close (p [0]); close (p [1]); return false; }
	if (n == 0) {
		close (p [0]);
		fcntl (p [1], F_SETFD, FD_CLOEXEC);
		setsid ();
		if (!cwd.empty () && chdir (cwd.c_str ())) _exit (126);
		std::vector<char *> v;
		v.push_back ((char *) exe.c_str ());
		for (auto &a : args) v.push_back ((char *) a.c_str ());
		v.push_back (nullptr);
		execvp (exe.c_str (), v.data ());
		if (write (p [1], "x", 1) < 0) _exit (126);
		_exit (127);
	}
	close (p [1]);
	char c;
	bool bad = read (p [0], &c, 1) == 1;
	close (p [0]);
	if (bad) { waitpid (n, nullptr, 0); return false; }
	pid = n;
#endif
	err.clear ();
	return true;
}

bool Child::running () {
#ifdef _WIN32
	return handle && WaitForSingleObject ((HANDLE) handle, 0) == WAIT_TIMEOUT;
#else
	if (pid > 0 && waitpid ((pid_t) pid, nullptr, WNOHANG) != 0) pid = -1;
	return pid > 0;
#endif
}

// --- Process ---------------------------------------------------------------------

struct Process::Impl {
	std::mutex m;
	std::string buffer;
	bool done = false;
	int code = 0;
	std::thread reader;
#ifdef _WIN32
	HANDLE proc = nullptr, out = nullptr, job = nullptr;
#else
	pid_t pid = -1;
	int fd = -1;
#endif
};

Process::~Process () {
	if (impl) {
		Fl::remove_timeout (poll, this);
#ifndef _WIN32
		if (running_ && impl->pid > 0) kill (-impl->pid, SIGTERM);
#else
		if (running_) TerminateJobObject (impl->job, 1);
#endif
		if (impl->reader.joinable ()) impl->reader.join ();
		delete impl;
	}
}

bool Process::start (const std::vector<std::string> &argv, const std::string &cwd,
		const std::vector<std::pair<std::string, std::string>> &env, std::string &err) {
	if (running_) { err = tr ("already running"); return false; }
	if (impl) {
		if (impl->reader.joinable ()) impl->reader.join ();
		delete impl;
	}
	impl = new Impl;

#ifdef _WIN32
	SECURITY_ATTRIBUTES sa = {sizeof sa, nullptr, TRUE};
	HANDLE rd, wr;
	if (!CreatePipe (&rd, &wr, &sa, 0)) { err = tr ("can't make a pipe"); return false; }
	SetHandleInformation (rd, HANDLE_FLAG_INHERIT, 0);
	for (auto &e : env) SetEnvironmentVariableW (W (e.first).c_str (), W (e.second).c_str ());
	std::wstring cmd;
	for (auto &a : argv) {
		if (!cmd.empty ()) cmd += L" ";
		cmd += L"\"" + W (a) + L"\"";
	}
	// cmd.exe /c needs the whole line quoted once more
	if (!argv.empty () && (argv [0] == "cmd.exe" || argv [0] == "cmd")) {
		std::wstring rest;
		for (size_t i = 2; i < argv.size (); i ++) rest += (i > 2 ? L" " : L"") + std::wstring (L"\"") + W (argv [i]) + L"\"";
		cmd = L"cmd.exe /c \"" + rest + L"\"";
	}
	STARTUPINFOW si = {};
	si.cb = sizeof si;
	si.dwFlags = STARTF_USESTDHANDLES;
	si.hStdOutput = wr; si.hStdError = wr;
	si.hStdInput = GetStdHandle (STD_INPUT_HANDLE);
	PROCESS_INFORMATION pi;
	// In a job, to stop it with all it runs
	impl->job = CreateJobObjectW (nullptr, nullptr);
	BOOL ok = CreateProcessW (nullptr, &cmd [0], nullptr, nullptr, TRUE, CREATE_NO_WINDOW | CREATE_SUSPENDED, nullptr,
		W (cwd).c_str (), &si, &pi);
	CloseHandle (wr);
	if (!ok) { CloseHandle (rd); err = tr ("can't run ") + (argv.empty () ? "" : argv [0]); return false; }
	AssignProcessToJobObject (impl->job, pi.hProcess);
	ResumeThread (pi.hThread);
	CloseHandle (pi.hThread);
	impl->proc = pi.hProcess;
	impl->out = rd;
	Impl *I = impl;
	impl->reader = std::thread ([I] () {
		char b [4096];
		DWORD n;
		while (ReadFile (I->out, b, sizeof b, &n, nullptr) && n) {
			std::lock_guard<std::mutex> g (I->m);
			I->buffer.append (b, n);
		}
		WaitForSingleObject (I->proc, INFINITE);
		DWORD c = 1;
		GetExitCodeProcess (I->proc, &c);
		CloseHandle (I->out);
		CloseHandle (I->proc);
		CloseHandle (I->job);
		std::lock_guard<std::mutex> g (I->m);
		I->code = (int) c;
		I->done = true;
	});
#else
	int p [2];
	if (pipe (p)) { err = tr ("can't make a pipe"); return false; }
	pid_t pid = fork ();
	if (pid < 0) { err = tr ("can't fork"); return false; }
	if (pid == 0) {
		setpgid (0, 0);				// To stop it with all it runs
		dup2 (p [1], 1);
		dup2 (p [1], 2);
		close (p [0]);
		close (p [1]);
		if (chdir (cwd.c_str ())) _exit (126);
		for (auto &e : env) setenv (e.first.c_str (), e.second.c_str (), 1);
		std::vector<char *> v;
		for (auto &a : argv) v.push_back ((char *) a.c_str ());
		v.push_back (nullptr);
		execvp (v [0], v.data ());
		_exit (127);
	}
	close (p [1]);
	impl->pid = pid;
	impl->fd = p [0];
	Impl *I = impl;
	impl->reader = std::thread ([I] () {
		char b [4096];
		ssize_t n;
		while ((n = read (I->fd, b, sizeof b)) > 0) {
			std::lock_guard<std::mutex> g (I->m);
			I->buffer.append (b, n);
		}
		close (I->fd);
		int st = 0;
		waitpid (I->pid, &st, 0);
		std::lock_guard<std::mutex> g (I->m);
		I->code = WIFEXITED (st) ? WEXITSTATUS (st) : 1;
		I->done = true;
	});
#endif
	running_ = true;
	Fl::add_timeout (0.05, poll, this);
	return true;
}

void Process::stop () {
	if (!running_ || !impl) return;
	{
		std::lock_guard<std::mutex> g (impl->m);
		if (impl->done) return;
	}
#ifndef _WIN32
	if (impl->pid > 0) kill (-impl->pid, SIGTERM);
#else
	TerminateJobObject (impl->job, 1);
#endif
}

void Process::poll (void *v) {
	Process *self = (Process *) v;
	std::string out;
	bool done;
	int code;
	{
		std::lock_guard<std::mutex> g (self->impl->m);
		out.swap (self->impl->buffer);
		done = self->impl->done;
		code = self->impl->code;
	}
	if (!out.empty () && self->onOutput) {
		// Windows line ends
		std::string clean;
		for (char c : out) if (c != '\r') clean += c;
		self->onOutput (clean);
	}
	if (done) {
		self->running_ = false;
		if (self->impl->reader.joinable ()) self->impl->reader.join ();
		if (self->onExit) self->onExit (code);
		return;
	}
	Fl::repeat_timeout (0.05, poll, v);
}
