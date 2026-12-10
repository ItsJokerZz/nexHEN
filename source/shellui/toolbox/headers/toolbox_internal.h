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
  lang_key title;
  const char *type;
  lang_key detail;
  const char *icon;
};

#ifdef __ORBIS__
inline constexpr const char *kDebugSettingsFile =
    "DebugSettings/data/debug_settings.xml";
#endif

#ifdef __PROSPERO__
inline constexpr const char *kDebugSettingsFile = "stock_debug_settings.xml";
#endif

inline constexpr size_t kMaxRows = 64;

inline constexpr ToolboxItem toolbox_items[] = {
    {"", "id_pkg_installer", lang_key::tb_pkg_installer_title, "setting_list",
     lang_key::tb_pkg_installer_detail, "package"},
    {"id_pkg_installer", "id_pkg_queue", lang_key::tb_pkg_queue_title,
     "setting_list", lang_key::tb_pkg_queue_detail, "queue"},
    {"", "id_payloads", lang_key::tb_payloads_title, "setting_list",
     lang_key::tb_payloads_detail, "payloads"},
    {"id_payloads", "id_payload_list", lang_key::tb_payload_list_title,
     "setting_list", lang_key::tb_payload_list_detail, "folder"},
    {"id_payloads", "id_auto_payloads", lang_key::tb_auto_payloads_title,
     "setting_list", lang_key::tb_auto_payloads_detail, "autoload"},
    {"", "id_plugins", lang_key::tb_plugins_title, "setting_list",
     lang_key::tb_plugins_detail, "plugins"},
    {"", "id_cheats", lang_key::tb_cheats_title, "setting_list",
     lang_key::tb_cheats_detail, "cheats"},
    {"id_cheats", "id_config_cheats_source", lang_key::tb_cheat_source_title,
     "list", lang_key::tb_cheat_source_detail, nullptr},
    {"id_config_cheats_source", "id_config_cheats_source_etahen",
     lang_key::none, "list_item", lang_key::none, nullptr},
    {"id_config_cheats_source", "id_config_cheats_source_goldhen",
     lang_key::none, "list_item", lang_key::none, nullptr},
    {"id_config_cheats_source", "id_config_cheats_source_onionhen",
     lang_key::none, "list_item", lang_key::none, nullptr},
    {"id_cheats", "id_dl_cheats", lang_key::tb_dl_cheats_title, "button",
     lang_key::tb_dl_cheats_detail, "download"},
    {"id_cheats", "id_dl_all_cheats", lang_key::tb_dl_all_cheats_title,
     "button", lang_key::tb_dl_all_cheats_detail, "download_all"},
    {"", "id_config", lang_key::tb_config_title, "setting_list",
     lang_key::tb_config_detail, "settings"},
    {"id_config", "id_services", lang_key::tb_services_title, "setting_list",
     lang_key::tb_services_detail, "services"},
#ifdef __ORBIS__
    {"id_services", "id_config_services_binsrv", lang_key::tb_srv_binsrv_title,
     "toggle_switch", lang_key::tb_srv_binsrv_detail, nullptr},
#endif
    {"id_services", "id_config_services_elfldr", lang_key::tb_srv_elfldr_title,
     "toggle_switch", lang_key::tb_srv_elfldr_detail, nullptr},
    {"id_services", "id_config_services_ftpsrv", lang_key::tb_srv_ftpsrv_title,
     "toggle_switch", lang_key::tb_srv_ftpsrv_detail, nullptr},
    {"id_services", "id_config_services_klogsrv",
     lang_key::tb_srv_klogsrv_title, "toggle_switch",
     lang_key::tb_srv_klogsrv_detail, nullptr},
    {"id_services", "id_config_services_websrv", lang_key::tb_srv_websrv_title,
     "toggle_switch", lang_key::tb_srv_websrv_detail, nullptr},
    {"id_services", "id_config_services_shsrv", lang_key::tb_srv_shsrv_title,
     "toggle_switch", lang_key::tb_srv_shsrv_detail, nullptr},
    {"id_services", "id_config_services_gdbsrv", lang_key::tb_srv_gdbsrv_title,
     "toggle_switch", lang_key::tb_srv_gdbsrv_detail, nullptr},
    {"id_services", "id_config_services_rpcsrv", lang_key::tb_srv_rpcsrv_title,
     "toggle_switch", lang_key::tb_srv_rpcsrv_detail, nullptr},
    {"id_config", "id_config_overlay", lang_key::tb_overlay_title,
     "setting_list", lang_key::tb_overlay_detail, "overlay"},
    {"id_config_overlay", "id_config_overlay_enable",
     lang_key::tb_overlay_enable_title, "toggle_switch",
     lang_key::tb_overlay_enable_detail, nullptr},
    {"id_config_overlay", "id_config_overlay_position",
     lang_key::tb_overlay_position_title, "list",
     lang_key::tb_overlay_position_detail, nullptr},
    {"id_config_overlay_position", "id_config_overlay_pos_tl",
     lang_key::tb_pos_tl, "list_item", lang_key::none, nullptr},
    {"id_config_overlay_position", "id_config_overlay_pos_tr",
     lang_key::tb_pos_tr, "list_item", lang_key::none, nullptr},
    {"id_config_overlay_position", "id_config_overlay_pos_bl",
     lang_key::tb_pos_bl, "list_item", lang_key::none, nullptr},
    {"id_config_overlay_position", "id_config_overlay_pos_br",
     lang_key::tb_pos_br, "list_item", lang_key::none, nullptr},
    {"id_config_overlay_position", "id_config_overlay_pos_tc",
     lang_key::tb_pos_tc, "list_item", lang_key::none, nullptr},
    {"id_config_overlay_position", "id_config_overlay_pos_bc",
     lang_key::tb_pos_bc, "list_item", lang_key::none, nullptr},
    {"id_config_overlay", "id_config_overlay_colors",
     lang_key::tb_overlay_colors_title, "setting_list",
     lang_key::tb_overlay_colors_detail, "colors"},
    {"id_config_overlay_colors", "id_color_label_r",
     lang_key::tb_color_label_r_title, "button",
     lang_key::tb_color_label_r_detail, "channel"},
    {"id_config_overlay_colors", "id_color_label_g",
     lang_key::tb_color_label_g_title, "button",
     lang_key::tb_color_label_g_detail, "channel"},
    {"id_config_overlay_colors", "id_color_label_b",
     lang_key::tb_color_label_b_title, "button",
     lang_key::tb_color_label_b_detail, "channel"},
    {"id_config_overlay_colors", "id_color_value_r",
     lang_key::tb_color_value_r_title, "button",
     lang_key::tb_color_value_r_detail, "channel"},
    {"id_config_overlay_colors", "id_color_value_g",
     lang_key::tb_color_value_g_title, "button",
     lang_key::tb_color_value_g_detail, "channel"},
    {"id_config_overlay_colors", "id_color_value_b",
     lang_key::tb_color_value_b_title, "button",
     lang_key::tb_color_value_b_detail, "channel"},
    {"id_config_overlay_colors", "id_color_bg_r", lang_key::tb_color_bg_r_title,
     "button", lang_key::tb_color_bg_r_detail, "channel"},
    {"id_config_overlay_colors", "id_color_bg_g", lang_key::tb_color_bg_g_title,
     "button", lang_key::tb_color_bg_g_detail, "channel"},
    {"id_config_overlay_colors", "id_color_bg_b", lang_key::tb_color_bg_b_title,
     "button", lang_key::tb_color_bg_b_detail, "channel"},
    {"id_config_overlay_colors", "id_color_bg_a", lang_key::tb_color_bg_a_title,
     "button", lang_key::tb_color_bg_a_detail, "opacity"},
    {"id_config_overlay", "id_config_overlay_text_size",
     lang_key::tb_overlay_text_size_title, "list",
     lang_key::tb_overlay_text_size_detail, nullptr},
    {"id_config_overlay_text_size", "id_config_overlay_text_size_small",
     lang_key::tb_size_small, "list_item", lang_key::none, nullptr},
    {"id_config_overlay_text_size", "id_config_overlay_text_size_medium",
     lang_key::tb_size_medium, "list_item", lang_key::none, nullptr},
    {"id_config_overlay_text_size", "id_config_overlay_text_size_large",
     lang_key::tb_size_large, "list_item", lang_key::none, nullptr},
    {"id_config_overlay", "id_overlay_order", lang_key::tb_overlay_order_title,
     "link", lang_key::tb_overlay_order_detail, nullptr},
    {"id_config_overlay", "id_config_overlay_fps",
     lang_key::tb_overlay_fps_title, "toggle_switch",
     lang_key::tb_overlay_fps_detail, nullptr},
    {"id_config_overlay", "id_config_overlay_frame_time",
     lang_key::tb_overlay_frame_time_title, "toggle_switch",
     lang_key::tb_overlay_frame_time_detail, nullptr},
    {"id_config_overlay", "id_config_overlay_fps_min",
     lang_key::tb_overlay_fps_min_title, "toggle_switch",
     lang_key::tb_overlay_fps_min_detail, nullptr},
    {"id_config_overlay", "id_config_overlay_fps_average",
     lang_key::tb_overlay_fps_avg_title, "toggle_switch",
     lang_key::tb_overlay_fps_avg_detail, nullptr},
    {"id_config_overlay", "id_config_overlay_runtime",
     lang_key::tb_overlay_runtime_title, "toggle_switch",
     lang_key::tb_overlay_runtime_detail, nullptr},
    {"id_config_overlay", "id_config_overlay_uptime",
     lang_key::tb_overlay_uptime_title, "toggle_switch",
     lang_key::tb_overlay_uptime_detail, nullptr},
    {"id_config_overlay", "id_config_overlay_cpu_freq",
     lang_key::tb_overlay_cpu_freq_title, "toggle_switch",
     lang_key::tb_overlay_cpu_freq_detail, nullptr},
    {"id_config_overlay", "id_config_overlay_cpu_average",
     lang_key::tb_overlay_cpu_avg_title, "toggle_switch",
     lang_key::tb_overlay_cpu_avg_detail, nullptr},
    {"id_config_overlay", "id_config_overlay_threads",
     lang_key::tb_overlay_threads_title, "toggle_switch",
     lang_key::tb_overlay_threads_detail, nullptr},
    {"id_config_overlay", "id_config_overlay_ram",
     lang_key::tb_overlay_ram_title, "list", lang_key::tb_overlay_ram_detail,
     nullptr},
    {"id_config_overlay_ram", "id_config_overlay_ram_off", lang_key::tb_mem_off,
     "list_item", lang_key::none, nullptr},
    {"id_config_overlay_ram", "id_config_overlay_ram_plain",
     lang_key::tb_mem_plain, "list_item", lang_key::none, nullptr},
    {"id_config_overlay_ram", "id_config_overlay_ram_full",
     lang_key::tb_mem_full, "list_item", lang_key::none, nullptr},
    {"id_config_overlay_ram", "id_config_overlay_ram_share",
     lang_key::tb_mem_share, "list_item", lang_key::none, nullptr},
    {"id_config_overlay_ram", "id_config_overlay_ram_used",
     lang_key::tb_mem_used, "list_item", lang_key::none, nullptr},
    {"id_config_overlay", "id_config_overlay_vram",
     lang_key::tb_overlay_vram_title, "list", lang_key::tb_overlay_vram_detail,
     nullptr},
    {"id_config_overlay_vram", "id_config_overlay_vram_off",
     lang_key::tb_mem_off, "list_item", lang_key::none, nullptr},
    {"id_config_overlay_vram", "id_config_overlay_vram_plain",
     lang_key::tb_mem_plain, "list_item", lang_key::none, nullptr},
    {"id_config_overlay_vram", "id_config_overlay_vram_full",
     lang_key::tb_mem_full, "list_item", lang_key::none, nullptr},
    {"id_config_overlay_vram", "id_config_overlay_vram_share",
     lang_key::tb_mem_share, "list_item", lang_key::none, nullptr},
    {"id_config_overlay_vram", "id_config_overlay_vram_used",
     lang_key::tb_mem_used, "list_item", lang_key::none, nullptr},
    {"id_config_overlay", "id_config_overlay_ip", lang_key::tb_overlay_ip_title,
     "toggle_switch", lang_key::tb_overlay_ip_detail, nullptr},
    {"id_config_overlay", "id_config_overlay_fan",
     lang_key::tb_overlay_fan_title, "toggle_switch",
     lang_key::tb_overlay_fan_detail, nullptr},
    {"id_config_overlay", "id_config_overlay_background",
     lang_key::tb_overlay_bg_title, "toggle_switch",
     lang_key::tb_overlay_bg_detail, nullptr},
    {"id_config_overlay", "id_config_overlay_temps",
     lang_key::tb_overlay_temps_title, "list",
     lang_key::tb_overlay_temps_detail, nullptr},
    {"id_config_overlay_temps", "id_config_overlay_temps_none",
     lang_key::tb_temps_none, "list_item", lang_key::none, nullptr},
    {"id_config_overlay_temps", "id_config_overlay_temps_cpu", lang_key::none,
     "list_item", lang_key::none, nullptr},
    {"id_config_overlay_temps", "id_config_overlay_temps_soc", lang_key::none,
     "list_item", lang_key::none, nullptr},
    {"id_config_overlay_temps", "id_config_overlay_temps_all",
     lang_key::tb_temps_all, "list_item", lang_key::none, nullptr},
    {"id_config_overlay", "id_config_overlay_fahrenheit",
     lang_key::tb_overlay_fahrenheit_title, "toggle_switch",
     lang_key::tb_overlay_fahrenheit_detail, nullptr},
    {"id_config", "id_system", lang_key::tb_system_title, "setting_list",
     lang_key::tb_system_detail, "system"},
    {"id_system", "id_config_fan_target", lang_key::tb_fan_target_title,
     "button", lang_key::tb_fan_target_detail, "thermometer"},
    {"id_system", "id_config_fan_reset", lang_key::tb_fan_reset_title, "button",
     lang_key::tb_fan_reset_detail, "reset"},
    {"id_system", "id_config_home_screen_dev_panel",
     lang_key::tb_dev_panel_title, "toggle_switch",
     lang_key::tb_dev_panel_detail, "panel"},
    {"id_system", "id_config_mounts_external", lang_key::tb_mounts_ext_title,
     "toggle_switch", lang_key::tb_mounts_ext_detail, "usb"},
    {"id_system", "id_config_home_screen_show_title_ids",
     lang_key::tb_show_title_ids_title, "toggle_switch",
     lang_key::tb_show_title_ids_detail, "title_ids"},
#ifdef __ORBIS__
    {"id_system", "id_config_home_screen_hide_psn_tiles",
     lang_key::tb_hide_psn_tiles_title, "toggle_switch",
     lang_key::tb_hide_psn_tiles_detail, "title_ids"},
#endif
    {"id_system", "id_config_disc_close_player", lang_key::tb_disc_close_title,
     "toggle_switch", lang_key::tb_disc_close_detail, "disc"},
    {"id_system", "id_config_disc_eject", lang_key::tb_disc_eject_title,
     "toggle_switch", lang_key::tb_disc_eject_detail, "eject"},
    {"id_system", "id_remote_play", lang_key::tb_remote_play_title, "button",
     lang_key::tb_remote_play_detail, "remote_play"},
    {"id_system", "id_config_debug_menu", lang_key::tb_debug_menu_title, "list",
     lang_key::tb_debug_menu_detail, nullptr},
    {"id_config_debug_menu", "id_config_debug_menu_off",
     lang_key::tb_debug_menu_off, "list_item", lang_key::none, nullptr},
    {"id_config_debug_menu", "id_config_debug_menu_mini",
     lang_key::tb_debug_menu_mini, "list_item", lang_key::none, nullptr},
    {"id_config_debug_menu", "id_config_debug_menu_full",
     lang_key::tb_debug_menu_full, "list_item", lang_key::none, nullptr},
    {"id_system", "id_config_language", lang_key::tb_language_title, "list",
     lang_key::tb_language_detail, "language"},
    {"id_config", "id_datetime", lang_key::tb_datetime_title, "setting_list",
     lang_key::tb_datetime_detail, "clock"},
    {"id_datetime", "id_datetime_update", lang_key::tb_datetime_update_title,
     "button", lang_key::tb_datetime_update_detail, nullptr},
    {"id_datetime", "id_config_datetime_source",
     lang_key::tb_datetime_source_title, "list",
     lang_key::tb_datetime_source_detail, nullptr},
    {"id_config_datetime_source", "id_config_datetime_source_net",
     lang_key::tb_datetime_net, "list_item", lang_key::none, nullptr},
    {"id_config_datetime_source", "id_config_datetime_source_fake",
     lang_key::tb_datetime_fake, "list_item", lang_key::none, nullptr},
    {"id_datetime", "id_config_datetime_auto", lang_key::tb_datetime_auto_title,
     "list", lang_key::tb_datetime_auto_detail, nullptr},
    {"id_config_datetime_auto", "id_config_datetime_auto_off",
     lang_key::tb_common_off, "list_item", lang_key::none, nullptr},
    {"id_config_datetime_auto", "id_config_datetime_auto_on",
     lang_key::tb_common_on, "list_item", lang_key::none, nullptr},
    {"id_config", "id_shortcuts", lang_key::tb_shortcuts_title, "setting_list",
     lang_key::tb_shortcuts_detail, "buttons"},
    {"id_shortcuts", "id_config_shortcuts_toolbox",
     lang_key::tb_sc_toolbox_title, "list", lang_key::tb_sc_toolbox_detail,
     nullptr},
    {"id_config_shortcuts_toolbox", "id_config_shortcuts_toolbox_off",
     lang_key::tb_common_off, "list_item", lang_key::none, nullptr},
    {"id_config_shortcuts_toolbox", "id_config_shortcuts_toolbox_hold",
     lang_key::tb_sc_hold, "list_item", lang_key::none, nullptr},
    {"id_config_shortcuts_toolbox", "id_config_shortcuts_toolbox_tap",
     lang_key::tb_sc_tap, "list_item", lang_key::none, nullptr},
#ifdef __ORBIS__
    {"id_config_shortcuts_toolbox", "id_config_shortcuts_toolbox_double",
     lang_key::tb_sc_double, "list_item", lang_key::none, nullptr},
    {"id_config_shortcuts_toolbox", "id_config_shortcuts_toolbox_ps",
     lang_key::tb_sc_ps, "list_item", lang_key::none, nullptr},
#endif
    {"id_shortcuts", "id_config_shortcuts_cheats", lang_key::tb_sc_cheats_title,
     "list", lang_key::tb_sc_cheats_detail, nullptr},
    {"id_config_shortcuts_cheats", "id_config_shortcuts_cheats_off",
     lang_key::tb_common_off, "list_item", lang_key::none, nullptr},
    {"id_config_shortcuts_cheats", "id_config_shortcuts_cheats_hold",
     lang_key::tb_sc_hold, "list_item", lang_key::none, nullptr},
    {"id_config_shortcuts_cheats", "id_config_shortcuts_cheats_tap",
     lang_key::tb_sc_tap, "list_item", lang_key::none, nullptr},
#ifdef __ORBIS__
    {"id_config_shortcuts_cheats", "id_config_shortcuts_cheats_double",
     lang_key::tb_sc_double, "list_item", lang_key::none, nullptr},
    {"id_config_shortcuts_cheats", "id_config_shortcuts_cheats_ps",
     lang_key::tb_sc_ps, "list_item", lang_key::none, nullptr},
#endif
    {"id_config", "id_debug", lang_key::tb_debug_title, "setting_list",
     lang_key::tb_debug_detail, "wrench"},
    {"id_debug", "id_close_app", lang_key::tb_close_app_title, "button",
     lang_key::tb_close_app_detail, "close"},
#ifdef __ORBIS__
    {"id_debug", "id_restart_shellui", lang_key::tb_reload_shellui_title,
     "button", lang_key::tb_reload_shellui_ps4_detail, "refresh"},
#endif
#ifdef __PROSPERO__
    {"id_debug", "id_restart_shellui", lang_key::tb_reload_shellui_title,
     "button", lang_key::tb_reload_shellui_ps5_detail, "refresh"},
#endif
    {"id_debug", "id_restart_daemon", lang_key::tb_restart_daemon_title,
     "button", lang_key::tb_restart_daemon_detail, "sync"},
    {"", "id_nexhen_debug_settings", lang_key::tb_debug_settings_title, "link",
     lang_key::tb_debug_settings_detail, "wrench"},
    {"", "id_button_update_toolbox", lang_key::tb_update_title, "button",
     lang_key::tb_update_detail, "update"},
    {"", "id_credits", lang_key::tb_about_title, "setting_list",
     lang_key::tb_about_detail, "about"},
    {"id_credits", "id_about_credits", lang_key::tb_about_credits_title,
     "setting_list", lang_key::tb_about_credits_detail, nullptr},
    {"id_credits", "id_about_testers", lang_key::tb_about_testers_title,
     "setting_list", lang_key::tb_about_testers_detail, nullptr},
    {"id_credits", "id_about_references", lang_key::tb_about_refs_title,
     "setting_list", lang_key::tb_about_refs_detail, nullptr},
    {"id_credits", "id_qr_support", lang_key::tb_about_support_title,
     "setting_list", lang_key::tb_about_support_detail, nullptr},
};

constexpr bool same(const char *a, const char *b) {
  while (*a && *a == *b) {
    a++;
    b++;
  }

  return *a == *b;
}

constexpr const ToolboxItem &item_for(const char *id) {
  for (const ToolboxItem &item : toolbox_items)
    if (same(item.id, id))
      return item;

  return toolbox_items[0];
}

constexpr const char *icon_for(const ToolboxItem &item) {
  if (item.icon || same(item.type, "list_item") || !*item.parent)
    return item.icon;

  return icon_for(item_for(item.parent));
}

inline constexpr const char *kConfirmPhrase = "OK,Cancel";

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
std::string running_title_id();
bool game_running();

void append_about_page(XMLDocument &doc, XMLElement *list, const char *page);
void append_qr_text(XMLDocument &doc, XMLElement *list, const char *page);
void append_cheats(XMLDocument &doc, XMLElement *list);
void append_packages(XMLDocument &doc, XMLElement *list);
void append_queue(XMLDocument &doc, XMLElement *list);
void append_payloads(XMLDocument &doc, XMLElement *list, bool automatic);
void append_plugins(XMLDocument &doc, XMLElement *list);

std::vector<InstalledTitle> read_title_list();

#ifdef __ORBIS__
void append_footer(XMLDocument &doc, XMLElement *list);
std::string decode_hex_id(const std::string &id, const char *prefix);
std::vector<std::string> split_titles(const char *list);
bool cheat_toggle_value(const std::string &id, bool &enabled);
#endif

#ifdef __PROSPERO__
std::string doubled_slashes(const std::string &path);
std::string folder_pick_xml();
#endif
