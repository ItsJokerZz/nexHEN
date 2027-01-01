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
#include "system_includes.h"
#include "xml.h"

#include "defs.h"
#include "funcs.h"
#include "helpers.h"
#include "toolbox_internal.h"

#ifdef __PROSPERO__
std::vector<xml_file_ident> xml_files;
#endif

namespace {
std::string payload_title(const std::string &name, bool running, int pid) {
  return running && pid > 0 ? name + " · PID " + std::to_string(pid) : name;
}

struct PayloadFile {
  std::string name;
  std::string path;
  bool running;
  bool autoload;
  int pid;
};

bool read_payload_list(std::vector<PayloadFile> &files) {
  XMLDocument catalogue;
  const std::string xml = daemon_list(LIST_PAYLOADS);

  catalogue.Parse(xml.c_str());

  XMLElement *root = catalogue.FirstChildElement("payloads");

  for (XMLElement *entry = root ? root->FirstChildElement("payload") : nullptr;
       entry; entry = entry->NextSiblingElement("payload")) {
    const char *name = entry->Attribute("name");
    const char *path = entry->Attribute("path");

    if (!name || !*name || strlen(name) > 255 || strchr(name, '/'))
      continue;

    files.push_back({name, path ? path : std::string(PAYLOAD_DIR) + name,
                     entry->BoolAttribute("running"),
                     entry->BoolAttribute("autoload"),
                     entry->IntAttribute("pid", 0)});
  }

  return root != nullptr;
}

#ifdef __PROSPERO__
// The daemon lists only payloads, in load order; the delays go between them.
void add_payload_delays(std::vector<PayloadFile> &files) {
  std::vector<std::string> names;

  for (const PayloadFile &file : files)
    names.push_back(file.name);

  names = sort_payloads(names);

  for (size_t i = 0; i < names.size(); ++i)
    if (payload_delay(names[i]))
      files.insert(files.begin() + i,
                   PayloadFile{names[i], "", false, false, 0});
}
#endif
}

namespace {
std::string payload_folder(const std::string &path) {
  const size_t at = path.rfind("/payloads/");

  return at == std::string::npos ? parent_dir(path)
                                 : display_dir(path.substr(0, at + 9));
}
}

std::string storage_folder_title(std::string folder, const std::string &kind,
                                 const char *label) {
  const std::string data = display_dir(DATA_DIR);
  std::string drive;

  if (folder == display_dir(HEN_DIRECTORY) + "/" + kind)
    return std::string(NAME_SYM " ") + label;

  if (folder.starts_with("/mnt/")) {
    const size_t slash = folder.find('/', 5);
    const std::string name = folder.substr(
        5, slash == std::string::npos ? std::string::npos : slash - 5);

    drive = (name.starts_with("usb") ? "USB " : "Extended Storage ") +
            name.substr(std::min<size_t>(3, name.size()));
    folder = slash == std::string::npos ? std::string() : folder.substr(slash);
  } else if (folder.starts_with(data + "/")) {
    folder.erase(0, data.size());
  }

  if (folder == "/" + kind || folder.ends_with("/" + kind))
    folder.resize(folder.size() - kind.size() - 1);

  while (!folder.empty() && folder.front() == '/')
    folder.erase(0, 1);

  if (folder.empty())
    return drive.empty() ? std::string("Data ") + label : drive;

  return drive.empty() ? folder : folder + " · " + drive;
}

void sort_storage_folders(std::vector<std::string> &folders,
                          const std::string &kind) {
  const std::string own = display_dir(HEN_DIRECTORY) + "/" + kind;

  std::sort(folders.begin(), folders.end(),
            [&](const std::string &a, const std::string &b) {
              return (a == own) != (b == own) ? a == own : a < b;
            });
}

void add_storage_folder_row(XMLDocument &doc, XMLElement *list,
                            const char *kind, const std::string &folder,
                            const std::string &title, size_t count,
                            const char *noun) {
  const std::string key = hex_id(kind, folder);
  XMLElement *row = add_row(doc, list, "link", kStorageFolderLink + key, title,
                            std::to_string(count) + " " + noun +
                                (count == 1 ? "" : "s") + " · " + folder,
                            "folder");

  row->SetAttribute("file", (kStorageFolderFile + key + ".xml").c_str());
  row->SetAttribute("target_id", (kStorageFolderPage + key).c_str());
}

std::string payload_refresh_page(const std::string &path) {
  return hex_id((std::string(kStorageFolderFile) + kPayloadFolderKey).c_str(),
                payload_folder(path));
}

void append_payload_folders(XMLDocument &doc, XMLElement *list) {
  std::vector<PayloadFile> files;
  std::vector<std::string> folders;
  const bool known = read_payload_list(files);

  for (const PayloadFile &file : files) {
    const std::string folder = payload_folder(file.path);

    if (std::find(folders.begin(), folders.end(), folder) == folders.end())
      folders.push_back(folder);
  }

  sort_storage_folders(folders, "payloads");

  for (const std::string &folder : folders)
    add_storage_folder_row(doc, list, kPayloadFolderKey, folder,
                           storage_folder_title(folder, "payloads", "Payloads"),
                           std::count_if(files.begin(), files.end(),
                                         [&](const PayloadFile &file) {
                                           return payload_folder(file.path) ==
                                                  folder;
                                         }),
                           "payload");

  if (folders.empty())
    add_label(doc, list, "id_no_payloads_label",
              known ? std::string("No payloads found in a payloads folder "
                                  "under /data or on a drive")
                    : std::string("Payload list loading; reopen Toolbox"));
}

void append_payloads(XMLDocument &doc, XMLElement *list, bool automatic,
                     const std::string &folder) {
#ifdef __PROSPERO__
  xml_files.clear();
#endif

  std::vector<PayloadFile> files;
  bool known = read_payload_list(files);
  size_t count = 0;

#ifdef __PROSPERO__
  if (automatic && !files.empty())
    add_payload_delays(files);
#endif

  for (const PayloadFile &file : files) {
    if (count >= kMaxRows)
      break;

    if (!automatic && payload_folder(file.path) != folder)
      continue;

#ifdef __PROSPERO__
    if (const unsigned seconds = payload_delay(file.name)) {
      const std::string id = row_id(kPayloadDelayPrefix, file.name, count++);

      add_row(doc, list, "button", id,
              "Wait " + std::to_string(seconds) +
                  (seconds == 1 ? " Second" : " Seconds"),
              "Square to remove · Press to change · Left or Right for 1 second",
              "clock");
      xml_files.push_back({false, id, file.name, "", "", true});
      continue;
    }
#endif

    const std::string id = row_id(
        automatic ? kAutoPayloadPrefix : kPayloadPrefix, file.name, count);
    std::string second_title =
        automatic       ? "Load this payload whenever " NAME_SYM " starts"
        : file.autoload ? "Loads automatically with " NAME_SYM
                        : "Start or stop this payload";
    const std::string where = parent_dir(file.path);

    if (folder.empty() && where != display_dir(PAYLOAD_DIR))
      second_title += " · " + where;

    bool enabled = false;

#ifdef __ORBIS__
    enabled = automatic ? file.autoload : file.running;
    payload_toggle_value(id, enabled);
#endif

    add_row(doc, list, "toggle_switch", id,
            automatic ? file.name
                      : payload_title(file.name, file.running, file.pid),
            second_title, automatic ? "autoload" : "payloads")
        ->SetAttribute("value", enabled ? "1" : "0");

#ifdef __PROSPERO__
    xml_files.push_back(
        {false, id, file.name, parent_dir(file.path), file.path, automatic});
#endif

    count++;
  }

  if (!count)
    add_label(doc, list,
              automatic ? "id_no_auto_payloads_label" : "id_no_payloads_label",
              !known ? std::string("Payload list loading; reopen Toolbox")
              : !folder.empty()
                  ? "No payloads found in " + folder
                  : std::string("No payloads found in a payloads "
                                "folder under /data or on a drive"));
}

std::string storage_folder_key(const std::string &resource) {
  const std::string marker = std::string(".") + kStorageFolderFile;
  const size_t at = resource.rfind(marker);

  if (at == std::string::npos || !resource.ends_with(".xml"))
    return {};

  const size_t from = at + marker.size();
  const std::string key = resource.substr(from, resource.size() - from - 4);
  const std::string folder =
      decode_hex_id(key, key.starts_with(kPluginFolderKey) ? kPluginFolderKey
                                                           : kPayloadFolderKey);

  return folder.starts_with("/") ? key : std::string();
}

std::string storage_folder_xml(const std::string &key) {
  const bool plugins = key.starts_with(kPluginFolderKey);
  const std::string folder =
      decode_hex_id(key, plugins ? kPluginFolderKey : kPayloadFolderKey);

  if (!folder.starts_with("/"))
    return {};

  XMLDocument doc;
  XMLElement *list = begin_settings_doc(
      doc, (kStorageFolderPage + key).c_str(),
      plugins ? storage_folder_title(folder, "plugins", "Plugins")
              : storage_folder_title(folder, "payloads", "Payloads"));

  if (plugins)
    append_plugin_folder(doc, list, folder);
  else
    append_payloads(doc, list, false, folder);

#ifdef __ORBIS__
  append_footer(doc, list);
#endif

  return print_settings_doc(doc);
}

#ifdef __ORBIS__

bool payload_toggle_value(const std::string &id, bool &enabled) {
  if (cheat_toggle_value(id, enabled) || patch_toggle_value(id, enabled))
    return true;

  if (!id.compare(0, strlen(kProcessPluginPrefix), kProcessPluginPrefix)) {
    const std::string key = decode_hex_id(id, kProcessPluginPrefix);
    const size_t bar = key.find('|');

    if (bar == std::string::npos)
      return false;

    const std::string name = key.substr(bar + 1);

    if (!pending_payload_value(name.c_str(), false, enabled, true))
      enabled = process_plugin_loaded(atoi(key.c_str()), name);

    return true;
  }

  bool rule = id.compare(0, strlen(kAutoPluginPrefix), kAutoPluginPrefix) == 0;
  bool plugin =
      rule || id.compare(0, strlen(kPluginPrefix), kPluginPrefix) == 0;
  bool automatic = rule || id.compare(0, strlen(kAutoPayloadPrefix),
                                      kAutoPayloadPrefix) == 0;
  const std::string prefix = rule        ? kAutoPluginPrefix
                             : plugin    ? kPluginPrefix
                             : automatic ? kAutoPayloadPrefix
                                         : kPayloadPrefix;

  if (id.compare(0, prefix.size(), prefix))
    return false;

  std::string name;
  const std::string encoded = id.substr(prefix.size());

  if (encoded.empty() || encoded.size() > 510 || encoded.size() % 2)
    return false;

  for (size_t i = 0; i < encoded.size(); i += 2) {
    auto digit = [](char c) {
      return c >= '0' && c <= '9'   ? c - '0'
             : c >= 'a' && c <= 'f' ? c - 'a' + 10
                                    : -1;
    };

    int a = digit(encoded[i]), b = digit(encoded[i + 1]);

    if (a < 0 || b < 0 || !(a * 16 + b) || a * 16 + b == '/')
      return false;

    name += static_cast<char>(a * 16 + b);
  }

  if (pending_payload_value(name.c_str(), automatic, enabled, plugin))
    return true;

  XMLDocument catalogue;
  std::string xml = plugin ? plugin_catalogue_copy() : payload_catalogue_copy();

  if (catalogue.Parse(xml.c_str()) != XML_SUCCESS)
    return false;

  XMLElement *root =
      catalogue.FirstChildElement(plugin ? "plugins" : "payloads");

  std::string scope;

  if (rule) {
    size_t bar = name.find('|');

    if (bar == std::string::npos)
      return false;

    scope = name.substr(0, bar);
    name.erase(0, bar + 1);
  }

  for (XMLElement *entry =
           root ? root->FirstChildElement(plugin ? "plugin" : "payload")
                : nullptr;
       entry;
       entry = entry->NextSiblingElement(plugin ? "plugin" : "payload")) {
    const char *file = entry->Attribute("name");

    if (rule && file && name == file) {
      const std::vector<std::string> titles =
          split_titles(entry->Attribute("auto_titles"));

      enabled =
          scope == kPluginEveryTitle
              ? entry->BoolAttribute("auto_all")
              : std::find(titles.begin(), titles.end(), scope) != titles.end();
      return true;
    }

    if (file && name == file) {
      enabled = entry->BoolAttribute(plugin      ? "loaded"
                                     : automatic ? "autoload"
                                                 : "running");
      return true;
    }
  }

  return false;
}

bool payload_row_key(const std::string &id, std::string &prefix,
                     std::string &key) {
  const size_t length = strlen(kAutoPayloadPrefix);

  if (id.size() <= length || id.compare(0, length, kAutoPayloadPrefix))
    return false;

  prefix = kAutoPayloadPrefix;
  key = id.substr(length);

  return true;
}

bool payload_row_title(const std::string &id, std::string &title) {
  const std::string name = decode_hex_id(id, kPayloadPrefix);

  if (name.empty())
    return false;

  std::vector<PayloadFile> files;

  read_payload_list(files);

  for (const PayloadFile &file : files) {
    if (file.name != name)
      continue;

    title = payload_title(file.name, file.running, file.pid);
    return true;
  }

  return false;
}

#endif
