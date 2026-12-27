// i18n.h - The languages of the application: English, which is in the code, and
// Spanish, in i18n_es.cpp. What is not there stays in English: tests/i18n.py
// lists it
// Copyleft 2026 The Mojon Twins

#pragma once

#include <string>

const char *tr (const char *en);
std::string tr (const std::string &en);
// Of a menu or the tree: each part on its own
std::string trPath (const std::string &en);

void setLanguage (bool spanish);
bool inSpanish ();
