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

#include "globals.h"
#include "shellui.h"
#include "system_includes.h"
#include "xml.h"

#include "defs.h"
#include "funcs.h"
#include "helpers.h"

struct ToolboxItem {
  const char *parent;
  const char *id;
  const char *title;
  const char *type;
  const char *detail;
  const char *icon;
  const char *when;
};

#ifdef __ORBIS__
inline constexpr const char *kDebugSettingsFile =
    "DebugSettings/data/debug_settings.xml";
#define SHARE_BUTTON "Share"
#endif

#ifdef __PROSPERO__
inline constexpr const char *kDebugSettingsFile = "stock_debug_settings.xml";
#define SHARE_BUTTON "Create"
#endif

inline constexpr size_t kMaxRows = 64;

constexpr bool same(const char *a, const char *b) {
  while (*a && *a == *b) {
    a++;
    b++;
  }

  return *a == *b;
}

const std::vector<ToolboxItem> &toolbox_items();
const ToolboxItem &item_for(const char *id);
const char *icon_for(const ToolboxItem &item);

inline constexpr const char *kConfirmPhrase = "OK,Cancel";
inline constexpr const char *kDebugNoticeText =
    "These are the console's own developer settings. Only change something "
    "here if you know what it does, because a wrong setting can cause "
    "problems.";

struct InstalledTitle {
  std::string id;
  std::string name;
};

std::vector<std::string> split_lines(const std::string &blob);
std::vector<std::string> split_fields(const std::string &line, size_t want);
std::string daemon_list(int command);
std::string display_dir(std::string dir);
std::string parent_dir(const std::string &path);

XMLElement *add_row(XMLDocument &doc, XMLElement *list, const char *tag,
                    const std::string &id, const std::string &title,
                    const std::string &second_title, const char *icon);
void add_label(XMLDocument &doc, XMLElement *list, const char *id,
               const std::string &title, bool centered = false);
XMLElement *begin_settings_doc(XMLDocument &doc, const char *id,
                               const std::string &title);
std::string print_settings_doc(XMLDocument &doc);

std::string row_id(const char *prefix, const std::string &key, size_t index);

struct row_progress {
  std::string id;
  float fraction;
  std::string text;
};

std::string human_size(size_t bytes);
std::vector<std::string> package_row_ids();
std::vector<row_progress> package_progress();
std::string running_title_id();
bool game_running();

void append_about_page(XMLDocument &doc, XMLElement *list, const char *page);
void append_qr_text(XMLDocument &doc, XMLElement *list, const char *page);
void append_cheats(XMLDocument &doc, XMLElement *list);
void append_patches(XMLDocument &doc, XMLElement *list);
std::string patch_target();
void append_packages(XMLDocument &doc, XMLElement *list);
void append_queue(XMLDocument &doc, XMLElement *list);
void append_payloads(XMLDocument &doc, XMLElement *list, bool automatic,
                     const std::string &folder = {});
void append_payload_folders(XMLDocument &doc, XMLElement *list);
void append_plugin_folder(XMLDocument &doc, XMLElement *list,
                          const std::string &folder);
std::string storage_folder_title(std::string folder, const std::string &kind,
                                 const char *label);
void sort_storage_folders(std::vector<std::string> &folders,
                          const std::string &kind);
void add_storage_folder_row(XMLDocument &doc, XMLElement *list,
                            const char *kind, const std::string &folder,
                            const std::string &title, size_t count,
                            const char *noun);
void append_plugins(XMLDocument &doc, XMLElement *list);
void append_title_plugins_link(XMLDocument &doc, XMLElement *list,
                               const std::string &tid);
bool process_plugin_loaded(int pid, const std::string &name);

std::vector<InstalledTitle> read_title_list(bool renamed = true);

std::string hex_id(const char *prefix, const std::string &text);
std::string decode_hex_id(const std::string &id, const char *prefix);

void add_hen_debug_section(XMLDocument &doc, XMLElement *list);

#ifdef __ORBIS__
void append_footer(XMLDocument &doc, XMLElement *list);
std::vector<std::string> split_titles(const char *list);
bool cheat_toggle_value(const std::string &id, bool &enabled);
#endif

#ifdef __PROSPERO__
std::string doubled_slashes(const std::string &path);
std::string folder_pick_xml();
#endif
