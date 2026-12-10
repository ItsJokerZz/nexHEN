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

#include "lang_keys.h"

#ifdef __cplusplus

#include <cstddef>
#include <string>

inline constexpr unsigned LANG_AUTO = 0;

struct lang_info {
  const char *code;
  const char *name;
};

void lang_sync(unsigned choice);
unsigned lang_current();
const char *lang_code();
unsigned lang_count();
lang_info lang_meta(unsigned index);

const char *tr(lang_key key);
std::string tr_fmt(lang_key key, ...);

int notify_tr(lang_key key);
int notify_tr_fmt(lang_key key, ...);

template <typename First, typename... Rest>
inline int notify_tr(lang_key key, First first, Rest... rest) {
  return notify_tr_fmt(key, first, rest...);
}

size_t utf8_codepoints(const char *text);

#endif
