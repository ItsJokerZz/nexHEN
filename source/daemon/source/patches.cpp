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

#include "config.h"
#include "daemon.h"
#include "errors.h"
#include "globals.h"
#include "log.h"
#include "process.h"
#include "shellui.h"
#include "system.h"
#include "system_includes.h"

#include "json.h"
#include "xml.h"
#include "zlib.h"

#include <algorithm>
#include <map>
#include <mutex>
#include <pthread.h>

namespace {

const struct {
  const char *name, *url, *folder, *archive;
} patch_sources[] = {
    {"illusionyy",
     "https://github.com/illusionyy/PS-Game-Patch/releases/latest/download/"
     "patch1.zip",
     "illusionyy/", nullptr},
    {"shadPS4", "https://github.com/shadps4-emu/ps4_cheats/archive/HEAD.zip",
     "shadPS4/", "PATCHES/"},
    {"NEO Enabler", "https://github.com/gasb07/NeoEnabler/archive/HEAD.zip",
     "NeoEnabler/", "xml/"},
};

static_assert(std::size(patch_sources) == SHELLUI_PATCH_SOURCES,
              "Patch sources must match the toolbox list");

constexpr uint32_t kProModeAttribute = 0x800000;

int download_source = 0;

using json = nlohmann::json;

struct patch_line {
  std::string type, address, value, offset, size, target;
};

struct game_patch {
  std::string key, title, name, note, author, app_ver, app_elf, image_base,
      needs;
  std::vector<std::string> ids;
  std::vector<patch_line> lines;
};

struct patch_target {
  pid_t pid;
  uintptr_t base;
  size_t size;
};

std::mutex patch_lock;
std::map<std::string, std::string> enabled_patches;
bool state_loaded = false;
std::atomic_bool download_running{false};
std::atomic_uint patch_revision{1};

std::string attribute(const XMLElement *element, const char *name) {
  const char *value = element->Attribute(name);

  return value ? value : "";
}

std::string lower(std::string text) {
  for (char &c : text)
    c = (char)tolower((unsigned char)c);

  return text;
}

std::string trimmed(const std::string &text) {
  const size_t start = text.find_first_not_of(" \t\r\n");
  const size_t end = text.find_last_not_of(" \t\r\n");

  return start == std::string::npos ? "" : text.substr(start, end - start + 1);
}

std::string one_line(std::string text) {
  for (char &c : text)
    if (c == '\t' || c == '\r' || c == '\n')
      c = ' ';

  return trimmed(text);
}

std::string patch_key(const std::string &tid, const game_patch &patch) {
  uint64_t hash = 0xcbf29ce484222325ull;

  for (const std::string *part :
       {&tid, &patch.title, &patch.name, &patch.app_ver, &patch.app_elf}) {
    for (unsigned char c : *part)
      hash = (hash ^ c) * 0x100000001b3ull;

    hash = (hash ^ 0x1f) * 0x100000001b3ull;
  }

  char key[17];

  snprintf(key, sizeof(key), "%016llx", (unsigned long long)hash);

  return key;
}

void add_patch(game_patch &&patch, const std::string &tid, bool named,
               std::vector<game_patch> &out) {
  if (patch.name.empty() || patch.lines.empty())
    return;

  if (!named &&
      std::find(patch.ids.begin(), patch.ids.end(), tid) == patch.ids.end())
    return;

  patch.key = patch_key(tid, patch);

  for (const game_patch &seen : out)
    if (seen.key == patch.key)
      return;

  out.push_back(std::move(patch));
}

void read_xml_patches(const std::string &path, const std::string &text,
                      const std::string &tid, bool named,
                      std::vector<game_patch> &out) {
  XMLDocument doc;

  if (doc.Parse(text.c_str(), text.size()) != XML_SUCCESS) {
    hen_log(WARN, "[Patches] %s is not valid XML", path.c_str());
    return;
  }

  const XMLElement *root = doc.FirstChildElement("Patch");
  const XMLElement *ids = root ? root->FirstChildElement("TitleID") : nullptr;
  std::vector<std::string> title_ids;

  for (const XMLElement *id = ids ? ids->FirstChildElement("ID") : nullptr; id;
       id = id->NextSiblingElement("ID"))
    if (id->GetText())
      title_ids.push_back(trimmed(id->GetText()));

  for (const XMLElement *meta = root ? root->FirstChildElement("Metadata")
                                     : nullptr;
       meta; meta = meta->NextSiblingElement("Metadata")) {
    game_patch patch;

    patch.title = attribute(meta, "Title");
    patch.name = attribute(meta, "Name");
    patch.note = attribute(meta, "Note");
    patch.author = attribute(meta, "Author");
    patch.app_ver = attribute(meta, "AppVer");
    patch.app_elf = attribute(meta, "AppElf");
    patch.image_base = attribute(meta, "ImageBase");
    patch.needs = lower(attribute(meta, "NeoRequires"));
    patch.ids = title_ids;

    const XMLElement *list = meta->FirstChildElement("PatchList");

    for (const XMLElement *line = list ? list->FirstChildElement("Line")
                                       : nullptr;
         line; line = line->NextSiblingElement("Line"))
      patch.lines.push_back(
          {attribute(line, "Type"), attribute(line, "Address"),
           attribute(line, "Value"), attribute(line, "Offset"),
           attribute(line, "Size"), attribute(line, "Target")});

    add_patch(std::move(patch), tid, named, out);
  }
}

std::string json_field(const json &node, const char *key) {
  const auto value = node.find(key);

  if (value == node.end())
    return "";

  if (value->is_string())
    return value->get<std::string>();

  return value->is_number_integer() ? std::to_string(value->get<int64_t>())
                                    : "";
}

void read_json_patches(const std::string &path, const std::string &text,
                       const std::string &tid, bool named,
                       std::vector<game_patch> &out) {
  const json root = json::parse(json_text(text), nullptr, false);
  const auto list = root.find("patch");

  if (root.is_discarded() || !root.is_object() || list == root.end() ||
      !list->is_array()) {
    hen_log(WARN, "[Patches] %s is not a patch JSON file", path.c_str());
    return;
  }

  for (const json &item : *list) {
    if (!item.is_object())
      continue;

    game_patch patch;

    patch.title = json_field(item, "title");
    patch.name = json_field(item, "name");
    patch.note = json_field(item, "note");
    patch.author = json_field(item, "author");
    patch.app_ver = json_field(item, "app_ver");
    patch.app_elf = json_field(item, "app_elf");
    patch.image_base = json_field(item, "image_base");

    const auto ids = item.find("app_titleid");

    if (ids != item.end() && ids->is_string())
      patch.ids.push_back(trimmed(ids->get<std::string>()));
    else if (ids != item.end() && ids->is_array())
      for (const json &id : *ids)
        if (id.is_string())
          patch.ids.push_back(trimmed(id.get<std::string>()));

    const auto lines = item.find("patch_list");

    if (lines != item.end() && lines->is_array())
      for (const json &line : *lines)
        if (line.is_object() && !json_field(line, "type").empty())
          patch.lines.push_back({json_field(line, "type"),
                                 json_field(line, "addr"),
                                 json_field(line, "value"), "", "", ""});

    add_patch(std::move(patch), tid, named, out);
  }
}

std::string yaml_uncommented(const std::string &line) {
  char quote = 0;

  for (size_t i = 0; i < line.size(); ++i) {
    const char c = line[i];

    if (quote == '"' && c == '\\') {
      ++i;
    } else if (quote) {
      if (c == quote)
        quote = 0;
    } else if (c == '"' || c == '\'') {
      quote = c;
    } else if (c == '#' && (!i || isspace((unsigned char)line[i - 1]))) {
      return line.substr(0, i);
    }
  }

  return line;
}

std::string yaml_scalar(const std::string &text) {
  const std::string value = trimmed(text);

  if (value.size() < 2 || (value[0] != '"' && value[0] != '\''))
    return value;

  std::string out;

  for (size_t i = 1; i < value.size(); ++i) {
    const char c = value[i];

    if (value[0] == '"' && c == '\\' && i + 1 < value.size()) {
      out += c;
      out += value[++i];
    } else if (c == value[0] && value[0] == '\'' && i + 1 < value.size() &&
               value[i + 1] == '\'') {
      out += c;
      ++i;
    } else if (c == value[0]) {
      break;
    } else {
      out += c;
    }
  }

  return out;
}

std::vector<std::string> yaml_list(const std::string &text) {
  std::string value = trimmed(text);
  std::vector<std::string> items;

  if (value.empty() || value[0] != '[')
    return {yaml_scalar(value)};

  const size_t close = value.rfind(']');

  value = value.substr(
      1, close == std::string::npos || !close ? std::string::npos : close - 1);

  char quote = 0;
  size_t start = 0;

  for (size_t i = 0; i <= value.size(); ++i) {
    const char c = i < value.size() ? value[i] : ',';

    if (quote == '"' && c == '\\') {
      ++i;
    } else if (quote) {
      if (c == quote)
        quote = 0;
    } else if (c == '"' || c == '\'') {
      quote = c;
    } else if (c == ',') {
      const std::string item = trimmed(value.substr(start, i - start));

      if (!item.empty())
        items.push_back(yaml_scalar(item));

      start = i + 1;
    }
  }

  return items;
}

void read_yaml_patches(const std::string &text, const std::string &tid,
                       bool named, std::vector<game_patch> &out) {
  std::map<std::string, std::string> anchors;
  game_patch patch;
  bool open = false;

  for (size_t pos = 0; pos < text.size();) {
    const size_t end = text.find('\n', pos);
    const std::string line = trimmed(yaml_uncommented(text.substr(
        pos, end == std::string::npos ? std::string::npos : end - pos)));

    pos = end == std::string::npos ? text.size() : end + 1;

    if (line.empty())
      continue;

    if (!line.compare(0, 8, "- patch:")) {
      if (open)
        add_patch(std::move(patch), tid, named, out);

      patch = {};
      open = true;
      continue;
    }

    if (!open)
      continue;

    if (line[0] == '-') {
      const std::vector<std::string> items = yaml_list(line.substr(1));

      if (items.size() >= 3)
        patch.lines.push_back({items[0], items[1], items[2], "", "", ""});

      continue;
    }

    const size_t colon = line.find(':');

    if (colon == std::string::npos)
      continue;

    const std::string key = trimmed(line.substr(0, colon));
    std::string value = trimmed(line.substr(colon + 1));

    if (!value.empty() && value[0] == '&') {
      const size_t space = value.find_first_of(" \t");
      const std::string name = value.substr(1, space - 1);

      value = space == std::string::npos ? "" : trimmed(value.substr(space));
      anchors[name] = value;
    } else if (!value.empty() && value[0] == '*') {
      value = anchors[value.substr(1)];
    }

    if (key == "app_titleid") {
      patch.ids = yaml_list(value);
      continue;
    }

    std::string *field = key == "title"        ? &patch.title
                         : key == "name"       ? &patch.name
                         : key == "note"       ? &patch.note
                         : key == "author"     ? &patch.author
                         : key == "app_ver"    ? &patch.app_ver
                         : key == "app_elf"    ? &patch.app_elf
                         : key == "image_base" ? &patch.image_base
                                               : nullptr;

    if (field)
      *field = yaml_scalar(value);
  }

  if (open)
    add_patch(std::move(patch), tid, named, out);
}

void read_patch_file(const std::string &path, const std::string &ext,
                     const std::string &tid, bool named,
                     std::vector<game_patch> &out) {
  const std::string text = read_text_file(path);

  if (text.empty() || (!named && text.find(tid) == std::string::npos))
    return;

  if (ext == "json")
    read_json_patches(path, text, tid, named, out);
  else if (ext == "yml" || ext == "yaml")
    read_yaml_patches(text, tid, named, out);
  else
    read_xml_patches(path, text, tid, named, out);
}

std::vector<game_patch> game_patches(const std::string &tid) {
  std::vector<game_patch> patches;

  if (!valid_title_id(tid))
    return patches;

  const int source = config_integer("patches.source");

  for (const std::string &path : storage_files("patches", 1)) {
    bool other_source = false;

    for (int s = 0; s < (int)std::size(patch_sources); ++s)
      if (s != source &&
          path.rfind(std::string(PATCHES_DIRECTORY) + patch_sources[s].folder,
                     0) == 0)
        other_source = true;

    if (other_source)
      continue;

    const std::string name = path.substr(path.rfind('/') + 1);
    const size_t dot = name.rfind('.');
    const std::string stem = name.substr(0, dot);
    const std::string ext =
        dot == std::string::npos ? "" : lower(name.substr(dot + 1));

    if (ext != "xml" && ext != "json" && ext != "yml" && ext != "yaml")
      continue;

    const bool named = lower(stem) == lower(tid);

    if (!named && valid_title_id(stem))
      continue;

    read_patch_file(path, ext, tid, named, patches);
  }

  return patches;
}

std::string title_version(const std::string &tid) {
  const std::string version = installed_version(tid);

  return version.empty() ? installed_version(tid, "external/") : version;
}

bool fits_version(const game_patch &patch, const std::string &version) {
  const std::vector<int> installed = version_parts(version);

  if (installed.empty())
    return true;

  for (size_t pos = 0; pos <= patch.app_ver.size();) {
    const size_t comma = patch.app_ver.find(',', pos);
    const std::string token = lower(trimmed(patch.app_ver.substr(
        pos, comma == std::string::npos ? std::string::npos : comma - pos)));

    if (token == "mask" || token == "all" ||
        (!token.empty() && version_parts(token) == installed))
      return true;

    if (comma == std::string::npos)
      break;

    pos = comma + 1;
  }

  return false;
}

bool fits_process(const game_patch &patch, const std::string &process) {
  if (patch.app_elf.empty() || process.empty())
    return true;

  const size_t length = std::min(patch.app_elf.size(), process.size());

  return lower(patch.app_elf.substr(0, length)) ==
         lower(process.substr(0, length));
}

void load_state() {
  if (state_loaded)
    return;

  state_loaded = true;

  const std::string text = read_text_file(PATCHES_STATE);

  for (size_t pos = 0; pos < text.size();) {
    const size_t end = text.find('\n', pos);
    const std::string line = text.substr(
        pos, end == std::string::npos ? std::string::npos : end - pos);

    pos = end == std::string::npos ? text.size() : end + 1;

    if (line.size() > 17 && line[16] == ' ')
      enabled_patches[line.substr(0, 16)] = line.substr(17);
  }
}

void save_state() {
  std::string text;

  for (const auto &[key, label] : enabled_patches)
    text += key + " " + label + "\n";

  hen_tmp_prepare();
  write_asset(PATCHES_STATE, (const uint8_t *)text.data(), text.size(), false);
}

int number_base(std::string &value) {
  value = trimmed(value);

  if (!value.empty() && (value[0] == '#' || value[0] == '$')) {
    value.erase(0, 1);
    return 16;
  }

  return value.size() > 2 && value[0] == '0' &&
                 (value[1] == 'x' || value[1] == 'X')
             ? 16
             : 10;
}

int hex_digit(char c) {
  return c >= '0' && c <= '9'   ? c - '0'
         : c >= 'a' && c <= 'f' ? c - 'a' + 10
         : c >= 'A' && c <= 'F' ? c - 'A' + 10
                                : -1;
}

bool hex_bytes(const std::string &text, std::vector<uint8_t> &out) {
  out.clear();

  for (size_t i = 0; i < text.size();) {
    if (isspace((unsigned char)text[i])) {
      ++i;
      continue;
    }

    if (i + 1 >= text.size())
      return false;

    const int high = hex_digit(text[i]), low = hex_digit(text[i + 1]);

    if (high < 0 || low < 0)
      return false;

    out.push_back((uint8_t)(high << 4 | low));
    i += 2;
  }

  return !out.empty();
}

bool mask_bytes(const std::string &text, std::vector<int> &out) {
  out.clear();

  for (size_t i = 0; i < text.size();) {
    if (isspace((unsigned char)text[i])) {
      ++i;
      continue;
    }

    if (text[i] == '?') {
      out.push_back(-1);
      i += i + 1 < text.size() && text[i + 1] == '?' ? 2 : 1;
      continue;
    }

    if (i + 1 >= text.size())
      return false;

    const int high = hex_digit(text[i]), low = hex_digit(text[i + 1]);

    if (high < 0 || low < 0)
      return false;

    out.push_back(high << 4 | low);
    i += 2;
  }

  return !out.empty();
}

std::string unescaped(const std::string &text) {
  std::string out;

  for (size_t i = 0; i < text.size(); ++i) {
    if (text[i] != '\\' || i + 1 >= text.size()) {
      out += text[i];
      continue;
    }

    const char c = text[++i];

    if (c == 'n')
      out += '\n';
    else if (c == 't')
      out += '\t';
    else if (c == 'r')
      out += '\r';
    else if (c == '0')
      out += '\0';
    else if (c == 'x' && i + 2 < text.size() && hex_digit(text[i + 1]) >= 0 &&
             hex_digit(text[i + 2]) >= 0) {
      out += (char)(hex_digit(text[i + 1]) << 4 | hex_digit(text[i + 2]));
      i += 2;
    } else
      out += c;
  }

  return out;
}

std::vector<uint8_t> utf16_bytes(const std::string &text) {
  std::vector<uint8_t> out;

  for (size_t i = 0; i < text.size();) {
    const unsigned char c = text[i];
    uint32_t point = c;
    size_t length = 1;

    if (c >= 0xf0 && i + 3 < text.size()) {
      point = (c & 0x07) << 18 | (text[i + 1] & 0x3f) << 12 |
              (text[i + 2] & 0x3f) << 6 | (text[i + 3] & 0x3f);
      length = 4;
    } else if (c >= 0xe0 && i + 2 < text.size()) {
      point =
          (c & 0x0f) << 12 | (text[i + 1] & 0x3f) << 6 | (text[i + 2] & 0x3f);
      length = 3;
    } else if (c >= 0xc0 && i + 1 < text.size()) {
      point = (c & 0x1f) << 6 | (text[i + 1] & 0x3f);
      length = 2;
    }

    i += length;

    if (point >= 0x10000) {
      point -= 0x10000;

      const uint16_t high = 0xd800 | (point >> 10),
                     low = 0xdc00 | (point & 0x3ff);

      out.insert(out.end(), {(uint8_t)high, (uint8_t)(high >> 8), (uint8_t)low,
                             (uint8_t)(low >> 8)});
    } else {
      out.insert(out.end(), {(uint8_t)point, (uint8_t)(point >> 8)});
    }
  }

  return out;
}

template <typename T> std::vector<uint8_t> raw_bytes(T value) {
  std::vector<uint8_t> out(sizeof(value));

  memcpy(out.data(), &value, sizeof(value));

  return out;
}

bool write_process(pid_t pid, uintptr_t address,
                   const std::vector<uint8_t> &bytes) {
  return write_patch(pid, address, bytes, true) == PATCH_DONE;
}

uintptr_t find_in_module(const patch_target &target,
                         const std::vector<int> &pattern) {
  constexpr size_t chunk = 0x10000;
  std::vector<uint8_t> buffer(chunk + pattern.size());

  for (size_t offset = 0; offset < target.size; offset += chunk) {
    const size_t wanted =
        std::min(chunk + pattern.size() - 1, target.size - offset);

    if (wanted < pattern.size() ||
        pt_copyout(target.pid, target.base + offset, buffer.data(), wanted))
      continue;

    for (size_t at = 0; at + pattern.size() <= wanted; ++at) {
      size_t matched = 0;

      while (matched < pattern.size() &&
             (pattern[matched] < 0 ||
              buffer[at + matched] == (uint8_t)pattern[matched]))
        ++matched;

      if (matched == pattern.size())
        return target.base + offset + at;
    }
  }

  return 0;
}

bool needs_pro_mode(const game_patch &patch) {
  return ("," + patch.needs + ",").find(",pro,") != std::string::npos &&
         !lower(patch.app_elf).ends_with(".prx");
}

const char *apply_line(const patch_target &target, const game_patch &patch,
                       const patch_line &line) {
  const std::string type = lower(line.type);
  std::string value = line.value;
  std::vector<uint8_t> bytes;
  uintptr_t address = 0;

  if (type == "mask" || type == "mask_jump32") {
    std::vector<int> pattern;

    if (!mask_bytes(line.address, pattern))
      return "its pattern is not valid";

    const uintptr_t found = find_in_module(target, pattern);

    if (!found)
      return "its pattern was not found";

    address = found + strtoll(line.offset.c_str(), nullptr, 0);
  } else {
    const uintptr_t image =
        patch.image_base.empty()
            ? 0x400000
            : strtoull(patch.image_base.c_str(), nullptr, 16);

    address =
        target.base + (strtoull(line.address.c_str(), nullptr, 16) - image);
  }

  if (trimmed(value).empty())
    return "its value is empty";

  if (type == "byte" || type == "bytes16" || type == "bytes32" ||
      type == "bytes64") {
    const int base = number_base(value);
    const uint64_t number = base == 16 || value[0] != '-'
                                ? strtoull(value.c_str(), nullptr, base)
                                : (uint64_t)strtoll(value.c_str(), nullptr, 10);
    const size_t width = type == "byte"      ? 1
                         : type == "bytes16" ? 2
                         : type == "bytes32" ? 4
                                             : 8;

    bytes = raw_bytes(number);
    bytes.resize(width);
  } else if (type == "float32") {
    bytes = raw_bytes(strtof(value.c_str(), nullptr));
  } else if (type == "float64") {
    bytes = raw_bytes(strtod(value.c_str(), nullptr));
  } else if (type == "utf8") {
    const std::string text = unescaped(value);

    bytes.assign(text.begin(), text.end());
  } else if (type == "utf16") {
    bytes = utf16_bytes(unescaped(value));
  } else if (type == "bytes" || type == "mask") {
    if (!hex_bytes(value, bytes))
      return "its value is not hex";
  } else if (type == "mask_jump32") {
    const size_t size =
        line.size.empty() ? 5 : strtoul(line.size.c_str(), nullptr, 0);
    std::vector<uint8_t> cave_bytes;
    std::vector<int> target_bytes;

    if (size < 5)
      return "its jump size is below 5";

    if (!hex_bytes(value, cave_bytes) || !hex_bytes(line.target, bytes))
      return "its value or target is not hex";

    target_bytes.assign(bytes.begin(), bytes.end());

    const uintptr_t cave = find_in_module(target, target_bytes);

    if (!cave)
      return "its code cave was not found";

    const uintptr_t cave_end = cave + cave_bytes.size();
    const int32_t back =
        (int32_t)((intptr_t)(address + size) - (intptr_t)(cave_end + 5));
    const int32_t into = (int32_t)((intptr_t)cave - (intptr_t)(address + 5));
    std::vector<uint8_t> jump_back{0xe9}, jump_in(size, 0x90);

    jump_back.resize(5);
    memcpy(&jump_back[1], &back, 4);
    jump_in[0] = 0xe9;
    memcpy(&jump_in[1], &into, 4);

    if (!write_process(target.pid, cave, cave_bytes) ||
        !write_process(target.pid, cave_end, jump_back) ||
        !write_process(target.pid, address, jump_in))
      return "the game's memory could not be written";

    return nullptr;
  } else {
    return "its type is not supported";
  }

  if (bytes.empty())
    return "its value is empty";

  return write_process(target.pid, address, bytes)
             ? nullptr
             : "the game's memory could not be written";
}

}

static bool zip_entry(const std::string &zip, size_t header, std::string &name,
                      std::string &data) {
  auto u16 = [&](size_t at) {
    return (uint32_t)(uint8_t)zip[at] | (uint32_t)(uint8_t)zip[at + 1] << 8;
  };
  auto u32 = [&](size_t at) { return u16(at) | u16(at + 2) << 16; };

  if (header + 46 > zip.size() || u32(header) != 0x02014b50)
    return false;

  const uint32_t method = u16(header + 10), packed = u32(header + 20),
                 size = u32(header + 24), name_length = u16(header + 28);
  const size_t local = u32(header + 42);

  if (header + 46 + name_length > zip.size() || local + 30 > zip.size())
    return false;

  name = zip.substr(header + 46, name_length);

  const size_t start = local + 30 + u16(local + 26) + u16(local + 28);

  if (start + packed > zip.size())
    return false;

  if (method == 0) {
    data = zip.substr(start, packed);
    return true;
  }

  if (method != 8)
    return false;

  data.assign(size, '\0');

  z_stream stream{};

  if (inflateInit2(&stream, -MAX_WBITS) != Z_OK)
    return false;

  stream.next_in = (Bytef *)zip.data() + start;
  stream.avail_in = packed;
  stream.next_out = (Bytef *)data.data();
  stream.avail_out = size;

  const int result = inflate(&stream, Z_FINISH);

  inflateEnd(&stream);

  return result == Z_STREAM_END && stream.total_out == size;
}

int each_zip_entry(const std::string &zip,
                   const std::function<void(const std::string &,
                                            const std::string &)> &visit) {
  auto u16 = [&](size_t at) {
    return (uint32_t)(uint8_t)zip[at] | (uint32_t)(uint8_t)zip[at + 1] << 8;
  };
  auto u32 = [&](size_t at) { return u16(at) | u16(at + 2) << 16; };

  size_t end = zip.size() < 22 ? std::string::npos : zip.size() - 22;

  while (end != std::string::npos && u32(end) != 0x06054b50)
    end = end ? end - 1 : std::string::npos;

  if (end == std::string::npos)
    return -1;

  const uint32_t count = u16(end + 10);
  size_t header = u32(end + 16);
  int seen = 0;

  for (uint32_t i = 0; i < count; ++i) {
    std::string name, data;

    if (header + 46 > zip.size())
      break;

    const size_t next =
        header + 46 + u16(header + 28) + u16(header + 30) + u16(header + 32);

    if (zip_entry(zip, header, name, data)) {
      visit(name, data);
      ++seen;
    }

    unpack_progress(i + 1, count);
    header = next;
  }

  return seen;
}

namespace {
int unpack_patches(const std::string &zip, int source) {
  static const char *const folders[] = {"patches/xml_orbis/",
#ifdef __PROSPERO__
                                        "patches/xml_prospero/"
#endif
  };
  const char *const archive = patch_sources[source].archive;
  const bool by_title = !archive;
  const char *const *prefixes = by_title ? folders : &archive;
  const size_t prefix_count = by_title ? std::size(folders) : 1;
  const std::string target =
      std::string(PATCHES_DIRECTORY) + patch_sources[source].folder;
  int written = 0;

  const int seen = each_zip_entry(
      zip, [&](const std::string &entry, const std::string &data) {
        std::string name = entry;

        if (!by_title)
          name.erase(0, name.find('/') + 1);

        for (size_t f = 0; f < prefix_count; ++f) {
          const char *folder = prefixes[f];
          const size_t length = strlen(folder);
          const std::string file = name.substr(std::min(length, name.size()));

          if (name.compare(0, length, folder) || file.size() < 5 ||
              file.find('/') != std::string::npos ||
              lower(file.substr(file.size() - 4)) != ".xml" ||
              (by_title &&
               (file.size() != 13 || !valid_title_id(file.substr(0, 9)))))
            continue;

          const std::string path = target + file;

          if (write_asset(path.c_str(), (const uint8_t *)data.data(),
                          data.size(), false))
            ++written;
        }
      });

  return seen < 0 ? -1 : written;
}

void clear_patch_folder(const std::string &folder) {
  DIR *dir = opendir(folder.c_str());

  if (!dir)
    return;

  while (const dirent *entry = readdir(dir))
    if (entry->d_type == DT_REG)
      unlink((folder + entry->d_name).c_str());

  closedir(dir);
}

void *patch_download_thread(void *) {
  const int source = download_source;
  const char *name = patch_sources[source].name;

  notify("Is downloading game patches from %s", name);

  mkdir(PATCHES_DIRECTORY, 0777);

  const std::string zip_path = PATCHES_DIRECTORY "patches.zip";
  const std::string folder =
      std::string(PATCHES_DIRECTORY) + patch_sources[source].folder;
  Downloader downloader;
  int written = -1;

  begin_progress(SHELLUI_ROW_PATCHES, true);
  expect_entries(github_archive_entries(patch_sources[source].url));

  const bool fetched =
      downloader.fetch(patch_sources[source].url, zip_path.c_str());

  if (fetched) {
    const std::string zip = read_text_file(zip_path);

    unlink(zip_path.c_str());

    if (zip.size() >= 22) {
      clear_patch_folder(folder);
      mkdir(folder.c_str(), 0777);
      written = unpack_patches(zip, source);
    }
  }

  end_progress();
  ++patch_revision;

  if (written > 0) {
    for (const auto &other : patch_sources)
      if (&other != &patch_sources[source])
        clear_patch_folder(std::string(PATCHES_DIRECTORY) + other.folder);

    notify("Downloaded %d patch file(s) from %s", written, name);
  } else if (written == 0)
    notify("The patch download had no patches for this console");
  else
    notify("Could not download game patches; check the network");

  hen_log(written > 0 ? INFO : ERROR, "[Patches] Download from %s: %d file(s)",
          patch_sources[source].url, written);

  download_running = false;

  return nullptr;
}

}

std::string patch_list_status(const std::string &tid) {
  const std::vector<game_patch> patches = game_patches(tid);
  const std::string version = title_version(tid);
  std::string out;
  size_t other_versions = 0;

  std::lock_guard<std::mutex> guard(patch_lock);

  load_state();

  for (const game_patch &patch : patches) {
    if (!fits_version(patch, version)) {
      ++other_versions;
      continue;
    }

    std::string detail = one_line(patch.note);

    for (const std::string *part : {&patch.author, &patch.app_elf}) {
      if (part->empty())
        continue;

      if (!detail.empty())
        detail += "  \xC2\xB7  ";

      detail += one_line(part == &patch.author ? "by " + *part : *part);
    }

    out += patch.key + "\t" + (enabled_patches.count(patch.key) ? "1" : "0") +
           "\t" + one_line(patch.name) + "\t" + detail + "\n";
  }

  return tid + "\t" + version + "\t" + std::to_string(other_versions) + "\n" +
         out;
}

bool set_patch(const std::string &request, bool enabled) {
  const size_t space = request.find(' ');

  if (space == std::string::npos)
    return false;

  const std::string tid = request.substr(0, space);
  const std::string key = request.substr(space + 1);

  for (const game_patch &patch : game_patches(tid)) {
    if (patch.key != key)
      continue;

    std::lock_guard<std::mutex> guard(patch_lock);

    load_state();

    if (enabled)
      enabled_patches[key] = tid + " " + one_line(patch.name);
    else
      enabled_patches.erase(key);

    save_state();
    ++patch_revision;
    hen_log(INFO, "[Patches] %s %s for %s", enabled ? "Enabled" : "Disabled",
            patch.name.c_str(), tid.c_str());

    return true;
  }

  return false;
}

bool download_patches(int source) {
  if (source < 0 || source >= (int)std::size(patch_sources))
    return false;

  if (download_running.exchange(true))
    return true;

  download_source = source;

  pthread_t thread;

  int rc = pthread_create(&thread, nullptr, patch_download_thread, nullptr);

  if (rc) {
    hen_log(ERROR, "[Patches] Could not start the download thread: %s",
            sce_error(rc).c_str());
    download_running = false;
    return false;
  }

  pthread_detach(thread);

  return true;
}

bool patches_wanted(const std::string &tid) {
  std::lock_guard<std::mutex> guard(patch_lock);

  load_state();

  const std::string prefix = tid + " ";

  for (const auto &[key, label] : enabled_patches)
    if (!label.compare(0, prefix.size(), prefix))
      return true;

  return false;
}

std::vector<std::string> pro_mode_titles() {
  static std::map<std::string, std::vector<game_patch>> patches;
  static unsigned seen = 0;
  static int seen_source = -1;
  const unsigned revision = patch_revision;
  const int source = config_integer("patches.source");
  std::vector<std::string> titles;

  if (revision != seen || source != seen_source) {
    std::lock_guard<std::mutex> guard(patch_lock);

    load_state();
    patches.clear();

    for (const auto &[key, label] : enabled_patches)
      patches[label.substr(0, 9)];

    for (auto &[tid, needed] : patches)
      for (game_patch &patch : game_patches(tid))
        if (enabled_patches.count(patch.key) && needs_pro_mode(patch))
          needed.push_back(std::move(patch));

    std::erase_if(patches, [](const auto &title) {
      return title.second.empty() || !title.first.starts_with("CUSA");
    });

    seen = revision;
    seen_source = source;
  }

  for (const auto &[tid, needed] : patches) {
    const std::string version = title_version(tid);

    if (std::any_of(needed.begin(), needed.end(),
                    [&](const game_patch &patch) {
                      return fits_version(patch, version);
                    }))
      titles.push_back(tid);
  }

  return titles;
}

void apply_patches(const process_info &game) {
  const pid_t pid = game.process_id;
  const std::string process = proc_name(pid);
  const std::string version = title_version(game.tid);
  std::vector<game_patch> wanted;

  {
    std::lock_guard<std::mutex> guard(patch_lock);

    load_state();

    for (game_patch &patch : game_patches(game.tid))
      if (enabled_patches.count(patch.key) && fits_version(patch, version) &&
          fits_process(patch, process))
        wanted.push_back(std::move(patch));
  }

  if (wanted.empty())
    return;

  dynlib_obj_t module{};

  if (kernel_dynlib_obj(pid, 0, &module) || !module.mapbase) {
    hen_log(ERROR, "[Patches] PID %d: its main module could not be read", pid);
    notify("Could not apply patches to %s", game.tid.c_str());
    return;
  }

  if (std::any_of(wanted.begin(), wanted.end(), needs_pro_mode)) {
    struct app_info info {};
    const int rc = sceKernelGetAppInfo(pid, &info);
    const bool pro = !rc && info.Attribute & kProModeAttribute;

    hen_log(pro ? INFO : WARN, "[Pro] %s runs in %s mode (attribute %#x)",
            game.tid.c_str(), pro ? "Pro" : "base", info.Attribute);

    if (!pro) {
      const size_t left_out = std::erase_if(wanted, needs_pro_mode);

      ++patch_revision;
      hen_log(WARN, "[Patches] %zu patch(es) need Pro mode, so %s runs without "
                    "them",
              left_out, game.tid.c_str());
      notify("%s did not start in Pro mode; close it and start it again to use "
             "its Pro patches",
             game.tid.c_str());

      if (wanted.empty())
        return;
    }
  }

  const patch_target target{pid, (uintptr_t)module.mapbase,
                            (size_t)module.mapsize};
  int applied = 0, failed = 0;

  for (const game_patch &patch : wanted) {
    int done = 0;

    for (const patch_line &line : patch.lines) {
      const char *error = apply_line(target, patch, line);

      if (!error) {
        ++done;
        continue;
      }

      ++failed;
      hen_log(WARN, "[Patches] %s: line %s %s skipped, %s", patch.name.c_str(),
              line.type.c_str(), line.address.c_str(), error);
    }

    if (done)
      ++applied;

    hen_log(INFO, "[Patches] %s: applied %d of %zu line(s) to %s %s",
            patch.name.c_str(), done, patch.lines.size(), game.tid.c_str(),
            process.c_str());
  }

  if (failed)
    notify("Applied %d patch(es) to %s; %d line(s) failed", applied,
           game.tid.c_str(), failed);
  else
    notify("Applied %d patch(es) to %s", applied, game.tid.c_str());
}
