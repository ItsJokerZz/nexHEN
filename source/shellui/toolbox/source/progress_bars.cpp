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

#include "ipc.h"
#include "shellui.h"
#include "system_includes.h"
#include "xml.h"

#include "defs.h"
#include "funcs.h"
#include "helpers.h"
#include "shellui_hooks.h"
#include "toolbox_internal.h"
#include "ui.h"
#include "utilities.h"

namespace {
constexpr unsigned kPollFrames = 15;
constexpr const char *download_rows[] = {
    SHELLUI_ROW_CHEATS, SHELLUI_ROW_ALL_CHEATS, SHELLUI_ROW_PATCHES,
    SHELLUI_ROW_UPDATE};

struct row_bar {
  std::string id;
  uint32_t bar = 0;
  uint32_t panel = 0;
  uint32_t label = 0;
};

std::vector<row_bar> bars;
std::vector<row_progress> active;
unsigned frames;

MonoObject *settings_manager() {
#ifdef __ORBIS__
  return app_singleton("Sce.Vsh.ShellUI.Settings.Core", "UIManager");
#endif
#ifdef __PROSPERO__
  MonoClass *klass = settings_class("UIManager");

  return klass ? Get_Property<MonoObject *>(klass, nullptr, "Instance")
               : nullptr;
#endif
}

MonoObject *row_panel(MonoObject *manager, const std::string &id) {
  MonoClass *owner = find_method_class(manager, "GetElement", 1);
  MonoMethod *get = owner ? find_method(owner, "GetElement", 1) : nullptr;

  if (!get)
    return nullptr;

  void *args[] = {mono_string_new(Root_Domain, id.c_str())};
  MonoRoot element(invoke_managed(get, manager, args, nullptr));

  if (!element.get())
    return nullptr;

  MonoRoot ui(get_property_object(mono_object_get_class(element.get()),
                                  element.get(), "Ui"));

  if (!ui.get())
    return nullptr;

  MonoClass *klass = mono_object_get_class(ui.get());

  if (!Get_Property<bool>(klass, ui.get(), "Assigned"))
    return nullptr;

  return get_property_object(klass, ui.get(), "Panel");
}

bool any_row_shown(MonoObject *manager, const std::vector<std::string> &ids) {
  for (const std::string &id : ids) {
    MonoRoot panel(row_panel(manager, id));

    if (panel.get())
      return true;
  }

  return false;
}

std::string download_text(int kind, uint64_t done, uint64_t total,
                          uint64_t rate, int64_t permille) {
  const std::string files =
      std::to_string(done) + " / " + std::to_string(total) + " files";
  std::string text;

  if (kind == PROGRESS_UNPACK)
    text = "Unpacking… " + files;
  else if (!done)
    return "Downloading…";
  else if (kind == PROGRESS_BYTES)
    text = "Downloading… " + human_size(done) +
           (total ? " / " + human_size(total) : "");
  else
    text = "Downloading… " + files;

  std::string detail;

  if (rate)
    detail = human_size(rate) + "/s";

  if (permille >= 0)
    detail += (detail.empty() ? "" : " ") + std::to_string(permille / 10) + "%";

  return detail.empty() ? text : text + " (" + detail + ")";
}

std::vector<row_progress> download_progress() {
  std::vector<row_progress> rows;

  for (const std::string &line : split_lines(daemon_list(LIST_PROGRESS))) {
    std::vector<std::string> fields = split_fields(line, 6);

    if (fields.size() < 6)
      continue;

    const int kind = atoi(fields[1].c_str());
    const uint64_t done = strtoull(fields[2].c_str(), nullptr, 10);
    const uint64_t total = strtoull(fields[3].c_str(), nullptr, 10);
    const uint64_t rate = strtoull(fields[4].c_str(), nullptr, 10);
    const int64_t permille = strtoll(fields[5].c_str(), nullptr, 10);

    rows.push_back({fields[0], permille >= 0 ? permille / 1000.0f : -1.0f,
                    download_text(kind, done, total, rate, permille)});
  }

  return rows;
}

void drop_bar(row_bar &entry) {
  remove_widget(&entry.label);
  remove_widget(&entry.bar);
  release_handle(&entry.panel);
}

bool create_bar(MonoObject *panel, row_bar &entry) {
  const char *family = widget_family(panel);
  MonoClass *klass = family ? pui_class(family, "ProgressBar") : nullptr;
  MonoRoot bar(klass ? new_instance(klass) : nullptr);

  if (!bar.get())
    return false;

  MonoClass *panel_klass = mono_object_get_class(panel);
  const float width = Get_Property<float>(panel_klass, panel, "Width");
  const float height = Get_Property<float>(panel_klass, panel, "Height");
  const float bar_width = width * 0.3f;
  const float x = width - bar_width - 60.0f;
  const float y = height * 0.5f - 12.0f;

  Set_Property(klass, bar.get(), "Name",
               mono_string_new(Root_Domain, NAME "_progress"));
  Set_Property(klass, bar.get(), "Width", bar_width);
  Set_Property(klass, bar.get(), "X", x);
  Set_Property(klass, bar.get(), "Y", y);

  if (!widget_append_child(panel, bar.get()))
    return false;

  entry.bar = mono_gchandle_new(bar.get(), 0);
  entry.panel = mono_gchandle_new(panel, 0);

#ifdef __ORBIS__
  const float bar_height = Get_Property<float>(klass, bar.get(), "Height");
  MonoRoot label(create_label(NAME "_progress_text", x, y + bar_height + 4.0f,
                              "", create_ui_font(16, 0, 0), 0, 0, 1.0f, 1.0f,
                              1.0f, 1.0f));
#endif
#ifdef __PROSPERO__
  if (find_property_class(bar.get(), "LowerText"))
    return true;

  MonoRoot label(create_label_ui3(NAME "_progress_text", x, y + 16.0f, "",
                                  create_ui_font(20, 0, 0), 1.0f, 1.0f, 1.0f,
                                  1.0f));
#endif

  if (label.get() && widget_append_child(panel, label.get()))
    entry.label = mono_gchandle_new(label.get(), 0);

  return true;
}

void show_progress(const row_bar &entry, const row_progress &row) {
  MonoRoot bar(handle_target(entry.bar));

  if (!bar.get())
    return;

  MonoClass *klass = mono_object_get_class(bar.get());

  Set_Property(klass, bar.get(), "Progress",
               row.fraction < 0.0f ? 0.0f : row.fraction);

  MonoRoot label(entry.label ? handle_target(entry.label) : nullptr);
  MonoObject *text = label.get() ? label.get() : bar.get();
  const char *property = label.get() ? "Text" : "LowerText";

  if (get_property_value(text, property) != row.text)
    Set_Property(mono_object_get_class(text), text, property,
                 mono_string_new(Root_Domain, row.text.c_str()));
}

void place_bars(MonoObject *manager) {
  for (row_bar &entry : bars) {
    const row_progress *row = nullptr;

    for (const row_progress &candidate : active)
      if (candidate.id == entry.id)
        row = &candidate;

    MonoRoot panel(row ? row_panel(manager, entry.id) : nullptr);

    if (!panel.get() || panel.get() != handle_target(entry.panel))
      drop_bar(entry);
  }

  std::erase_if(bars, [](const row_bar &entry) { return !entry.bar; });

  for (const row_progress &row : active) {
    row_bar *entry = nullptr;

    for (row_bar &candidate : bars)
      if (candidate.id == row.id)
        entry = &candidate;

    if (!entry) {
      MonoRoot panel(row_panel(manager, row.id));

      if (!panel.get())
        continue;

      row_bar created{row.id};

      if (!create_bar(panel.get(), created))
        continue;

      bars.push_back(created);
      entry = &bars.back();
    }

    show_progress(*entry, row);
  }
}
}

void sync_progress_bars() {
  MonoRoot manager(settings_manager());

  if (!manager.get()) {
    for (row_bar &entry : bars)
      drop_bar(entry);

    bars.clear();
    return;
  }

  if (!(frames++ % kPollFrames)) {
    const std::vector<std::string> packages = package_row_ids();
    const bool downloads = any_row_shown(
        manager.get(), std::vector<std::string>(std::begin(download_rows),
                                                std::end(download_rows)));
    const bool installs = any_row_shown(manager.get(), packages);

#ifdef __ORBIS__
    if (downloads || installs)
      watch_progress(installs);
#endif

    active.clear();

    if (downloads)
      active = download_progress();

    if (installs)
      for (row_progress &row : package_progress())
        active.push_back(std::move(row));
  }

  if (!active.empty() || !bars.empty())
    place_bars(manager.get());
}
