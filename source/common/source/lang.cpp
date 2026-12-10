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

#include "lang.h"
#include "globals.h"
#include "sdk_defs.h"
#include "shellui.h"
#include "system.h"
#include "system_includes.h"

#include "lang_tables.inc"

namespace {
std::atomic<uint8_t> active_language{0};

unsigned detect_system_language() {
  int sys_lang = -1;

#ifdef __ORBIS__
  if (!sceSystemServiceParamGetInt)
    return 0;
#endif

  if (sceSystemServiceParamGetInt(SYSTEM_SERVICE_PARAM_ID_LANG, &sys_lang) != 0)
    return 0;

  for (unsigned i = 0; i < LANG_COUNT; ++i) {
    for (size_t j = 0; j < lang_entries[i].system_id_count; ++j) {
      if (lang_entries[i].system_ids[j] == sys_lang)
        return i;
    }
  }

  return 0;
}

std::string format_va(const char *fmt, va_list args) {
  char buffer[1024];

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wformat-nonliteral"
  vsnprintf(buffer, sizeof(buffer), fmt, args);
#pragma clang diagnostic pop

  return buffer;
}
} // namespace

void lang_sync(unsigned choice) {
  unsigned resolved = 0;

  if (choice == LANG_AUTO)
    resolved = detect_system_language();
  else if (choice <= LANG_COUNT)
    resolved = choice - 1;

  active_language.store(static_cast<uint8_t>(resolved),
                        std::memory_order_release);
}

unsigned lang_current() {
  unsigned idx = active_language.load(std::memory_order_acquire);

  return idx < LANG_COUNT ? idx : 0;
}

const char *lang_code() { return lang_entries[lang_current()].code; }

unsigned lang_count() { return LANG_COUNT; }

lang_info lang_meta(unsigned index) {
  const lang_meta_entry &entry = lang_entries[index < LANG_COUNT ? index : 0];

  return {entry.code, entry.name};
}

const char *tr(lang_key key) {
  const size_t idx = static_cast<size_t>(key);

  if (idx == 0 || idx >= static_cast<size_t>(lang_key::count))
    return "";

  return lang_table[lang_current()][idx];
}

std::string tr_fmt(lang_key key, ...) {
  const char *fmt = tr(key);
  va_list args;

  va_start(args, key);
  std::string out = format_va(fmt, args);
  va_end(args);

  return out;
}

int notify_tr(lang_key key) { return notify("%s", tr(key)); }

int notify_tr_fmt(lang_key key, ...) {
  const char *fmt = tr(key);
  va_list args;

  va_start(args, key);
  std::string text = format_va(fmt, args);
  va_end(args);

  return notify("%s", text.c_str());
}

size_t utf8_codepoints(const char *text) {
  if (!text)
    return 0;

  size_t count = 0;

  for (const unsigned char *p = reinterpret_cast<const unsigned char *>(text);
       *p; ++p) {
    if ((*p & 0xC0) != 0x80)
      ++count;
  }

  return count;
}
