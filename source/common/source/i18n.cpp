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

#include "i18n.h"
#include "config.h"
#include "globals.h"
#include "sdk_defs.h"
#include "system.h"
#include "system_includes.h"

#include <cctype>
#include <ctime>

extern "C" const char _binary_ar_po_start[], _binary_ar_po_end[];

namespace {

constexpr LanguageInfo languages[kLanguageCount] = {
    {"en", "English", "English", false},
    {"ar", "Arabic", "\xd8\xa7\xd9\x84\xd8\xb9\xd8\xb1\xd8\xa8\xd9\x8a\xd8\xa9",
     true},
};

struct CatalogueSource {
  const char *start;
  const char *end;
};

const CatalogueSource catalogue_sources[kLanguageCount] = {
    {nullptr, nullptr},
    {_binary_ar_po_start, _binary_ar_po_end},
};

// One translated message. `forms` holds the plural forms of a msgid_plural
// entry, in the order the language's plural rule numbers them.
struct Entry {
  std::string english;
  std::string text;
  std::vector<std::string> forms;
};

using Catalogue = std::vector<Entry>;

std::atomic<const Catalogue *> catalogues[kLanguageCount];
std::atomic<language_choice_source> choice_source{nullptr};
std::atomic<unsigned> cached_language{~0u};
std::atomic<long> checked_at{0};

long monotonic_seconds() {
  struct timespec now {};

  if (clock_gettime(CLOCK_MONOTONIC, &now))
    return 0;

  return (long)now.tv_sec;
}

// The gettext plural rule of each language: which msgstr[n] a count uses.
unsigned plural_form(Language language, unsigned long n) {
  if (language == Language::Arabic) {
    const unsigned long hundreds = n % 100;

    return n == 0                           ? 0
           : n == 1                         ? 1
           : n == 2                         ? 2
           : hundreds >= 3 && hundreds <= 10 ? 3
           : hundreds >= 11                 ? 4
                                            : 5;
  }

  return n == 1 ? 0 : 1;
}

// gettext .po reader. It understands what translation tools write: comments,
// msgid, msgid_plural, msgstr and msgstr[n] with continued lines, and the
// "fuzzy" flag, whose entries gettext also ignores. Entries with a msgctxt
// are skipped, since nexHEN looks strings up by their English text alone.

bool quoted(const std::string &line, size_t at, std::string &out) {
  at = line.find('"', at);

  if (at == std::string::npos)
    return false;

  for (size_t i = at + 1; i < line.size(); ++i) {
    char c = line[i];

    if (c == '"')
      return true;

    if (c != '\\' || i + 1 >= line.size()) {
      out += c;
      continue;
    }

    switch (line[++i]) {
    case 'n':
      out += '\n';
      break;
    case 't':
      out += '\t';
      break;
    case 'r':
      out += '\r';
      break;
    default:
      out += line[i];
      break;
    }
  }

  return false;
}

std::string trimmed(const std::string &text) {
  size_t first = text.find_first_not_of(" \t\r");

  if (first == std::string::npos)
    return {};

  size_t last = text.find_last_not_of(" \t\r");

  return text.substr(first, last - first + 1);
}

Catalogue *parse_catalogue(const char *start, const char *end) {
  auto *catalogue = new Catalogue();

  if (!start || end <= start)
    return catalogue;

  enum { kNone, kContext, kId, kPlural, kText } field = kNone;
  std::string id, plural_id, text, ignored;
  std::vector<std::string> forms;
  bool fuzzy = false, context = false;
  std::string *target = nullptr;

  auto finish = [&]() {
    bool complete = !forms.empty();

    for (const std::string &form : forms)
      complete = complete && !form.empty();

    if (!id.empty() && !fuzzy && !context) {
      if (plural_id.empty() && !text.empty())
        catalogue->push_back({id, text, {}});
      else if (!plural_id.empty() && complete)
        catalogue->push_back({id, forms[0], forms});
    }

    id.clear();
    plural_id.clear();
    text.clear();
    forms.clear();
    fuzzy = context = false;
    field = kNone;
    target = nullptr;
  };

  const std::string source(start, (size_t)(end - start));
  size_t at = 0;

  if (source.compare(0, 3, "\xef\xbb\xbf") == 0)
    at = 3;

  while (at < source.size()) {
    size_t stop = source.find('\n', at);

    if (stop == std::string::npos)
      stop = source.size();

    const std::string line = trimmed(source.substr(at, stop - at));

    at = stop + 1;

    if (line.empty()) {
      if (field == kText)
        finish();
      continue;
    }

    if (line[0] == '#') {
      if (field == kText)
        finish();

      if (line.compare(0, 2, "#,") == 0 &&
          line.find("fuzzy") != std::string::npos)
        fuzzy = true;

      continue;
    }

    if (line.compare(0, 7, "msgctxt") == 0) {
      if (field == kText)
        finish();
      context = true;
      field = kContext;
      ignored.clear();
      target = &ignored;
      continue;
    }

    if (line.compare(0, 12, "msgid_plural") == 0) {
      field = kPlural;
      target = &plural_id;
      quoted(line, 12, plural_id);
      continue;
    }

    if (line.compare(0, 5, "msgid") == 0) {
      if (field == kText)
        finish();
      field = kId;
      target = &id;
      quoted(line, 5, id);
      continue;
    }

    if (line.compare(0, 7, "msgstr[") == 0) {
      const size_t index = strtoul(line.c_str() + 7, nullptr, 10);

      if (index >= 8) {
        target = &ignored;
        continue;
      }

      if (forms.size() <= index)
        forms.resize(index + 1);

      field = kText;
      target = &forms[index];
      quoted(line, line.find(']'), *target);
      continue;
    }

    if (line.compare(0, 6, "msgstr") == 0) {
      field = kText;
      target = &text;
      quoted(line, 6, text);
      continue;
    }

    if (line[0] == '"' && target)
      quoted(line, 0, *target);
  }

  finish();

  std::sort(catalogue->begin(), catalogue->end(),
            [](const Entry &a, const Entry &b) { return a.english < b.english; });

  return catalogue;
}

const Catalogue *catalogue_for(Language language) {
  const unsigned index = (unsigned)language;

  if (index >= kLanguageCount)
    return nullptr;

  const Catalogue *ready = catalogues[index].load(std::memory_order_acquire);

  if (ready)
    return ready;

  Catalogue *built = parse_catalogue(catalogue_sources[index].start,
                                     catalogue_sources[index].end);

  if (catalogues[index].compare_exchange_strong(ready, built,
                                                std::memory_order_acq_rel))
    return built;

  delete built;

  return ready;
}

unsigned config_choice() {
  if (!fsize(CONFIG_INI))
    return LANGUAGE_CHOICE_AUTO;

  int choice = config_integer("language", LANGUAGE_CHOICE_AUTO);

  return choice < 0 || (unsigned)choice >= LANGUAGE_CHOICES
             ? LANGUAGE_CHOICE_AUTO
             : (unsigned)choice;
}

const Entry *find_entry(const Catalogue &catalogue, const char *english) {
  size_t low = 0, high = catalogue.size();

  while (low < high) {
    size_t middle = low + (high - low) / 2;
    int order = strcmp(catalogue[middle].english.c_str(), english);

    if (order == 0)
      return &catalogue[middle];

    if (order < 0)
      low = middle + 1;
    else
      high = middle;
  }

  return nullptr;
}

std::string replace_values(const char *pattern,
                           std::initializer_list<std::string> values) {
  std::string out;

  for (const char *at = pattern; *at; ++at) {
    if (*at == '{' && isdigit((unsigned char)at[1]) && at[2] == '}') {
      size_t index = (size_t)(at[1] - '0');

      if (index < values.size()) {
        out += values.begin()[index];
        at += 2;
        continue;
      }
    }

    out += *at;
  }

  return out;
}

// One printf conversion: flags, width, precision, length and the conversion
// itself. Flags and widths may differ between languages, the rest may not.
bool next_argument(const char *&at, std::string &shape) {
  for (; *at; ++at) {
    if (*at != '%')
      continue;

    if (at[1] == '%') {
      ++at;
      continue;
    }

    ++at;
    shape.clear();

    while (*at && strchr("-+ #0'", *at))
      ++at;

    while (*at && (isdigit((unsigned char)*at) || *at == '*' || *at == '.')) {
      if (*at == '*')
        shape += '*';
      ++at;
    }

    while (*at && strchr("hljztqL", *at))
      shape += *at++;

    if (!*at)
      return false;

    shape += *at++;

    return true;
  }

  return false;
}

}

const LanguageInfo &language_info(Language language) {
  const unsigned index = (unsigned)language;

  return languages[index < kLanguageCount ? index : 0];
}

Language system_language() {
  int value = -1;

  if (sceSystemServiceParamGetInt &&
      !sceSystemServiceParamGetInt(SYSTEM_SERVICE_PARAM_ID_LANG, &value) &&
      value == SYSTEM_PARAM_LANG_ARABIC)
    return Language::Arabic;

  return Language::English;
}

Language language_for_choice(unsigned choice) {
  switch (choice) {
  case LANGUAGE_CHOICE_ENGLISH:
    return Language::English;

  case LANGUAGE_CHOICE_ARABIC:
    return Language::Arabic;

  default:
    return system_language();
  }
}

void set_language_source(language_choice_source source) {
  choice_source.store(source, std::memory_order_release);
  refresh_language();
}

void refresh_language() { checked_at.store(0, std::memory_order_release); }

Language current_language() {
  const long now = monotonic_seconds();
  unsigned language = cached_language.load(std::memory_order_acquire);
  const long checked = checked_at.load(std::memory_order_acquire);

  if (language < kLanguageCount && checked && now - checked < 1)
    return (Language)language;

  language_choice_source source =
      choice_source.load(std::memory_order_acquire);

  language = (unsigned)language_for_choice(source ? source() : config_choice());
  cached_language.store(language, std::memory_order_release);
  checked_at.store(now ? now : 1, std::memory_order_release);

  return (Language)language;
}

bool right_to_left() { return language_info(current_language()).right_to_left; }

const char *tr(const char *english) {
  if (!english || !*english)
    return english;

  const Language language = current_language();

  if (language == Language::English)
    return english;

  const Catalogue *catalogue = catalogue_for(language);
  const Entry *entry = catalogue ? find_entry(*catalogue, english) : nullptr;

  return entry ? entry->text.c_str() : english;
}

std::string tr(const std::string &english) { return tr(english.c_str()); }

std::string tr_format(const char *english,
                      std::initializer_list<std::string> values) {
  return replace_values(tr(english), values);
}

std::string tr_count(unsigned long count, const char *singular,
                     const char *plural) {
  const Language language = current_language();
  const char *pattern = count == 1 ? singular : plural;

  if (language != Language::English)
    if (const Catalogue *catalogue = catalogue_for(language))
      if (const Entry *entry = find_entry(*catalogue, singular)) {
        const unsigned form = plural_form(language, count);

        pattern = form < entry->forms.size() ? entry->forms[form].c_str()
                                             : entry->text.c_str();
      }

  return replace_values(pattern, {std::to_string(count)});
}

bool same_printf_arguments(const char *a, const char *b) {
  std::string left, right;

  for (;;) {
    bool more_left = next_argument(a, left);
    bool more_right = next_argument(b, right);

    if (more_left != more_right)
      return false;

    if (!more_left)
      return true;

    if (left != right)
      return false;
  }
}
