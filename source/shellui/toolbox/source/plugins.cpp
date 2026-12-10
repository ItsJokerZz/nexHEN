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

#include "globals.h"
#include "ipc.h"
#include "payload.h"
#include "process.h"
#include "system_includes.h"
#include "xml.h"

#include "defs.h"
#include "funcs.h"
#include "helpers.h"
#include "toolbox_internal.h"

#ifdef __PROSPERO__
std::vector<pkg_file_ident> plugin_rule_rows;
#endif

namespace {
constexpr size_t kMaxTitleRows = 300;

struct PluginFile {
  std::string name;
  std::string path;
  std::string second_title;
  bool loaded;
  bool autoload;
  bool auto_all;
  std::vector<std::string> auto_titles;
};

bool plugin_files(std::vector<PluginFile> &files) {
  XMLDocument catalogue;
  const std::string xml = daemon_list(LIST_PLUGINS);

  catalogue.Parse(xml.c_str());

  XMLElement *root = catalogue.FirstChildElement("plugins");

#ifdef __PROSPERO__
  std::vector<plugin_binding> bindings = plugin_bindings();
  std::string running = app_tid();
#endif

  for (XMLElement *entry = root ? root->FirstChildElement("plugin") : nullptr;
       entry; entry = entry->NextSiblingElement("plugin")) {
    const char *listed = entry->Attribute("name");
    const char *found = entry->Attribute("path");

    if (!listed || !*listed || strlen(listed) > 255 || strchr(listed, '/'))
      continue;

    const std::string name = listed;
    const std::string path = found ? found : std::string(PLUGIN_DIR) + name;
    const std::string folder = parent_dir(path);
    const std::string where =
        folder == display_dir(PLUGIN_DIR) ? "" : " · " + folder;

#ifdef __ORBIS__
    files.push_back(
        {name, path,
         tr(entry->BoolAttribute("elf") ? lang_key::plugin_elf_detail
                                        : lang_key::plugin_sprx_detail) +
             where,
         entry->BoolAttribute("loaded"), false,
         entry->BoolAttribute("auto_all"),
         split_titles(entry->Attribute("auto_titles"))});
#endif
#ifdef __PROSPERO__
    const plugin_binding *binding = plugin_for(bindings, name);
    std::vector<std::string> auto_titles = plugin_auto_titles(binding);
    bool autoload = !auto_titles.empty();
    bool auto_all = false;
    std::string automatic = plugin_auto_text(binding);
    std::string second_title =
        autoload ? tr_fmt(lang_key::plugin_ps5_auto_detail, automatic.c_str())
                 : std::string(tr(lang_key::plugin_ps5_manual_detail));

    if (!plugin_allows(binding, running))
      second_title += " " + tr_fmt(lang_key::plugin_only_for,
                                   plugin_titles(binding).c_str());

    for (auto title = auto_titles.begin(); title != auto_titles.end();) {
      if (*title == kPluginEveryTitle) {
        auto_all = true;
        title = auto_titles.erase(title);
      } else {
        ++title;
      }
    }

    files.push_back({name, path, second_title + where, false, autoload,
                     auto_all, auto_titles});
#endif
  }

  return root != nullptr;
}

std::string folded_title(std::string text, bool upper) {
  std::transform(text.begin(), text.end(), text.begin(),
                 [upper](unsigned char c) {
                   return upper ? std::toupper(c) : std::tolower(c);
                 });

  return text;
}

bool plugin_loads_with(const PluginFile &file, const std::string &scope) {
  return scope == kPluginEveryTitle
             ? file.auto_all
             : std::find(file.auto_titles.begin(), file.auto_titles.end(),
                         scope) != file.auto_titles.end();
}

std::vector<InstalledTitle>
autoload_titles(const std::vector<PluginFile> &files) {
  std::vector<InstalledTitle> titles = read_title_list();

  for (const PluginFile &file : files) {
    for (const std::string &title : file.auto_titles) {
      bool listed = false;

      for (const InstalledTitle &known : titles)
        listed |= known.id == title;

      if (!listed)
        titles.push_back({title, tr(lang_key::plugin_not_installed)});
    }
  }

  std::sort(titles.begin(), titles.end(),
            [](const InstalledTitle &a, const InstalledTitle &b) {
              return a.id < b.id;
            });

  if (titles.size() > kMaxTitleRows)
    titles.resize(kMaxTitleRows);

  return titles;
}

void append_autoload_titles(XMLDocument &doc, XMLElement *list) {
  std::vector<PluginFile> files;

  plugin_files(files);

  const std::string open = running_title_id();

  auto add_title = [&](const std::string &scope, std::string detail) {
    size_t set = 0;

    for (const PluginFile &file : files)
      set += plugin_loads_with(file, scope);

    if (set)
      detail += (detail.empty() ? "" : " · ") +
                tr_fmt(set == 1 ? lang_key::plugin_count_one
                                : lang_key::plugin_count_other,
                       set);

    const std::string key = folded_title(scope, false);
    XMLElement *row = add_row(doc, list, "link", "id_plugin_rule_" + key, scope,
                              detail, "autoload");

    row->SetAttribute("file", (kPluginAutoFile + key + ".xml").c_str());
    row->SetAttribute("target_id", (kPluginAutoPage + key).c_str());
  };

  add_title(kPluginEveryTitle, tr(lang_key::plugin_every_title_detail));

  for (const InstalledTitle &title : autoload_titles(files)) {
    std::string detail = title.name;

    if (title.id == open)
      detail += detail.empty()
                    ? std::string(tr(lang_key::plugin_open_now_cap))
                    : " " + std::string(tr(lang_key::plugin_open_now));

    add_title(title.id, detail);
  }
}

void append_title_plugins(XMLDocument &doc, XMLElement *list,
                          const std::string &scope) {
  std::vector<PluginFile> files;
  bool known = plugin_files(files);
  size_t count = 0;

#ifdef __PROSPERO__
  plugin_rule_rows.clear();
#endif

  for (const PluginFile &file : files) {
    if (count >= kMaxRows)
      break;

    const std::string id =
        row_id(kAutoPluginPrefix, scope + "|" + file.name, count);
    bool on = plugin_loads_with(file, scope);

#ifdef __ORBIS__
    payload_toggle_value(id, on);
#endif

    add_row(doc, list, "toggle_switch", id, file.name,
            tr(scope == kPluginEveryTitle ? lang_key::plugin_auto_every_detail
               : file.auto_all            ? lang_key::plugin_auto_already_detail
                                          : lang_key::plugin_auto_title_detail),
            "plugins")
        ->SetAttribute("value", on ? "1" : "0");

#ifdef __PROSPERO__
    plugin_rule_rows.push_back({id, file.name, scope});
#endif

    count++;
  }

  if (!count)
    add_label(doc, list, "id_no_plugins_label",
              known ? tr_fmt(lang_key::plugin_none_found,
                             display_dir(PLUGIN_DIR).c_str())
                    : std::string(tr(lang_key::plugin_loading)));
}
}

void append_plugins(XMLDocument &doc, XMLElement *list) {
  const bool open = game_running();

#ifdef __ORBIS__
  if (open)
    add_label(
        doc, list, "id_plugin_target",
        tr_fmt(lang_key::plugin_running_game, running_title_id().c_str()));
#endif
#ifdef __PROSPERO__
  xml_files.clear();
#endif

  std::vector<PluginFile> files;
  bool known = plugin_files(files);
  size_t count = 0;

  if (!files.empty()) {
    XMLElement *row = add_row(doc, list, "link", "id_plugin_auto",
                              tr(lang_key::plugin_autoload),
                              tr(lang_key::plugin_autoload_detail), "autoload");

    row->SetAttribute("file",
                      (std::string(kPluginAutoFile) + "index.xml").c_str());
    row->SetAttribute("target_id",
                      (std::string(kPluginAutoPage) + "index").c_str());
  }

  for (const PluginFile &file : files) {
    if (!open || count >= kMaxRows)
      break;

    const std::string id = row_id(kPluginPrefix, file.name, count);
    bool enabled = false;

#ifdef __ORBIS__
    enabled = file.loaded;
    payload_toggle_value(id, enabled);
#endif

    add_row(doc, list, "toggle_switch", id, file.name, file.second_title,
            "plugins")
        ->SetAttribute("value", enabled ? "1" : "0");

#ifdef __PROSPERO__
    xml_files.push_back({true, id, file.name, parent_dir(file.path),
                         parent_dir(file.path) + "/" + file.name, false});
#endif

    count++;
  }

  if (files.empty())
    add_label(doc, list, "id_no_plugins_label",
              known ? tr_fmt(lang_key::plugin_none_found,
                             display_dir(PLUGIN_DIR).c_str())
                    : std::string(tr(lang_key::plugin_loading)));
}

std::vector<InstalledTitle> read_title_list() {
  std::vector<InstalledTitle> titles;
  XMLDocument catalogue;

#ifdef __ORBIS__
  const std::string xml = plugin_catalogue_copy();
#endif
#ifdef __PROSPERO__
  const std::string xml = daemon_list(LIST_PLUGINS);
#endif

  catalogue.Parse(xml.c_str());

  XMLElement *root = catalogue.FirstChildElement("plugins");

  for (XMLElement *entry = root ? root->FirstChildElement("title") : nullptr;
       entry; entry = entry->NextSiblingElement("title")) {
    const char *id = entry->Attribute("id");
    const char *name = entry->Attribute("name");

    if (id && valid_title_id(id))
      titles.push_back({id, name ? name : ""});
  }

  return titles;
}

std::string plugin_auto_key(const std::string &resource) {
  const std::string marker = std::string(".") + kPluginAutoFile;
  const size_t at = resource.rfind(marker);

  if (at == std::string::npos || !resource.ends_with(".xml"))
    return {};

  const size_t from = at + marker.size();
  const std::string key = resource.substr(from, resource.size() - from - 4);
  const std::string scope = folded_title(key, true);

  return key == "index" || scope == kPluginEveryTitle || valid_title_id(scope)
             ? key
             : std::string();
}

std::string plugin_auto_xml(const std::string &key) {
  XMLDocument doc;
  XMLElement *list = nullptr;
  const std::string page = kPluginAutoPage + key;

  if (key == "index") {
    list = begin_settings_doc(doc, page.c_str(),
                              tr(lang_key::plugin_autoload_page));
    append_autoload_titles(doc, list);
  } else {
    const std::string scope = folded_title(key, true);
    std::string title = scope;

    for (const InstalledTitle &known : read_title_list())
      if (known.id == scope && !known.name.empty())
        title += " · " + known.name;

    list = begin_settings_doc(doc, page.c_str(), title);
    append_title_plugins(doc, list, scope);
  }

#ifdef __ORBIS__
  append_footer(doc, list);
#endif

  return print_settings_doc(doc);
}

#ifdef __ORBIS__

std::vector<std::string> split_titles(const char *list) {
  std::vector<std::string> titles;
  std::string title;

  for (const char *c = list ? list : ""; *c; c++) {
    if (*c != ',') {
      title += *c;
      continue;
    }

    if (!title.empty())
      titles.push_back(title);

    title.clear();
  }

  if (!title.empty())
    titles.push_back(title);

  return titles;
}

int plugin_target() {
  XMLDocument doc;
  std::string xml = plugin_catalogue_copy();

  if (doc.Parse(xml.c_str()) != XML_SUCCESS)
    return -1;

  XMLElement *root = doc.FirstChildElement("plugins");

  return root ? root->IntAttribute("pid", -1) : -1;
}

#endif
