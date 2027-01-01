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

#include "config.h"
#include "ipc.h"
#include "log.h"
#include "payload.h"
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
#include "ui.h"
#include "utilities.h"

#include <cmath>
#include <sys/syscall.h>

#ifdef __ORBIS__

void on_render_detour(MonoObject *instance) {
  MonoHookScope active;

  ((void (*)(MonoObject *))api->ui_trampoline)(instance);

  static unsigned frames;
  static int initialized;

  if (__atomic_load_n(&api->ui_stop, __ATOMIC_ACQUIRE)) {
    if (!api->ui_clean) {
      remove_title_ids();
      update_psn_tiles(false);
      release_toolbox_shortcut();
      refresh_quick_menu(true);
      remove_info_panel();
      remove_game_overlay();
      restore_version_string();

      for (auto &handle : payload_elements)
        release_handle(&handle);

      for (auto &handle : package_elements)
        release_handle(&handle);

      for (auto &handle : overlay_list_elements)
        release_handle(&handle);

      for (unsigned i = 0; i < SHELLUI_INTEGER_COUNT; ++i)
        release_slider_row(i);

      for (auto &handle : setting_elements)
        release_handle(&handle);

      __atomic_store_n(&api->ui_clean, 1, __ATOMIC_RELEASE);
    }
  } else {
    update_quick_menu();
    run_keyboard();

    sync_slider_rows();
    handle_pad_buttons();
    run_shortcut();
    sync_footer_hints();
    sync_debug_row();
    run_clock_pass();
    poll_update_prompt();
    sync_progress_bars();

    if (debug_notice_accepted())
      open_debug_settings();

    if (!initialized) {
      set_version_string((display_version() + " (" NAME " " + version_name +
                          "b" + build_number + ")")
                             .c_str());
      run_disc_pass();
      initialized = 1;
    }

    unsigned options = shellui_options();

    update_info_panel(options & SHELLUI_OPTION_OVERLAY);
    refresh_ps_plus_caption();

    if ((frames++ % 15) == 0) {
      sync_debug_gates();
      refresh_toolbox_shortcut();
      refresh_quick_menu();
      update_game_overlay();
      sync_setting_elements();

      if (options & SHELLUI_OPTION_TITLE_IDS)
        update_title_ids();
      else
        remove_title_ids();

      update_psn_tiles(shellui_options() & SHELLUI_OPTION_HIDE_PSN);
    } else {
      if (game_overlay_settling())
        update_game_overlay();

      if (options & SHELLUI_OPTION_TITLE_IDS)
        place_title_ids();
    }
  }
}

#endif

#ifdef __PROSPERO__

static const char *refresh_key_for_page(const std::string &id) {
  if (id == "id_debug_settings")
    return open_page == "cheats" ? "cheats" : toolbox_refresh_key();

  if (id == "id_cheats")
    return "cheats";

  if (id == "id_auto_payloads")
    return "auto_payloads";

  if (id == "id_plugins")
    return "plugins";

  if (id == "id_package_installer")
    return "pkg";

  if (id == "id_pkg_queue")
    return "pkg_queue";

  if (id == kOverlayOrderPage)
    return "overlay_order";

  if (id == kFolderSortPage)
    return kFolderSortKey;

  static std::string keyed;

  if (id.starts_with(kPluginAutoPage)) {
    keyed = kPluginAutoFile + id.substr(strlen(kPluginAutoPage));
    return keyed.c_str();
  }

  if (id.starts_with(kStorageFolderPage)) {
    keyed = kStorageFolderFile + id.substr(strlen(kStorageFolderPage));
    return keyed.c_str();
  }

  return nullptr;
}

std::string focused_item_id() {
  MonoClass *klass = settings_class("UIManager");

  if (!klass)
    return std::string();

  MonoObject *manager = Get_Property<MonoObject *>(klass, nullptr, "Instance");

  if (!manager)
    return std::string();

  MonoRoot focused(call_method(manager, "GetFocusedMenuItem", 0));

  return focused.get() ? get_property_value(focused.get(), "Id")
                       : std::string();
}

static bool remove_focused_queue_entry() {
  std::string id = focused_item_id();

  for (const pkg_file_ident &row : pkg_queue_rows) {
    if (row.ident != id)
      continue;

    return ipc_send(ACTION, {(int32_t)ACTION_PKG_QUEUE_REMOVE, row.full_path});
  }

  return false;
}

// Rows go by position, because two delays can have the same name.
static bool load_order_row(const std::string &id,
                           std::vector<std::string> &names, size_t &index) {
  bool found = false;

  for (const xml_file_ident &entry : xml_files) {
    if (!entry.auto_load || entry.plugin)
      continue;

    if (entry.ident == id) {
      index = names.size();
      found = true;
    }

    names.push_back(entry.file);
  }

  return found;
}

static void save_load_order(MonoObject *element,
                            const std::vector<std::string> &names,
                            size_t focus) {
  if (!save_order(names))
    return;

  pending_focus =
      (payload_delay(names[focus]) ? kPayloadDelayPrefix : kAutoPayloadPrefix) +
      std::to_string(focus + 1);

  queue_page_refresh(element, "auto_payloads");
}

void next_payload_delay(MonoObject *element, const std::string &id) {
  static constexpr unsigned lengths[] = {1, 3, 5, 10, 15, 30, 60};
  std::vector<std::string> names;
  size_t index = 0;

  if (!load_order_row(id, names, index))
    return;

  const unsigned *next = std::upper_bound(
      std::begin(lengths), std::end(lengths), payload_delay(names[index]));

  names[index] =
      "!" + std::to_string(next == std::end(lengths) ? lengths[0] : *next);
  save_load_order(element, names, index);
}

static void edit_load_order(MonoObject *page, int down) {
  std::vector<std::string> names;
  size_t index = 0;

  if (!load_order_row(focused_item_id(), names, index))
    return;

  const int delay = (int)payload_delay(names[index]);
  const bool shorter = down & kPadLeft;

  if (delay && ((down & kPadSquare) || (shorter && delay == 1))) {
    names.erase(names.begin() + index);
    index -= index > 0;
  } else if (down & kPadSquare) {
    names.insert(names.begin() + ++index, "!5");
  } else if (down & (kPadL1 | kPadR1)) {
    const bool up = down & kPadL1;

    if (up ? index == 0 : index + 1 >= names.size())
      return;

    const size_t target = up ? index - 1 : index + 1;

    std::swap(names[index], names[target]);
    index = target;
  } else {
    const int length = std::min(delay + (shorter ? -1 : 1), 999);

    if (!delay || length == delay)
      return;

    names[index] = "!" + std::to_string(length);
  }

  save_load_order(page, names, index);
}

static bool move_focused_overlay_row(MonoObject *page, int delta) {
  const std::string id = focused_item_id();
  const int slot = overlay_row_number(id) - 1;
  const int target = slot + delta;

  if (slot < 0 || target < 0 || slot >= (int)overlay_row_count ||
      target >= (int)overlay_row_count)
    return false;

  unsigned rows[overlay_row_count];

  overlay_order_rows(overlay_settings().order, rows);
  std::swap(rows[slot], rows[target]);

  const unsigned code = overlay_order_code(rows);

  if (!ipc_send(SET_SETTING, {"overlay.order", (int32_t)code}))
    return false;

  pending_focus = kOverlayRowPrefix + std::to_string(target + 1);

  queue_page_refresh(page, "overlay_order");

  return true;
}

static bool move_focused_folder_game(MonoObject *page, int delta) {
  const std::string id = focused_item_id();

  if (!id.starts_with(kFolderSlotPrefix))
    return false;

  int target = folder_draft_swap(
      (int)std::strtoul(id.c_str() + strlen(kFolderSlotPrefix), nullptr, 10),
      delta);

  if (target < 0)
    return false;

  pending_focus = kFolderSlotPrefix + std::to_string(target);
  queue_page_refresh(page, kFolderSortKey);

  return true;
}

static void poll_hint_buttons() {
  if (refresh_manager || !our_settings_page())
    return;

  int down = read_pad_buttons_down();

  if (!(down &
        (kPadSquare | kPadTriangle | kPadL1 | kPadR1 | kPadLeft | kPadRight)))
    return;

  MonoObject *page = current_setting_page();

  if (!page)
    return;

  const char *key = refresh_key_for_page(get_property_value(page, "Id"));

  if (!key)
    return;

  if (!(down & kPadTriangle) && strcmp(key, "auto_payloads") == 0) {
    edit_load_order(page, down);
    return;
  }

  if (down & kPadSquare) {
    if (strcmp(key, "pkg_queue") == 0 && remove_focused_queue_entry())
      queue_page_refresh(page, key);

    return;
  }

  if (down & (kPadL1 | kPadR1)) {
    if (strcmp(key, "overlay_order") == 0)
      move_focused_overlay_row(page, (down & kPadL1) ? -1 : 1);
    else if (strcmp(key, kFolderSortKey) == 0)
      move_focused_folder_game(page, (down & kPadL1) ? -1 : 1);
    else if (strcmp(key, "cheats") == 0 &&
             step_cheat_tab((down & kPadL1) ? -1 : 1))
      queue_page_refresh(page, key);

    return;
  }

  if (!(down & kPadTriangle) || strcmp(key, kFolderSortKey) == 0)
    return;

  if (strcmp(key, "cheats") == 0)
    ipc_send(LIST, {(int32_t)LIST_CHEATS, true});

  rescan_storage_for(key);
  queue_page_refresh(page, key);
}

void on_render_detour(MonoObject *Instance) {
  if (!OnRender_orig)
    return;

  flush_sliders();
  run_pending_folder_edit();
  run_keyboard();

  align_right_hints();
  poll_hint_buttons();
  run_pending_page_refresh();
  sync_debug_row();
  run_clock_pass();
  pump_debug_notifications();
  poll_update_prompt();
  sync_progress_bars();

  if (debug_notice_accepted())
    open_debug_settings();

  static bool disc_pass_done = false;

  if (!disc_pass_done) {
    disc_pass_done = true;
    run_disc_pass();
  }

  if (!Game)
    return OnRender_orig(Instance);

  run_pending_app_reloads();

  static int wait = 0;

  if (wait > 0) {
    wait--;

    if (game_overlay_settling())
      update_game_overlay();

    return OnRender_orig(Instance);
  }

  update_game_overlay();
  update_info_panel(overlay_settings().options & SHELLUI_OPTION_OVERLAY);

  wait = 60;
  OnRender_orig(Instance);
}

#endif
