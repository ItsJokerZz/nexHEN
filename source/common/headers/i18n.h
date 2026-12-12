/*
Copyright (C) 2026 ItsJokerZz

This program is free software; you can redistribute it and/or modify it
under the terms of the GNU General Public License as published by the
Free Software Foundation; either version 3, or (at your option) any
later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; see the file COPYING. If not, see
<http://www.gnu.org/licenses/>.
*/

#pragma once

#include <initializer_list>
#include <string>

// Interface languages. English is the source language: every string in the
// code is written in English and is its own translation key. Other languages
// come from gettext catalogues in source/common/assets/lang/<code>.po that are
// built into the binary. A string missing from a catalogue stays in English.

enum class Language : unsigned {
  English = 0,
  Arabic = 1,
};

inline constexpr unsigned kLanguageCount = 2;

// Values of the "language" key in config.ini, in the order the toolbox lists
// them. Auto follows the console's system language and falls back to English
// when nexHEN has no translation for it.
#define LANGUAGE_CHOICE_AUTO 0u
#define LANGUAGE_CHOICE_ENGLISH 1u
#define LANGUAGE_CHOICE_ARABIC 2u
#define LANGUAGE_CHOICES 3u

struct LanguageInfo {
  const char *code;
  const char *english_name;
  const char *native_name;
  bool right_to_left;
};

const LanguageInfo &language_info(Language language);

// The console's system language, or English when nexHEN has no translation
// for it or the system call is not available.
Language system_language();

// The language a config.ini choice resolves to.
Language language_for_choice(unsigned choice);

// Where the language choice is read from. By default it is read from
// config.ini; ShellUI points this at its own copy of the setting.
using language_choice_source = unsigned (*)();
void set_language_source(language_choice_source source);

// The language in use. It is re-read at most once a second, so a change made
// in the toolbox or in the console's settings shows up on the next screen.
Language current_language();
bool right_to_left();

// Forces the next current_language() call to read the choice again.
void refresh_language();

// Marks an English string for translation where it is defined, in a table or
// one branch of a condition, when tr() is applied to it somewhere else.
// tools/check_translations.py looks for these marks as well as tr() calls.
#define N_(text) (text)

// The translation of an English interface string, or the string itself.
// The returned pointer stays valid for the life of the process.
const char *tr(const char *english);
std::string tr(const std::string &english);

// Translates `english` and replaces {0}, {1}, ... with the given values, so
// that translators can move values to wherever their grammar needs them.
std::string tr_format(const char *english,
                      std::initializer_list<std::string> values);

// A count with its noun, such as "3 packages". Both forms use {0} for the
// number. Catalogues give every plural form their language has (Arabic has
// six) as msgid_plural entries keyed by `singular`.
std::string tr_count(unsigned long count, const char *singular,
                     const char *plural);

// True when both printf formats take the same arguments in the same order.
// Used to refuse a translated format that would read the wrong arguments.
bool same_printf_arguments(const char *a, const char *b);
