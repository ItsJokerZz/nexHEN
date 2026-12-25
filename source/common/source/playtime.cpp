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

#include "playtime.h"
#include "globals.h"
#include "system.h"
#include "system_includes.h"

#include <fcntl.h>
#include <unistd.h>

namespace {
constexpr char kMagic[4] = {'N', 'X', 'P', 'T'};
constexpr uint32_t kVersion = 1;
constexpr uint64_t kKey = 0x6e78504c41595449ULL;
constexpr size_t kMaxBytes = 1u << 20;

struct file_head {
  char magic[4];
  uint32_t version;
  uint64_t nonce;
  uint64_t tag;
  uint32_t length;
  uint32_t reserved;
};

uint64_t next_key(uint64_t &state) {
  uint64_t z = (state += 0x9e3779b97f4a7c15ULL);
  z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
  z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
  return z ^ (z >> 31);
}

void scramble(std::string &data, uint64_t nonce) {
  uint64_t state = kKey ^ nonce, word = 0;

  for (size_t i = 0; i < data.size(); ++i) {
    if (!(i & 7))
      word = next_key(state);

    data[i] ^= (char)(word >> ((i & 7) * 8));
  }
}

uint64_t seal(const std::string &plain, uint64_t nonce) {
  std::string keyed(sizeof(kKey) + sizeof(nonce), '\0');

  memcpy(keyed.data(), &kKey, sizeof(kKey));
  memcpy(keyed.data() + sizeof(kKey), &nonce, sizeof(nonce));
  keyed += plain;

  return fnv_hash(keyed.data(), keyed.size()) ^ kKey;
}
}

bool played_title(const std::string &id) {
  if (id.size() != 9 || id.starts_with("NPXS"))
    return false;

  for (size_t i = 0; i < 9; ++i)
    if (i < 4 ? !isupper((unsigned char)id[i]) : !isdigit((unsigned char)id[i]))
      return false;

  return true;
}

std::map<std::string, play_record> load_play_time() {
  std::map<std::string, play_record> records;
  const std::string raw = read_text_file(PLAY_TIME_FILE);
  file_head head;

  if (raw.size() < sizeof(head))
    return records;

  memcpy(&head, raw.data(), sizeof(head));

  if (memcmp(head.magic, kMagic, sizeof(kMagic)) || head.version != kVersion ||
      head.length != raw.size() - sizeof(head) || head.length > kMaxBytes)
    return records;

  std::string plain = raw.substr(sizeof(head));

  scramble(plain, head.nonce);

  if (seal(plain, head.nonce) != head.tag)
    return records;

  for (size_t at = 0; at < plain.size();) {
    size_t end = plain.find('\n', at);

    if (end == std::string::npos)
      end = plain.size();

    const std::string line = plain.substr(at, end - at);
    char id[16] = {};
    unsigned long long seconds = 0;
    unsigned sessions = 0;
    long long last = 0;

    if (sscanf(line.c_str(), "%15[^\t]\t%llu\t%u\t%lld", id, &seconds,
               &sessions, &last) == 4 &&
        played_title(id))
      records[id] = {seconds, sessions, last};

    at = end + 1;
  }

  return records;
}

bool save_play_time(const std::map<std::string, play_record> &records) {
  std::string plain;

  for (const auto &[id, record] : records) {
    char line[80];

    snprintf(line, sizeof(line), "%s\t%llu\t%u\t%lld\n", id.c_str(),
             (unsigned long long)record.seconds, record.sessions,
             (long long)record.last);
    plain += line;
  }

  file_head head{};

  memcpy(head.magic, kMagic, sizeof(kMagic));
  head.version = kVersion;
  head.nonce = ((uint64_t)time(nullptr) << 20) ^ (uint64_t)uptime_ms() ^
               (uint64_t)getpid() << 48;
  head.tag = seal(plain, head.nonce);
  head.length = (uint32_t)plain.size();

  scramble(plain, head.nonce);

  const std::string temporary = std::string(PLAY_TIME_FILE) + ".tmp";
  int fd = open(temporary.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0666);

  if (fd < 0)
    return false;

  bool written = write_all(fd, &head, sizeof(head)) &&
                 write_all(fd, plain.data(), plain.size()) && !fsync(fd);

  close(fd);

  if (!written || rename(temporary.c_str(), PLAY_TIME_FILE)) {
    unlink(temporary.c_str());
    return false;
  }

  return true;
}

std::string play_time_text(uint64_t seconds) {
  if (!seconds)
    return "None yet";

  static constexpr struct {
    uint64_t size;
    const char *unit;
  } units[] = {{31536000, "Y"}, {2592000, "M"}, {86400, "D"},
               {3600, "H"},     {60, "M"},      {1, "S"}};
  std::string text;

  for (const auto &part : units) {
    const uint64_t count = seconds / part.size;

    seconds %= part.size;

    if (!count && text.empty())
      continue;

    if (!text.empty())
      text += ' ';

    text += std::to_string(count) + part.unit;
  }

  return text;
}
