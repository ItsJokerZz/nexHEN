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

#ifdef __PROSPERO__
#include "json.h"
#endif

#include "errors.h"
#include "globals.h"
#include "log.h"
#include "process.h"
#include "sdk_defs.h"
#include "system.h"
#include "system_includes.h"
#include "version.h"

#include <stdarg.h>
#include <time.h>

int64_t uptime_ms() {
  struct timespec now {};

  clock_gettime(CLOCK_MONOTONIC, &now);

  return (int64_t)now.tv_sec * 1000 + now.tv_nsec / 1000000;
}

bool write_asset(const char *path, const uint8_t *data, size_t size,
                 bool durable) {
  std::string temporary = std::string(path) + ".tmp";
  int fd = open(temporary.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);

  if (fd < 0) {
    hen_log(ERROR, "[File] Cannot create %s: %s", temporary.c_str(),
            sce_error(errno).c_str());
    return false;
  }

  bool ok = write_all(fd, data, size) && (!durable || fsync(fd) == 0);

  if (close(fd))
    ok = false;

  if (ok && !rename(temporary.c_str(), path))
    return true;

  hen_log(ERROR, "[File] Cannot %s %s (%zu bytes): %s",
          ok ? "rename the temporary file to" : "write", path, size,
          sce_error(errno).c_str());
  unlink(temporary.c_str());

  return false;
}

static bool kernel_heap_pointer(unsigned long value, unsigned long anchor) {
  return value >> 48 == 0xffff && !(value & 7) && value >> 36 == anchor >> 36;
}

static size_t kernel_page_read(unsigned long address, void *buffer,
                               size_t size) {
  const size_t room = 0x1000 - (address & 0xfff);
  const size_t count = size < room ? size : room;

  return kernel_copyout(address, buffer, count) ? 0 : count;
}

static unsigned long tmpfs_mount_data(unsigned long vnode,
                                      const struct statfs &stat,
                                      const char *path) {
  unsigned long fields[8] = {};

  if (kernel_copyout(vnode, fields, sizeof(fields)))
    return 0;

  std::vector<uint8_t> mount(0x1000);
  const size_t name_size = strlen(path) + 1;

  for (unsigned long candidate : fields) {
    if (!kernel_heap_pointer(candidate, vnode))
      continue;

    const size_t size = kernel_page_read(candidate, mount.data(), mount.size());

    if (std::search(mount.begin(), mount.begin() + size, path,
                    path + name_size) == mount.begin() + size)
      continue;

    for (size_t at = 0; at + sizeof(unsigned long) <= size;
         at += sizeof(unsigned long)) {
      unsigned long data = 0;
      unsigned long head[3] = {};

      memcpy(&data, mount.data() + at, sizeof(data));

      if (!kernel_heap_pointer(data, candidate) || data == vnode ||
          data == candidate ||
          kernel_page_read(data, head, sizeof(head)) != sizeof(head) ||
          head[0] != stat.f_blocks)
        continue;

      for (unsigned long field : fields)
        if (field && field == head[2])
          return data;
    }
  }

  return 0;
}

void grow_system_tmp() {
  static constexpr const char *path = "/system_tmp";
  static constexpr uint64_t wanted_bytes = 128ull << 20;
  static constexpr uint32_t wanted_files = 8192;
  struct statfs before {};

  if (statfs(path, &before) || strcmp(before.f_fstypename, "tmpfs") ||
      !before.f_bsize)
    return;

  const unsigned long pages = wanted_bytes / before.f_bsize;

  if (before.f_blocks >= pages)
    return;

  const int cwd = open(".", O_RDONLY);
  unsigned long vnode = 0;

  if (cwd >= 0 && !chdir(path))
    vnode = kernel_get_proc_currdir(getpid());

  if (cwd >= 0) {
    fchdir(cwd);
    close(cwd);
  }

  const unsigned long data = vnode ? tmpfs_mount_data(vnode, before, path) : 0;

  if (!data) {
    hen_log(WARN,
            "[Boot] Could not find the size limit of %s; it stays at "
            "%lu KB",
            path, (unsigned long)(before.f_blocks * before.f_bsize >> 10));
    return;
  }

  uint32_t files = 0;

  kernel_setlong(data, pages);

  if (!kernel_copyout(data + 0x18, &files, sizeof(files)) &&
      files == before.f_files && files < wanted_files)
    kernel_setint(data + 0x18, wanted_files);

  struct statfs after {};

  statfs(path, &after);
  hen_log(INFO, "[Boot] Grew %s from %lu KB to %lu MB (%lu files)", path,
          (unsigned long)(before.f_blocks * before.f_bsize >> 10),
          (unsigned long)(after.f_blocks * after.f_bsize >> 20),
          (unsigned long)after.f_files);
}

std::string read_text_file(const std::string &path) {
  std::string text;
  FILE *file = fopen(path.c_str(), "rb");

  if (!file)
    return text;

  char buffer[4096];
  size_t count;

  while ((count = fread(buffer, 1, sizeof(buffer), file)) > 0)
    text.append(buffer, count);

  fclose(file);

  return text;
}

std::string json_value(const std::string &json, const char *key) {
  const std::string quoted = std::string("\"") + key + "\"";
  size_t at = json.find(quoted);
  size_t open =
      at == std::string::npos ? at : json.find('"', at + quoted.size());
  size_t close = open == std::string::npos ? open : json.find('"', open + 1);

  return close == std::string::npos ? ""
                                    : json.substr(open + 1, close - open - 1);
}

std::string sfo_text(const std::string &sfo, const char *wanted) {
  uint32_t header[5];

  if (sfo.size() < sizeof(header) || memcmp(sfo.data(), "\0PSF", 4) != 0)
    return "";

  memcpy(header, sfo.data(), sizeof(header));

  size_t keys = header[2];
  size_t values = header[3];

  for (size_t i = 0; i < header[4]; ++i) {
    uint16_t key = 0;
    uint32_t length = 0, offset = 0;
    size_t entry = sizeof(header) + i * 16;

    if (entry + 16 > sfo.size())
      break;

    memcpy(&key, sfo.data() + entry, sizeof(key));
    memcpy(&length, sfo.data() + entry + 4, sizeof(length));
    memcpy(&offset, sfo.data() + entry + 12, sizeof(offset));

    if (keys + key >= sfo.size() || values + offset + length > sfo.size())
      continue;

    if (strncmp(sfo.data() + keys + key, wanted, sfo.size() - keys - key) != 0)
      continue;

    const char *text = sfo.data() + values + offset;

    return std::string(text, strnlen(text, length));
  }

  return "";
}

bool path_exists(const char *path) {
  struct stat st;

  return path && !stat(path, &st);
}

bool touch_file(const char *path) {
  int fd = path ? open(path, O_WRONLY | O_CREAT | O_TRUNC, 0666) : -1;

  if (fd < 0)
    return false;

  close(fd);

  return true;
}

int lock_file(const char *path) {
  const int fd = open(path, O_CREAT | O_RDWR, 0666);

  if (fd < 0)
    return -1;

  struct flock lock {};

  lock.l_type = F_WRLCK;
  lock.l_whence = SEEK_SET;

  if (fcntl(fd, F_SETLK, &lock) < 0) {
    const int saved_errno = errno;

    close(fd);
    errno = saved_errno;

    return -1;
  }

  return fd;
}

size_t fsize(const char *path) {
  struct stat st;

  return path && !stat(path, &st) && st.st_size >= 0 ? st.st_size : 0;
}

size_t read_all(int fd, void *buffer, size_t size) {
  uint8_t *bytes = static_cast<uint8_t *>(buffer);
  size_t used = 0;

  while (used < size) {
    ssize_t count = read(fd, bytes + used, size - used);

    if (count < 0 && errno == EINTR)
      continue;

    if (count <= 0)
      break;

    used += count;
  }

  return used;
}

bool write_all(int fd, const void *buffer, size_t size) {
  const uint8_t *bytes = static_cast<const uint8_t *>(buffer);
  size_t used = 0;

  while (used < size) {
    ssize_t count = write(fd, bytes + used, size - used);

    if (count < 0 && errno == EINTR)
      continue;

    if (count <= 0)
      return false;

    used += count;
  }

  return true;
}

uint64_t fnv_hash(const void *data, size_t size) {
  const uint8_t *bytes = static_cast<const uint8_t *>(data);
  uint64_t hash = 14695981039346656037ULL;

  for (size_t i = 0; i < size; i++) {
    hash ^= bytes[i];
    hash *= 1099511628211ULL;
  }

  return hash;
}

bool list_dir(const std::string &path, std::vector<std::string> &names) {
  DIR *dir = opendir(path.c_str());

  if (!dir)
    return false;

  while (dirent *entry = readdir(dir))
    if (strcmp(entry->d_name, ".") && strcmp(entry->d_name, ".."))
      names.push_back(entry->d_name);

  closedir(dir);

  return true;
}

static bool is_folder(const std::string &path) {
  struct stat st {};

  return !stat(path.c_str(), &st) && S_ISDIR(st.st_mode);
}

std::vector<std::string> storage_folders(const char *name) {
  std::vector<std::string> folders = {std::string(HEN_DIRECTORY) + name,
                                      std::string(DATA_DIR) + name};
  std::vector<std::string> projects;

  if (list_dir(DATA_DIR, projects)) {
    std::sort(projects.begin(), projects.end());

    for (const std::string &project : projects) {
      if (project[0] == '.' || project[0] == '$')
        continue;

      const std::string folder = std::string(DATA_DIR) + project + '/' + name;

      if (std::find(folders.begin(), folders.end(), folder) == folders.end() &&
          is_folder(folder))
        folders.push_back(folder);
    }
  }

  for (const char *family : {"/mnt/usb", "/mnt/ext"})
    for (int index = 0; index < 8; index++)
      folders.push_back(family + std::to_string(index) + '/' + name);

  return folders;
}

static void collect_files(const std::string &folder, int depth,
                          std::vector<std::string> &paths) {
  std::vector<std::string> names;

  if (!list_dir(folder, names))
    return;

  std::sort(names.begin(), names.end());

  for (const std::string &name : names) {
    if (name[0] == '.' || name[0] == '$')
      continue;

    const std::string path = folder + '/' + name;
    struct stat st {};

    if (stat(path.c_str(), &st))
      continue;

    if (S_ISREG(st.st_mode))
      paths.push_back(path);
    else if (S_ISDIR(st.st_mode) && depth > 0)
      collect_files(path, depth - 1, paths);
  }
}

std::vector<std::string> storage_files(const char *name, int depth) {
  std::vector<std::string> paths;

  for (const std::string &folder : storage_folders(name))
    collect_files(folder, depth, paths);

  return paths;
}

intptr_t find_symbol(pid_t pid, std::initializer_list<const char *> libraries,
                     const char *symbol) {
  for (const char *library : libraries) {
    uint32_t handle = 0;

    if (kernel_dynlib_handle(pid, library, &handle) || !handle)
      continue;

    if (intptr_t address = kernel_dynlib_dlsym(pid, handle, symbol))
      return address;
  }

  return 0;
}

intptr_t find_symbol(std::initializer_list<const char *> libraries,
                     const char *symbol) {
  return find_symbol(getpid(), libraries, symbol);
}

std::string clean_utf8(const std::string &text, size_t limit) {
  std::string cleaned;

  cleaned.reserve(text.size());

  for (size_t at = 0; at < text.size();) {
    const unsigned char lead = text[at];
    size_t length = 0;

    if (lead < 0x80)
      length = 1;
    else if (lead >= 0xc2 && lead <= 0xdf)
      length = 2;
    else if (lead >= 0xe0 && lead <= 0xef)
      length = 3;
    else if (lead >= 0xf0 && lead <= 0xf4)
      length = 4;

    bool valid = length && at + length <= text.size();

    for (size_t i = 1; valid && i < length; i++)
      valid = (static_cast<unsigned char>(text[at + i]) & 0xc0) == 0x80;

    if (valid && length > 2) {
      const unsigned char second = text[at + 1];

      valid = !(lead == 0xe0 && second < 0xa0) &&
              !(lead == 0xed && second > 0x9f) &&
              !(lead == 0xf0 && second < 0x90) &&
              !(lead == 0xf4 && second > 0x8f);

      if (valid && lead == 0xef && second == 0xbf)
        valid = static_cast<unsigned char>(text[at + 2]) < 0xbe;
    }

    if (valid && length == 1 && lead < 0x20 && lead != '\t' && lead != '\n' &&
        lead != '\r')
      valid = false;

    const std::string piece = valid ? text.substr(at, length) : "?";

    if (cleaned.size() + piece.size() > limit)
      break;

    cleaned += piece;
    at += valid ? length : 1;
  }

  return cleaned;
}

std::string trim_text(const std::string &text) {
  const size_t first = text.find_first_not_of(" \t\r\n");

  if (first == std::string::npos)
    return {};

  return text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}

std::string base_name(const std::string &full_path) {
  const size_t last_slash = full_path.find_last_of("/\\");

  return last_slash == std::string::npos ? full_path
                                         : full_path.substr(last_slash + 1);
}

std::string ini_line(const std::string &line) {
  const size_t cut = line.find_first_of(";#");

  return trim_text(cut == std::string::npos ? line : line.substr(0, cut));
}

std::string upper_text(std::string text) {
  for (char &c : text)
    c = toupper((unsigned char)c);

  return text;
}

std::string lower_text(std::string text) {
  for (char &c : text)
    c = tolower((unsigned char)c);

  return text;
}

static void configure_socket(int fd, int seconds) {
  timeval timeout{};

  timeout.tv_sec = seconds;
  setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
  setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));

#ifdef SO_NOSIGPIPE
  int yes = 1;

  setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &yes, sizeof(yes));
#endif
}

bool send_all(int fd, const void *data, size_t size) {
  const auto *bytes = static_cast<const uint8_t *>(data);

  while (size) {
    ssize_t count = send(fd, bytes, size,
#ifdef MSG_NOSIGNAL
                         MSG_NOSIGNAL
#else
                         0
#endif
    );

    if (count < 0 && errno == EINTR)
      continue;

    if (count <= 0)
      return false;

    bytes += count;
    size -= count;
  }

  return true;
}

int connect_local(int port, int seconds) {
  int fd = socket(AF_INET, SOCK_STREAM, 0);

  if (fd < 0)
    return -1;

  if (seconds > 0)
    configure_socket(fd, seconds);

  sockaddr_in address{};

  address.sin_family = AF_INET;
  address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  address.sin_port = htons(port);

  if (connect(fd, reinterpret_cast<sockaddr *>(&address), sizeof(address))) {
    int saved = errno;

    close(fd);
    errno = saved;

    return -1;
  }

  return fd;
}

int listen_on(uint32_t host, int port, int backlog, bool reuse_port) {
  int listener = socket(AF_INET, SOCK_STREAM, 0);

  if (listener < 0)
    return -1;

  int yes = 1;

  setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));

#ifdef __PROSPERO__
  if (reuse_port) {
    setsockopt(listener, SOL_SOCKET, SO_NOSIGPIPE, &yes, sizeof(yes));

#ifdef SO_REUSEPORT
    setsockopt(listener, SOL_SOCKET, SO_REUSEPORT, &yes, sizeof(yes));
#endif
  }
#endif

  sockaddr_in address{};

  address.sin_family = AF_INET;
  address.sin_addr.s_addr = htonl(host);
  address.sin_port = htons(port);

  if (bind(listener, reinterpret_cast<sockaddr *>(&address), sizeof(address)) ||
      listen(listener, backlog)) {
    int saved = errno;

    close(listener);
    errno = saved;

    return -1;
  }

  return listener;
}

bool port_open(int port) {
  int fd = connect_local(port, 1);

  if (fd < 0)
    return false;

  close(fd);

  return true;
}

void block_updates() {
  static const char *const files[] = {"/update/" PLATFORM_NAME "UPDATE.PUP",
                                      "/update/" PLATFORM_NAME
                                      "UPDATE.PUP.net.temp"};

  for (const char *file : files) {
    unlink(file);
    rmdir(file);

#ifdef __ORBIS__
    mkdir(file, 0777);
#endif
  }

  int result = unmount("/update", 0x80000);

  if (result < 0)
    result = unmount("/update", 0);

  if (result < 0)
    hen_log(INFO, "[Boot] Update partition not unmounted: %s",
            sce_error(errno).c_str());

#ifdef __PROSPERO__
  kill_process("SceUpdatePupUtil");
#endif
}

int notify(const char *format, ...) {
  char message[1024];
  va_list args;

  va_start(args, format);
  vsnprintf(message, sizeof(message), format, args);
  va_end(args);

  char *action_text = strchr(message, NOTIFY_ACTION[0]);
  char *action_uri = nullptr;

  if (action_text) {
    *action_text++ = 0;
    action_uri = strchr(action_text, NOTIFY_ACTION[0]);

    if (action_uri)
      *action_uri++ = 0;
  }

#ifdef __ORBIS__
  nexhen_notification request = {0};

  prepare_notification(&request, message);

  int result =
      sceKernelSendNotificationRequest(0, &request, sizeof(request), 0);

  if (result)
    hen_log(WARN, "[Notify] Could not send the notification: %s",
            sce_error(result).c_str());

  return result;
#endif

#ifdef __PROSPERO__
  using json = nlohmann::json;

  struct timespec now {};
  char created[32], expires[32];

  clock_gettime(CLOCK_REALTIME, &now);

  time_t local = now.tv_sec;
  struct timezone zone {};
  int dst_seconds = 0;

  int converted =
      sceKernelConvertUtcToLocaltime(now.tv_sec, &local, &zone, &dst_seconds);

  if (converted != 0) {
    static bool reported = false;

    if (!reported) {
      reported = true;
      hen_log(WARN, "[Notify] Could not convert the time to local time: %s",
              sce_error(converted).c_str());
    }

    local = now.tv_sec;
  }

  for (int later = 0; later < 2; ++later) {
    const time_t at =
        later ? (local > now.tv_sec ? local : now.tv_sec) + 60 : now.tv_sec;
    struct tm parts {};

    gmtime_r(&at, &parts);
    snprintf(later ? expires : created, sizeof(created),
             "%04d-%02d-%02dT%02d:%02d:%02d.%03ldZ", parts.tm_year + 1900,
             parts.tm_mon + 1, parts.tm_mday, parts.tm_hour, parts.tm_min,
             parts.tm_sec, (long)(now.tv_nsec / 1000000));
  }

  json toast;
  json &raw = toast["rawData"];
  json &view = raw["viewData"];
  json &summary = raw["platformViews"]["previewDisabled"]["viewData"];

  raw["viewTemplateType"] =
      action_uri ? "InteractiveToastTemplateB" : "ToastTemplateB";
  raw["channelType"] = "Downloads";
  raw["useCaseId"] = nullptr;
  raw["toastOverwriteType"] = "No";
  raw["isImmediate"] = true;
  raw["priority"] = 100;

  view["icon"] = {{"type", "Url"},
                  {"parameters", {{"url", ICONS_DIR "logo.png"}}}};
  view["message"]["body"] = message;
  view["subMessage"]["body"] =
      std::string(NAME_SYM " ") + version_name + " by ItsJokerZz";

  if (action_uri) {
    json &action = view["actions"].emplace_back();

    action["actionName"] = action_text;
    action["actionType"] = "DeepLink";
    action["defaultFocus"] = true;
    action["parameters"]["actionUrl"] = action_uri;
  }

  summary["icon"] = {{"type", "Predefined"},
                     {"parameters", {{"icon", "download"}}}};
  summary["message"]["body"] = std::string(NAME) + " Notification";

  toast["createdDateTime"] = created;
  toast["updatedDateTime"] = created;
  toast["expirationDateTime"] = expires;
  toast["localNotificationId"] =
      std::to_string(0x05F5E100 + arc4random_uniform(0x3B9AC9FF));

  int sent = sceNotificationSend(SCE_NOTIFICATION_LOCAL_USER_ID_SYSTEM, true,
                                 toast.dump().c_str());

  if (!sent)
    return 0;

  hen_log(WARN, "[Notify] sceNotificationSend failed: %s; sending it plainly",
          sce_error(sent).c_str());

  notify_request request{};

  snprintf(request.message, sizeof(request.message) - 2, "%s", message);

  int result =
      sceKernelSendNotificationRequest(0, &request, sizeof(request), 0);

  if (result)
    hen_log(WARN, "[Notify] Could not send the notification: %s",
            sce_error(result).c_str());

  return result;
#endif
}

static void *sce_dlsym(int handle, const char *symbol, bool warn = true) {
  void *found = nullptr;
  int result = sceKernelDlsym(handle, symbol, &found);

  if (found)
    return found;

  char nid[12] = {};

  nid_encode(symbol, nid);

  found = (void *)kernel_dynlib_resolve(getpid(), (uint32_t)handle, nid);

  if (!found && warn)
    hen_log(WARN, "[LaunchUri] %s did not resolve (dlsym %s, NID %s)", symbol,
            sce_error(result).c_str(), nid);

  return found;
}

void *resolve_sdk_export(int handle, const char *name,
                         const char *required_by) {
  void *address = handle >= 0 ? sce_dlsym(handle, name, false) : nullptr;
  dynlib_obj_t module{};

  if (!address && kernel_dynlib_obj(getpid(), 0, &module))
    module.next = 0;

  for (int seen = 0; !address && module.next && seen < 512; ++seen) {
    if (kernel_copyout(module.next, &module, sizeof(module)))
      break;

    if ((int)module.handle != handle)
      address = sce_dlsym((int)module.handle, name, false);
  }

  if (!address && required_by)
    hen_log(FAIL, "[%s] %s is missing", required_by, name);
  return address;
}

int launch_by_uri(const char *uri) {
  static int (*launch)(const char *, launch_uri_params *) = nullptr;
  static int state = -1;

  if (state < 0) {
    state = 0;

#ifdef __PROSPERO__
    static const char *const paths[] = {
        "/system_ex/common_ex/lib/libSceShellUIUtil.sprx", nullptr};
#else
    static const char *const paths[] = {
        "/system/common/lib/libSceShellUIUtil.sprx",
        "/system_ex/common_ex/lib/libSceShellUIUtil.sprx",
        "libSceShellUIUtil.sprx", nullptr};
#endif

    int handle = -1;

    for (const char *const *path = paths; *path && handle < 0; ++path) {
      handle = sceKernelLoadStartModule(*path, 0, 0, 0, 0, 0);

      if (handle < 0)
        hen_log(ERROR, "[LaunchUri] Load %s -> %s (file %s)", *path,
                sce_error(handle).c_str(),
                path_exists(*path) ? "exists" : "missing");
    }

    if (handle >= 0) {
      auto initialize =
          (int (*)())sce_dlsym(handle, "sceShellUIUtilInitialize");

      launch = (decltype(launch))sce_dlsym(handle, "sceShellUIUtilLaunchByUri");

      if (initialize && launch) {
        int initialized = initialize();

        if (initialized)
          hen_log(DEBUG, "[LaunchUri] sceShellUIUtilInitialize returned %s",
                  sce_error(initialized).c_str());

        state = 1;
      } else {
        hen_log(FAIL, "[LaunchUri] libSceShellUIUtil is missing %s",
                !initialize ? "sceShellUIUtilInitialize"
                            : "sceShellUIUtilLaunchByUri");
      }
    }
  }

  if (!uri || state != 1) {
    hen_log(FAIL, "[LaunchUri] Not launching: %s",
            !uri ? "no URI" : "the module is unavailable");

    return 1;
  }

  launch_uri_params params{};

  params.size = sizeof(launch_uri_params);

  int user_result = sceUserServiceGetForegroundUser(&params.user_id);

  if (user_result) {
    params.user_id = -1;
    hen_log(WARN,
            "[LaunchUri] No foreground user (result %s); launching with user "
            "-1",
            sce_error(user_result).c_str());
  }

  int result = launch(uri, &params);

  hen_log(result ? FAIL : PASS, "[LaunchUri] %s -> %s", uri,
          sce_error(result).c_str());

  return result;
}

#ifdef __ORBIS__

bool goldhen_loaded() {
  constexpr int kGoldHenSyscall = 200;
  constexpr long kCmdPrint = 2, kCmdIsLoaded = 6;

  struct sigaction ignore {
  }, previous{};

  ignore.sa_handler = SIG_IGN;
  sigaction(SIGSYS, &ignore, &previous);

  const bool loaded = ps_syscall(kGoldHenSyscall, kCmdIsLoaded, nullptr) == 1 ||
                      ps_syscall(kGoldHenSyscall, kCmdPrint, "LEGACY") == 0;

  sigaction(SIGSYS, &previous, nullptr);

  return loaded;
}

#endif
