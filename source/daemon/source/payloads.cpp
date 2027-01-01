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
#include "payload.h"
#include "process.h"
#include "system.h"
#include "system_includes.h"

#include "xml.h"

static pid_t payload_pid(const std::string &name,
                         const std::vector<process_info> &processes);

static constexpr size_t payload_limit = 64;

static const std::vector<std::string> &payload_directories() {
  static const std::vector<std::string> directories = [] {
    std::vector<std::string> list = storage_folders("payloads");

    for (std::string &folder : list)
      folder += '/';

    return list;
  }();

  return directories;
}

static std::mutex payload_list_mutex;
static std::mutex payload_process_mutex;

static bool valid_payload_name(const std::string &name) {
  if (name.empty() || name.size() > 255 ||
      name.find('/') != std::string::npos ||
      name.find('?') != std::string::npos ||
      name.find('\0') != std::string::npos)
    return false;

  return payload_extension(file_extension(name));
}

static bool hen_boot_payload(const std::string &path) {
  if (strcasecmp(base_name(path).c_str(), "payload.bin"))
    return false;

  MappedFile image(path, 0);

  return image_release(image.data, image.size).build >= 0;
}

static bool usable_payload(const std::string &path) {
  struct stat st {};

  return !lstat(path.c_str(), &st) && S_ISREG(st.st_mode) && st.st_size > 0 &&
         !hen_boot_payload(path);
}

static std::string payload_path(const std::string &name) {
  for (const std::string &directory : payload_directories())
    if (usable_payload(directory + name))
      return directory + name;

  for (const std::string &path : found_payloads())
    if (base_name(path) == name && usable_payload(path))
      return path;

  return {};
}

static std::map<std::string, std::string> payload_catalogue() {
  std::map<std::string, std::string> catalogue;

  mkdir(PAYLOAD_DIR, 0777);

  for (const std::string &path : payload_directories()) {
    std::vector<std::string> names;

    list_dir(path, names);

    for (const std::string &name : names)
      if (valid_payload_name(name) && !catalogue.count(name) &&
          usable_payload(path + name))
        catalogue[name] = path + name;
  }

  for (const std::string &path : found_payloads()) {
    const std::string name = base_name(path);

    if (valid_payload_name(name) && !catalogue.count(name) &&
        usable_payload(path))
      catalogue[name] = path;
  }

  while (catalogue.size() > payload_limit)
    catalogue.erase(std::prev(catalogue.end()));

  return catalogue;
}

static std::vector<std::string> payload_files() {
  std::vector<std::string> files;

  for (const auto &entry : payload_catalogue())
    files.push_back(entry.first);

  return files;
}

std::string list_payloads() {
  std::lock_guard<std::mutex> lock(payload_list_mutex);

  tinyxml2::XMLDocument doc;
  auto *root = doc.NewElement("payloads");

  doc.InsertEndChild(root);

  const auto processes = proc_list();

  init_payload_ini();

  const std::vector<payload_entry> entries = payload_entries();
  const std::map<std::string, std::string> catalogue = payload_catalogue();
  std::vector<std::string> names;

  for (const auto &entry : catalogue)
    names.push_back(entry.first);

  for (const auto &name : sort_payloads(names)) {
    const auto known = catalogue.find(name);

    if (known == catalogue.end())
      continue;

    auto *item = doc.NewElement("payload");

    item->SetAttribute("name", name.c_str());
    item->SetAttribute("path", known->second.c_str());
    item->SetAttribute("autoload", entry_auto(entries, name));

    pid_t pid = payload_pid(name, processes);

    item->SetAttribute("running", pid > 0);

    if (pid > 0)
      item->SetAttribute("pid", pid);

    root->InsertEndChild(item);
  }

  tinyxml2::XMLPrinter printer;

  doc.Print(&printer);

  return printer.CStr();
}

bool set_payload_autoload(const std::string &name, bool enabled) {
  if (!valid_payload_name(name) || payload_path(name).empty())
    return false;

  {
    std::lock_guard<std::mutex> lock(payload_list_mutex);

    if (!set_payload_auto(name, enabled))
      return false;
  }

  if (!enabled)
    return true;

  if (payload_pid(name, proc_list()) <= 0) {
    std::string message;

    if (!set_payload_running(name, 1, message))
      hen_log(WARN,
              "[Payload] Autoload switched on for %s but it did not start (%s)",
              name.c_str(), message.c_str());
  }

  return true;
}

bool set_payload_order(const std::string &names) {
  std::lock_guard<std::mutex> lock(payload_list_mutex);

  std::vector<std::string> order;
  size_t start = 0;

  while (start <= names.size()) {
    size_t end = names.find('\n', start);

    if (end == std::string::npos)
      end = names.size();

    std::string name = names.substr(start, end - start);

    start = end + 1;

    if (!name.empty() && name.back() == '\r')
      name.pop_back();

    if (name.empty())
      continue;

    if (!valid_payload_name(name) ||
        std::find(order.begin(), order.end(), name) != order.end())
      return false;

    order.push_back(name);
  }

  if (order.empty() || order.size() > payload_limit || !save_order(order))
    return false;

  return true;
}

MappedFile::MappedFile(const std::string &path, int flags) {
  int fd = open(path.c_str(), O_RDONLY | flags);

  if (fd < 0) {
    hen_log(ERROR, "[File] Unable to open %s: %s", path.c_str(),
            sce_error(errno).c_str());

    return;
  }

  struct stat st {};

  if (!fstat(fd, &st) && S_ISREG(st.st_mode) && st.st_size > 0) {
    void *image =
        mmap(nullptr, st.st_size, PROT_READ | PROT_WRITE, MAP_PRIVATE, fd, 0);

    if (image != MAP_FAILED) {
      data = static_cast<uint8_t *>(image);
      size = st.st_size;
    } else {
      hen_log(ERROR, "[File] Unable to map %s: %s", path.c_str(),
              sce_error(errno).c_str());
    }
  } else {
    hen_log(WARN, "[File] %s is not a readable regular file of a usable size",
            path.c_str());
  }

  close(fd);
}

MappedFile::~MappedFile() {
  if (data)
    munmap(data, size);
}

struct tracked_payload {
  process_info process;
  std::vector<std::string> names;
};

static constexpr size_t payload_name_limit = 8;
static constexpr useconds_t payload_watch_us = 1000000;

static std::mutex tracked_mutex;

static std::map<std::string, tracked_payload> &tracked_payloads() {
  static std::map<std::string, tracked_payload> tracked;

  return tracked;
}

static std::string pid_path(const std::string &name) {
  return PAYLOAD_TMP + name + ".pid";
}

static std::string names_path(const std::string &name) {
  return PAYLOAD_TMP + name + ".names";
}

static bool save_text(const std::string &path, const std::string &text) {
  hen_tmp_prepare();

  return write_asset(path.c_str(),
                     reinterpret_cast<const uint8_t *>(text.data()),
                     text.size(), false);
}

static bool save_process(const std::string &name, const process_info &process) {
  return save_text(pid_path(name),
                   std::to_string(process.process_id) + " " +
                       std::to_string(process.born_microseconds) + "\n");
}

static tracked_payload &tracked_entry(const std::string &name) {
  auto &tracked = tracked_payloads();
  const auto known = tracked.find(name);

  if (known != tracked.end())
    return known->second;

  tracked_payload &payload = tracked[name];
  int pid = -1;
  long long born = 0;

  if (sscanf(read_text_file(pid_path(name)).c_str(), "%d %lld", &pid, &born) >=
          1 &&
      pid > 1) {
    payload.process.process_id = pid;
    payload.process.born_microseconds = born;
  } else {
    remove(pid_path(name).c_str());
  }

  const std::string names = read_text_file(names_path(name));

  for (size_t start = 0; start < names.size();) {
    const size_t end = std::min(names.find('\n', start), names.size());

    if (end > start)
      payload.names.push_back(names.substr(start, end - start));

    start = end + 1;
  }

  return payload;
}

static bool shared_process_name(const std::string &name) {
  static constexpr const char *shared[] = {
      "payload",    "payload.elf", "payload.bin",
      "elfldr.elf", "binldr.elf",  "eboot.bin"};

  if (name.empty() || name.starts_with("Sce"))
    return true;

  for (const char *other : shared)
    if (!strcasecmp(name.c_str(), other))
      return true;

  return false;
}

static void note_process_name(const std::string &name, tracked_payload &payload,
                              const std::string &running_as) {
  if (running_as == name || shared_process_name(running_as) ||
      payload.names.size() >= payload_name_limit ||
      std::find(payload.names.begin(), payload.names.end(), running_as) !=
          payload.names.end())
    return;

  payload.names.push_back(running_as);

  std::string text;

  for (const std::string &known : payload.names)
    text += known + "\n";

  save_text(names_path(name), text);
  hen_log(INFO, "[Payload] %s (PID %d) runs under the name %s", name.c_str(),
          (int)payload.process.process_id, running_as.c_str());
}

static bool same_payload(const process_info &noted,
                         const process_info &process) {
  return noted.born_microseconds ? same_instance(noted, process)
                                 : noted.process_id == process.process_id;
}

static std::vector<process_info> &stuck_processes() {
  static std::vector<process_info> stuck;

  return stuck;
}

static bool can_be_payload(const process_info &process) {
  if (process.process_id == getpid() || process.state == SSTOP ||
      (process.flags & (P_STOPPED | P_WEXIT | P_WKILLED)))
    return false;

  for (const process_info &stuck : stuck_processes())
    if (same_instance(stuck, process))
      return false;

  return true;
}

static bool owned_by_another(const std::string &name,
                             const process_info &process) {
  for (const auto &[other, payload] : tracked_payloads())
    if (other != name && payload.process.process_id > 0 &&
        same_payload(payload.process, process))
      return true;

  return false;
}

static pid_t payload_pid(const std::string &name,
                         const std::vector<process_info> &processes) {
  std::lock_guard<std::mutex> lock(tracked_mutex);

  tracked_payload &payload = tracked_entry(name);
  const pid_t noted = payload.process.process_id;

  if (noted > 0) {
    process_info current;

    for (const process_info &process : processes)
      if (same_payload(payload.process, process))
        current = process;

    if (current.process_id <= 0) {
      const process_info fresh = get_process(noted);

      if (fresh.process_id > 0 && same_payload(payload.process, fresh))
        current = fresh;
    }

    if (current.process_id > 0) {
      payload.process = current;
      note_process_name(name, payload, current.name);

      return noted;
    }
  }

  const process_info *found = nullptr;

  for (const process_info &process : processes) {
    if (!can_be_payload(process) || process.process_id == noted ||
        shared_process_name(process.name) ||
        (process.name != name &&
         std::find(payload.names.begin(), payload.names.end(), process.name) ==
             payload.names.end()) ||
        owned_by_another(name, process))
      continue;

    if (!found || process.born_microseconds > found->born_microseconds)
      found = &process;
  }

  if (!found) {
    if (noted > 0) {
      payload.process = {};
      remove(pid_path(name).c_str());
    }

    return -1;
  }

  payload.process = *found;
  save_process(name, *found);

  if (noted > 0)
    hen_log(INFO, "[Payload] %s replaced itself: PID %d is now PID %d (%s)",
            name.c_str(), (int)noted, (int)found->process_id,
            found->name.c_str());
  else
    hen_log(INFO, "[Payload] %s is running as PID %d (%s)", name.c_str(),
            (int)found->process_id, found->name.c_str());

  return found->process_id;
}

static void forget_stuck_payload(const std::string &name) {
  std::lock_guard<std::mutex> lock(tracked_mutex);

  tracked_payload &payload = tracked_entry(name);
  const process_info &process = payload.process;

  hen_log(WARN,
          "[Payload] %s (PID %d) was killed but has not exited: state %d, "
          "flags %#llx, waiting on \"%s\" \"%s\"",
          name.c_str(), (int)process.process_id, process.state,
          (unsigned long long)process.flags, process.wmesg.c_str(),
          process.lockname.c_str());

  stuck_processes().push_back(process);
  payload.process = {};
  remove(pid_path(name).c_str());
}

static void record_payload(const std::string &name, pid_t pid) {
  std::lock_guard<std::mutex> lock(tracked_mutex);

  tracked_payload &payload = tracked_entry(name);

  payload.process = get_process(pid);
  payload.process.process_id = pid;

  if (!save_process(name, payload.process))
    hen_log(WARN,
            "[Payload] Could not save PID %d for %s; it keeps running, but the "
            "toolbox may show it as off",
            (int)pid, name.c_str());

  note_process_name(name, payload, payload.process.name);
}

static void resume_tracking() {
  std::vector<std::string> files;

  list_dir(PAYLOAD_TMP, files);

  std::lock_guard<std::mutex> lock(tracked_mutex);

  for (const std::string &file : files)
    for (const std::string ending : {".pid", ".names"})
      if (file.size() > ending.size() && file.ends_with(ending))
        tracked_entry(file.substr(0, file.size() - ending.size()));
}

void *payload_watch_thread(void *) {
  resume_tracking();

  for (;;) {
    std::vector<std::string> names;

    usleep(payload_watch_us);

    {
      std::lock_guard<std::mutex> lock(tracked_mutex);

      for (const auto &entry : tracked_payloads())
        names.push_back(entry.first);
    }

    if (names.empty())
      continue;

    const auto processes = proc_list_light();

    if (processes.empty())
      continue;

    for (const std::string &name : names)
      payload_pid(name, processes);
  }

  return nullptr;
}

template <typename Relay> static pid_t launch_through_loader(Relay relay) {
  pid_t loader = find_proc_by_name("elfldr.elf");

  if (loader <= 0) {
    hen_log(ERROR,
            "[Payload] elfldr.elf is not running; the payload was not sent");
    return -1;
  }

  if (!wait_for(10000, 250, [] { return port_open(ELFLDR_PORT); }))
    hen_log(WARN, "[Payload] elfldr.elf (PID %d) is not listening on %d yet",
            (int)loader, ELFLDR_PORT);

  const auto before = proc_list();

  if (!relay())
    return -1;

  for (unsigned i = 0; i < 20; ++i) {
    usleep(100000);

    for (const process_info &process : proc_list()) {
      if (process.process_id == getpid() ||
          (process.parent_id != loader && process.name != "Payload"))
        continue;

      bool known = false;

      for (const process_info &old : before)
        known |= same_instance(old, process);

      if (!known)
        return process.process_id;
    }
  }

  hen_log(ERROR,
          "[Payload] The loader (PID %d) took the payload but no new process "
          "appeared within 2 seconds",
          (int)loader);

  return -1;
}

#ifdef __ORBIS__

static pid_t launch_image(const uint8_t *data, size_t size,
                          std::string &message) {
  pid_t pid = -1;

  if (is_self_header(data, size) ||
      (is_elf_header(data, size) && !is_legacy_elf(data, size))) {
    pid = launch_through_loader([&] { return relay_elf(data, size); });
  } else {
    if (ensure_binldr())
      pid = launch_through_loader([&] { return relay_bin(data, size); });
  }

  if (pid <= 0)
    message = find_proc_by_name("elfldr.elf") > 0
                  ? "The loader did not start the payload"
                  : "Turn on ELF Loader in the toolbox to start payloads";

  return pid;
}

static pid_t launch(const std::string &, const MappedFile &image,
                    std::string &message) {
  return launch_image(image.data, image.size, message);
}

static bool forward_payload(const std::string &name, const uint8_t *data,
                            size_t size, std::string &message) {
  if (!data || !size || name.find('/') != std::string::npos) {
    message = "Invalid payload";
    return false;
  }

  if (launch_image(data, size, message) <= 0)
    return false;

  message = "1";

  return true;
}

#endif

#ifdef __PROSPERO__

static pid_t launch(const std::string &name, const MappedFile &image,
                    std::string &message) {
  const bool self = is_self_header(image.data, image.size);
  pid_t pid = self ? launch_through_loader(
                         [&] { return relay_elf(image.data, image.size); })
                   : spawn_payload(name.c_str(), image.data, image.size);

  if (pid <= 0)
    message = self && find_proc_by_name("elfldr.elf") <= 0
                  ? "Turn on ELF Loader in the toolbox to start SELF payloads"
                  : "The payload could not be started";

  return pid;
}

static bool forward_payload(const std::string &name, const uint8_t *data,
                            size_t size, std::string &message) {
  if (!data || !size || name.find('/') != std::string::npos) {
    message = "Invalid payload";
    return false;
  }

  std::vector<uint8_t> image(data, data + size);
  const bool self = is_self_header(data, size);

  if (!self && !elf_valid(image.data(), image.size())) {
    message = "Only ELF and SELF payloads can be started on PS5";
    return false;
  }

  pid_t pid = self ? launch_through_loader(
                         [&] { return relay_elf(image.data(), image.size()); })
                   : spawn_payload(name.c_str(), image.data(), image.size());

  if (pid <= 0) {
    message = "The payload could not be started";
    return false;
  }

  hen_log(PASS, "[Payload] Started %s as PID %d", name.c_str(), pid);
  message = "Started " + name + " as PID " + std::to_string(pid);

  return true;
}

#endif

static bool switch_payload(const std::string &name, int wanted,
                           std::string &message) {
  std::lock_guard<std::mutex> lock(payload_process_mutex);

  if (!valid_payload_name(name)) {
    message = "Invalid payload filename";
    return false;
  }

  pid_t pid = payload_pid(name, proc_list());
  bool start = wanted < 0 ? pid <= 0 : wanted != 0;

  if (!start) {
    for (unsigned i = 0; pid > 0 && i < 20; ++i) {
      if (kill(pid, SIGKILL) && errno != ESRCH) {
        hen_log(ERROR, "[Payload] Could not stop %s (PID %d): %s", name.c_str(),
                (int)pid, sce_error(errno).c_str());
        message = "Cannot stop payload";
        return false;
      }

      pid = payload_pid(name, proc_list());

      if (pid > 0)
        usleep(50000);
    }

    if (pid > 0) {
      forget_stuck_payload(name);
      notify("%s was stopped but is stuck closing. Restart the console to "
             "clear it.",
             name.c_str());
    }

    message = "0";

    return true;
  }

  if (pid > 0) {
    message = "1";
    return true;
  }

  MappedFile image(payload_path(name), O_NOFOLLOW);

  if (!image.data) {
    message = "Cannot open payload";
    return false;
  }

  pid = launch(name, image, message);

  if (pid <= 0)
    return false;

  record_payload(name, pid);
  hen_log(PASS, "[Payload] Started %s pid=%d", name.c_str(), pid);
  message = "1";

  return true;
}

bool set_payload_running(const std::string &name, int wanted,
                         std::string &message) {
  if (!switch_payload(name, wanted, message))
    return false;

  if (message != "1" || !wanted)
    return true;

  for (unsigned i = 0; i < 20; ++i) {
    if (payload_pid(name, proc_list()) > 0) {
      usleep(50000);
      continue;
    }

    hen_log(INFO, "[Payload] %s ran and exited", name.c_str());
    notify("%s ran and finished", name.c_str());
    message = "0";
    break;
  }

  return true;
}

bool launch_payload(const std::string &name, const std::string &requested,
                    std::string &message) {
  if (requested.empty() || requested.front() != '/') {
    message = "Invalid payload path";
    return false;
  }

  std::string path = requested;

#ifdef __PROSPERO__
  if (path.starts_with("/data/"))
    path = "/user" + path;
#endif

  if (path == payload_path(name))
    return set_payload_running(name, -1, message);

  MappedFile image(path, 0);

  if (!image.data) {
    message = "Cannot read payload path";
    return false;
  }

  return forward_payload(name, image.data, image.size, message);
}

static constexpr const char *autoloaded_path = PAYLOAD_TMP "autoloaded.txt";

static bool autoloaded_since_boot(const std::string &list,
                                  const std::string &name) {
  return ("\n" + list).find("\n" + name + "\n") != std::string::npos;
}

static void remember_autoload(std::string &list, const std::string &name) {
  list += name + "\n";
  hen_tmp_prepare();
  write_asset(autoloaded_path, reinterpret_cast<const uint8_t *>(list.data()),
              list.size(), false);
}

static void autoload() {
  init_payload_ini();
  await_storage_scan();

  const std::vector<payload_entry> entries = payload_entries();
  std::string autoloaded = read_text_file(autoloaded_path);

#ifdef __PROSPERO__
  unsigned delay = 0;
#endif

  for (const std::string &name : sort_payloads(payload_files())) {
#ifdef __PROSPERO__
    if (const unsigned seconds = payload_delay(name)) {
      delay += seconds;
      continue;
    }
#endif

    if (!entry_auto(entries, name))
      continue;

    if (autoloaded_since_boot(autoloaded, name)) {
      hen_log(DEBUG,
              "[Payload] Autoload skips %s: it was started once since "
              "boot",
              name.c_str());
      continue;
    }

    pid_t running = payload_pid(name, proc_list());

    if (running > 0) {
      hen_log(DEBUG, "[Payload] Autoload skips %s: already running as PID %d",
              name.c_str(), (int)running);
      remember_autoload(autoloaded, name);
      continue;
    }

#ifdef __PROSPERO__
    // Waiting only here keeps a second load, which starts nothing, instant.
    if (delay) {
      hen_log(DEBUG, "[Payload] Autoload waits %u seconds before %s", delay,
              name.c_str());
      sleep(delay);
      delay = 0;
    }
#endif

    std::string message;

    if (switch_payload(name, 1, message))
      remember_autoload(autoloaded, name);
    else
      hen_log(FAIL, "[Payload] Autoload %s failed (%s)", name.c_str(),
              message.c_str());

#ifdef __PROSPERO__
    sleep(1);
#endif
  }
}

#ifdef __PROSPERO__

void autoload_payloads() { autoload(); }

#endif

#ifdef __ORBIS__

static std::atomic_bool autoload_pending{false};

void autoload_payloads() { autoload_pending = true; }

void run_pending_autoload() {
  static unsigned ticks;

  if (ticks < 5) {
    ++ticks;
    return;
  }

  if (autoload_pending.exchange(false))
    autoload();
}

#endif
