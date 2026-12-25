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

#include "daemon.h"
#include "errors.h"
#include "globals.h"
#include "log.h"
#include "system.h"
#include "system_includes.h"

#include <dirent.h>
#include <map>

std::string file_extension(const std::string &name) {
  size_t dot = name.rfind('.');

  if (dot == std::string::npos)
    return "";

  std::string extension = name.substr(dot);

  for (char &c : extension)
    if (c >= 'A' && c <= 'Z')
      c += 'a' - 'A';

  return extension;
}

#ifdef __ORBIS__
static constexpr const char *payload_extensions[] = {".elf", ".self", ".bin"};
#endif

#ifdef __PROSPERO__
static constexpr const char *payload_extensions[] = {".elf", ".self"};
#endif

bool payload_extension(const std::string &extension) {
  for (const char *allowed : payload_extensions)
    if (extension == allowed)
      return true;

  return false;
}

static constexpr size_t package_limit = 1024;
static constexpr size_t loose_file_limit = 256;
static constexpr size_t package_list_limit = 60000;
static constexpr size_t storage_entry_budget = 400000;
static constexpr int64_t storage_rescan_ms = 1000;

using StorageFiles = std::map<std::string, uint64_t>;

struct StorageCatalogue {
  StorageFiles packages, payloads, plugins;
};

static std::mutex storage_cache_mutex, storage_scan_mutex;
static StorageCatalogue storage_cache;
static std::atomic_bool storage_scan_done{false}, storage_scan_queued{false};

struct StorageWalk {
  StorageCatalogue &found;
  size_t budget;
  int64_t deadline;
  bool complete = true;
  bool cut_short = false;
};

static std::string trimmed_folder(std::string folder) {
  while (folder.size() > 1 && folder.back() == '/')
    folder.pop_back();

  return folder;
}

enum StorageKind { storage_packages, storage_payloads, storage_plugins };

static void walk_storage(const std::string &folder, StorageKind kind,
                         StorageWalk &walk, int depth) {
  DIR *dir = opendir(folder.c_str());

  if (!dir)
    return;

  while (walk.complete) {
    dirent *entry = readdir(dir);

    if (!entry)
      break;

    const char *name = entry->d_name;

    if (name[0] == '.' || name[0] == '$')
      continue;

    if (!walk.budget || (!(--walk.budget & 63) && walk.deadline &&
                         uptime_ms() >= walk.deadline)) {
      walk.complete = false;
      walk.cut_short = true;
      break;
    }

    const std::string path = folder + '/' + name;
    struct stat st {};
    unsigned char type = entry->d_type;

    if (type == DT_UNKNOWN) {
      if (lstat(path.c_str(), &st))
        continue;

      type = S_ISREG(st.st_mode) ? DT_REG : S_ISDIR(st.st_mode) ? DT_DIR : 0;
    }

    if (type == DT_DIR && depth > 0) {
      walk_storage(path, kind, walk, depth - 1);
      continue;
    }

    if (type != DT_REG)
      continue;

    const std::string extension = file_extension(name);
    StorageFiles *files = nullptr;
    size_t limit = loose_file_limit;

    if (kind == storage_packages) {
      if (extension == ".pkg") {
        files = &walk.found.packages;
        limit = package_limit;
      }
    } else if (kind == storage_plugins) {
      if (extension == ".prx" || extension == ".sprx" || extension == ".elf" ||
          extension == ".self")
        files = &walk.found.plugins;
    } else if (payload_extension(extension) && strcasecmp(name, "eboot.bin")) {
      files = &walk.found.payloads;
    }

    if (!files || files->size() >= limit)
      continue;

    if (!st.st_mode && lstat(path.c_str(), &st))
      continue;

    (*files)[path] = (uint64_t)st.st_size;
    walk.complete = walk.found.packages.size() < package_limit;
  }

  closedir(dir);
}

static size_t drop_missing(StorageFiles &files) {
  size_t dropped = 0;

  for (auto file = files.begin(); file != files.end();) {
    struct stat st {};

    if (lstat(file->first.c_str(), &st) || !S_ISREG(st.st_mode)) {
      file = files.erase(file);
      dropped++;
    } else {
      file->second = (uint64_t)st.st_size;
      ++file;
    }
  }

  return dropped;
}

void rescan_storage(bool limited) {
  std::unique_lock<std::mutex> scanning(storage_scan_mutex, std::defer_lock);

  if (!limited)
    scanning.lock();
  else if (!scanning.try_lock())
    return;

  StorageCatalogue found;

  {
    std::lock_guard<std::mutex> guard(storage_cache_mutex);

    found = storage_cache;
  }

  const size_t dropped = drop_missing(found.packages) +
                         drop_missing(found.payloads) +
                         drop_missing(found.plugins);

  StorageWalk walk{found, storage_entry_budget,
                   limited ? uptime_ms() + storage_rescan_ms : 0};

  for (const std::string &folder : storage_folders("pkgs"))
    walk_storage(folder, storage_packages, walk, 0);

  for (const char *family : {"/mnt/usb", "/mnt/ext"})
    for (int index = 0; index < 8; index++)
      walk_storage(family + std::to_string(index), storage_packages, walk, 0);

  walk_storage("/mnt/disc", storage_packages, walk, 0);

  for (const std::string &folder : storage_folders("payloads"))
    walk_storage(folder, storage_payloads, walk, 2);

  for (const std::string &folder : storage_folders("plugins"))
    walk_storage(folder, storage_plugins, walk, 0);

  bool changed = dropped || !walk.complete;

  {
    std::lock_guard<std::mutex> guard(storage_cache_mutex);

    changed = changed || !storage_scan_done ||
              found.packages.size() != storage_cache.packages.size() ||
              found.payloads.size() != storage_cache.payloads.size() ||
              found.plugins.size() != storage_cache.plugins.size();

    std::swap(storage_cache, found);
  }

  if (changed)
    hen_log(INFO,
            "[Storage] Found %u package(s), %u payload(s) and %u plugin(s); %u "
            "gone since the last scan%s",
            (unsigned)storage_cache.packages.size(),
            (unsigned)storage_cache.payloads.size(),
            (unsigned)storage_cache.plugins.size(), (unsigned)dropped,
            walk.complete ? "" : "; the scan stopped early");

  storage_scan_done = true;
  scanning.unlock();

  if (limited && walk.cut_short)
    start_storage_scan();
}

static void *storage_scan_thread(void *) {
  rescan_storage(false);
  storage_scan_queued = false;

  return nullptr;
}

void start_storage_scan() {
  if (storage_scan_queued.exchange(true))
    return;

  pthread_t thread;

  int rc = pthread_create(&thread, nullptr, storage_scan_thread, nullptr);

  if (rc) {
    hen_log(ERROR, "[Storage] The scan thread could not be started: %s",
            sce_error(rc).c_str());
    storage_scan_queued = false;
    storage_scan_done = true;
    return;
  }

  pthread_detach(thread);
}

void await_storage_scan() {
  for (int i = 0; i < 60 && !storage_scan_done; i++)
    usleep(50000);
}

static std::vector<std::string>
found_files(StorageFiles StorageCatalogue::*kind) {
  std::vector<std::string> paths;
  std::lock_guard<std::mutex> guard(storage_cache_mutex);

  for (const auto &file : storage_cache.*kind)
    paths.push_back(file.first);

  return paths;
}

std::vector<std::string> found_payloads() {
  return found_files(&StorageCatalogue::payloads);
}

std::vector<std::string> found_plugins() {
  return found_files(&StorageCatalogue::plugins);
}

std::string find_packages() {
  await_storage_scan();

  StorageCatalogue live;

  {
    std::lock_guard<std::mutex> guard(storage_cache_mutex);

    live.packages = storage_cache.packages;
  }

  StorageFiles &files = live.packages;
  const std::string own = trimmed_folder(PKGS_DIR);
  const std::string inside = own + '/';

  for (auto file = files.lower_bound(inside);
       file != files.end() && file->first.starts_with(inside);)
    file = files.erase(file);

  StorageWalk walk{live, storage_entry_budget, 0};

  walk_storage(own, storage_packages, walk, 0);

  std::string result;

  for (const auto &[path, size] : files) {
    const std::string line = path + '\t' + std::to_string(size) + '\n';

    if (result.size() + line.size() > package_list_limit)
      break;

    result += line;
  }

  errno = 0;

  return result;
}

static constexpr uint32_t pkg_magic = 0x7f434e54;
static constexpr uint32_t pkg_wrapper_magic = 0x7f464948;
static constexpr uint32_t pkg_lih_magic = 0x7f4c4948;
static constexpr uint32_t pkg_sfo_entry = 0x1000;
static constexpr uint32_t pkg_json_entry = 0x2000;
static constexpr size_t pkg_wrapper_header = 0x100;
static constexpr size_t pkg_entry_size = 32;
static constexpr size_t pkg_entry_limit = 8192;
static constexpr size_t pkg_sfo_limit = 4 * 1024 * 1024;
static constexpr size_t pkg_reply_limit = 60000;
static constexpr size_t pkg_cache_limit = 2048;

static std::mutex pkg_info_mutex;
static std::map<std::string, std::string> pkg_info_cache;

static uint32_t big32(const uint8_t *bytes) {
  return (uint32_t)bytes[0] << 24 | (uint32_t)bytes[1] << 16 |
         (uint32_t)bytes[2] << 8 | bytes[3];
}

static uint64_t big64(const uint8_t *bytes) {
  return (uint64_t)big32(bytes) << 32 | big32(bytes + 4);
}

static uint64_t little64(const uint8_t *bytes) {
  return (uint64_t)bytes[0] | (uint64_t)bytes[1] << 8 |
         (uint64_t)bytes[2] << 16 | (uint64_t)bytes[3] << 24 |
         (uint64_t)bytes[4] << 32 | (uint64_t)bytes[5] << 40 |
         (uint64_t)bytes[6] << 48 | (uint64_t)bytes[7] << 56;
}

static bool add_u64(uint64_t left, uint64_t right, uint64_t &out) {
  if (left > ~uint64_t(0) - right)
    return false;

  out = left + right;
  return true;
}

static bool read_at(int fd, void *out, size_t size, off_t offset) {
  return pread(fd, out, size, offset) == (ssize_t)size;
}

static bool cnt_at(int fd, uint64_t at) {
  uint8_t magic[4];

  return at && at <= (uint64_t)INT64_MAX &&
         read_at(fd, magic, sizeof(magic), (off_t)at) &&
         big32(magic) == pkg_magic;
}

static bool package_base(int fd, off_t &base) {
  uint8_t header[pkg_wrapper_header];

  if (!read_at(fd, header, sizeof(header), 0))
    return false;

  base = 0;

  const uint32_t magic = big32(header);

  if (magic == pkg_magic)
    return true;

  if (magic == pkg_wrapper_magic) {
    const uint64_t at = little64(header + 0x58);

    if (cnt_at(fd, at)) {
      base = (off_t)at;
      return true;
    }
  } else if (magic == pkg_lih_magic) {
    const uint64_t direct_at = little64(header + 0x30);

    if (cnt_at(fd, direct_at)) {
      base = (off_t)direct_at;
      return true;
    }

    const uint64_t fih_at = little64(header + 0x20);

    if (fih_at && fih_at <= (uint64_t)INT64_MAX) {
      uint8_t fih[pkg_wrapper_header];

      if (read_at(fd, fih, sizeof(fih), (off_t)fih_at) &&
          big32(fih) == pkg_wrapper_magic) {
        const uint64_t at = little64(fih + 0x58);

        if (cnt_at(fd, at)) {
          base = (off_t)at;
          return true;
        }
      }
    }
  } else {
    return false;
  }

  for (size_t at = 0x10; at + sizeof(uint64_t) <= sizeof(header);
       at += sizeof(uint64_t)) {
    uint64_t offset;
    memcpy(&offset, header + at, sizeof(offset));

    if (!(offset & 0xffff) && cnt_at(fd, offset)) {
      base = (off_t)offset;
      return true;
    }
  }

  return false;
}

static bool entry_name_matches(const std::string &names, uint32_t at,
                               const char *name) {
  if (names.empty() || !name || at >= names.size())
    return false;

  const size_t len = strlen(name);
  const size_t left = names.size() - at;

  return len < left && !memcmp(names.data() + at, name, len) &&
         names[at + len] == '\0';
}

static std::string package_entry(int fd, uint32_t wanted, const char *name) {
  off_t base;
  uint8_t header[0x20];

  if (!package_base(fd, base) ||
      !read_at(fd, header, sizeof(header), base))
    return "";

  uint32_t count = big32(header + 0x10);
  uint32_t table = big32(header + 0x18);

  if (!count || count > pkg_entry_limit)
    return "";

  std::vector<uint8_t> entries(count * pkg_entry_size);

  if (!read_at(fd, entries.data(), entries.size(), base + table))
    return "";

  std::string names;

  if (name) {
    for (uint32_t i = 0; i < count; i++) {
      const uint8_t *entry = entries.data() + i * pkg_entry_size;

      if (big32(entry) != 0x0200)
        continue;

      uint32_t offset = big32(entry + 0x10);
      uint32_t size = big32(entry + 0x14);

      if (size && size < 65536) {
        names.resize(size);

        if (!read_at(fd, names.data(), size, base + offset))
          names.clear();
      }

      break;
    }
  }

  for (uint32_t i = 0; i < count; i++) {
    const uint8_t *entry = entries.data() + i * pkg_entry_size;

    if (big32(entry) != wanted &&
        !entry_name_matches(names, big32(entry + 4), name))
      continue;

    uint32_t offset = big32(entry + 0x10);
    uint32_t size = big32(entry + 0x14);

    if (!size || size > pkg_sfo_limit)
      return "";

    std::string data(size, '\0');

    return read_at(fd, data.data(), size, base + offset) ? data : "";
  }

  return "";
}

static std::string read_package_entry(const std::string &path, uint32_t wanted,
                                      const char *name) {
  int fd = open(path.c_str(), O_RDONLY);

  if (fd < 0)
    return "";

  std::string data = package_entry(fd, wanted, name);

  close(fd);

  return data;
}

static std::string printable(std::string text) {
  for (char &c : text)
    if ((unsigned char)c < 0x20)
      c = ' ';

  while (!text.empty() && text.back() == ' ')
    text.pop_back();

  return text;
}

std::string read_package_sfo(const std::string &path) {
  return read_package_entry(path, pkg_sfo_entry, "param.sfo");
}

static uint64_t cnt_end(const uint8_t *cnt, uint64_t base = 0) {
  uint64_t end;

  if (!add_u64(base, big64(cnt + 0x20), end) ||
      !add_u64(end, big64(cnt + 0x28), end))
    return 0;

  return end;
}

uint64_t read_package_size(const std::string &path) {
  int fd = open(path.c_str(), O_RDONLY);

  if (fd < 0)
    return 0;

  uint8_t header[pkg_wrapper_header];
  uint64_t declared = 0;

  if (!read_at(fd, header, sizeof(header), 0)) {
    close(fd);
    return 0;
  }

  const uint32_t magic = big32(header);
  uint8_t cnt[0x30];

  if (magic == pkg_magic) {
    declared = cnt_end(header);

    const uint32_t content_type = big32(header + 0x74);
    const bool ps5 =
        content_type == 0x20 || content_type == 0x21 || content_type == 0x26;

    if (!ps5) {
      uint8_t image[0x38];

      if (read_at(fd, image, sizeof(image), 0x400)) {
        if (big32(image) >= 1) {
          uint64_t end;

          if (add_u64(big64(image + 0x10), big64(image + 0x18), end) &&
              end > declared)
            declared = end;
        }

        const uint64_t image_size = big64(image + 0x30);

        if (image_size > declared)
          declared = image_size;
      }
    }
  } else if (magic == pkg_wrapper_magic) {
    const uint64_t at = little64(header + 0x58);

    if (at && at <= (uint64_t)INT64_MAX) {
      uint64_t min_end;

      if (add_u64(at, 0xA0, min_end) && min_end > declared)
        declared = min_end;

      if (read_at(fd, cnt, sizeof(cnt), (off_t)at) && big32(cnt) == pkg_magic) {
        const uint64_t end = cnt_end(cnt, at);

        if (end > declared)
          declared = end;
      }
    }

    if (header[0x05] == 0) {
      uint64_t debug_end;

      if (add_u64(little64(header + 0x10), little64(header + 0x18),
                  debug_end) &&
          debug_end > declared)
        declared = debug_end;
    }
  } else if (magic == pkg_lih_magic) {
    declared = little64(header + 0x18);

    off_t base = 0;

    if (package_base(fd, base) && base >= 0 &&
        read_at(fd, cnt, sizeof(cnt), base) && big32(cnt) == pkg_magic) {
      const uint64_t end = cnt_end(cnt, (uint64_t)base);

      if (end > declared)
        declared = end;
    }
  }

  close(fd);
  return declared;
}

std::string read_package_version(const std::string &path) {
  std::string sfo = read_package_sfo(path);

  if (!sfo.empty()) {
    std::string version =
        sfo_text(sfo, sfo_text(sfo, "CATEGORY") == "ac" ? "VERSION" : "APP_VER");

    if (!version.empty())
      return version;
  }

  std::string param = read_package_entry(path, pkg_json_entry, "param.json");
  return param.empty() ? "" : json_value(param, "contentVersion");
}

std::string read_package_content_id(const std::string &path) {
  std::string param = read_package_entry(path, pkg_json_entry, "param.json");
  std::string id = param.empty() ? "" : json_value(param, "contentId");

  if (!id.empty())
    return id;

  std::string sfo = read_package_sfo(path);
  return sfo.empty() ? "" : sfo_text(sfo, "CONTENT_ID");
}

static std::string package_json_title(const std::string &param) {
  size_t names = param.find("\"localizedParameters\"");

  if (names == std::string::npos)
    return "";

  const std::string language =
      "\"" + json_value(param.substr(names), "defaultLanguage") + "\"";
  size_t block = names;

  for (size_t at = param.find(language, names); at != std::string::npos;
       at = param.find(language, at + 1)) {
    size_t next = param.find_first_not_of(" \t\r\n", at + language.size());

    if (next != std::string::npos && param[next] == ':') {
      block = at;
      break;
    }
  }

  return json_value(param.substr(block), "titleName");
}

static std::string read_package_info(const std::string &path) {
  std::string sfo = read_package_sfo(path);

  if (sfo.empty()) {
    std::string param = read_package_entry(path, pkg_json_entry, "param.json");

    if (!param.empty())
      return printable(json_value(param, "titleId")) + '\t' +
             printable(json_value(param, "contentVersion")) + '\t' +
             printable(package_json_title(param));

    hen_log(WARN, "[Storage] No readable param.sfo or param.json in %s",
            path.c_str());
    return "\t\t";
  }

  std::string version =
      sfo_text(sfo, sfo_text(sfo, "CATEGORY") == "ac" ? "VERSION" : "APP_VER");

  return printable(sfo_text(sfo, "TITLE_ID")) + '\t' + printable(version) +
         '\t' + printable(sfo_text(sfo, "TITLE"));
}

static std::string package_info(const std::string &line) {
  std::lock_guard<std::mutex> guard(pkg_info_mutex);

  auto found = pkg_info_cache.find(line);

  if (found != pkg_info_cache.end())
    return found->second;

  if (pkg_info_cache.size() >= pkg_cache_limit)
    pkg_info_cache.clear();

  std::string info = read_package_info(line.substr(0, line.find('\t')));

  pkg_info_cache[line] = info;

  return info;
}

std::string describe_packages(const std::string &list) {
  std::string described;

  for (size_t pos = 0; pos < list.size();) {
    size_t end = list.find('\n', pos);

    if (end == std::string::npos)
      end = list.size();

    std::string line = list.substr(pos, end - pos);

    pos = end + 1;

    if (line.empty())
      continue;

    described += line + '\t' + package_info(line) + '\n';
  }

  return described.size() <= pkg_reply_limit ? described : list;
}
