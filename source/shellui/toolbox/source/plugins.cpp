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
std::vector<pkg_file_ident> plugin_process_rows;
#endif

bool plugin_rows_pending = false;

namespace {
constexpr size_t kMaxTitleRows = 300;
constexpr const char *kProcessAutoKey = "process_autoload";
constexpr const char *kProcessAutoPrefix = "proc_";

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
         (entry->BoolAttribute("elf")
              ? "Load into the game; ELF plugins remain until the game closes"
              : "Load or unload in the running game") +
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
    std::string second_title = autoload
                                   ? "Loads automatically with " + automatic
                                   : "Load into the running game";

    if (!plugin_allows(binding, running))
      second_title += " · only for " + plugin_titles(binding);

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
      bool listed = process_scope(title);

      for (const InstalledTitle &known : titles)
        listed |= known.id == title;

      if (!listed)
        titles.push_back({title, "Not installed"});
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

XMLElement *add_title_link(XMLDocument &doc, XMLElement *list,
                           const std::vector<PluginFile> &files,
                           const std::string &scope, const std::string &title,
                           std::string detail, const char *icon) {
  size_t set = 0;

  for (const PluginFile &file : files)
    set += plugin_loads_with(file, scope);

  if (set)
    detail += (detail.empty() ? "" : " · ") + std::to_string(set) +
              (set == 1 ? " plugin" : " plugins");

  const std::string key = folded_title(scope, false);
  XMLElement *row = add_row(doc, list, "link", "id_plugin_rule_" + key, title,
                            detail, icon);

  row->SetAttribute("file", (kPluginAutoFile + key + ".xml").c_str());
  row->SetAttribute("target_id", (kPluginAutoPage + key).c_str());

  return row;
}

void append_autoload_titles(XMLDocument &doc, XMLElement *list) {
  std::vector<PluginFile> files;

  plugin_files(files);

  const std::string open = running_title_id();

  auto add_title = [&](const std::string &scope, const std::string &detail) {
    XMLElement *row =
        add_title_link(doc, list, files, scope, scope, detail, "autoload");

    if (scope != kPluginEveryTitle) {
      const std::string icon = title_icon_path(scope);

      if (!icon.empty())
        row->SetAttribute("icon", icon.c_str());
    }
  };

  add_title(kPluginEveryTitle, "Every title, including ones installed later");

  size_t rules = 0;

  for (const PluginFile &file : files)
    for (const std::string &title : file.auto_titles)
      rules += process_scope(title);

  std::string detail = "Load whenever a process such as ShellUI starts";

  if (rules)
    detail +=
        " · " + std::to_string(rules) + (rules == 1 ? " plugin" : " plugins");

  XMLElement *processes = add_row(doc, list, "link", "id_plugin_rule_processes",
                                  "System Processes", detail, "autoload");

  processes->SetAttribute(
      "file",
      (kPluginAutoFile + std::string(kProcessAutoKey) + ".xml").c_str());
  processes->SetAttribute(
      "target_id", (kPluginAutoPage + std::string(kProcessAutoKey)).c_str());

  for (const InstalledTitle &title : autoload_titles(files)) {
    std::string detail = title.name;

    if (title.id == open)
      detail += detail.empty() ? "Open now" : " · open now";

    add_title(title.id, detail);
  }
}

void append_title_plugins(XMLDocument &doc, XMLElement *list,
                          const std::string &scope) {
  std::vector<PluginFile> files;
  bool known = plugin_files(files);
  size_t count = 0;

  plugin_rows_pending = !known;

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
            scope == kPluginEveryTitle ? "Load by itself with every title"
            : process_scope(scope)
                ? "Load by itself whenever this process starts"
            : file.auto_all ? "Already loads with every title"
                            : "Load by itself when this title starts",
            "plugins")
        ->SetAttribute("value", on ? "1" : "0");

#ifdef __PROSPERO__
    plugin_rule_rows.push_back({id, file.name, scope});
#endif

    count++;
  }

  if (!count)
    add_label(doc, list, "id_no_plugins_label",
              known ? "No plugins found in " + display_dir(PLUGIN_DIR) +
                          ", /data/plugins or plugins on a drive"
                    : std::string("Plugin list loading; reopen Toolbox"));
}

constexpr const char *kProcessListKey = "processes";
constexpr const char *kProcessKey = "pid";

struct RunningProcess {
  int pid;
  std::string name;
  std::string tid;
  std::vector<std::string> plugins;
};

std::vector<RunningProcess> running_processes() {
  XMLDocument catalogue;
  const std::string xml = daemon_list(LIST_PROCESSES);
  std::vector<RunningProcess> processes;

  catalogue.Parse(xml.c_str());

  XMLElement *root = catalogue.FirstChildElement("processes");

  for (XMLElement *entry = root ? root->FirstChildElement("process") : nullptr;
       entry; entry = entry->NextSiblingElement("process")) {
    const char *name = entry->Attribute("name");
    const char *tid = entry->Attribute("title_id");
    RunningProcess process{
        entry->IntAttribute("pid", -1), name ? name : "", tid ? tid : "", {}};

    for (XMLElement *plugin = entry->FirstChildElement("plugin"); plugin;
         plugin = plugin->NextSiblingElement("plugin"))
      if (const char *loaded = plugin->Attribute("name"))
        process.plugins.push_back(loaded);

    if (process.pid > 0)
      processes.push_back(std::move(process));
  }

  return processes;
}

int process_key_pid(const std::string &key) {
  const size_t length = strlen(kProcessKey);
  int pid = 0;

  if (key.size() <= length || key.size() > length + 9 ||
      key.compare(0, length, kProcessKey))
    return -1;

  for (size_t i = length; i < key.size(); i++) {
    if (key[i] < '0' || key[i] > '9')
      return -1;

    pid = pid * 10 + (key[i] - '0');
  }

  return pid > 0 ? pid : -1;
}

void append_processes(XMLDocument &doc, XMLElement *list) {
  const std::vector<RunningProcess> processes = running_processes();
  size_t count = 0;

  plugin_rows_pending = processes.empty();

  for (const RunningProcess &process : processes) {
    if (count >= kMaxRows)
      break;

    const std::string key = kProcessKey + std::to_string(process.pid);
    std::string detail =
        "PID " + std::to_string(process.pid) + " · " + process.tid;

    if (const size_t loaded = process.plugins.size())
      detail += " · " + std::to_string(loaded) +
                (loaded == 1 ? " plugin" : " plugins") + " loaded";

    XMLElement *row = add_row(doc, list, "link", "id_plugin_process_" + key,
                              process.name, detail, "plugins");

    row->SetAttribute("file", (kPluginAutoFile + key + ".xml").c_str());
    row->SetAttribute("target_id", (kPluginAutoPage + key).c_str());
    count++;
  }

  if (!count)
    add_label(doc, list, "id_no_processes_label",
              "Process list loading; reopen Toolbox");
}

void append_process_plugins(XMLDocument &doc, XMLElement *list,
                            const RunningProcess &process) {
  std::vector<PluginFile> files;
  const bool known = plugin_files(files);
  size_t count = 0;

  plugin_rows_pending = !known;

#ifdef __PROSPERO__
  plugin_process_rows.clear();
#endif

  for (const PluginFile &file : files) {
    if (count >= kMaxRows)
      break;

    const std::string id =
        row_id(kProcessPluginPrefix,
               std::to_string(process.pid) + "|" + file.name, count);
    const std::string folder = parent_dir(file.path);
    bool on = std::find(process.plugins.begin(), process.plugins.end(),
                        file.name) != process.plugins.end();

#ifdef __ORBIS__
    payload_toggle_value(id, on);
#endif

    add_row(doc, list, "toggle_switch", id, file.name,
            "Load or unload in " + process.name +
                (folder == display_dir(PLUGIN_DIR) ? "" : " · " + folder),
            "plugins")
        ->SetAttribute("value", on ? "1" : "0");

#ifdef __PROSPERO__
    plugin_process_rows.push_back({id, file.name, std::to_string(process.pid)});
#endif

    count++;
  }

  if (!count)
    add_label(doc, list, "id_no_plugins_label",
              known ? "No plugins found in " + display_dir(PLUGIN_DIR) +
                          ", /data/plugins or plugins on a drive"
                    : std::string("Plugin list loading; reopen Toolbox"));
}

void append_autoload_processes(XMLDocument &doc, XMLElement *list) {
  struct ProcessScope {
    std::string scope;
    std::string name;
    bool running;
  };

  std::vector<PluginFile> files;
  std::vector<ProcessScope> scopes;
  const std::vector<RunningProcess> running = running_processes();

  plugin_files(files);

  auto add_scope = [&](const std::string &scope, const std::string &name,
                       bool live) {
    if (process_scope(scope) && std::none_of(scopes.begin(), scopes.end(),
                                             [&](const ProcessScope &known) {
                                               return known.scope == scope;
                                             }))
      scopes.push_back({scope, name, live});
  };

  for (const RunningProcess &process : running)
    add_scope(folded_title(process.name, true), process.name, true);

  for (const PluginFile &file : files)
    for (const std::string &title : file.auto_titles)
      add_scope(title, title, false);

  plugin_rows_pending = running.empty();

  size_t count = 0;

  for (const ProcessScope &process : scopes) {
    if (count >= kMaxRows)
      break;

    size_t set = 0;

    for (const PluginFile &file : files)
      set += plugin_loads_with(file, process.scope);

    std::string detail = process.running ? "Running" : "Not running";

    if (set)
      detail +=
          " · " + std::to_string(set) + (set == 1 ? " plugin" : " plugins");

    const std::string key = hex_id(kProcessAutoPrefix, process.scope);
    XMLElement *row = add_row(doc, list, "link", "id_plugin_rule_" + key,
                              process.name, detail, "autoload");

    row->SetAttribute("file", (kPluginAutoFile + key + ".xml").c_str());
    row->SetAttribute("target_id", (kPluginAutoPage + key).c_str());
    count++;
  }

  if (!count)
    add_label(doc, list, "id_no_processes_label",
              "Process list loading; reopen Toolbox");
}
}

bool process_plugin_loaded(int pid, const std::string &name) {
  for (const RunningProcess &process : running_processes())
    if (process.pid == pid)
      return std::find(process.plugins.begin(), process.plugins.end(), name) !=
             process.plugins.end();

  return false;
}

void append_plugins(XMLDocument &doc, XMLElement *list) {
  std::vector<PluginFile> files;
  std::vector<std::string> folders;
  const bool known = plugin_files(files);

  plugin_rows_pending = !known;

  if (!files.empty()) {
    XMLElement *row =
        add_row(doc, list, "link", "id_plugin_auto", "Autoload",
                "Choose the plugins each title loads", "autoload");

    row->SetAttribute("file",
                      (std::string(kPluginAutoFile) + "index.xml").c_str());
    row->SetAttribute("target_id",
                      (std::string(kPluginAutoPage) + "index").c_str());

    row = add_row(doc, list, "link", "id_plugin_processes", "Running Processes",
                  "Load plugins into a running process, such as ShellUI",
                  "plugins");
    row->SetAttribute(
        "file",
        (kPluginAutoFile + std::string(kProcessListKey) + ".xml").c_str());
    row->SetAttribute("target_id",
                      (kPluginAutoPage + std::string(kProcessListKey)).c_str());
  }

  for (const PluginFile &file : files) {
    const std::string folder = parent_dir(file.path);

    if (std::find(folders.begin(), folders.end(), folder) == folders.end())
      folders.push_back(folder);
  }

  sort_storage_folders(folders, "plugins");

  for (const std::string &folder : folders)
    add_storage_folder_row(doc, list, kPluginFolderKey, folder,
                           storage_folder_title(folder, "plugins", "Plugins"),
                           std::count_if(files.begin(), files.end(),
                                         [&](const PluginFile &file) {
                                           return parent_dir(file.path) ==
                                                  folder;
                                         }),
                           "plugin");

  if (files.empty())
    add_label(doc, list, "id_no_plugins_label",
              known ? "No plugins found in " + display_dir(PLUGIN_DIR) +
                          ", /data/plugins or plugins on a drive"
                    : std::string("Plugin list loading; reopen Toolbox"));
}

void append_plugin_folder(XMLDocument &doc, XMLElement *list,
                          const std::string &folder) {
  const bool open = game_running();

#ifdef __ORBIS__
  if (open)
    add_label(doc, list, "id_plugin_target",
              "Running game: " + running_title_id());
#endif
#ifdef __PROSPERO__
  xml_files.clear();
#endif

  std::vector<PluginFile> files;
  size_t count = 0;

  plugin_rows_pending = !plugin_files(files) || !open;

  for (const PluginFile &file : files) {
    if (!open || count >= kMaxRows)
      break;

    if (parent_dir(file.path) != folder)
      continue;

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

  if (!open)
    add_label(doc, list, "id_no_plugins_label",
              "Start a game to load these plugins");
  else if (!count)
    add_label(doc, list, "id_no_plugins_label",
              "No plugins found in " + folder);
}

std::vector<InstalledTitle> read_title_list(bool renamed) {
  std::vector<InstalledTitle> titles;
  const std::map<std::string, std::string> names =
      renamed ? load_title_names() : std::map<std::string, std::string>();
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

    if (!id || !valid_title_id(id))
      continue;

    auto custom = names.find(id);

    titles.push_back({id, custom != names.end() ? custom->second
                          : name                ? name
                                                : ""});
  }

  return titles;
}

void append_title_plugins_link(XMLDocument &doc, XMLElement *list,
                               const std::string &tid) {
  if (!valid_title_id(tid))
    return;

  std::vector<PluginFile> files;

  plugin_files(files);
  add_title_link(doc, list, files, tid, "Plugins",
                 "Choose the plugins " + tid + " loads", "plugins");
}

std::string plugin_auto_key(const std::string &resource) {
  const std::string marker = std::string(".") + kPluginAutoFile;
  const size_t at = resource.rfind(marker);

  if (at == std::string::npos || !resource.ends_with(".xml"))
    return {};

  const size_t from = at + marker.size();
  const std::string key = resource.substr(from, resource.size() - from - 4);
  const std::string scope = folded_title(key, true);

  return key == "index" || key == kProcessListKey || process_key_pid(key) > 0 ||
                 key == kProcessAutoKey ||
                 process_scope(decode_hex_id(key, kProcessAutoPrefix)) ||
                 scope == kPluginEveryTitle || valid_title_id(scope)
             ? key
             : std::string();
}

std::string plugin_auto_xml(const std::string &key) {
  XMLDocument doc;
  XMLElement *list = nullptr;
  const std::string page = kPluginAutoPage + key;

  if (key == "index") {
    list = begin_settings_doc(doc, page.c_str(), "Plugin Autoload");
    append_autoload_titles(doc, list);
  } else if (key == kProcessAutoKey) {
    list = begin_settings_doc(doc, page.c_str(), "System Processes");
    append_autoload_processes(doc, list);
  } else if (const std::string scope = decode_hex_id(key, kProcessAutoPrefix);
             process_scope(scope)) {
    std::string title = scope;

    for (const RunningProcess &process : running_processes())
      if (folded_title(process.name, true) == scope)
        title = process.name;

    list = begin_settings_doc(doc, page.c_str(), title);
    append_title_plugins(doc, list, scope);
  } else if (key == kProcessListKey) {
    list = begin_settings_doc(doc, page.c_str(), "Running Processes");
    append_processes(doc, list);
  } else if (const int pid = process_key_pid(key); pid > 0) {
    const std::vector<RunningProcess> processes = running_processes();
    const auto found = std::find_if(
        processes.begin(), processes.end(),
        [pid](const RunningProcess &process) { return process.pid == pid; });

    list = begin_settings_doc(
        doc, page.c_str(),
        found != processes.end() ? found->name : "PID " + std::to_string(pid));

    if (found != processes.end())
      append_process_plugins(doc, list, *found);
    else if ((plugin_rows_pending = processes.empty()))
      add_label(doc, list, "id_no_processes_label",
                "Process list loading; reopen Toolbox");
    else
      add_label(doc, list, "id_no_processes_label",
                "This process is no longer running");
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
