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
#include "log.h"
#include "shellui.h"
#include "system_includes.h"
#include "xml.h"

#include "toolbox_internal.h"

namespace {

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wc23-extensions"

const char kToolboxXml[] = {
#embed "../xml/toolbox.xml"
    , 0};
const char kPackagesXml[] = {
#embed "../xml/packages.xml"
    , 0};
const char kPayloadsXml[] = {
#embed "../xml/payloads.xml"
    , 0};
const char kPluginsXml[] = {
#embed "../xml/plugins.xml"
    , 0};
const char kCheatsXml[] = {
#embed "../xml/cheats.xml"
    , 0};
const char kConfigXml[] = {
#embed "../xml/config.xml"
    , 0};
const char kDebugXml[] = {
#embed "../xml/debug.xml"
    , 0};
const char kAboutXml[] = {
#embed "../xml/about.xml"
    , 0};

#pragma clang diagnostic pop

struct LayoutFile {
  const char *name;
  const char *xml;
};

constexpr LayoutFile layout_files[] = {
    {"toolbox.xml", kToolboxXml},   {"packages.xml", kPackagesXml},
    {"payloads.xml", kPayloadsXml}, {"plugins.xml", kPluginsXml},
    {"cheats.xml", kCheatsXml},     {"config.xml", kConfigXml},
    {"debug.xml", kDebugXml},       {"about.xml", kAboutXml},
};

struct Token {
  const char *name;
  const char *value;
};

constexpr Token tokens[] = {
    {"{NAME_SYM}", NAME_SYM},
    {"{NAME}", NAME},
    {"{SHARE}", SHARE_BUTTON},
#ifdef RNPS_DUMP_DIR
    {"{RNPS_DUMP_DIR}", RNPS_DUMP_DIR},
#endif
    {"{CLOCK_FAKE}", SHELLUI_CLOCK_FAKE_TEXT},
};

#ifdef __ORBIS__
constexpr const char *kConsole = "ps4";
#endif
#ifdef __PROSPERO__
constexpr const char *kConsole = "ps5";
#endif

std::vector<ToolboxItem> items;
const ToolboxItem empty_item = {"", "", "", "", "", nullptr, nullptr};

const char *keep(const char *text) {
  if (!text)
    return nullptr;

  std::string value = text;

  for (const Token &token : tokens)
    for (size_t at = value.find(token.name); at != std::string::npos;
         at = value.find(token.name, at + strlen(token.value)))
      value.replace(at, strlen(token.name), token.value);

  return strdup(value.c_str());
}

void load_file(const char *name, const char *parent);

void load_rows(XMLElement *element, const char *parent) {
  for (XMLElement *row = element->FirstChildElement(); row;
       row = row->NextSiblingElement()) {
    const char *console = row->Attribute("console");

    if (console && strcmp(console, kConsole))
      continue;

    if (!strcmp(row->Name(), "include")) {
      load_file(row->Attribute("file"), parent);
      continue;
    }

    const char *id = row->Attribute("id");

    if (!id) {
      hen_log(ERROR, "[Toolbox] A %s row has no id", row->Name());
      continue;
    }

    items.push_back({parent, keep(id), keep(row->Attribute("title")),
                     keep(row->Name()), keep(row->Attribute("detail")),
                     keep(row->Attribute("icon")),
                     keep(row->Attribute("when"))});

    if (!items.back().title)
      items.back().title = "";

    if (!items.back().detail)
      items.back().detail = "";

    load_rows(row, items.back().id);
  }
}

void load_file(const char *name, const char *parent) {
  for (const LayoutFile &file : layout_files) {
    if (!name || strcmp(file.name, name))
      continue;

    XMLDocument doc;

    if (doc.Parse(file.xml) != XML_SUCCESS || !doc.RootElement()) {
      hen_log(ERROR, "[Toolbox] %s could not be read: %s", file.name,
              doc.ErrorStr());
      return;
    }

    load_rows(doc.RootElement(), parent);
    return;
  }

  hen_log(ERROR, "[Toolbox] %s is not built in", name ? name : "(no name)");
}

}

const std::vector<ToolboxItem> &toolbox_items() {
  if (items.empty())
    load_file("toolbox.xml", "");

  return items;
}

const ToolboxItem &item_for(const char *id) {
  for (const ToolboxItem &item : toolbox_items())
    if (same(item.id, id))
      return item;

  return empty_item;
}

const char *icon_for(const ToolboxItem &item) {
  if (item.icon || same(item.type, "list_item") || !*item.parent)
    return item.icon;

  return icon_for(item_for(item.parent));
}
