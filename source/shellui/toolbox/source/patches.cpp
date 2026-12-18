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
#include "system_includes.h"
#include "xml.h"

#include "defs.h"
#include "funcs.h"
#include "helpers.h"
#include "shellui_hooks.h"
#include "toolbox_internal.h"

namespace {
struct PatchRow {
  std::string key;
  bool enabled;
  std::string name;
  std::string detail;
};

struct PatchList {
  std::string tid;
  std::string version;
  size_t others = 0;
  std::vector<PatchRow> rows;
};

std::string patch_shown_tid;

PatchList parse_patch_list(const std::string &blob) {
  PatchList list;
  bool header = true;

  for (const std::string &line : split_lines(blob)) {
    std::vector<std::string> fields = split_fields(line, header ? 3 : 4);

    if (header) {
      header = false;

      if (fields.size() == 3) {
        list.tid = fields[0];
        list.version = fields[1];
        list.others = strtoul(fields[2].c_str(), nullptr, 10);
      }

      continue;
    }

    if (fields.size() == 4 && !fields[0].empty() && !fields[2].empty())
      list.rows.push_back({fields[0], fields[1] == "1", fields[2], fields[3]});
  }

  return list;
}

std::string patch_target() {
  return patch_title.empty() ? running_title_id() : patch_title;
}

std::string patch_blob(const std::string &tid) {
#ifdef __ORBIS__
  request_patch_catalogue(tid);

  return patch_catalogue_copy();
#endif
#ifdef __PROSPERO__
  std::string blob;

  if (!ipc_send(LIST, {(int32_t)LIST_PATCHES, false, tid}, &blob))
    blob.clear();

  return blob;
#endif
}
}

void append_patches(XMLDocument &doc, XMLElement *list) {
  const std::string tid = patch_target();

  patch_shown_tid.clear();

#ifdef __PROSPERO__
  patch_enabled_ids.clear();
#endif

  if (tid.empty()) {
    add_label(doc, list, "id_patches_empty",
              "Start a game, or open Cheats & Patches from a game's options "
              "menu, to choose its patches.",
              true);
    return;
  }

  const PatchList patches = parse_patch_list(patch_blob(tid));

  if (patches.tid != tid) {
    add_label(doc, list, "id_patches_empty",
              "Loading the patches for " + tid + "...", true);
    return;
  }

  patch_shown_tid = tid;

  const std::string version =
      patches.version.empty() ? "" : " version " + patches.version;
  std::string first;

  if (!patches.rows.empty())
    add_label(doc, list, "id_patches_note",
              "Patches for " + tid + version + " apply when the game starts.",
              true);

  for (const PatchRow &row : patches.rows) {
    const std::string id = kPatchPrefix + row.key;
    bool enabled = row.enabled;

#ifdef __ORBIS__
    patch_toggle_value(id, enabled);
#endif
#ifdef __PROSPERO__
    if (row.enabled)
      patch_enabled_ids.push_back(id);
#endif

    add_row(doc, list, "toggle_switch", id, row.name, row.detail, "cheats")
        ->SetAttribute("value", enabled ? "1" : "0");

    if (first.empty())
      first = id;
  }

  if (patches.rows.empty()) {
    std::string text = "No patches for " + tid + version + ".";

    if (patches.others)
      text += " " + std::to_string(patches.others) +
              " patch(es) are for other game versions.";

    add_label(doc, list, "id_patches_empty",
              text + " Use Download Patches below to fetch them.", true);
  }

#ifdef __PROSPERO__
  if (!first.empty())
    list->SetAttribute("initial_focus_to", first.c_str());
#endif
}

std::string patch_request(const std::string &id) {
  const size_t length = strlen(kPatchPrefix);

  if (patch_shown_tid.empty() || id.size() != length + 16 ||
      id.compare(0, length, kPatchPrefix))
    return {};

  return patch_shown_tid + " " + id.substr(length);
}

#ifdef __ORBIS__

bool patch_toggle_value(const std::string &id, bool &enabled) {
  const std::string request = patch_request(id);

  if (request.empty())
    return false;

  if (pending_patch_value(request, enabled))
    return true;

  const PatchList patches = parse_patch_list(patch_catalogue_copy());
  const std::string key = id.substr(strlen(kPatchPrefix));

  for (const PatchRow &row : patches.rows)
    if (patches.tid == patch_shown_tid && row.key == key) {
      enabled = row.enabled;
      return true;
    }

  return false;
}

#endif
