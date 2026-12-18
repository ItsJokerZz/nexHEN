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
#include "system_includes.h"

static constexpr uint32_t kErrnoBase = 0x80020000;
static constexpr uint32_t kHighestErrno = 0xFF;

static bool find_error(uint32_t code, std::string &name,
                       std::string &description) {
  int fd = open(ASSETS_DIR ERROR_TABLE_FILE, O_RDONLY);

  if (fd < 0)
    return false;

  uint32_t header[2] = {};
  bool found = false;

  if (pread(fd, header, sizeof(header), 0) == sizeof(header) &&
      !memcmp(header, "NXER", 4)) {
    const off_t strings = sizeof(header) + (off_t)header[1] * 8;
    uint32_t low = 0, high = header[1];

    while (low < high && !found) {
      const uint32_t middle = low + (high - low) / 2;
      uint32_t entry[2] = {};

      if (pread(fd, entry, sizeof(entry),
                sizeof(header) + (off_t)middle * sizeof(entry)) !=
          sizeof(entry))
        break;

      if (entry[0] < code) {
        low = middle + 1;
      } else if (entry[0] > code) {
        high = middle;
      } else {
        char text[1024] = {};
        const ssize_t size =
            pread(fd, text, sizeof(text) - 1, strings + entry[1]);

        if (size > 0) {
          name = text;

          if (name.size() + 1 < (size_t)size)
            description = text + name.size() + 1;

          found = !name.empty();
        }

        break;
      }
    }
  }

  close(fd);

  return found;
}

std::string sce_error(int code) {
  const int saved = errno;
  uint32_t value = (uint32_t)code;

  if (value > 0 && value <= kHighestErrno)
    value |= kErrnoBase;

  char hex[16];
  snprintf(hex, sizeof(hex), "0x%08X", value);

  std::string text = hex, name, description;

  if (find_error(value, name, description)) {
    text += " " + name;

    if (!description.empty())
      text += " (" + description + ")";
  }

  errno = saved;

  return text;
}
