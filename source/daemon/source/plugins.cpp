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

#include "config.h"
#include "daemon.h"
#include "errors.h"
#include "globals.h"
#include "log.h"
#include "payload.h"
#include "process.h"
#include "self.h"
#include "system.h"
#include "system_includes.h"

#include "plugins_internal.h"
#include <deque>
#include <memory>
#include <set>

using namespace plugin_detail;

static constexpr size_t plugin_limit = 64;
static constexpr long game_settle_seconds = 10;
static constexpr long process_settle_seconds = 30;
static constexpr unsigned plugin_load_timeout_ms = 14000;

#ifdef __ORBIS__

static constexpr long drive_wait_seconds = 30;
static constexpr const char *game_prefix = "CUSA";

#endif

#ifdef __PROSPERO__

static constexpr const char *game_prefix = "";

#endif

static bool find_game(pid_t &pid, process_info &info) {
  if (pid <= 0) {
    info = front_app();
  } else {
    info = {};

    for (const process_info &process : proc_list())
      if (process.process_id == pid)
        info = process;
  }

  pid = info.process_id;
  return pid > 0 && info.tid.starts_with(game_prefix);
}

static bool plugin_extension(const std::string &name) {
  const std::string extension = file_extension(name);

  return extension == ".elf" || extension == ".prx" || extension == ".sprx" ||
         extension == ".self";
}

static bool raw_elf(const std::string &path, bool module) {
  MappedFile image(path, 0);

  return is_elf_header(image.data, image.size) &&
         elf_is_module(image.data, image.size) == module;
}

static bool elf_plugin(const std::string &path) { return raw_elf(path, false); }

static bool raw_module(const std::string &path) { return raw_elf(path, true); }

static bool usable_plugin(const std::string &path) {
  struct stat st {};

  return !stat(path.c_str(), &st) && S_ISREG(st.st_mode) && st.st_size > 0;
}

static std::string plugin_root() { return PLUGIN_DIR; }

static std::map<std::string, std::string> plugin_catalogue() {
  std::map<std::string, std::string> catalogue;

  mkdir(PLUGIN_DIR, 0777);

  std::vector<std::string> names;

  list_dir(PLUGIN_DIR, names);

  for (const std::string &name : names)
    if (plugin_extension(name) && usable_plugin(PLUGIN_DIR + name))
      catalogue[name] = PLUGIN_DIR + name;

  for (const std::string &path : found_plugins()) {
    const std::string name = base_name(path);

    if (!catalogue.count(name) && plugin_extension(name) && usable_plugin(path))
      catalogue[name] = path;
  }

  while (catalogue.size() > plugin_limit)
    catalogue.erase(std::prev(catalogue.end()));

  return catalogue;
}

static bool plugin_path(const std::string &input, std::string &path,
                        bool &elf) {
  if (input.empty() || input.size() >= 512 ||
      input.find('\0') != std::string::npos)
    return false;

  const std::map<std::string, std::string> catalogue = plugin_catalogue();

  if (input.front() != '/') {
    const auto known = catalogue.find(input);

    if (known == catalogue.end())
      return false;

    path = known->second;
  } else {
    path = input;
  }

  if (path.size() >= 512 || !plugin_extension(path) || !usable_plugin(path))
    return false;

  elf = elf_plugin(path);

  return true;
}

static bool sandbox_reaches(const std::string &path) {
  if (path.starts_with("/user/data/") || path.starts_with("/data/"))
    return true;

  for (const char *drive : external_mount_sources)
    if (path.starts_with(drive) && path[strlen(drive)] == '/')
      return true;

  return false;
}

static std::string load_path(const std::string &path, bool elf) {
  return elf || (sandbox_reaches(path) && !raw_module(path))
             ? path
             : plugin_root() + ".staged/" + base_name(path);
}

static bool stage_plugin(const std::string &source, const std::string &target) {
  if (source == target)
    return true;

  MappedFile image(source, 0);

  if (!image.data)
    return false;

  std::vector<uint8_t> wrapped;
  const uint8_t *data = image.data;
  size_t size = image.size;

  if (is_elf_header(data, size) && elf_is_module(data, size)) {
    if (!elf_to_fself(data, size, wrapped)) {
      hen_log(FAIL,
              "[Plugin] %s is an unsigned module that could not be "
              "wrapped as a SELF",
              source.c_str());
      return false;
    }

    data = wrapped.data();
    size = wrapped.size();
  }

  if (path_exists(target.c_str())) {
    MappedFile staged(target, 0);

    if (staged.data && staged.size == size && !memcmp(staged.data, data, size))
      return true;
  }

  mkdir((plugin_root() + ".staged").c_str(), 0777);

  bool copied = write_asset(target.c_str(), data, size);

  hen_log(copied ? PASS : FAIL, "[Plugin] %s %s to %s: %s", source.c_str(),
          wrapped.empty() ? "copied" : "signed and copied", target.c_str(),
          copied ? "ok" : "failed");

  return copied;
}

#ifdef __ORBIS__

static constexpr const char *elf_failure =
    "The plugin could not be loaded; see daemon log";

static std::mutex elf_mutex;
static std::map<std::string, process_info> injected_elfs;

#endif

#ifdef __PROSPERO__

static constexpr const char *elf_failure = "The plugin could not be loaded";

#endif

static std::string sandbox_view(const std::string &path) {
  static const char *const hosts[] = {"/user/data/", "/data/"};

  for (const char *host : hosts)
    if (path.starts_with(host))
      return "/data/" + path.substr(strlen(host));

  return path;
}

static std::string system_view(const std::string &path) {
  return path.starts_with("/data/") ? "/user" + path : path;
}

static bool game_plugin_loaded(const process_info &process,
                               const std::string &path, bool elf) {
#ifdef __ORBIS__
  if (elf) {
    std::lock_guard<std::mutex> lock(elf_mutex);
    const auto known = injected_elfs.find(path);

    return known != injected_elfs.end() &&
           same_instance(known->second, process);
  }
#endif

  return !elf && (plugin_loaded(process.process_id, path.c_str()) ||
                  plugin_loaded(process.process_id, spoof_path(path).c_str()));
}

static bool inject_game_elf(const process_info &process,
                            const std::string &path) {
  MappedFile image(path, 0);

  if (!image.data ||
      !inject_elf(process.process_id, image.data, image.size, false)) {
    hen_log(ERROR, "[Plugins] ELF plugin %s was not injected into %s (PID %d)",
            path.c_str(), process.tid.c_str(), (int)process.process_id);
    return false;
  }

  hen_log(PASS, "[Plugins] ELF plugin %s injected into %s (PID %d)",
          path.c_str(), process.tid.c_str(), (int)process.process_id);

#ifdef __ORBIS__
  std::lock_guard<std::mutex> lock(elf_mutex);

  injected_elfs[path] = process;
#endif

  return true;
}

static const char *plugin_error(PluginFailure failure, bool enabled) {
  switch (failure) {
  case PluginFailure::BadPath:
    return "Invalid plugin path";
  case PluginFailure::NoLoader:
    return "Target module-loader export is unavailable";
  case PluginFailure::NoThread:
    return "Could not start the plugin loader thread";
  case PluginFailure::TimedOut:
    return "Plugin operation timed out; see daemon log";
  case PluginFailure::Rejected:
    return enabled ? "Module load failed; see daemon log"
                   : "Module stop failed; see daemon log";
  case PluginFailure::None:
    break;
  }

  return "";
}

void log_plugin_call(const char *action, const std::string &path, pid_t pid,
                     const PluginCall &call) {
  const std::string detail =
      call.entered ? "plugin_load returned " + std::to_string(call.result)
      : call.done && call.failure != PluginFailure::None
          ? std::string("plugin_load did not return")
      : call.done ? std::string("it has no plugin_load to run")
                  : sce_error(call.result);

  hen_log(call.done ? PASS : FAIL, "[Plugins] %s %s in PID %d: %s, %s%s%s",
          action, path.c_str(), pid, call.done ? "done" : "failed",
          detail.c_str(), call.failure == PluginFailure::None ? "" : ", ",
          plugin_error(call.failure, !strcmp(action, "load")));
}

namespace plugin_detail {

bool settle_game(const process_info &game) {
  const process_info now = refreshed(game);

  if (now.process_id <= 0) {
    int status = 0;
    const bool collected =
        waitpid(game.process_id, &status, WNOHANG) == game.process_id;

    hen_log(WARN, "[Plugins] PID %d left the process list during the call%s",
            game.process_id, collected ? " and was collected" : "");

    return false;
  }

  if ((now.flags & P_TRACED) && pt_detach(now.process_id, 0))
    hen_log(WARN, "[Plugins] PID %d is still traced: %s", now.process_id,
            sce_error(errno).c_str());

  const process_info after = refreshed(game);

  if (after.process_id > 0 && !(after.flags & P_TRACED) &&
      (after.state == SSTOP || (after.flags & P_STOPPED))) {
    hen_log(WARN,
            "[Plugins] PID %d was left stopped after the call; resuming it",
            after.process_id);
    kill(after.process_id, SIGCONT);
  }

  return true;
}

}

void make_plugin_executable(const std::string &path) {
  struct stat info;

  if (stat(path.c_str(), &info) || !S_ISREG(info.st_mode) ||
      (info.st_mode & 0111) == 0111)
    return;

  if (chmod(path.c_str(), (info.st_mode & 07777) | 0111))
    hen_log(WARN,
            "[Plugins] %s has mode %04o and cannot be made executable: %s",
            path.c_str(), (unsigned)(info.st_mode & 07777),
            sce_error(errno).c_str());
  else
    hen_log(INFO,
            "[Plugins] %s had mode %04o; added the execute bits the "
            "system needs to load it",
            path.c_str(), (unsigned)(info.st_mode & 07777));
}

std::string spoof_path(const std::string &path) {
  const size_t slash = path.rfind('/');
  const size_t dot = path.rfind('.');
  const size_t cut =
      dot != std::string::npos && (slash == std::string::npos || dot > slash)
          ? dot
          : path.size();

  return path.substr(0, cut) + "_spoof" + path.substr(cut);
}

static int spoofed_abi(const std::string &tid, uint8_t abi) {
#ifdef __PROSPERO__
  if (tid.starts_with("PPSA"))
    return abi < 2 ? 3 : -1;

  if (tid.starts_with("CUSA"))
    return abi == 2 ? 3 : -1;
#endif

  return -1;
}

#ifdef __PROSPERO__

static constexpr uint32_t pt_sce_procparam = 0x61000001;
static constexpr uint32_t pt_sce_moduleparam = 0x61000002;
static constexpr uint32_t pt_sce_relro = 0x61000010;
static constexpr uint32_t procparam_magic = 0x4942524f;
static constexpr uint32_t moduleparam_magic = 0x3c13f4bf;
static constexpr size_t moduleparam_size = 0x20;
static constexpr size_t moduleparam_padding = 0x100;

static bool game_sdk_versions(pid_t pid, const std::string &tid,
                              uint32_t (&sdk)[2]) {
  dynlib_obj_t module{};
  char name[PATH_MAX] = {};
  std::vector<Elf64_Phdr> phdrs;

  if (pid <= 0 || kernel_dynlib_obj(pid, 0, &module) || !module.mapbase ||
      kernel_dynlib_path(pid, 0, name, sizeof(name)))
    return false;

  const std::string path = !strncmp(name, "/app0/", 6)
                               ? app_sandbox_path(tid, name)
                               : std::string(name);

  if (path.empty() || !self_program_headers(path, phdrs))
    return false;

  uintptr_t lowest = UINTPTR_MAX;

  for (const Elf64_Phdr &segment : phdrs)
    if (segment.p_type == PT_LOAD && segment.p_memsz)
      lowest = std::min<uintptr_t>(lowest, segment.p_vaddr & ~0x3fffULL);

  if (lowest == UINTPTR_MAX || lowest > module.mapbase)
    return false;

  for (const Elf64_Phdr &segment : phdrs) {
    uint32_t param[6] = {};

    if (segment.p_type != pt_sce_procparam || segment.p_filesz < sizeof(param))
      continue;

    if (kernel_proc_copyout(pid, module.mapbase - lowest + segment.p_vaddr,
                            param, sizeof(param)) ||
        param[2] != procparam_magic || !param[5])
      return false;

    sdk[0] = param[4];
    sdk[1] = param[5];

    return true;
  }

  return false;
}

static size_t image_offset(const std::string &data, size_t elf,
                           const std::vector<Elf64_Phdr> &phdrs,
                           uint64_t offset, size_t length) {
  if (!elf)
    return offset + length <= data.size() ? offset : std::string::npos;

  uint32_t magic = 0;
  uint16_t entries = 0;

  memcpy(&magic, data.data(), sizeof(magic));
  memcpy(&entries, data.data() + 0x18, sizeof(entries));

  if (magic != 0x1d3d154f)
    return std::string::npos;

  for (unsigned i = 0; i < entries; i++) {
    uint64_t entry[4];
    const size_t at = 0x20 + (size_t)i * sizeof(entry);

    if (at + sizeof(entry) > data.size())
      break;

    memcpy(entry, data.data() + at, sizeof(entry));

    const size_t segment = (entry[0] >> 20) & 0xfff;

    if (!(entry[0] & 0x800) || (entry[0] & 0xa) || segment >= phdrs.size())
      continue;

    const Elf64_Phdr &program = phdrs[segment];

    if (offset < program.p_offset ||
        offset + length > program.p_offset + entry[2])
      continue;

    const size_t found = entry[1] + (offset - program.p_offset);

    return found + length <= data.size() ? found : std::string::npos;
  }

  return std::string::npos;
}

static bool ps5_module_param(std::string &data, size_t elf,
                             const Elf64_Ehdr &header, const uint32_t (&sdk)[2],
                             std::string &result) {
  std::vector<Elf64_Phdr> phdrs(header.e_phnum);

  if (header.e_phentsize < sizeof(Elf64_Phdr) ||
      elf + header.e_phoff + (size_t)header.e_phnum * header.e_phentsize >
          data.size()) {
    result = "the program headers are out of range";
    return false;
  }

  for (unsigned i = 0; i < header.e_phnum; i++)
    memcpy(&phdrs[i],
           data.data() + elf + header.e_phoff + (size_t)i * header.e_phentsize,
           sizeof(Elf64_Phdr));

  unsigned param = header.e_phnum;

  for (unsigned i = 0; i < header.e_phnum; i++)
    if (phdrs[i].p_type == pt_sce_moduleparam)
      param = i;

  if (param == header.e_phnum) {
    result = "there is no module param";
    return false;
  }

  const size_t old = image_offset(data, elf, phdrs, phdrs[param].p_offset, 0x10);
  uint32_t fields[4] = {};

  if (old == std::string::npos) {
    result = "the module param is not readable";
    return false;
  }

  memcpy(fields, data.data() + old, sizeof(fields));

  if (fields[2] != moduleparam_magic) {
    result = "the module param has no magic";
    return false;
  }

  if (fields[3] >= 3 && phdrs[param].p_filesz >= moduleparam_size) {
    result = "the module param is already in the PS5 layout";
    return true;
  }

  for (unsigned i = 0; i < header.e_phnum; i++) {
    const Elf64_Phdr &home = phdrs[i];

    if ((home.p_type != PT_LOAD && home.p_type != pt_sce_relro) ||
        (home.p_flags & (PF_X | PF_W)) || home.p_filesz > home.p_memsz ||
        home.p_filesz < moduleparam_padding)
      continue;

    const uint64_t end = home.p_offset + home.p_filesz;
    const uint64_t place = (end - moduleparam_size) & ~7ULL;
    const size_t tail = image_offset(data, elf, phdrs, end - moduleparam_padding,
                                     moduleparam_padding);

    if (tail == std::string::npos ||
        std::any_of(data.begin() + tail,
                    data.begin() + tail + moduleparam_padding,
                    [](char c) { return c != 0; }))
      continue;

    bool shared = false;

    for (unsigned j = 0; j < header.e_phnum; j++) {
      const Elf64_Phdr &other = phdrs[j];

      if (j == i || j == param || other.p_type == PT_LOAD ||
          other.p_type == pt_sce_relro || other.p_type == PT_GNU_RELRO)
        continue;

      if (other.p_filesz && other.p_offset < place + moduleparam_size &&
          other.p_offset + other.p_filesz > place)
        shared = true;
    }

    if (shared)
      continue;

    const size_t at = tail + moduleparam_padding - (end - place);
    const uint32_t layout[8] = {(uint32_t)moduleparam_size,
                                0,
                                moduleparam_magic,
                                3,
                                sdk[0],
                                sdk[1],
                                1,
                                0};

    memcpy(&data[at], layout, sizeof(layout));

    Elf64_Phdr moved = phdrs[param];

    moved.p_offset = place;
    moved.p_vaddr = home.p_vaddr + (place - home.p_offset);
    moved.p_paddr = moved.p_vaddr;
    moved.p_filesz = moduleparam_size;
    moved.p_memsz = moduleparam_size;
    memcpy(&data[elf + header.e_phoff + (size_t)param * header.e_phentsize],
           &moved, sizeof(moved));

    char text[160];

    snprintf(text, sizeof(text),
             "wrote a PS5 module param (SDK %08x, PS5 SDK %08x) at 0x%lx in "
             "the padding of segment %u",
             sdk[0], sdk[1], (unsigned long)moved.p_vaddr, i);
    result = text;

    return true;
  }

  result = "no read-only segment has room for a PS5 module param";
  return false;
}

#endif

std::string abi_spoof::path_for(const std::string &path,
                                const std::string &tid, pid_t pid) {
  static const uint8_t magic[] = {0x7f, 'E', 'L', 'F'};
  std::string data;
  size_t elf = 0;
  uint8_t abi = 0;
  int target = -1;

  {
    MappedFile image(path, 0);

    if (!image.data)
      return path;

    const uint8_t *end = image.data + std::min<size_t>(image.size, 0x1000);
    const uint8_t *found = std::search((const uint8_t *)image.data, end, magic,
                                       magic + sizeof(magic));

    if (end - found < (ptrdiff_t)sizeof(Elf64_Ehdr))
      return path;

    elf = found - image.data;
    abi = image.data[elf + EI_ABIVERSION];
    target = spoofed_abi(tid, abi);

    if (target < 0)
      return path;

    data.assign((const char *)image.data, image.size);
  }

  Elf64_Ehdr header{};

  memcpy(&header, data.data() + elf, sizeof(header));
  data[elf + EI_ABIVERSION] = (char)target;

  if (abi < 2 && header.e_phentsize >= sizeof(Elf64_Phdr)) {
    for (unsigned i = 0; i < header.e_phnum; i++) {
      const size_t at = elf + header.e_phoff + (size_t)i * header.e_phentsize;
      Elf64_Phdr segment{};

      if (at + sizeof(segment) > data.size())
        break;

      memcpy(&segment, data.data() + at, sizeof(segment));

      if (segment.p_type != PT_LOAD || !(segment.p_flags & PF_X) ||
          !(segment.p_flags & PF_R))
        continue;

      segment.p_flags &= ~PF_R;
      memcpy(&data[at], &segment, sizeof(segment));
    }
  }

#ifdef __PROSPERO__
  if (abi < 2) {
    uint32_t sdk[2] = {};
    std::string result;

    if (!game_sdk_versions(pid, tid, sdk))
      hen_log(WARN,
              "[Plugins] Could not read the SDK versions of %s (PID %d); %s "
              "keeps its PS4 module param",
              tid.c_str(), (int)pid, path.c_str());
    else if (ps5_module_param(data, elf, header, sdk, result))
      hen_log(INFO, "[Plugins] %s for %s: %s", path.c_str(), tid.c_str(),
              result.c_str());
    else
      hen_log(WARN, "[Plugins] %s keeps its PS4 module param: %s",
              path.c_str(), result.c_str());
  }
#endif

  const std::string copy = spoof_path(path);
  FILE *file = fopen(copy.c_str(), "wb");
  bool written =
      file && fwrite(data.data(), 1, data.size(), file) == data.size();

  if (file) {
    written = fflush(file) == 0 && fsync(fileno(file)) == 0 && written;
    written = fclose(file) == 0 && written;
  }

  if (!written || chmod(copy.c_str(), 0777)) {
    hen_log(WARN, "[Plugins] Could not write %s: %s; loading %s as it is",
            copy.c_str(), sce_error(errno).c_str(), path.c_str());
    remove(copy.c_str());
    return path;
  }

  made.push_back(copy);
  hen_log(INFO, "[Plugins] %s has ABI %u; loading %s as ABI %d for %s",
          path.c_str(), (unsigned)abi, copy.c_str(), target, tid.c_str());

  return copy;
}

abi_spoof::~abi_spoof() {
  for (const std::string &copy : made)
    remove(copy.c_str());
}

static std::string plugin_header_text(const std::string &path) {
  MappedFile image(path, 0);

  if (!image.data)
    return "unreadable";

  char text[320];
  int length = snprintf(text, sizeof(text), "%zu bytes, sha256 %s, begins",
                        image.size, sha256_hex(image.data, image.size).c_str());

  for (size_t i = 0; i < 16 && i < image.size; i++)
    length +=
        snprintf(text + length, sizeof(text) - length, " %02x", image.data[i]);

  static const uint8_t magic[] = {0x7f, 'E', 'L', 'F'};
  const uint8_t *begin = image.data;
  const uint8_t *end = begin + std::min<size_t>(image.size, 0x1000);
  const uint8_t *elf = std::search(begin, end, magic, magic + sizeof(magic));

  if (end - elf >= 18)
    snprintf(text + length, sizeof(text) - length,
             ", ELF header at +0x%zx, type 0x%04x", (size_t)(elf - begin),
             elf[16] | (elf[17] << 8));
  else
    snprintf(text + length, sizeof(text) - length,
             ", no ELF header in the first 4 KiB");

  return text;
}

static bool plain_elf_file(const std::string &path) {
  static const uint8_t magic[] = {0x7f, 'E', 'L', 'F'};

  MappedFile image(path, 0);

  return image.data && image.size >= sizeof(magic) &&
         !memcmp(image.data, magic, sizeof(magic));
}

static std::mutex switching;

static bool switch_game_plugin(const process_info &process,
                               const std::string &path, bool elf, bool enabled,
                               std::string &message) {
  std::lock_guard<std::mutex> lock(switching);

  if (elf) {
    if (!enabled) {
      message = "ELF plugins stay loaded until the game closes";
      return false;
    }

    bool loaded = game_plugin_loaded(process, path, elf) ||
                  inject_game_elf(process, path);

    message = loaded ? "1" : elf_failure;

    return loaded;
  }

  if (enabled) {
    if (game_plugin_loaded(process, path, elf)) {
      message = "1";
      return true;
    }

    make_plugin_executable(path);

    const bool system = process.tid.starts_with("NPXS");

    if (!system)
      plugin_visible(process, path);

    abi_spoof spoof;
    const std::string spoofed =
        spoof.path_for(path, process.tid, process.process_id);
    const std::string inside =
        system ? system_view(spoofed) : sandbox_view(spoofed);
    const PluginCall call =
        load_plugin(process.process_id, inside.c_str(), plugin_load_timeout_ms);

    log_plugin_call("load", inside, process.process_id, call);
    message = call.done ? "1" : plugin_error(call.failure, true);

    if (!call.done) {
      if (call.failure == PluginFailure::Rejected) {
        hen_log(ERROR, "[Plugins] %s rejected with %s: %s", inside.c_str(),
                sce_error(call.result).c_str(),
                plugin_header_text(path).c_str());

        if (call.result == (int)0x80020008 && plain_elf_file(path))
          message = "The file is a plain ELF, not a signed SELF; use the "
                    "original plugin file";
      }

      if (!settle_game(process))
        message = "The game closed while the plugin was loading";
    }

    return call.done;
  }

  const std::string loaded =
      plugin_loaded(process.process_id, path.c_str()) ? path : spoof_path(path);
  const PluginCall call = unload_plugin(process.process_id, loaded.c_str());

  log_plugin_call("unload", path, process.process_id, call);
  message = call.done ? "0" : plugin_error(call.failure, false);

  if (!settle_game(process))
    message = "The game closed while the plugin was unloading";

  return call.done;
}

struct installed_title {
  std::string id;
  std::string name;
};

static std::string json_text(const std::string &json, const char *key) {
  const std::string quoted = std::string("\"") + key + "\"";
  size_t at = json.find(quoted);
  size_t colon = at == std::string::npos ? at : json.find(':', at);
  size_t open = colon == std::string::npos ? colon : json.find('"', colon);
  size_t close = open == std::string::npos ? open : json.find('"', open + 1);

  return close == std::string::npos ? ""
                                    : json.substr(open + 1, close - open - 1);
}

static std::string json_title(const std::string &json) {
  const std::string language = json_text(json, "defaultLanguage");
  const std::string key = "\"" + language + "\"";

  for (size_t at = language.empty() ? std::string::npos : json.find(key);
       at != std::string::npos; at = json.find(key, at + key.size())) {
    size_t next = json.find_first_not_of(" \t\r\n", at + key.size());

    if (next == std::string::npos || json[next] != ':')
      continue;

    next = json.find_first_not_of(" \t\r\n", next + 1);

    if (next == std::string::npos || json[next] != '{')
      continue;

    const size_t end = json.find('}', next);
    const std::string name =
        json_text(json.substr(next, end == std::string::npos ? std::string::npos
                                                             : end - next + 1),
                  "titleName");

    if (!name.empty())
      return name;
  }

  return json_text(json, "titleName");
}

static const std::vector<installed_title> &installed_titles() {
  static constexpr const char *root = "/system_data/priv/appmeta/";
  static constexpr size_t title_limit = 300;
  static std::vector<installed_title> cache;
  static time_t stamps[2] = {-1, -1};
  static constexpr const char *folders[2] = {"", "external/"};

  struct stat st {};

  if (stat(root, &st)) {
    cache.clear();
    return cache;
  }

  bool changed = false;

  for (size_t i = 0; i < 2; ++i) {
    struct stat folder {};
    const time_t mtime = stat((std::string(root) + folders[i]).c_str(), &folder)
                             ? 0
                             : folder.st_mtime;

    changed |= mtime != stamps[i];
    stamps[i] = mtime;
  }

  if (!changed)
    return cache;

  cache.clear();

  for (const char *folder : folders) {
    std::vector<std::string> ids;

    list_dir(std::string(root) + folder, ids);

    for (const std::string &id : ids) {
      if (!valid_title_id(id) || id.starts_with("NPXS") ||
          !id.starts_with(game_prefix) ||
          std::any_of(cache.begin(), cache.end(),
                      [&](const installed_title &t) { return t.id == id; }))
        continue;

      const std::string meta = std::string(root) + folder + id + "/";
      std::string name = sfo_text(read_text_file(meta + "param.sfo"), "TITLE");

      if (name.empty())
        name = json_title(read_text_file(meta + "param.json"));

      for (char &c : name)
        if ((unsigned char)c < 32)
          c = ' ';

      name = clean_utf8(name, 80);

      cache.push_back({id, name});
    }
  }

  std::sort(cache.begin(), cache.end(),
            [](const installed_title &a, const installed_title &b) {
              return a.id < b.id;
            });

  if (cache.size() > title_limit)
    cache.resize(title_limit);

  return cache;
}

std::string list_plugins() {
  mkdir(PLUGIN_DIR, 0777);

  tinyxml2::XMLDocument doc;
  auto *root = doc.NewElement("plugins");

  doc.InsertEndChild(root);

  pid_t pid = -1;
  process_info game;
  bool open = find_game(pid, game);

  root->SetAttribute("pid", open ? pid : -1);
  root->SetAttribute("title_id", open ? game.tid.c_str() : "");

  const std::vector<plugin_binding> bindings = plugin_bindings();

  for (const auto &[name, found] : plugin_catalogue()) {
    const std::string &path = found;
    const bool elf = elf_plugin(path);
    bool loaded = open && game_plugin_loaded(game, load_path(path, elf), elf);
    bool every = false;
    std::string titles;

    for (const std::string &title :
         plugin_auto_titles(plugin_for(bindings, name))) {
      if (title == kPluginEveryTitle)
        every = true;
      else
        titles += (titles.empty() ? "" : ",") + title;
    }

    auto *item = doc.NewElement("plugin");

    item->SetAttribute("name", name.c_str());
    item->SetAttribute("path", found.c_str());
    item->SetAttribute("loaded", loaded);
    item->SetAttribute("elf", elf);
    item->SetAttribute("auto_all", every);
    item->SetAttribute("auto_titles", titles.c_str());
    root->InsertEndChild(item);
  }

  for (const installed_title &title : installed_titles()) {
    auto *item = doc.NewElement("title");

    item->SetAttribute("id", title.id.c_str());
    item->SetAttribute("name", title.name.c_str());
    root->InsertEndChild(item);
  }

  tinyxml2::XMLPrinter printer;

  doc.Print(&printer);

  return printer.CStr();
}

static std::vector<int32_t> kernel_thread_ids(pid_t pid) {
  std::vector<int32_t> tids;
  uint64_t proc = pid > 0 ? kernel_get_proc(pid) : 0;
  uint64_t thread = 0;

  if (!proc || kernel_copyout(proc + 0x10, &thread, sizeof(thread)))
    return tids;

  while (thread && tids.size() < 4096) {
    int32_t tid = 0;

    if (kernel_copyout(thread + KERNEL_OFFSET_THREAD_TD_TID, &tid,
                       sizeof(tid)) ||
        tid <= 0 || std::find(tids.begin(), tids.end(), tid) != tids.end() ||
        kernel_copyout(thread + 0x10, &thread, sizeof(thread)))
      break;

    tids.push_back(tid);
  }

  return tids;
}

static std::string full_process_name(const process_info &process) {
  struct cached {
    pid_t pid;
    int64_t seconds;
    int64_t microseconds;
    std::string name;
  };

  static std::mutex lock;
  static std::vector<cached> cache;

  if (process.name.size() < 19 || process.process_id <= 0)
    return process.name;

  {
    std::lock_guard<std::mutex> guard(lock);

    for (const cached &known : cache)
      if (known.pid == process.process_id &&
          known.seconds == process.start_seconds &&
          known.microseconds == process.start_microseconds)
        return known.name;
  }

  std::string full = process.name;
  const std::vector<int32_t> tids = sceKernelGetThreadName
                                        ? kernel_thread_ids(process.process_id)
                                        : std::vector<int32_t>();

  for (size_t n = 0; n < tids.size() && n < 6; n++) {
    const size_t i = n % 2 ? tids.size() - 1 - n / 2 : n / 2;
    char buffer[64]{};

    if (sceKernelGetThreadName((uint32_t)tids[i], buffer))
      continue;

    std::string thread(buffer, strnlen(buffer, sizeof(buffer)));

    if (thread.ends_with("Main") && thread.size() > 4)
      thread.resize(thread.size() - 4);
    else if (!thread.ends_with(".self") && !thread.ends_with(".elf") &&
             !thread.ends_with(".sprx") && !thread.ends_with(".bin"))
      continue;

    if (thread.size() > process.name.size() &&
        thread.starts_with(process.name)) {
      full = std::move(thread);
      break;
    }
  }

  std::lock_guard<std::mutex> guard(lock);

  if (cache.size() >= 256)
    cache.clear();

  cache.push_back({process.process_id, process.start_seconds,
                   process.start_microseconds, full});

  return full;
}

std::string list_processes() {
  struct candidate {
    std::string name;
    std::string path;
    bool elf;
  };

  std::vector<candidate> plugins;

  for (const auto &[name, found] : plugin_catalogue()) {
    const bool elf = elf_plugin(found);

    plugins.push_back({name, load_path(found, elf), elf});
  }

  std::vector<process_info> processes = proc_list();

  std::erase_if(processes, [](const process_info &process) {
    return process.process_id <= 0 || !valid_title_id(process.tid);
  });

  for (process_info &process : processes)
    process.name = full_process_name(process);
  std::sort(processes.begin(), processes.end(),
            [](const process_info &a, const process_info &b) {
              const bool shell_a = a.name == "SceShellUI";
              const bool shell_b = b.name == "SceShellUI";

              return shell_a != shell_b ? shell_a : a.name < b.name;
            });

  tinyxml2::XMLDocument doc;
  auto *root = doc.NewElement("processes");

  doc.InsertEndChild(root);

  for (const process_info &process : processes) {
    auto *item = doc.NewElement("process");

    item->SetAttribute("pid", (int)process.process_id);
    item->SetAttribute("name", process.name.c_str());
    item->SetAttribute("title_id", process.tid.c_str());

    for (const candidate &plugin : plugins) {
      if (!game_plugin_loaded(process, plugin.path, plugin.elf))
        continue;

      auto *loaded = doc.NewElement("plugin");

      loaded->SetAttribute("name", plugin.name.c_str());
      item->InsertEndChild(loaded);
    }

    root->InsertEndChild(item);
  }

  tinyxml2::XMLPrinter printer;

  doc.Print(&printer);

  return printer.CStr();
}

static bool process_settled(const process_info &process) {
  return process.process_id > 0 &&
         !(process.flags & (P_TRACED | P_STOPPED | P_WEXIT | P_INEXEC)) &&
         (process.state == SRUN || process.state == SSLEEP) &&
         time(nullptr) - process.start_seconds >= process_settle_seconds;
}

void *process_autoload_thread(void *) {
  struct autoloaded {
    process_info process;
    std::string plugin;
  };

  std::vector<autoloaded> handled;

  sleep(process_settle_seconds);

  while (true) {
    sleep(3);

    if (rest_pending() || rest_active())
      continue;

    std::vector<std::pair<std::string, std::string>> wanted;

    for (const plugin_binding &binding : plugin_bindings())
      for (const plugin_rule &rule : binding.rules)
        if (rule.autoload && process_scope(rule.title))
          wanted.push_back({rule.title, base_name(binding.path)});

    if (wanted.empty()) {
      handled.clear();
      continue;
    }

    const std::vector<process_info> processes = proc_list_light();

    std::erase_if(handled, [&](const autoloaded &mark) {
      return std::none_of(processes.begin(), processes.end(),
                          [&](const process_info &process) {
                            return same_instance(process, mark.process);
                          });
    });

    for (const process_info &process : processes) {
      const std::string scope = upper_text(full_process_name(process));

      for (const auto &[title, plugin] : wanted) {
        if (title != scope || !process_settled(process) ||
            std::any_of(handled.begin(), handled.end(),
                        [&](const autoloaded &mark) {
                          return mark.plugin == plugin &&
                                 same_instance(mark.process, process);
                        }))
          continue;

        handled.push_back({process, plugin});

        std::string message;
        const bool loaded =
            set_plugin(process.process_id, plugin, true, message);

        hen_log(loaded ? PASS : WARN,
                "[Plugins] Autoload %s into %s (PID %d): %s", plugin.c_str(),
                process.name.c_str(), (int)process.process_id,
                loaded ? "loaded" : message.c_str());
      }
    }
  }

  return nullptr;
}

bool set_plugin(pid_t pid, const std::string &input, bool enabled,
                std::string &message) {
  process_info game;
  const bool open = find_game(pid, game);

  if (!open && (pid <= 0 || game.process_id <= 0)) {
    message = pid > 0 ? "That process is no longer running"
                      : "Open a game before loading plugins";
    return false;
  }

  std::string path;
  bool elf;

  if (!plugin_path(input, path, elf)) {
    message = "Plugin not found";
    return false;
  }

  const std::string target = load_path(path, elf);

  if (enabled && !stage_plugin(path, target)) {
    message = "Cannot copy the plugin to where the game can load it";
    return false;
  }

  return switch_game_plugin(game, target, elf, enabled, message);
}

static void load_into_open_game(const std::string &name,
                                const std::string &scope) {
  pid_t pid = -1;
  process_info game;

  if (!find_game(pid, game) ||
      (scope != kPluginEveryTitle && scope != game.tid))
    return;

  if (time(nullptr) - game.start_seconds < game_settle_seconds) {
    hen_log(DEBUG,
            "[Plugins] %s started under %ld seconds ago; %s loads next time",
            game.tid.c_str(), game_settle_seconds, name.c_str());
    return;
  }

  if (!game_ready(game)) {
    hen_log(WARN, "[Plugins] %s is not ready for %s; it loads next time",
            game.tid.c_str(), name.c_str());
    return;
  }

  std::string message;

  if (!set_plugin(pid, name, true, message))
    hen_log(WARN,
            "[Plugins] Autoload switched on for %s but it did not load (%s)",
            name.c_str(), message.c_str());
}

bool set_plugin_rule(const std::string &name, const std::string &title,
                     bool enabled, std::string &message) {
  std::string scope = title;

  if (scope.empty()) {
    pid_t pid = -1;
    process_info game;

    if (!find_game(pid, game)) {
      message = "Open a game, or name a title ID or DEFAULT";
      return false;
    }

    scope = game.tid;
  }

  std::string path;
  bool elf;

  if (name.find('/') != std::string::npos ||
      (enabled && !plugin_path(name, path, elf))) {
    message = "Plugin not found";
    return false;
  }

  std::string target;

  if (enabled) {
    target = load_path(path, elf);

    if (!stage_plugin(path, target)) {
      message = "Cannot copy the plugin to where the game can load it";
      return false;
    }

#ifdef __PROSPERO__
    target = sandbox_view(target);
#endif
  }

  if (!set_plugin_auto(name, scope, enabled, target)) {
    message = "Expected DEFAULT, a title ID or a process name, and a writable "
              "plugins.ini";
    return false;
  }

  message = enabled ? "1" : "0";

  if (enabled)
    load_into_open_game(name, scope);

  return true;
}

#ifdef __ORBIS__

static PluginCall load_system_module(pid_t pid, const char *path) {
  static constexpr int access_denied = (int)0x8002000D;

  PluginCall call = load_module(pid, path, plugin_load_timeout_ms);

  if (call.failure != PluginFailure::Rejected || call.result != access_denied ||
      app_is_unjailed(pid))
    return call;

  proc_creds *creds = elevate_process(pid);

  if (!creds) {
    hen_log(ERROR, "[Plugins] Could not raise the credentials of PID %d",
            (int)pid);
    return call;
  }

  hen_log(INFO, "[Plugins] %s was denied; retrying with raised credentials",
          path);
  call = load_module(pid, path, plugin_load_timeout_ms);

  if (!jail_process(pid, creds))
    hen_log(ERROR, "[Plugins] Could not restore the credentials of PID %d",
            (int)pid);

  release_creds(creds);

  return call;
}

#endif

long module_call(bool load, pid_t pid, const char *path, uint32_t handle,
                 const char *source) {
  PluginCall call{};

#ifdef __ORBIS__
  std::string inside;
  bool system = false;

  if (load) {
    const process_info process = get_process(pid);

    system = process.tid.starts_with("NPXS") || process.name == "SceShellUI";
    make_plugin_executable(path);

    if (system) {
      inside = system_view(path);
      path = inside.c_str();
    }
  }
#endif

  {
    std::lock_guard<std::mutex> lock(switching);

#ifdef __ORBIS__
    if (load && system)
      call = load_system_module(pid, path);
    else
#endif
      call = load ? load_module(pid, path, plugin_load_timeout_ms)
                  : unload_module(pid, handle);
  }

  if (load)
    hen_log(call.done ? PASS : FAIL,
            "[Plugins] %s load %s in PID %d: %s (%s)%s%s", source, path, pid,
            call.done ? "done" : "failed",
            (call.done ? std::to_string(call.result) : sce_error(call.result))
                .c_str(),
            call.failure == PluginFailure::None ? "" : ", ",
            plugin_error(call.failure, true));
  else
    hen_log(call.done ? PASS : FAIL,
            "[Plugins] %s unload handle 0x%x in PID %d: %s (%s)%s%s", source,
            (unsigned)handle, pid, call.done ? "done" : "failed",
            sce_error(call.result).c_str(),
            call.failure == PluginFailure::None ? "" : ", ",
            plugin_error(call.failure, false));

  return call.done || call.failure == PluginFailure::Rejected ? call.result
                                                              : -1;
}

#ifdef __ORBIS__

void autoload_plugins() {
  static process_info watched;
  static bool handled = false;

  pid_t pid = -1;
  process_info game;

  if (!find_game(pid, game)) {
    watched = {};
    handled = false;
    return;
  }

  if (!same_instance(watched, game)) {
    watched = game;
    handled = false;
    hen_log(INFO, "[Plugins] Watching %s (PID %d) for plugin autoload",
            game.tid.c_str(), (int)game.process_id);
  }

  if (handled || time(nullptr) - game.start_seconds < game_settle_seconds ||
      !game_ready(game))
    return;

  if (config_enabled("mounts.external") && !drives_settled()) {
    if (time(nullptr) - game.start_seconds < drive_wait_seconds)
      return;

    hen_log(WARN,
            "[Plugins] Drive mounts did not finish for %s; loading the "
            "plugins anyway",
            game.tid.c_str());
  }

  handled = true;

  int flagged = 0;
  int loaded = 0;

  for (const plugin_binding &binding : plugin_bindings()) {
    if (!plugin_auto(&binding, game.tid))
      continue;

    if (!game_ready(refreshed(game))) {
      hen_log(ERROR,
              "[Plugins] %s is no longer ready, leaving the remaining "
              "plugin(s) unloaded",
              game.tid.c_str());
      break;
    }

    flagged++;

    std::string message;
    bool ok = set_plugin(pid, binding.path, true, message);

    if (!ok)
      hen_log(WARN, "[Plugins] Autoload %s into %s failed: %s",
              binding.path.c_str(), game.tid.c_str(), message.c_str());

    if (ok)
      loaded++;
  }

  if (flagged)
    hen_log(INFO, "[Plugins] %d of %d flagged plugin(s) loaded into %s", loaded,
            flagged, game.tid.c_str());
}

static constexpr long module_probe = 0x6e780000;
static constexpr long module_wait = 0x6e780001;
static constexpr long module_reply = 0x6e780002;
static constexpr int module_magic = 0x6e784e58;

struct module_request {
  uint32_t kind;
  int32_t pid;
  uint64_t handle;
  char path[104];
};

static bool module_service_ready() {
  struct sigaction ignore {};
  struct sigaction saved {};

  ignore.sa_handler = SIG_IGN;
  sigaction(SIGSYS, &ignore, &saved);

  const int answer = syscall(500, module_probe, 0L);

  sigaction(SIGSYS, &saved, nullptr);

  return answer == module_magic;
}

static void *module_service(void *) {
  if (goldhen_loaded()) {
    hen_log(INFO, "[Plugins] GoldHEN is loaded and serves syscall 500 itself");
    return nullptr;
  }

  if (!module_service_ready()) {
    hen_log(WARN, "[Plugins] Syscall 500 module load and unload are "
                  "unavailable; kstuff did not install them");
    return nullptr;
  }

  hen_log(INFO, "[Plugins] Serving syscall 500 module load and unload");

  while (!daemon_should_stop()) {
    module_request request{};

    if (syscall(500, module_wait, &request) != 1)
      continue;

    request.path[sizeof(request.path) - 1] = 0;

    const long result =
        module_call(request.kind == 6, request.pid, request.path,
                    static_cast<uint32_t>(request.handle), "Syscall 500");

    syscall(500, module_reply, result);
  }

  return nullptr;
}

void start_module_service() { spawn_thread(module_service); }

#endif
