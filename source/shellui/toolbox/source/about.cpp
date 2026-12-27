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
#include "system_includes.h"
#include "version.h"
#include "xml.h"

#include "defs.h"
#include "funcs.h"
#include "toolbox_internal.h"

namespace {
constexpr const char *credit_lines[] = {
    "LightningMods   John Tornblom   EchoStretch   Specter   Sleirsgoevy",
    "earthonion   OSM (Master Odin)   SiSTRo   Flatz   qwertyoruiopz",
    "fail0verflow   Kiwidog   ChendoChap   Drakmor   Buzzer-re   Znullptr",
    "Al-Azif   BestPig   Sonic-Iso   zecoxao   SocraticBliss   Biorn1950",
    "idc   Joonie   xvortex   red_prig   Kernel Panic   TheMagịcalBlob",
    "Niels Lohmann   Lee Thomason   kokke   Lasse Collin   Igor Pavlov",
    "Tsuda Kageyu   Michael Maltsev   Andrey Unis   Vyacheslav Patkov",
    "illusionyy   Bucanero   ……以及所有其他帮助过我们的人 <3"};

constexpr const char *tester_lines[] = {
    "感谢所有在自己的主机上测试 " NAME_SYM " 的人。",
    "ArabPixel   kalaposfos   zReal   Grum   GOTAY   RaringM",
    "Nobody64   Optus   Basil   earthonion   TRESOP"};

constexpr const char *reference_lines[] = {
    "etaHEN (+ its forks)   PS4-HEN   Orbis Toolbox",
    "kstuff   NineS   OpenOrbis", "PS4/PS5 Payload SDK   elfldr   StubMaker",
    "ps-patch-system   PS-Game-Patch (illusionyy)",
    "MinHook   nlohmann/json   TinyXML-2",
    "tiny-AES-c   XZ Embedded   psdevwiki.com"};

void append_lines(XMLDocument &doc, XMLElement *list, const char *prefix,
                  const std::vector<std::string> &lines, bool centered = true) {
  if (centered)
    list->SetAttribute("style", "center");

  for (size_t i = 0; i < lines.size(); i++) {
#ifdef __ORBIS__
    if (i > 0)
      add_label(doc, list,
                (std::string(prefix) + "_spacing" + std::to_string(i)).c_str(),
                "\xC2\xA0", centered);
#endif

    add_label(doc, list, (std::string(prefix) + std::to_string(i + 1)).c_str(),
              lines[i].c_str(), centered);
  }
}
}

void append_about_page(XMLDocument &doc, XMLElement *list, const char *page) {
  std::vector<std::string> lines;

  if (!strcmp(page, "id_credits")) {
    lines.push_back(std::string("感谢选择 " NAME_SYM " ") + version_name +
                    "（构建 " + build_number +
                    "），本项目由 ItsJokerZz 开源。");
  } else if (!strcmp(page, "id_about_credits")) {
    lines.assign(std::begin(credit_lines), std::end(credit_lines));
  } else if (!strcmp(page, "id_about_testers")) {
    lines.assign(std::begin(tester_lines), std::end(tester_lines));
  } else if (!strcmp(page, "id_about_references")) {
    lines.assign(std::begin(reference_lines), std::end(reference_lines));
  } else {
    return;
  }

  append_lines(doc, list, page, lines, strcmp(page, "id_credits") != 0);
}

void append_qr_text(XMLDocument &doc, XMLElement *list, const char *page) {
  if (strcmp(page, "id_qr_support"))
    return;

#ifdef __ORBIS__
  constexpr size_t reserved = 8;
#endif
#ifdef __PROSPERO__
  constexpr size_t reserved = 4;
#endif

  static const char *const lines[] = {
      "欢迎小额捐赠 @ https://www.github.com/sponsors/ItsJokerZz "
      "<3",
      "发现 Bug？请前往以下地址反馈 @ "
      "https://github.com/ItsJokerZz/nexHEN/issues",
      "欢迎加入社区 Discord 交流 @ "
      "https://discord.gg/RjG4Whf",
      "该服务器并非专门的技术支持渠道，请前往 GitHub 仓库反馈问题。"};

  list->SetAttribute("style", "center");

  for (size_t i = 0; i < reserved; i++)
    add_label(doc, list,
              i == 0 ? "id_qr_board"
                     : ("id_qr_gap" + std::to_string(i)).c_str(),
              "\xC2\xA0", true);

  for (size_t i = 0; i < sizeof(lines) / sizeof(lines[0]); i++) {
#ifdef __ORBIS__
    if (i > 0)
      add_label(doc, list, ("id_qr_space" + std::to_string(i)).c_str(), " ",
                true);
#endif

    add_label(doc, list, ("id_qr_text" + std::to_string(i + 1)).c_str(),
              lines[i], true);
  }
}
