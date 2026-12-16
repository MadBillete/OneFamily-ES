#pragma once
// OneFamily Companion - lightweight UI localization
// English strings in the source are the lookup keys. tr() returns the
// translation for the active language, or the original text when none exists.
#include <string>

enum AppLanguage {
    LANG_EN = 0,
    LANG_ES = 1
};

// Spanish by default; English when the PS4 system language is English (US/UK).
void lang_init();
void lang_set(AppLanguage lang);
AppLanguage lang_get();

// Translate an exact UI string (or a known "prefix + value" string). Never returns NULL.
const char* tr(const char* en);
std::string tr(const std::string& en);

// Converts UTF-8 text to the single-byte (Latin-1) encoding the glyph renderer expects.
std::string lang_to_render(const std::string& utf8);
