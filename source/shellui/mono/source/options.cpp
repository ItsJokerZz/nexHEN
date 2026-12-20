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

// Mono/PUI features ported from OSM-Made/Orbis-Toolbox.

#include "json.h"

#include "config.h"
#include "ipc.h"
#include "log.h"
#include "payload.h"
#include "playtime.h"
#include "process.h"
#include "sdk_defs.h"
#include "system.h"
#include "system_includes.h"
#include "version.h"

#include "defs.h"
#include "folders.h"
#include "funcs.h"
#include "helpers.h"
#include "hooks_internal.h"
#include "nav_patch.h"
#include "overlay.h"
#include "shellui_hooks.h"
#include "toolbox_internal.h"
#include "ui.h"
#include "utilities.h"

#include <cmath>
#include <sys/syscall.h>

namespace {

#ifdef __ORBIS__
struct title_name_cache {
  std::mutex lock;
  bool loaded = false;
  std::map<std::string, std::string> names;
};

title_name_cache &cached_title_names() {
  static title_name_cache cache;

  return cache;
}

void forget_title_names() {
  title_name_cache &cache = cached_title_names();
  std::lock_guard<std::mutex> guard(cache.lock);

  cache.loaded = false;
}
#endif
constexpr size_t kTitleNameBytes = 128;
constexpr char kRenameUri[] = NAME "?Rename";

bool rename_target(const std::string &id) {
  return id.size() == 9 && std::all_of(id.begin(), id.end(), [](char c) {
           return isalnum((unsigned char)c);
         });
}

std::string stock_title_name(const std::string &id) {
  for (const InstalledTitle &title : read_title_list(false))
    if (title.id == id)
      return title.name;

  return {};
}

std::string clean_title_name(const std::string &text) {
  std::string name;

  for (unsigned char c : text)
    if (c >= 0x20 && c != 0x7f)
      name += (char)c;

  size_t first = name.find_first_not_of(' ');

  if (first == std::string::npos)
    return {};

  name = name.substr(first, name.find_last_not_of(' ') - first + 1);

  if (name.size() > kTitleNameBytes) {
    name.resize(kTitleNameBytes);

    while (!name.empty() && ((unsigned char)name.back() & 0xC0) == 0x80)
      name.pop_back();

    if (!name.empty() && (unsigned char)name.back() >= 0xC0)
      name.pop_back();
  }

  return name;
}

bool save_title_names(const std::map<std::string, std::string> &names) {
  std::string text = nlohmann::json(names).dump(2) + "\n";
  std::string temp = std::string(TITLE_NAMES_FILE) + ".tmp";
  FILE *file = fopen(temp.c_str(), "wb");

  if (!file) {
    hen_log(ERROR, "[Rename] Could not create %s: %s", temp.c_str(),
            sce_error(errno).c_str());
    return false;
  }

  bool written = fwrite(text.data(), 1, text.size(), file) == text.size();

  written = fclose(file) == 0 && written;

  if (!written || rename(temp.c_str(), TITLE_NAMES_FILE) != 0) {
    hen_log(ERROR, "[Rename] Could not write %s: %s", TITLE_NAMES_FILE,
            sce_error(errno).c_str());
    remove(temp.c_str());
    return false;
  }

  return true;
}

void set_title_name(const std::string &id, const std::string &text) {
  std::map<std::string, std::string> names = load_title_names();
  std::string name = clean_title_name(text);

  if (name.empty() || name == stock_title_name(id)) {
    if (!names.erase(id))
      return;

    hen_log(INFO, "[Rename] %s has its own name again", id.c_str());
  } else if (names[id] == name) {
    return;
  } else {
    names[id] = name;
    hen_log(INFO, "[Rename] %s is now shown as %s", id.c_str(), name.c_str());
  }

  if (!save_title_names(names))
    return;

#ifdef __ORBIS__
  forget_title_names();
  refresh_home_titles();
#endif
#ifdef __PROSPERO__
  refresh_home_folders();
  push_title_names();
#endif
}
}

std::map<std::string, std::string> load_title_names() {
  std::map<std::string, std::string> names;
  nlohmann::json root =
      nlohmann::json::parse(read_text_file(TITLE_NAMES_FILE), nullptr, false);

  if (!root.is_object())
    return names;

  for (auto &[id, name] : root.items())
    if (rename_target(id) && name.is_string() &&
        !name.get<std::string>().empty())
      names[id] = name.get<std::string>();

  return names;
}

void rename_title(const std::string &id, std::function<void()> finished) {
  if (!rename_target(id)) {
    hen_log(WARN, "[Rename] No title to rename");

    if (finished)
      finished();

    return;
  }

  std::map<std::string, std::string> names = load_title_names();
  auto custom = names.find(id);
  std::string initial =
      custom != names.end() ? custom->second : stock_title_name(id);

  hen_log(INFO, "[Rename] Asking for a new name for %s (now %s)", id.c_str(),
          initial.c_str());
  request_keyboard("Rename", initial, kTitleNameBytes, 0, true,
                   [id, finished](bool accepted, const std::string &text) {
                     if (accepted)
                       set_title_name(id, text);

                     if (finished)
                       finished();
                   });
}

bool handle_rename_uri(const std::string &uri) {
  size_t at = uri.find(kRenameUri);

  if (at == std::string::npos)
    return false;

  size_t key = uri.find("titleid=", at);

  rename_title(key == std::string::npos ? "" : uri.substr(key + 8, 9));

  return true;
}

std::string rename_option_uri(const std::string &id) {
  return std::string(kRenameUri) + "&titleid=" + id;
}

#ifdef __ORBIS__

unsigned option_quit_hook, option_build_hook, option_add_hook;
unsigned title_name_hook;
static MonoObject *option_cheats_owner;
void (*option_add)(MonoObject *, MonoString *, uint64_t, uint64_t, MonoString *,
                   MonoString *);

static bool game_title(const std::string &id) {
  static constexpr const char *games[] = {"CUSA", "SCES", "SCUS", "SLES",
                                          "SLPM", "SLPS", "SLUS"};

  for (const char *prefix : games)
    if (id.compare(0, 4, prefix) == 0)
      return true;

  return false;
}

static void add_cheats_option(MonoObject *factory, MonoString *title) {
  const std::string target =
      "pssettings:play?mode=settings&function=nexhen_toolbox&section=cheats&"
      "titleid=" +
      Mono_to_String(title);
  MonoRoot label(
      (MonoObject *)mono_string_new(Root_Domain, "★ Cheats & Patches"));
  MonoRoot uri((MonoObject *)mono_string_new(Root_Domain, target.c_str()));

  if (!label.get() || !uri.get())
    return;

  option_add(factory, (MonoString *)label.get(), 0, 0, title,
             (MonoString *)uri.get());
  option_cheats_owner = factory;
}

static void add_delete_update_option(MonoObject *factory, MonoString *title,
                                     const std::string &id) {
  if (id.size() != 9)
    return;

  for (char c : id)
    if (!isalnum((unsigned char)c))
      return;

  MonoRoot label((MonoObject *)mono_string_new(Root_Domain, "★ Delete Update"));
  MonoRoot uri((MonoObject *)mono_string_new(
      Root_Domain, ("appinst:pat-uninstall?titleid=" + id).c_str()));

  if (!label.get() || !uri.get())
    return;

  option_add(factory, (MonoString *)label.get(), 0, 0, title,
             (MonoString *)uri.get());
}

static void add_rename_option(MonoObject *factory, MonoString *title,
                              const std::string &id) {
  const std::string target =
      "pssettings:play?mode=settings&function=nexhen_toolbox&section=rename&"
      "titleid=" +
      id;
  MonoRoot label((MonoObject *)mono_string_new(Root_Domain, "★ Rename"));
  MonoRoot uri((MonoObject *)mono_string_new(Root_Domain, target.c_str()));

  if (!label.get() || !uri.get())
    return;

  option_add(factory, (MonoString *)label.get(), 0, 0, title,
             (MonoString *)uri.get());
}

constexpr int kInfoVersion = 2;
constexpr int kInfoSize = 3;
constexpr int kInfoDownload = 6;
constexpr int kInfoStarting = 7;
constexpr const char *kInfoSpace = "Sce.Vsh.ShellUI.ContentInformation";

static void add_play_time_row(MonoObject *scene) {
  MonoObject *id = get_field_value(scene, "m_titleId");
  MonoObject *list = get_field_value(scene, "m_infoListPanel");

  if (!id || !list)
    return;

  const std::string key = Mono_to_String((MonoString *)id);

  if (!rename_target(key))
    return;

  const std::map<std::string, play_record> records = load_play_time();
  auto found = records.find(key);
  const std::string text = found == records.end() || !found->second.seconds
                               ? "None yet"
                               : play_time_text(found->second.seconds);
  MonoClass *panel_class =
      mono_class_from_name(AppSystem_img, kInfoSpace, "ContentInfoPanel");
  MonoClass *list_class =
      mono_class_from_name(AppSystem_img, kInfoSpace, "ScrollPanelExtender");
  MonoRoot panel(panel_class ? new_instance(panel_class) : nullptr);
  MonoRoot title((MonoObject *)mono_string_new(Root_Domain, "Play time"));
  MonoRoot value((MonoObject *)mono_string_new(Root_Domain, text.c_str()));
  int type = 0, ok = 0;
  void *ctor_args[] = {&type, title.get(), value.get()};

  if (!panel.get() || !list_class)
    return;

  invoke_by_desc(panel_class,
                 ":.ctor(Sce.Vsh.ShellUI.ContentInformation.ItemType,string,"
                 "string)",
                 panel.get(), ctor_args, &ok);

  if (!ok) {
    hen_log(WARN, "[PlayTime] Could not build the Information row");
    return;
  }

  void *append_args[] = {list, panel.get()};

  invoke_managed(find_method(list_class, "AppendBottom", 2), nullptr,
                 append_args, &ok);

  if (!ok)
    hen_log(WARN, "[PlayTime] Could not add the Information row");
}

static void drop_info_rows() {
  MonoClass *scene =
      mono_class_from_name(AppSystem_img, kInfoSpace, "ContentInfoScene");
  MonoClass *type = mono_class_from_name(AppSystem_img, kInfoSpace, "ItemType");
  MonoClassField *field =
      scene ? mono_class_get_field_from_name(scene, "s_showItemList") : nullptr;
  MonoVTable *vtable = field ? mono_class_vtable(Root_Domain, scene) : nullptr;
  MonoArray *lists = nullptr;

  if (!type || !vtable)
    return;

  mono_field_static_get_value(vtable, field, &lists);

  const uintptr_t count = lists ? mono_array_length(lists) : 0;

  for (uintptr_t i = 0; i < count; ++i) {
    MonoArray *items =
        *(MonoArray **)mono_array_addr_with_size(lists, sizeof(void *), i);
    const uintptr_t length = items ? mono_array_length(items) : 0;
    std::vector<int32_t> kept;

    for (uintptr_t j = 0; j < length; ++j) {
      const int32_t item =
          *(int32_t *)mono_array_addr_with_size(items, sizeof(int32_t), j);

      if (item != kInfoDownload && item != kInfoStarting)
        kept.push_back(item);
    }

    if (kept.size() == length)
      continue;

    MonoArray *filtered = mono_array_new(Root_Domain, type, kept.size());

    if (!filtered)
      continue;

    for (uintptr_t j = 0; j < kept.size(); ++j)
      *(int32_t *)mono_array_addr_with_size(filtered, sizeof(int32_t), j) =
          kept[j];

    mono_array_setref(lists, i, (MonoObject *)filtered);
  }
}

struct info_size {
  std::string id, text;
};

static info_size &shown_size() {
  static info_size size;

  return size;
}

static void set_info_value(MonoObject *scene, int type,
                           const std::string &text) {
  MonoRoot value((MonoObject *)mono_string_new(Root_Domain, text.c_str()));
  void *args[] = {&type, value.get()};

  invoke_managed(
      find_method(mono_object_get_class(scene), "updateInfoItemValue", 2),
      scene, args);
}

static void fix_info_rows(MonoObject *scene) {
  MonoObject *id = get_field_value(scene, "m_titleId");

  if (!id)
    return;

  const std::string key = Mono_to_String((MonoString *)id);

  if (!rename_target(key))
    return;

  std::string version = installed_title_version(key);

  if (version.size() > 1 && version[0] == '0' && version[1] != '.')
    version.erase(0, 1);

  if (!version.empty())
    set_info_value(scene, kInfoVersion, version);

  std::string blob;
  info_size &size = shown_size();

  size = {};

  if (ipc_send(LIST, {(int32_t)LIST_APP_SIZE, false, key}, &blob)) {
    const std::string text = human_size(strtoull(blob.c_str(), nullptr, 10));

    if (!text.empty()) {
      size = {key, text};
      set_info_value(scene, kInfoSize, text);
    }
  }
}

unsigned content_items_hook, info_value_hook;

void content_items_detour(MonoObject *scene) {
  MonoHookScope active;

  if (scene && !stopping()) {
    drop_info_rows();
    add_play_time_row(scene);
  }

  original<void (*)(MonoObject *)>(content_items_hook)(scene);

  if (scene && !stopping())
    fix_info_rows(scene);
}

void info_value_detour(MonoObject *scene, int type, MonoString *value) {
  MonoHookScope active;
  const info_size &size = shown_size();

  if (type == kInfoSize && scene && !size.text.empty()) {
    MonoObject *id = get_field_value(scene, "m_titleId");

    if (id && Mono_to_String((MonoString *)id) == size.id)
      value = mono_string_new(Root_Domain, size.text.c_str());
  }

  original<void (*)(MonoObject *, int, MonoString *)>(info_value_hook)(
      scene, type, value);
}

uint64_t option_quit_detour(MonoObject *factory, MonoString *title) {
  MonoHookScope active;
  const bool add = !stopping() && factory && title && option_add &&
                   factory != option_cheats_owner &&
                   game_title(Mono_to_String(title));
  uint64_t result = original<uint64_t (*)(MonoObject *, MonoString *)>(
      option_quit_hook)(factory, title);

  if (add && !stopping())
    add_cheats_option(factory, title);

  return result;
}

static bool dropped_option(const std::string &msg) {
  if (msg == "msg_health_safety" || msg == "msg_intellectual_property_notices")
    return true;

  return (shellui_options() & SHELLUI_OPTION_HIDE_PSN) &&
         (msg == "msg_upload_download_savedata" ||
          msg == "msg_check_for_update");
}

static void drop_options(MonoObject *list) {
  if (!list)
    return;

  auto *klass = mono_object_get_class(list);
  auto *remove = find_method(klass, "RemoveAt", 1);
  int count = Get_Property<int>(klass, list, "Count");

  if (!remove || count < 1 || count > 64)
    return;

  for (int i = count - 1; i >= 0; --i) {
    void *index[] = {&i};
    MonoRoot item(call_method(list, "get_Item", 1, index));
    MonoObject *msg = get_field_value(item.get(), "MsgId");
    int ok = 0;

    if (msg && dropped_option(Mono_to_String((MonoString *)msg)))
      invoke_managed(remove, list, index, &ok);
  }
}

MonoString *title_name_detour(MonoObject *item) {
  MonoHookScope active;
  MonoString *name =
      original<MonoString *(*)(MonoObject *)>(title_name_hook)(item);
  MonoObject *id =
      item ? get_property_object(mono_object_get_class(item), item, "TitleId")
           : nullptr;

  if (!id)
    return name;

  const std::string key = Mono_to_String((MonoString *)id);
  title_name_cache &cache = cached_title_names();
  std::lock_guard<std::mutex> guard(cache.lock);

  if (!cache.loaded) {
    cache.names = load_title_names();
    cache.loaded = true;
  }

  auto found = cache.names.find(key);

  return found == cache.names.end()
             ? name
             : mono_string_new(Root_Domain, found->second.c_str());
}

uint64_t option_build_detour(MonoObject *factory) {
  MonoHookScope active;
  const bool ours =
      !stopping() && factory && option_add && factory != option_cheats_owner;
  const std::string id =
      ours ? get_property_value(factory, "TitleId") : std::string();
  MonoRoot title(game_title(id)
                     ? (MonoObject *)mono_string_new(Root_Domain, id.c_str())
                     : nullptr);

  const bool running =
      title.get() &&
      Get_Property<bool>(mono_object_get_class(factory), factory, "AppRunning");

  if (title.get() && !running)
    add_cheats_option(factory, (MonoString *)title.get());

  uint64_t result =
      original<uint64_t (*)(MonoObject *)>(option_build_hook)(factory);

  if (title.get() && !stopping() && factory != option_cheats_owner)
    add_cheats_option(factory, (MonoString *)title.get());

  if (title.get() && !stopping())
    add_delete_update_option(factory, (MonoString *)title.get(), id);

  if (title.get() && !stopping())
    add_rename_option(factory, (MonoString *)title.get(), id);

  if (!stopping())
    drop_options((MonoObject *)result);

  option_cheats_owner = nullptr;

  return result;
}

static bool foreign_option_label(const std::string &label) {
  std::string lower = label;

  for (char &c : lower)
    c = (char)tolower((unsigned char)c);

  return lower.find("goldhen") != std::string::npos;
}

MonoObject *option_add_detour(MonoObject *factory, MonoString *label,
                              uint64_t first, uint64_t second,
                              MonoString *title, MonoString *uri) {
  MonoHookScope active;

  const std::string text = label ? Mono_to_String(label) : std::string();
  const bool foreign = !stopping() && foreign_option_label(text);

  if (foreign)
    return nullptr;

  return original<MonoObject *(*)(MonoObject *, MonoString *, uint64_t,
                                  uint64_t, MonoString *, MonoString *)>(
      option_add_hook)(factory, label, first, second, title, uri);
}

#endif

#ifdef __PROSPERO__

static std::string option_title_id(const std::string &url) {
  const size_t fragment = url.find('#');
  const size_t end = std::min(fragment, url.size());
  for (const char *key : {"titleid=", "id="}) {
    size_t at = url.find('?');
    while (at < end) {
      const size_t start = at + 1;
      at = std::min(url.find('&', start), end);
      const size_t n = strlen(key);
      if (at - start != n + 9 || strncasecmp(url.data() + start, key, n) != 0)
        continue;
      std::string title = url.substr(start + n, 9);
      if (std::all_of(title.begin(), title.end(),
                      [](unsigned char c) { return isalnum(c); }))
        return title;
    }
  }

  return {};
}

static bool option_contains_title(const std::string &url,
                                  const std::string &title) {
  if (title.empty())
    return false;

  const std::string key = "nexhenTitles=";
  size_t start = url.find(key);

  if (start == std::string::npos)
    return false;

  start += key.size();
  size_t end = url.find_first_of("&#", start);
  std::string titles = url.substr(start, end - start);

  for (size_t at = 0; at < titles.size(); ++at)
    if (titles[at] == '%' && at + 2 < titles.size() &&
        tolower((unsigned char)titles[at + 1]) == '2' &&
        tolower((unsigned char)titles[at + 2]) == 'c') {
      titles.replace(at, 3, ",");
    }

  size_t at = 0;
  while (at <= titles.size()) {
    size_t separator = titles.find(',', at);
    if (separator == std::string::npos)
      separator = titles.size();

    if (titles.compare(at, separator - at, title) == 0)
      return true;

    if (separator == titles.size())
      break;
    at = separator + 1;
  }

  return false;
}

static void add_option_entry(MonoObject *inst, MonoObject *array,
                             const char *id, const std::string &label,
                             const std::string &url, MonoString *actionId,
                             MonoObject *subMenu, bool enable) {
  MonoRoot id_root(
      reinterpret_cast<MonoObject *>(mono_string_new(Root_Domain, id)));
  MonoRoot label_root(reinterpret_cast<MonoObject *>(
      mono_string_new(Root_Domain, label.c_str())));
  MonoRoot url_root(reinterpret_cast<MonoObject *>(
      mono_string_new(Root_Domain, url.c_str())));

  createJson_orig(inst, array, reinterpret_cast<MonoString *>(id_root.get()),
                  reinterpret_cast<MonoString *>(label_root.get()),
                  reinterpret_cast<MonoString *>(url_root.get()), actionId,
                  nullptr, subMenu, enable);
}

void create_json_detour(MonoObject *inst, MonoObject *array, MonoString *id,
                        MonoString *label, MonoString *actionUrl,
                        MonoString *actionId, MonoString *messageId,
                        MonoObject *subMenu, bool enable) {
  std::string id_string = Mono_to_String(id);
  std::string url = Mono_to_String(actionUrl);
  std::string title = option_title_id(url);
  std::string label_text = Mono_to_String(label);
  bool play_label = label_text == "Play" || label_text == "Play Game" ||
                    label_text == "Start";
  bool play_uri = url.find("psgm:play") != std::string::npos;
  std::string running_title = (play_label || play_uri) ? app_tid() : "";

  bool close_running_game =
      (play_label || play_uri) && !title.empty() && title == running_title;
  bool close_running_folder =
      play_label && option_contains_title(url, running_title);
  close_running_game = close_running_game || close_running_folder;

  MonoRoot close_label(close_running_game
                           ? reinterpret_cast<MonoObject *>(
                                 mono_string_new(Root_Domain, "Close Game"))
                           : nullptr);

  if (close_running_game) {
    label = reinterpret_cast<MonoString *>(close_label.get());
    messageId = nullptr;
  }

  if (id_string.starts_with("MENU_ID_DEBUG_"))
    return;

  if (id_string == "MENU_ID_SAVE_DATA_MANAGEMENT_PS4_MANUAL" ||
      id_string == "MENU_ID_SAVE_DATA_MANAGEMENT_PS5_AUTO" ||
      id_string == "MENU_ID_INTELLECTUAL_PROPERTY_NOTICES")
    return;

  std::string folder_title;

  switch (folder_menu_step(title, &folder_title)) {
  case FolderMenuStep::Start: {
    MonoRoot array_root(array);
    MonoRoot no_action(
        reinterpret_cast<MonoObject *>(mono_string_new(Root_Domain, "")));
    MonoString *action = reinterpret_cast<MonoString *>(no_action.get());
    std::string suffix = "&titleid=" + folder_title;

    add_option_entry(inst, array, "MENU_ID_FOLDER_EDIT", "★ Edit Folder",
                     std::string(NAME) + "?FolderEdit" + suffix, action,
                     nullptr, true);

    add_option_entry(inst, array, "MENU_ID_FOLDER_RENAME", "★ Rename Folder",
                     std::string(NAME) + "?FolderRename" + suffix, action,
                     nullptr, true);
    add_option_entry(inst, array, "MENU_ID_FOLDER_DELETE", "★ Delete Folder",
                     std::string(NAME) + "?FolderDelete" + suffix, action,
                     nullptr, true);

    return;
  }
  case FolderMenuStep::Drop:
    return;
  case FolderMenuStep::None:
    break;
  }

  if (id_string == "MENU_ID_CHECK_PATCH") {
    MonoRoot array_root(array), sub_root(subMenu);
    MonoRoot action_root(reinterpret_cast<MonoObject *>(actionId));

    add_option_entry(inst, array, "MENU_ID_CHEATS", "★ Cheats & Patches",
                     std::string(NAME) + "?Cheats" +
                         (title.empty() ? "" : "&titleid=" + title),
                     actionId, subMenu, enable);

    if (!title.empty())
      add_option_entry(inst, array, "MENU_ID_RENAME_TITLE", "★ Rename",
                       rename_option_uri(title), actionId, subMenu, enable);

    if (!title.empty() && app_tid() != title) {
      add_option_entry(inst, array, "MENU_ID_REMOVE_UPDATE", "★ Delete Update",
                       "psappinst:pat-uninstall?titleid=" + title, actionId,
                       subMenu, enable);
    }

    if (!title.empty() && home_folders_active())
      for (const FolderOption &option : folder_options(title))
        add_option_entry(inst, array, option.id.c_str(), option.label,
                         option.url, actionId, subMenu, true);

    return;
  }

  if (id_string == "MENU_ID_GAME_DATA_MANAGEMENT" &&
      (title.starts_with("CUSA") || title.starts_with("PPSA"))) {
    MonoRoot array_root(array), sub_root(subMenu);
    MonoRoot action_root(reinterpret_cast<MonoObject *>(actionId));

    add_option_entry(inst, array, "MENU_ID_GAME_HUB", "Go to Game Hub",
                     "psgamehub:main?titleId=" + title, actionId, subMenu,
                     enable);
  }

  createJson_orig(inst, array, id, label, actionUrl, actionId, messageId,
                  subMenu, enable);
}

#endif
