#!/usr/bin/env python3
# Copyright (C) 2026 ItsJokerZz
#
# This program is free software; you can redistribute it and/or modify it
# under the terms of the GNU General Public License as published by the
# Free Software Foundation; either version 3, or (at your option) any
# later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program; see the file COPYING. If not, see
# <http://www.gnu.org/licenses/>.

import glob
import os
import re
import sys

PRINTF_RE = re.compile(
    r"%(?:\d+\$)?[-+#0 ]*(?:\d+|\*)?(?:\.(?:\d+|\*))?"
    r"(?:hh|h|ll|l|z|t|j)?[diuoxXfFeEgGaAcsp]|%%"
)

TOKENS = {
    "{NAME}": "NAME",
    "{NAME_SYM}": "NAME_SYM",
    "{PLATFORM}": "PLATFORM_NAME",
    "{SHARE}": "SHARE_BUTTON",
    "{FAKE_DATE}": "SHELLUI_CLOCK_FAKE_TEXT",
}

TOKEN_RE = re.compile(r"\{[A-Za-z0-9_]+\}")
IDENT_RE = re.compile(r"^[A-Za-z_][A-Za-z0-9_]*$")
QUICKMENU_MAX_BYTES = 44


def parse_ini(path):
    meta = {}
    entries = {}
    section = ""

    with open(path, "r", encoding="utf-8") as f:
        for lineno, raw in enumerate(f, 1):
            line = raw.rstrip("\r\n")
            stripped = line.strip()

            if not stripped or stripped[0] in (";", "#"):
                continue

            if stripped.startswith("[") and stripped.endswith("]"):
                section = stripped[1:-1].strip()
                continue

            if "=" not in line:
                raise ValueError(f"{path}:{lineno}: expected 'key = value'")

            key, value = line.split("=", 1)
            key = key.strip()
            value = value.lstrip(" \t")

            if not section or not key:
                raise ValueError(f"{path}:{lineno}: empty section or key")

            if section == "meta":
                meta[key] = value.strip()
                continue

            enum_name = f"{section}_{key}".replace(".", "_").replace("-", "_")
            if not IDENT_RE.match(enum_name):
                raise ValueError(
                    f"{path}:{lineno}: invalid identifier '{enum_name}'"
                )

            if enum_name in entries:
                raise ValueError(f"{path}:{lineno}: duplicate key '{enum_name}'")

            entries[enum_name] = unescape_value(value, path, lineno)

    return meta, entries


def unescape_value(text, path, lineno):
    out = []
    i = 0
    while i < len(text):
        ch = text[i]
        if ch == "\\" and i + 1 < len(text):
            nxt = text[i + 1]
            if nxt == "n":
                out.append("\n")
                i += 2
                continue
            if nxt == "\\":
                out.append("\\")
                i += 2
                continue
            if nxt == "t":
                out.append("\t")
                i += 2
                continue
        out.append(ch)
        i += 1
    return "".join(out)


def printf_specs(text):
    return [m.group(0) for m in PRINTF_RE.finditer(text) if m.group(0) != "%%"]


def check_tokens(text, path, key):
    for m in TOKEN_RE.finditer(text):
        if m.group(0) not in TOKENS:
            raise ValueError(
                f"{path}: unknown token {m.group(0)} in key '{key}'"
            )


def hermes_byte_len(text):
    expanded = text
    for tok in TOKENS:
        expanded = expanded.replace(tok, "nexHEN")
    if all(ord(c) < 0x80 for c in expanded):
        return len(expanded)
    return len(expanded.encode("utf-16-le"))


def c_string_fragment(text):
    out = ['"']
    for ch in text:
        if ch == "\\":
            out.append("\\\\")
        elif ch == '"':
            out.append('\\"')
        elif ch == "\n":
            out.append("\\n")
        elif ch == "\t":
            out.append("\\t")
        elif ord(ch) < 0x20:
            out.append(f"\\x{ord(ch):02x}")
        else:
            out.append(ch)
    out.append('"')
    return "".join(out)


def c_literal(text):
    parts = []
    pos = 0
    while pos < len(text):
        best_at = len(text)
        best_tok = None
        for tok in TOKENS:
            at = text.find(tok, pos)
            if at != -1 and at < best_at:
                best_at = at
                best_tok = tok
        if best_tok is None:
            parts.append(c_string_fragment(text[pos:]))
            break
        if best_at > pos:
            parts.append(c_string_fragment(text[pos:best_at]))
        parts.append(TOKENS[best_tok])
        pos = best_at + len(best_tok)
    return " ".join(parts) if parts else '""'


def write_if_changed(path, content):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    if os.path.exists(path):
        with open(path, "r", encoding="utf-8") as f:
            if f.read() == content:
                return
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(content)


def main():
    if len(sys.argv) != 4:
        print(
            f"Usage: {sys.argv[0]} <lang_dir> <out_header> <out_tables>",
            file=sys.stderr,
        )
        return 2

    lang_dir, out_header, out_tables = sys.argv[1:4]
    files = sorted(glob.glob(os.path.join(lang_dir, "*.ini")))
    en_path = os.path.join(lang_dir, "en.ini")

    if en_path not in files:
        print(f"Error: canonical language file not found: {en_path}", file=sys.stderr)
        return 1

    files = [en_path] + [p for p in files if p != en_path]
    languages = []

    for path in files:
        meta, entries = parse_ini(path)
        code = meta.get("code", os.path.splitext(os.path.basename(path))[0])
        name = meta.get("name", code)
        raw_ids = meta.get("system_ids", "")
        sys_ids = [int(x.strip()) for x in raw_ids.split(",") if x.strip()]
        languages.append(
            {
                "path": path,
                "code": code,
                "name": name,
                "sys_ids": sys_ids,
                "entries": entries,
            }
        )

    en = languages[0]["entries"]
    keys = list(en.keys())

    for key in keys:
        check_tokens(en[key], en_path, key)

    for lang in languages[1:]:
        path = lang["path"]
        entries = lang["entries"]
        for key, val in entries.items():
            if key not in en:
                raise ValueError(f"{path}: unknown key '{key}'")
            check_tokens(val, path, key)
            if printf_specs(val) != printf_specs(en[key]):
                raise ValueError(
                    f"{path}: printf specifier mismatch for '{key}': "
                    f"{printf_specs(val)} != {printf_specs(en[key])}"
                )
            if key.startswith("quickmenu_") and key != "quickmenu_title":
                nbytes = hermes_byte_len(val)
                if nbytes > QUICKMENU_MAX_BYTES:
                    raise ValueError(
                        f"{path}: '{key}' exceeds {QUICKMENU_MAX_BYTES} bytes "
                        f"for PS5 Quick Menu ({nbytes} bytes)"
                    )

    header_lines = [
        "// Generated by tools/gen_lang.py. Do not edit.",
        "#pragma once",
        "",
        f"#define LANG_COUNT {len(languages)}u",
        "",
        "#ifdef __cplusplus",
        "",
        "#include <cstdint>",
        "",
        "enum class lang_key : uint16_t {",
        "  none = 0,",
    ]
    for key in keys:
        header_lines.append(f"  {key},")
    header_lines += [
        "  count",
        "};",
        "",
        "#endif",
        "",
    ]

    table_lines = [
        "// Generated by tools/gen_lang.py. Do not edit.",
        "",
        "#include <cstddef>",
        "",
    ]

    for idx, lang in enumerate(languages):
        ids = lang["sys_ids"]
        if ids:
            id_list = ", ".join(str(x) for x in ids)
            table_lines.append(
                f"static constexpr int lang_sys_ids_{idx}[] = {{{id_list}}};"
            )

    table_lines += [
        "",
        "struct lang_meta_entry {",
        "  const char *code;",
        "  const char *name;",
        "  const int *system_ids;",
        "  size_t system_id_count;",
        "};",
        "",
        f"static constexpr lang_meta_entry lang_entries[LANG_COUNT] = {{",
    ]
    for idx, lang in enumerate(languages):
        ids = lang["sys_ids"]
        ptr = f"lang_sys_ids_{idx}" if ids else "nullptr"
        cnt = len(ids)
        table_lines.append(
            f"    {{{c_string_fragment(lang['code'])}, "
            f"{c_string_fragment(lang['name'])}, {ptr}, {cnt}}},"
        )
    table_lines += [
        "};",
        "",
        f"static constexpr const char *const lang_table[LANG_COUNT][static_cast<size_t>(lang_key::count)] = {{",
    ]

    for lang in languages:
        table_lines.append("    {")
        table_lines.append('        "", // none')
        for key in keys:
            val = lang["entries"].get(key, en[key])
            table_lines.append(f"        {c_literal(val)}, // {key}")
        table_lines.append("    },")

    table_lines += [
        "};",
        "",
    ]

    write_if_changed(out_header, "\n".join(header_lines))
    write_if_changed(out_tables, "\n".join(table_lines))
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Exception as exc:
        print(f"Error: {exc}", file=sys.stderr)
        sys.exit(1)
