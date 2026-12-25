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
#include "fps.h"
#include "log.h"
#include "process.h"
#include "sdk_defs.h"
#include "shellui.h"
#include "system_includes.h"

#include <sys/ioctl.h>
#include <time.h>

namespace {
constexpr double kFpsCeiling = 245;
constexpr double kFpsMinInterval = 0.2;

double frame_rate(uint64_t count, uint64_t before, double elapsed) {
  return count < before ? -1.0 : (double)(count - before) / elapsed;
}
}

#ifdef __ORBIS__

#include <sys/proc.h>

namespace {
int active_app = -1;
process_info sampled_process;
uintptr_t sampled_base;
uint64_t previous_count, previous_port;
double previous_time;
double ready_since;
bool failed;
bool headset_shown;
bool reading_logged;
bool range_logged;
int announced_app = -1;
std::string failure_detail;
process_info pending_detach;
int cached_remote = -1;
uint64_t cached_port;
uintptr_t cached_base;
process_info cached_process;
double full_read_at;

constexpr double kFullReadInterval = 5;

void drop_cached() {
  cached_remote = -1;
  cached_process = {};
}

bool dce_count(int fd, uint64_t port, uint64_t &count) {
  struct Packet {
    DceFlipStatus status;
    uint64_t guard[4];
  } packet{};

  DceQuery query{
      10, port, (uintptr_t)&packet.status, sizeof(packet.status), {0, 0}};

  for (auto &word : packet.guard)
    word = UINT64_C(0xa5a5a5a5a5a5a5a5);

  if (ioctl(fd, 0xc0308203UL, &query))
    return false;

  for (auto word : packet.guard)
    if (word != UINT64_C(0xa5a5a5a5a5a5a5a5)) {
      errno = EOVERFLOW;
      return false;
    }

  count = packet.status.count;

  return true;
}

bool same_process(const process_info &a, const process_info &b);

bool cached_count(const process_info &process, uint64_t &count, uint64_t &port,
                  uintptr_t &base) {
  if (cached_remote < 0 || !same_process(cached_process, process))
    return false;

  const int fd = (int)syscall(0x25b, process.process_id, cached_remote);

  if (fd < 0) {
    hen_log(WARN, "[FPS] Could not copy the display descriptor of pid %d: %s",
            process.process_id, sce_error(errno).c_str());
    drop_cached();
    return false;
  }

  const bool counted = dce_count(fd, cached_port, count);

  close(fd);

  if (!counted) {
    drop_cached();
    return false;
  }

  port = cached_port;
  base = cached_base;

  return true;
}

bool same_process(const process_info &a, const process_info &b) {
  return same_instance(a, b) && a.name == b.name;
}

bool sampleable(const process_info &p, bool attached = false) {
  const uint64_t transitioning = P_PPWAIT | P_WEXIT | P_WKILLED | P_INEXEC;

  if (p.process_id <= 0 || (p.flags & transitioning))
    return false;

  return attached || ((p.state == SRUN || p.state == SSLEEP) &&
                      !(p.flags & (P_TRACED | P_STOPPED)));
}

bool release_pending_trace() {
  if (pending_detach.process_id <= 0)
    return true;

  const auto processes = proc_list();

  if (processes.empty())
    return false;

  for (const auto &p : processes) {
    if (p.process_id != pending_detach.process_id)
      continue;

    if (same_instance(p, pending_detach) && (p.flags & P_TRACED) &&
        pt_detach(p.process_id, 0))
      return false;

    break;
  }

  int status = 0;

  if (waitpid(pending_detach.process_id, &status, WNOHANG) == 0)
    return false;

  pending_detach = {};

  return true;
}

process_info game_process(int app) {
  for (const auto &p : proc_list())
    if (p.app_id == app && p.tid.starts_with("CUSA"))
      return p;

  return {};
}

struct flip_layout {
  uintptr_t ports = 0;
  uintptr_t descriptor = 0;
  uint32_t port = 0;
  uint8_t callback = 0;
};

using code_bytes = std::vector<uint8_t>;

constexpr size_t kNoCode = SIZE_MAX;
constexpr size_t kCodeSize = 0xa0;

size_t find_code(const code_bytes &code, size_t from,
                 std::initializer_list<int> pattern) {
  for (size_t at = from; at + pattern.size() <= code.size(); ++at)
    if (std::equal(pattern.begin(), pattern.end(), code.begin() + at,
                   [](int wanted, uint8_t byte) {
                     return wanted < 0 || wanted == byte;
                   }))
      return at;

  return kNoCode;
}

uint32_t code_value(const code_bytes &code, size_t at) {
  uint32_t value = 0;

  memcpy(&value, &code[at], sizeof(value));

  return value;
}

uintptr_t code_target(const code_bytes &code, uintptr_t address, size_t at) {
  return address + at + 4 + (int32_t)code_value(code, at);
}

bool find_ports(const code_bytes &status, uintptr_t address, uintptr_t &lookup,
                flip_layout &layout) {
  const size_t call =
      std::min(find_code(status, 0, {0xe8, -1, -1, -1, -1, 0x48, 0x85, 0xc0}),
               find_code(status, 0, {0xe8, -1, -1, -1, -1, 0x48, 0x89, 0xc3}));

  if (call == kNoCode)
    return false;

  const size_t method = std::min(
      find_code(status, call, {0x48, 0x8b, 0x40, 0x08, 0x48, 0x8b, 0x40, -1}),
      find_code(status, call, {0x48, 0x8b, 0x43, 0x08, 0x48, 0x8b, 0x40, -1}));

  if (method == kNoCode)
    return false;

  lookup = code_target(status, address, call + 1);
  layout.callback = status[method + 7];

  return true;
}

bool find_table(const code_bytes &lookup, uintptr_t address,
                flip_layout &layout) {
  const size_t index =
      find_code(lookup, 0, {0x48, 0xc1, 0xe0, 0x04, 0x48, 0x8d, 0x0d, -1, -1,
                            -1, -1});

  if (index == kNoCode)
    return false;

  layout.ports = code_target(lookup, address, index + 7);

  return true;
}

bool find_query(const code_bytes &callback, uintptr_t address,
                flip_layout &layout) {
  const size_t port = find_code(callback, 0, {0x48, 0x8b, 0x87, -1, -1, 0, 0});
  size_t descriptor = find_code(callback, 1, {0x8b, 0x3d, -1, -1, -1, -1});

  while (descriptor != kNoCode && (callback[descriptor - 1] & 0xf0) == 0x40)
    descriptor =
        find_code(callback, descriptor + 1, {0x8b, 0x3d, -1, -1, -1, -1});

  if (port == kNoCode || descriptor == kNoCode ||
      find_code(callback, 0, {0xbe, 0x03, 0x82, 0x30, 0xc0}) == kNoCode ||
      find_code(callback, 0, {0x0a, 0, 0, 0}) == kNoCode ||
      find_code(callback, 0, {(int)sizeof(DceFlipStatus), 0, 0, 0}) == kNoCode)
    return false;

  layout.port = code_value(callback, port + 3);
  layout.descriptor = code_target(callback, address, descriptor + 2);

  return true;
}

bool read_count(int app, const process_info &process, uint64_t &count,
                uint64_t &port, uintptr_t &base, bool &headset,
                bool headset_only = false) {
  const pid_t pid = process.process_id;

  if (pt_attach(pid)) {
    if (errno == ETIMEDOUT)
      pending_detach = process;

    return false;
  }

  int dce_fd = -1;
  int remote_fd = -1;
  const char *stage = "identity";

  failure_detail.clear();

  errno = 0;

  bool ok = [&]() {
    const process_info current = game_process(app);

    if (!same_process(process, current) || !sampleable(current, true)) {
      errno = ESRCH;
      return false;
    }

    headset = headset_open(pid);

    if (headset || headset_only)
      return true;

    stage = "VideoOut module";

    uint32_t handle = 0;
    dynlib_obj_t obj{};

    if (kernel_dynlib_handle(pid, "libSceVideoOut.sprx", &handle) ||
        kernel_dynlib_obj(pid, handle, &obj)) {
      failure_detail = "libSceVideoOut.sprx not found";
      return false;
    }

    const intptr_t flip_status =
        kernel_dynlib_dlsym(pid, handle, "sceVideoOutGetFlipStatus");

    const auto inside = [&](uintptr_t address, size_t size) {
      return address >= (uintptr_t)obj.mapbase &&
             address + size <= (uintptr_t)obj.mapbase + obj.mapsize;
    };

    code_bytes code(kCodeSize);

    const auto unknown = [&](const char *part) {
      const uint32_t firmware = kernel_get_fw_version();
      char text[96];

      snprintf(text, sizeof(text), "%s is not known on firmware %x.%02x: ",
               part, (firmware >> 24) & 0xff, (firmware >> 16) & 0xff);
      failure_detail = text;

      for (const uint8_t byte : code) {
        snprintf(text, sizeof(text), "%02x", byte);
        failure_detail += text;
      }

      return false;
    };

    const auto read_code = [&](uintptr_t address) {
      std::fill(code.begin(), code.end(), 0);

      return inside(address, code.size()) &&
             !pt_copyout(pid, address, code.data(), code.size());
    };

    flip_layout layout;
    uintptr_t lookup = 0;

    if (!read_code(flip_status) ||
        !find_ports(code, flip_status, lookup, layout))
      return unknown("sceVideoOutGetFlipStatus");

    if (!read_code(lookup) || !find_table(code, lookup, layout) ||
        !inside(layout.ports, 16))
      return unknown("the port lookup");

    uint64_t slot[2]{}, entry[2]{}, callback = 0;

    const auto not_ready = [&]() {
      char text[96];

      snprintf(text, sizeof(text),
               "flip port not set up yet (slot 0x%lx, fd %d)",
               (unsigned long)slot[1], remote_fd);
      failure_detail = text;

      return false;
    };

    if (pt_copyout(pid, layout.ports, slot, sizeof(slot)) || !slot[1] ||
        !(uint32_t)slot[0] || ((uint32_t)slot[0] & 0xff) ||
        pt_copyout(pid, slot[1], entry, sizeof(entry)) || !entry[0] ||
        !entry[1] ||
        pt_copyout(pid, entry[1] + layout.callback, &callback,
                   sizeof(callback)))
      return not_ready();

    if (!read_code(callback) || !find_query(code, callback, layout) ||
        !inside(layout.descriptor, sizeof(remote_fd)))
      return unknown("the flip query");

    if (pt_copyout(pid, entry[0] + layout.port, &port, sizeof(port)) ||
        pt_copyout(pid, layout.descriptor, &remote_fd, sizeof(remote_fd)) ||
        remote_fd < 0)
      return not_ready();

    stage = "DCE descriptor";

    dce_fd = (int)syscall(0x25b, pid, remote_fd);

    if (dce_fd < 0)
      return false;

    stage = "DCE status";

    if (!dce_count(dce_fd, port, count))
      return false;

    base = obj.mapbase;

    return true;
  }();

  if (ok && !headset && !headset_only && dce_fd >= 0) {
    cached_remote = remote_fd;
    cached_port = port;
    cached_base = base;
    cached_process = process;
  }

  int error = ok ? 0 : (errno ? errno : EIO);

  if (dce_fd >= 0 && close(dce_fd)) {
    if (!error)
      error = errno;

    ok = false;
  }

  if (pt_detach(pid, 0)) {
    pending_detach = process;

    if (!error)
      error = errno;

    ok = false;
  }

  if (!ok && !failed)
    hen_log(ERROR, "[FPS] Sample failed: pid=%d stage=%s %s%s%s", pid, stage,
            sce_error(error).c_str(), failure_detail.empty() ? "" : ": ",
            failure_detail.c_str());

  errno = error;

  return ok;
}
}

void stop_fps() {
  drop_cached();
  release_pending_trace();
  active_app = -1;
  sampled_process = {};
  sampled_base = 0;
  previous_time = 0;
  ready_since = 0;
  failed = false;
  headset_shown = false;
  reading_logged = false;
  range_logged = false;
  worker_publish_fps(-1, 0, 0);
}

constexpr double kHeadsetOpenRecheck = 5;
constexpr double kHeadsetClosedRecheck = 1;
static double headset_checked;

static void check_headset(int app) {
  if (app != active_app) {
    stop_fps();
    active_app = app;
    headset_checked = 0;
  }

  const process_info process = game_process(app);

  if (!same_process(sampled_process, process)) {
    sampled_process = process;
    headset_checked = 0;
    headset_shown = false;
    failed = false;
    worker_publish_fps(-1, 0, 0);
  }

  timespec ts{};

  if (clock_gettime(CLOCK_MONOTONIC, &ts))
    return;

  const double now = ts.tv_sec + ts.tv_nsec / 1e9;

  if (!sampleable(process))
    return;

  if (!headset_loaded(process.process_id)) {
    headset_shown = false;

    worker_publish_fps(-1, 0, 0);

    return;
  }

  const double interval =
      headset_shown ? kHeadsetOpenRecheck : kHeadsetClosedRecheck;

  if (!headset_checked || now - headset_checked >= interval) {
    uint64_t count = 0, port = 0;
    uintptr_t base = 0;
    bool headset = false;

    headset_checked = now;

    if (read_count(app, process, count, port, base, headset, true)) {
      failed = false;

      headset_shown = headset;
    } else
      failed = true;
  }

  if (headset_shown)
    worker_publish_fps(app, SHELLUI_FPS_HEADSET, (uint32_t)ts.tv_sec);
  else
    worker_publish_fps(-1, 0, 0);
}

void update_fps(unsigned options) {
  if (!release_pending_trace())
    return;

  int app = worker_game_app();

  if (app > 0 && app != announced_app) {
    const process_info game = game_process(app);

    announced_app = app;
    hen_log(INFO,
            "[FPS] Game app=%x pid=%d %s; game overlay %s, FPS counter %s", app,
            game.process_id,
            game.tid.empty() ? "(no CUSA process yet)" : game.tid.c_str(),
            (options & SHELLUI_OPTION_GAME) ? "on" : "off",
            (options & SHELLUI_OPTION_FPS) ? "on" : "off");
  } else if (app <= 0 && announced_app > 0) {
    announced_app = -1;
    hen_log(INFO, "[FPS] No game in focus; sampling stopped");
  }

  if (!(options & SHELLUI_OPTION_GAME) || app <= 0) {
    if (active_app != -1)
      stop_fps();

    return;
  }

  if (!(options & SHELLUI_OPTION_FPS)) {
    drop_cached();
    check_headset(app);

    return;
  }

  if (app != active_app) {
    stop_fps();
    active_app = app;
  }

  const process_info process = game_process(app);

  if (!same_process(sampled_process, process)) {
    drop_cached();
    sampled_process = process;
    sampled_base = 0;
    previous_time = 0;
    ready_since = 0;
    failed = false;
    reading_logged = false;
    range_logged = false;
    worker_publish_fps(-1, 0, 0);
  }

  timespec ts{};

  if (clock_gettime(CLOCK_MONOTONIC, &ts))
    return;

  const double now = ts.tv_sec + ts.tv_nsec / 1e9;

  if (!sampleable(process)) {
    drop_cached();
    return;
  }

  if (!ready_since)
    ready_since = now;

  if (now - ready_since < 2)
    return;

  uint64_t count = 0, port = 0;
  uintptr_t base = 0;
  bool headset = false;
  bool process_failed = false;
  const bool recheck = headset_loaded(process.process_id) &&
                       now - full_read_at >= kFullReadInterval;

  if (recheck || !cached_count(process, count, port, base)) {
    full_read_at = now;

    if (process.process_id > 0 &&
        !read_count(app, process, count, port, base, headset))
      process_failed = true;
  } else {
    headset = headset_shown && headset_loaded(process.process_id);
  }

  if (process.process_id <= 0 || process_failed) {
    if (!failed)
      hen_log(ERROR,
              "[FPS] Game DCE status unavailable: app=%x pid=%d %s", app,
              process.process_id, sce_error(errno).c_str());

    failed = true;
    previous_time = 0;
    worker_publish_fps(-1, 0, 0);

    return;
  }

  headset_shown = headset;

  if (headset) {
    previous_time = 0;
    failed = false;

    if (!clock_gettime(CLOCK_MONOTONIC, &ts))
      worker_publish_fps(app, SHELLUI_FPS_HEADSET, (uint32_t)ts.tv_sec);

    return;
  }

  if (base != sampled_base) {
    sampled_base = base;
    previous_time = 0;
  }

  if (clock_gettime(CLOCK_MONOTONIC, &ts))
    return;

  const double sampled_at = ts.tv_sec + ts.tv_nsec / 1e9;
  double elapsed = sampled_at - previous_time;

  if (previous_time && port == previous_port && count >= previous_count &&
      elapsed >= kFpsMinInterval && elapsed <= 5) {
    double fps = frame_rate(count, previous_count, elapsed);

    if (fps <= kFpsCeiling) {
      if (!reading_logged) {
        reading_logged = true;
        hen_log(INFO, "[FPS] First reading %.1f fps for pid %d", fps,
                process.process_id);
      }

      worker_publish_fps(app, (uint32_t)(fps * 100 + 0.5), (uint32_t)ts.tv_sec);
    } else {
      if (!range_logged) {
        range_logged = true;
        hen_log(WARN, "[FPS] Discarded %.1f fps from pid %d (above 245)", fps,
                process.process_id);
      }

      worker_publish_fps(-1, 0, 0);
    }
  } else if (previous_time) {
    worker_publish_fps(-1, 0, 0);
  }

  previous_count = count;
  previous_port = port;
  previous_time = sampled_at;
  failed = false;
}

#endif

#ifdef __PROSPERO__

namespace {
constexpr unsigned long kDceGetFlipStatus = 0x80308217UL;
constexpr uint64_t kDceFlipSelector = 0x10000000AULL;
constexpr uint64_t kDceFlipMask = 0x8000000000ULL;

constexpr size_t kDceStatusSize = 0x200;
constexpr size_t kDceGuardSize = 0x200;
constexpr uint8_t kDceGuardByte = 0xA5;
constexpr size_t kDceWordCount = kDceStatusSize / sizeof(uint64_t);

constexpr double kFpsFloor = 20.0;

uint8_t dce_status[kDceStatusSize + kDceGuardSize];

size_t guard_overrun() {
  for (size_t i = kDceGuardSize; i > 0; i--) {
    if (dce_status[kDceStatusSize + i - 1] != kDceGuardByte)
      return i;
  }

  return 0;
}

bool read_flip_count(uint64_t *out_words, size_t word_count) {
  static int dce_fd = -1;
  static bool mismatched = false;
  static bool failing = false;

  if (mismatched)
    return false;

  if (dce_fd < 0) {
    dce_fd = open("/dev/dce", O_RDWR);

    if (dce_fd < 0) {
      if (!failing) {
        failing = true;
        hen_log(WARN, "[FPS] /dev/dce is unavailable (%s)",
                sce_error(errno).c_str());
      }

      return false;
    }
  }

  memset(dce_status, 0, kDceStatusSize);
  memset(dce_status + kDceStatusSize, kDceGuardByte, kDceGuardSize);

  dce_flip_query query{};

  query.selector = kDceFlipSelector;
  query.mask = kDceFlipMask;
  query.output = (uint64_t)dce_status;

  if (ioctl(dce_fd, kDceGetFlipStatus, &query) < 0) {
    if (!failing) {
      failing = true;
      hen_log(WARN, "[FPS] The flip counter is unavailable (%s), retrying",
              sce_error(errno).c_str());
    }

    close(dce_fd);
    dce_fd = -1;

    return false;
  }

  if (size_t past = guard_overrun()) {
    hen_log(WARN,
            "[FPS] The display controller wrote %zu bytes past the %zu byte"
            " window, leaving FPS off",
            past, kDceStatusSize);
    mismatched = true;
    return false;
  }

  if (failing)
    hen_log(INFO, "[FPS] The flip counter is available again");

  failing = false;

  memcpy(out_words, dce_status, word_count * sizeof(uint64_t));

  return true;
}

float sample_fps() {
  static uint64_t last[kDceWordCount] = {};
  static timespec last_time = {};
  static float measured = 0.0f;
  static size_t locked = SIZE_MAX;
  static int searched = 0;

  uint64_t words[kDceWordCount] = {};

  if (!read_flip_count(words, kDceWordCount)) {
    last_time = {};
    return 0.0f;
  }

  timespec now{};

  clock_gettime(CLOCK_MONOTONIC, &now);

  if (last_time.tv_sec == 0) {
    memcpy(last, words, sizeof(words));
    last_time = now;
    return measured;
  }

  double elapsed = (double)(now.tv_sec - last_time.tv_sec) +
                   (double)(now.tv_nsec - last_time.tv_nsec) * 1e-9;

  if (elapsed < kFpsMinInterval)
    return measured;

  if (locked == SIZE_MAX) {
    for (size_t i = 0; i < kDceWordCount; i++) {
      double rate = frame_rate(words[i], last[i], elapsed);

      if (rate < kFpsFloor || rate > kFpsCeiling)
        continue;

      locked = i;
      hen_log(INFO, "[FPS] Frame counter found at status word %zu (%.1f fps)",
              i, rate);
      break;
    }

    if (locked == SIZE_MAX && ++searched == 5)
      hen_log(WARN,
              "[FPS] No field in the %zu byte status looks like a frame"
              " counter on this firmware",
              kDceStatusSize);
  }

  if (locked != SIZE_MAX) {
    double rate = frame_rate(words[locked], last[locked], elapsed);

    if (rate >= 0.0 && rate <= kFpsCeiling)
      measured = (float)rate;
  }

  memcpy(last, words, sizeof(words));
  last_time = now;

  return measured;
}
}

bool fps_reading(int app, float &fps) {
  static int last_app = -1;

  if (app != last_app) {
    uint64_t discard = 0;

    if (app > 0)
      hen_log(INFO, "[FPS] Sampling the flip counter for game pid %d", app);

    last_app = app;
    read_flip_count(&discard, 1);

    return false;
  }

  float measured = sample_fps();

  if (measured == 0.0f)
    return false;

  fps = measured;

  return true;
}

#endif
