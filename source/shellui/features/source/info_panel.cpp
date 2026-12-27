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

#include "errors.h"
#include "globals.h"
#include "log.h"
#include "sdk_defs.h"
#include "system.h"
#include "system_includes.h"
#include "version.h"

#include "defs.h"
#include "funcs.h"
#include "helpers.h"

#include "overlay.h"
#include "utilities.h"

#include <optional>
#include <time.h>

#ifdef __PROSPERO__
#include <sys/ioctl.h>
#include <sys/statvfs.h>
#endif

namespace {
enum InfoSection { kInfoSection, kNetworkSection, kSystemSection };

enum InfoKind {
  kSoftware,
  kReleaseMode,
  kStorage,
  kTrcCheck,
  kNpDebug,
  kOperationMode,
  kAddress,
  kMacAddress,
  kHostName,
  kSerial,
  kModel,
  kSystemName,
  kM2,
  kHenVersion,
  kInfoCount
};

struct InfoField {
  const char *label;
  const char *native_label;
  InfoSection section;
};

constexpr InfoField info_fields[kInfoCount] = {
    {"系统软件", "System Software", kInfoSection},
    {"版本检查模式", "Release Check Mode", kInfoSection},
    {"硬盘", "HDD", kInfoSection},
    {"TRC 检查通知", "TRC Check Notifications", kInfoSection},
    {"NP 调试", "NP Debug", kInfoSection},
    {"运行模式", "Operation Mode", kInfoSection},
    {"IP 地址", "IP Address", kNetworkSection},
    {"MAC 地址", "MAC Address", kNetworkSection},
    {"DHCP 主机名", "DHCP Host Name", kNetworkSection},
    {"序列号", "Serial No", kSystemSection},
    {"型号名称", "Model Name", kSystemSection},
    {"系统名称", "System Name", kSystemSection},
    {"M.2", "M.2", kSystemSection},
    {NAME_SYM, NAME_SYM, kSystemSection},
};

std::optional<std::string> device_value(size_t kind, const std::string &native);
const char *separator(size_t kind) { return kind == kHenVersion ? " " : ": "; }

std::optional<std::string> info_value(size_t kind, const std::string &native) {
  switch (kind) {
  case kHenVersion:
    return std::string(version_name) + "b" + build_number;

  default:
    return device_value(kind, native);
  }
}

std::vector<std::string> info_rows(int section, const std::string &native) {
  std::vector<std::string> lines;

  for (size_t kind = 0; kind < kInfoCount; kind++) {
    if (section >= 0 && info_fields[kind].section != section)
      continue;

    std::optional<std::string> value = info_value(kind, native);

    if (value)
      lines.push_back(std::string(info_fields[kind].label) +
                      separator(kind) + *value);
  }

  return lines;
}

#ifdef __ORBIS__

constexpr unsigned kStatusFrames = 60;
constexpr unsigned kPanelChildren = 32;

uint32_t area_handle;
uint32_t panel_handle;
uint32_t timer_handle;
bool was_visible;
bool timer_was_running;
unsigned panel_frames;

char status_address[64];
char status_host_name[256];
char status_system_name[65];

struct PanelLabel {
  uint32_t widget;
  uint32_t original;
  uint32_t replacement;
};

PanelLabel info_label;
PanelLabel network_label;
PanelLabel system_label;
PanelLabel model_label;

std::string native_value(const std::string &text, const char *label) {
  std::string prefix = std::string(label) + ':';
  size_t start = text.find(prefix);

  if (start == std::string::npos || (start && text[start - 1] != '\n'))
    return "";

  start += prefix.size();

  size_t end = text.find_first_of("\r\n", start);

  if (end == std::string::npos)
    end = text.size();

  while (start < end && text[start] == ' ')
    start++;

  while (end > start && text[end - 1] == ' ')
    end--;

  return text.substr(start, end - start);
}

std::optional<std::string> present(const std::string &value) {
  if (value.empty())
    return std::nullopt;

  return value;
}

std::optional<std::string> device_value(size_t kind,
                                        const std::string &native) {
  switch (kind) {
  case kTrcCheck:
    return "已禁用";

  case kNpDebug:
    return "关闭";

  case kAddress:
    return present(status_address);

  case kHostName:
    return present(status_host_name);

  case kSystemName:
    return present(status_system_name);

  default:
    return present(native_value(native, info_fields[kind].native_label));
  }
}

void read_status() {
  snprintf(status_address, sizeof(status_address), "%s",
           net_text(NET_CTL_INFO_IP_ADDRESS).c_str());
  snprintf(status_host_name, sizeof(status_host_name), "%s",
           net_text(NET_CTL_INFO_DHCP_HOSTNAME).c_str());
  snprintf(status_system_name, sizeof(status_system_name), "%s",
           system_name_text().c_str());
}

MonoObject *label_text(MonoObject *widget) {
  return widget ? get_property_object(mono_object_get_class(widget), widget,
                                      "Text")
                : nullptr;
}

void restore_label(PanelLabel &label) {
  MonoObject *widget = handle_target(label.widget);

  if (widget && label.original &&
      label_text(widget) == handle_target(label.replacement))
    set_property_value(widget, "Text", handle_target(label.original));

  release_handle(&label.replacement);
  release_handle(&label.original);
  release_handle(&label.widget);
}

void update_label(PanelLabel &label, InfoSection section, bool refresh,
                  const std::string &extra = "") {
  MonoObject *widget = handle_target(label.widget);
  MonoObject *current = label_text(widget);

  if (!current)
    return;

  MonoObject *replacement = handle_target(label.replacement);

  if (current == replacement && !refresh)
    return;

  if (current != replacement) {
    release_handle(&label.original);
    label.original = mono_gchandle_new(current, 0);
  }

  std::string text;

  for (const std::string &line :
       info_rows(section,
                 Mono_to_String((MonoString *)handle_target(label.original)) +
                     extra)) {
    if (!text.empty())
      text += '\n';

    text += line;
  }

  if (!replacement || Mono_to_String((MonoString *)replacement) != text) {
    MonoRoot next((MonoObject *)mono_string_new(Root_Domain, text.c_str()));

    if (!next.get())
      return;

    release_handle(&label.replacement);
    label.replacement = mono_gchandle_new(next.get(), 0);
  }

  set_property_value(widget, "Text", handle_target(label.replacement));
}

void hide_label(PanelLabel &label) {
  MonoObject *widget = handle_target(label.widget);
  MonoObject *current = label_text(widget);

  if (!current || current == handle_target(label.replacement))
    return;

  release_handle(&label.original);
  label.original = mono_gchandle_new(current, 0);

  if (!label.replacement) {
    MonoRoot empty((MonoObject *)mono_string_new(Root_Domain, ""));

    if (!empty.get())
      return;

    label.replacement = mono_gchandle_new(empty.get(), 0);
  }

  set_property_value(widget, "Text", handle_target(label.replacement));
}

void find_labels(MonoObject *panel) {
  MonoObject *child = get_field_value(panel, "firstChild");

  for (unsigned i = 0; child && i < kPanelChildren; i++) {
    std::string text = Mono_to_String((MonoString *)label_text(child));
    PanelLabel *slot = nullptr;

    if (text.rfind("System Software:", 0) == 0)
      slot = &info_label;
    else if (text.rfind("IP Address:", 0) == 0)
      slot = &network_label;
    else if (text.rfind("Serial No:", 0) == 0)
      slot = &system_label;
    else if (text.rfind("Model Name:", 0) == 0)
      slot = &model_label;

    if (slot && !slot->widget)
      slot->widget = mono_gchandle_new(child, 0);

    MonoObject *next = get_field_value(child, "nextSibling");

    if (next == child)
      break;

    child = next;
  }
}

void show_info_panel() {
  MonoObject *area = app_singleton("Sce.Vsh.ShellUI.TopMenu", "AreaManager");

  if (!area)
    return;

  if (handle_target(area_handle) != area)
    remove_info_panel();

  if (!panel_handle) {
    MonoObject *panel = get_field_value(area, "m_devKitPanel");
    MonoObject *timer = get_field_value(area, "m_updatePanelTimer");

    was_visible = panel && Get_Property<bool>(mono_object_get_class(panel),
                                              panel, "Visible");
    timer_was_running =
        timer &&
        !Get_Property<bool>(mono_object_get_class(timer), timer, "IsStopped");

    if (!panel) {
      int ok = 0;

      invoke_managed(
          find_method(mono_object_get_class(area), "createDevKitPanel", 0),
          area, nullptr, &ok);

      if (!ok)
        return;

      panel = get_field_value(area, "m_devKitPanel");
      timer = get_field_value(area, "m_updatePanelTimer");
    }

    if (!panel)
      return;

    area_handle = mono_gchandle_new(area, 0);
    panel_handle = mono_gchandle_new(panel, 0);

    if (timer) {
      timer_handle = mono_gchandle_new(timer, 0);
      call_method(timer, "Start", 0);
    }

    Set_Property<bool>(mono_object_get_class(panel), panel, "Visible", true);
    find_labels(panel);
  }

  bool refresh = (panel_frames++ % kStatusFrames) == 0;

  if (refresh) {
    read_status();

    if (!info_label.widget || !network_label.widget || !system_label.widget)
      find_labels(handle_target(panel_handle));
  }

  update_label(info_label, kInfoSection, refresh);
  update_label(network_label, kNetworkSection, refresh);
  hide_label(model_label);
  update_label(system_label, kSystemSection, refresh,
               model_label.original
                   ? "\n" + Mono_to_String((MonoString *)handle_target(
                                model_label.original))
                   : "");
}

void hide_info_panel() {
  remove_info_panel();

  MonoRoot area(app_singleton("Sce.Vsh.ShellUI.TopMenu", "AreaManager"));

  if (!area.get())
    return;

  MonoRoot panel(get_field_value(area.get(), "m_devKitPanel"));
  MonoRoot timer(get_field_value(area.get(), "m_updatePanelTimer"));

  if (timer.get())
    call_method(timer.get(), "Stop", 0);

  if (panel.get())
    Set_Property<bool>(mono_object_get_class(panel.get()), panel.get(),
                       "Visible", false);
}

#endif

#ifdef __PROSPERO__

constexpr const char *kInfoPanelBackgroundId = "id_info_panel_background";
constexpr size_t kInfoPanelMaxRows = 16;

constexpr int kInfoPanelFontSize = 22;
constexpr float kInfoPanelCharWidth = 11.0f;
constexpr float kInfoPanelSymbolChars = 7.0f;
constexpr float kInfoPanelRowHeight = 28.0f;
constexpr float kInfoPanelPad = 14.0f;
constexpr float kInfoPanelMargin = 32.0f;

size_t info_panel_shown_rows = 0;

MonoObject *info_panel_root() {
  static const char *layer = nullptr;

  if (layer)
    return scene_root(layer);

  for (const char *path : {"TopMenu", "ShellApp", "SystemOverlay", "Game"}) {
    MonoObject *root = scene_root(path);

    if (!root)
      continue;

    layer = path;

    return root;
  }

  hen_log(FAIL, "[InfoPanel] No usable layer");

  return nullptr;
}

const char *info_panel_row_id(size_t index) {
  static char ids[kInfoPanelMaxRows][28];
  static bool built = false;

  if (!built) {
    for (size_t i = 0; i < kInfoPanelMaxRows; i++)
      snprintf(ids[i], sizeof(ids[i]), "id_info_panel_row%lu",
               (unsigned long)i);

    built = true;
  }

  return ids[index];
}

std::string mac_address_text() {
  SceNetCtlInfo info{};
  static bool reported = false;
  int result = sceNetCtlGetInfo(NET_CTL_INFO_ETHER_ADDR, &info);

  if (result < 0) {
    if (!reported) {
      reported = true;
      hen_log(WARN, "[InfoPanel] sceNetCtlGetInfo(%d) failed: %s",
              NET_CTL_INFO_ETHER_ADDR, sce_error(result).c_str());
    }

    return "";
  }

  char text[24];

  snprintf(text, sizeof(text), "%02X:%02X:%02X:%02X:%02X:%02X",
           info.ether_addr[0], info.ether_addr[1], info.ether_addr[2],
           info.ether_addr[3], info.ether_addr[4], info.ether_addr[5]);

  return text;
}

constexpr uint64_t kSlowRefreshUs = 5000000;
constexpr long kTrcCheckKey = 2013422592;

MonoMethod *wrapper_method(const char *dll, const char *klass,
                           const char *name, int argc,
                           const char *space = "Sce.Vsh") {
  MonoImage *image = get_dll_image(dll);
  MonoClass *found = image ? mono_class_from_name(image, space, klass)
                           : nullptr;

  return found ? find_method(found, name, argc) : nullptr;
}

std::string byte_text(uint64_t bytes) {
  static const char *const units[] = {"B", "KB", "MB", "GB"};
  double value = (double)bytes;
  char text[48];

  for (int i = 0; i < 4; i++) {
    if (value <= 10000.0 || i == 3) {
      if (i)
        snprintf(text, sizeof(text), "%.3f%s", value, units[i]);
      else
        snprintf(text, sizeof(text), "%.0f%s", value, units[i]);

      return text;
    }

    value /= 1000.0;
  }

  return "";
}

std::string storage_text() {
  static MonoMethod *method =
      wrapper_method("Sce.Vsh.ShellCoreUtilWrapper.dll", "ShellCoreUtilWrapper",
                     "sceShellCoreUtilGetFreeSizeOfUserPartition", 2);
  uint64_t free_bytes = 0, total_bytes = 0;
  void *args[] = {&free_bytes, &total_bytes};
  int ok = 0;

  if (method)
    invoke_managed(method, nullptr, args, &ok);

  if (!ok) {
    static bool reported = false;

    if (!reported) {
      reported = true;
      hen_log(WARN, "[InfoPanel] The user partition size could not be read");
    }

    return "";
  }

  return byte_text(free_bytes) + " / " + byte_text(total_bytes);
}

std::string release_check_mode_text() {
  static MonoMethod *method = wrapper_method(
      "Sce.Vsh.KernelSysWrapper.dll", "KernelSysWrapper", "IsAssistMode", 0);
  int ok = 0;
  MonoObject *result = method ? invoke_managed(method, nullptr, nullptr, &ok)
                              : nullptr;

  return ok && result && *(int *)mono_object_unbox(result) > 0 ? "辅助模式"
                                                               : "发行模式";
}

std::string trc_check_text() {
  static int (*get_int)(long, int *) = (int (*)(long, int *))find_symbol(
      {"libSceRegMgr.sprx"}, "sceRegMgrGetInt");
  int value = 0;

  if (!get_int || get_int(kTrcCheckKey, &value) != 0)
    value = 0;

  return value ? "已启用" : "已禁用";
}

std::string operation_mode_text() {
  static int (*get_mode)(int, int *) = (int (*)(int, int *))find_symbol(
      {"libSceSysCore.sprx", "libSceSysBridge.sprx"}, "sceApplicationGetMode");
  static MonoMethod *ultra_boost =
      wrapper_method("Sce.Vsh.ShellUI.AppSystem.dll", "NativeCall",
                     "IsUltraBoostMode", 0, "Sce.Vsh.ShellUI.AppMain");
  int app = sceSystemServiceGetAppIdOfRunningBigApp();
  int mode = -1;

  if (app < 0 || !get_mode || get_mode(app, &mode) < 0)
    return ultra_boost ? "无" : "Native";

  if (!ultra_boost)
    return mode == 1 ? "Base" : mode == 2 ? "Neo" : "Native";

  if (mode == 0) {
    int ok = 0;
    MonoObject *result = invoke_managed(ultra_boost, nullptr, nullptr, &ok);

    return ok && result && *(int *)mono_object_unbox(result) == 1
               ? "PS5 Boost"
               : "PS5 Base";
  }

  return mode == 1   ? "PS4 Base"
         : mode == 2 ? "PS4 Neo"
         : mode == 3 ? "Trinity"
                     : "无";
}

std::string host_name_text() {
  static int (*get_info)(int, void *) = (int (*)(int, void *))find_symbol(
      {"libSceNetCtl.sprx", "libSceSysBridge.sprx"}, "sceNetCtlGetInfoIpcInt");
  char name[256]{};

  if (!get_info || get_info(NET_CTL_INFO_DHCP_HOSTNAME, name) < 0)
    return net_text(NET_CTL_INFO_DHCP_HOSTNAME);

  return std::string(name, strnlen(name, sizeof(name) - 1));
}

std::optional<std::string> m2_space_text() {
  static MonoMethod *method =
      wrapper_method("Sce.Vsh.AutoMounterWrapper.dll", "AutoMounterWrapper",
                     "sceAutoMounterM2GetDeviceInfo", 1);
  MonoMethodSignature *signature = method ? mono_method_signature(method)
                                          : nullptr;
  gpointer iterator = nullptr;
  MonoType *type =
      signature ? mono_signature_get_params(signature, &iterator) : nullptr;
  MonoClass *klass = type ? mono_class_from_mono_type(type) : nullptr;
  MonoClassField *free_field =
      klass ? mono_class_get_field_from_name(klass, "freeSpace") : nullptr;
  MonoClassField *total_field =
      klass ? mono_class_get_field_from_name(klass, "space") : nullptr;

  if (!free_field || !total_field)
    return std::nullopt;

  MonoRoot info(mono_object_new(Root_Domain, klass));

  if (!info.get())
    return std::nullopt;

  void *args[] = {mono_object_unbox(info.get())};
  int ok = 0;

  invoke_managed(method, nullptr, args, &ok);

  if (!ok)
    return std::nullopt;

  uint64_t free_bytes = 0, total_bytes = 0;

  mono_field_get_value(info.get(), free_field, &free_bytes);
  mono_field_get_value(info.get(), total_field, &total_bytes);

  if (!total_bytes)
    return std::nullopt;

  return byte_text(free_bytes) + " / " + byte_text(total_bytes);
}

std::optional<std::string> m2_text() {
  static const char *const states[] = {"未连接",
                                       "可用",
                                       "未格式化",
                                       "加密密钥不匹配",
                                       "文件系统已损坏",
                                       "不支持",
                                       "设备故障",
                                       "系统软件版本过旧",
                                       "内部错误"};
  static MonoMethod *method =
      wrapper_method("Sce.Vsh.AutoMounterWrapper.dll", "AutoMounterWrapper",
                     "sceAutoMounterM2GetAvailabilityInternal", 1);
  int availability = -1;
  void *args[] = {&availability};
  int ok = 0;

  if (method)
    invoke_managed(method, nullptr, args, &ok);

  if (!ok)
    return std::nullopt;

  if (availability < 0 ||
      availability >= (int)(sizeof(states) / sizeof(states[0])))
    return "未知";

  if (availability == 1)
    if (std::optional<std::string> space = m2_space_text())
      return space;

  return states[availability];
}

std::string hw_serial_text() {
  char buffer[128]{};
  static bool reported = false;
  int result = sceKernelGetHwSerialNumber(buffer);

  if (result != 0) {
    if (!reported) {
      reported = true;
      hen_log(WARN, "[InfoPanel] sceKernelGetHwSerialNumber failed: %s",
              sce_error(result).c_str());
    }

    return "N/A";
  }

  std::string serial(buffer, strnlen(buffer, sizeof(buffer)));

  if (serial.size() > 10) {
    serial.insert(10, "-");
    serial.insert(2, "-");
  }

  return serial;
}

std::string hw_model_text() {
  char buffer[16]{};
  static bool reported = false;
  int result = sceKernelGetHwModelName(buffer);

  if (result != 0) {
    if (!reported) {
      reported = true;
      hen_log(WARN, "[InfoPanel] sceKernelGetHwModelName failed: %s",
              sce_error(result).c_str());
    }

    return "N/A";
  }

  return std::string(buffer, strnlen(buffer, sizeof(buffer)));
}

std::string system_software_text() {
  OrbisKernelSwVersion sw{};
  static bool reported = false;
  int result = sceKernelGetProsperoSystemSwVersion(&sw);

  if (result != 0) {
    if (!reported) {
      reported = true;
      hen_log(WARN,
              "[InfoPanel] sceKernelGetProsperoSystemSwVersion failed: %s",
              sce_error(result).c_str());
    }

    return "";
  }

  return short_version(sw.version_str);
}

struct SlowValues {
  uint64_t read_at = 0;
  std::string software;
  std::string storage;
  std::string release_mode;
  std::string trc_check;
  std::string serial;
  std::string model;
  std::optional<std::string> m2;
};

SlowValues &slow_values() {
  static SlowValues values;
  struct timespec clock {};

  clock_gettime(CLOCK_MONOTONIC, &clock);

  uint64_t now = (uint64_t)clock.tv_sec * 1000000 + clock.tv_nsec / 1000;

  if (values.read_at && now - values.read_at < kSlowRefreshUs)
    return values;

  values.read_at = now;

  if (values.software.empty())
    values.software = system_software_text();

  if (values.serial.empty())
    values.serial = hw_serial_text();

  if (values.model.empty())
    values.model = hw_model_text();

  if (values.release_mode.empty())
    values.release_mode = release_check_mode_text();

  values.storage = storage_text();
  values.trc_check = trc_check_text();
  values.m2 = m2_text();

  return values;
}

std::optional<std::string> device_value(size_t kind, const std::string &) {
  switch (kind) {
  case kSoftware:
    return slow_values().software;

  case kReleaseMode:
    return slow_values().release_mode;

  case kStorage:
    return slow_values().storage;

  case kTrcCheck:
    return slow_values().trc_check;

  case kOperationMode:
    return operation_mode_text();

  case kAddress:
    return net_text(NET_CTL_INFO_IP_ADDRESS);

  case kMacAddress:
    return mac_address_text();

  case kHostName:
    return host_name_text();

  case kSerial:
    return slow_values().serial;

  case kModel:
    return slow_values().model;

  case kSystemName:
    return system_name_text();

  case kM2:
    return slow_values().m2;

  default:
    return std::nullopt;
  }
}

constexpr int kStockSymbol = 0xEFDD;
constexpr int kPanelSymbol = 0xEEF0;
constexpr std::string_view kStockSymbolText = "\xEE\xBF\x9D";
constexpr std::string_view kPanelSymbolText = "\xEE\xBB\xB0";

bool panel_symbol_ready() {
  static bool tried = false;
  static bool ready = false;

  if (tried)
    return ready;

  tried = true;

  MonoClass *manager_class = pui_class(pui_root, "UIEmojiManager");
  MonoClassField *field =
      manager_class
          ? mono_class_get_field_from_name(manager_class, "internalEmoji")
          : nullptr;
  MonoVTable *vtable =
      manager_class ? mono_class_vtable(Root_Domain, manager_class) : nullptr;
  MonoRoot manager(manager_class ? get_instance(manager_class, "Instance")
                                 : nullptr);

  if (!manager.get() || !field || !vtable) {
    hen_log(WARN, "[InfoPanel] No symbol table to borrow the %s symbol from",
            NAME);
    return false;
  }

  MonoObject *table = nullptr;

  mono_field_static_get_value(vtable, field, &table);

  if (!table) {
    return false;
  }

  MonoRoot table_root(table);
  MonoClass *table_class = mono_object_get_class(table);
  int stock = kStockSymbol;
  void *key[] = {&stock};
  MonoObject *known =
      invoke_managed(find_method(table_class, "ContainsKey", 1), table, key);

  if (!known || !*(bool *)mono_object_unbox(known)) {
    hen_log(WARN, "[InfoPanel] The symbol table has no picture for U+%04X",
            kStockSymbol);
    return false;
  }

  MonoRoot info(
      invoke_managed(find_method(table_class, "get_Item", 1), table, key));
  MonoRoot uri(
      info.get() ? invoke_managed(find_method(mono_object_get_class(info.get()),
                                              "get_Uri", 0),
                                  info.get())
                 : nullptr);

  if (!uri.get()) {
    hen_log(WARN, "[InfoPanel] The U+%04X symbol has no picture address",
            kStockSymbol);
    return false;
  }

  MonoClass *image_class = pui_class(pui_root, "ImageAsset");
  MonoRoot image(new_object(image_class));
  void *source[] = {uri.get()};
  int built = 0, registered = 0;

  if (image.get())
    invoke_by_desc(image_class, ":.ctor(string)", image.get(), source, &built);

  if (built) {
    int spare = kPanelSymbol;
    void *args[] = {&spare, image.get()};

    invoke_managed(find_method(manager_class, "RegisterUnicodeEmoji", 2),
                   manager.get(), args, &registered);
  }

  ready = registered;

  return ready;
}

std::vector<std::string> info_panel_lines() {
  std::vector<std::string> lines = info_rows(-1, "");

  if (lines.size() > kInfoPanelMaxRows)
    lines.resize(kInfoPanelMaxRows);

  if (!panel_symbol_ready())
    return lines;

  for (std::string &line : lines) {
    for (size_t at = line.find(kStockSymbolText); at != std::string::npos;
         at = line.find(kStockSymbolText, at + kPanelSymbolText.size()))
      line.replace(at, kStockSymbolText.size(), kPanelSymbolText);
  }

  return lines;
}

void create_info_panel() {
  MonoObject *root = info_panel_root();

  if (!root)
    return;

  remove_info_panel();

  std::vector<std::string> lines = info_panel_lines();
  size_t count = lines.size();
  float width = 0.0f;

  for (const std::string &line : lines) {
    float chars = (float)line.size();

    if (line.find(kPanelSymbolText) != std::string::npos)
      chars += kInfoPanelSymbolChars - (float)kPanelSymbolText.size();

    float line_width = chars * kInfoPanelCharWidth;

    if (line_width > width)
      width = line_width;
  }

  float x = kScreenWidth - kInfoPanelMargin - width;
  float y =
      kScreenHeight - kInfoPanelMargin - (float)count * kInfoPanelRowHeight;

  OverlaySettings settings = overlay_settings();
  const unsigned *c = settings.colors;

  widget_append_child(
      root,
      create_panel(kInfoPanelBackgroundId, x - kInfoPanelPad, y - kInfoPanelPad,
                   width + kInfoPanelPad * 2.0f,
                   (float)count * kInfoPanelRowHeight + kInfoPanelPad * 2.0f,
                   c[6] / 255.0f, c[7] / 255.0f, c[8] / 255.0f, c[9] / 100.0f));

  for (size_t i = 0; i < count; i++)
    widget_append_child(
        root, create_label(info_panel_row_id(i), x,
                           y + (float)i * kInfoPanelRowHeight, lines[i].c_str(),
                           create_ui_font(kInfoPanelFontSize, 0, 0), 0, 0, 1.0f,
                           1.0f, 1.0f, 1.0f));

  info_panel_shown_rows = count;
}

void refresh_info_panel() {
  MonoObject *root = info_panel_root();

  if (!root)
    return;

  std::vector<std::string> lines = info_panel_lines();

  if (lines.size() != info_panel_shown_rows) {
    create_info_panel();
    return;
  }

  for (size_t i = 0; i < lines.size(); i++) {
    MonoObject *label = Invoke<MonoObject *>(
        pui_img, widget_class(), root, "FindWidgetByName",
        mono_string_new(Root_Domain, info_panel_row_id(i)));

    if (label)
      set_text(label, lines[i].c_str());
  }
}

#endif
}

void remove_info_panel() {
#ifdef __ORBIS__
  restore_label(info_label);
  restore_label(network_label);
  restore_label(system_label);
  restore_label(model_label);

  MonoObject *timer = handle_target(timer_handle);

  if (timer && !timer_was_running)
    call_method(timer, "Stop", 0);

  MonoObject *panel = handle_target(panel_handle);

  if (panel && !was_visible)
    Set_Property<bool>(mono_object_get_class(panel), panel, "Visible", false);

  release_handle(&timer_handle);
  release_handle(&panel_handle);
  release_handle(&area_handle);

  was_visible = timer_was_running = false;
  panel_frames = 0;
#endif
#ifdef __PROSPERO__
  MonoObject *root = info_panel_root();

  if (!root)
    return;

  for (size_t i = 0; i < kInfoPanelMaxRows; i++)
    remove_named(root, info_panel_row_id(i));

  remove_named(root, kInfoPanelBackgroundId);

  info_panel_shown_rows = 0;
#endif
}

void update_info_panel(bool wanted) {
#ifdef __ORBIS__
  if (wanted)
    show_info_panel();
  else
    hide_info_panel();
#endif
#ifdef __PROSPERO__
  static bool started = false;
  static bool shown = false;

  if (!started) {
    started = true;
    remove_info_panel();
  }

  if (wanted != shown) {
    shown = wanted;

    if (wanted)
      create_info_panel();
    else
      remove_info_panel();
  } else if (wanted) {
    refresh_info_panel();
  }
#endif
}
