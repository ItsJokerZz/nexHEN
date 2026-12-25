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
#include "log.h"
#include "process.h"
#include "system.h"
#include "system_includes.h"

#ifdef __PROSPERO__

#include <map>
#include <set>

namespace {

constexpr uint64_t kSafeExtra = 3ULL << 30;
constexpr uint64_t kAppPointerGap = 0x60d8;
constexpr uint64_t kBackingGap = 0x28;
constexpr uint64_t kGuessBase = 5888ULL << 20;
constexpr uint64_t kPage = 0x1000;
constexpr uint64_t kDataSpanMax = 0x10000000;
constexpr unsigned kBlockWords = 40;
constexpr unsigned kRefsMax = 16;
constexpr uint64_t kDmapSpan = 0x1000000000ULL;
constexpr uint64_t kHeapStart = 0xffffff8000000000ULL;
constexpr uint64_t kHeapEnd = 0xffffffff00000000ULL;
constexpr uint64_t kTotalMin = 0x100000000ULL;
constexpr uint64_t kTotalMax = 0x1000000000ULL;
constexpr uint64_t kAligned = 0x1fffff;
constexpr useconds_t kIdlePollUs = 1000000;
constexpr useconds_t kPollUs = 20000;
constexpr useconds_t kTitlePollUs = 5000;
constexpr int64_t kTitleWaitMs = 10000;
constexpr int64_t kProcScanMs = 25;
constexpr int64_t kRiseSlackUs = 500000;
constexpr uint64_t kFlexibleShift = 256ULL << 20;
constexpr uint64_t kFlexibleSlack = 16ULL << 20;
constexpr uint64_t kFlexibleMin = 16ULL << 20;
constexpr uint64_t kFlexibleAligned = 0x3fff;
constexpr int64_t kFlexibleWaitMs = 10000;
constexpr useconds_t kFlexiblePollUs = 50000;
constexpr int64_t kCreateWaitMs = 300;
constexpr useconds_t kCreateSettleUs = 5000;
constexpr uint64_t kLateCarve = 32ULL << 20;
constexpr uint64_t kSmallestStock = 0x128000000ULL;
constexpr size_t kFlexibleCandidates = 1024;
constexpr int kFlexibleChecks = 5;
constexpr int64_t kFlexibleHoldMs = 8000;
constexpr int64_t kPendingHoldMs = 1500;

struct extended_block {
  uint64_t size;
  uint64_t refs;
};

struct app_layout {
  uint32_t flexible, type, ready;
};

struct app_budget {
  uint64_t record, area, room, used, flexible, flexible_field;
  uint32_t type;
  bool ready;
};

std::map<std::string, uint64_t> stock_areas;
std::atomic<bool> memory_pending{false}, flexible_busy{false};

bool read_kernel_page(uint64_t va, uint8_t *page) {
  unsigned long pa = 0, len = 0;

  return !kernel_proc_getpaddr(0, va, &pa, &len) && pa &&
         !kernel_copyout(KERNEL_ADDRESS_DMAP_BASE + pa, page, kPage);
}

uint64_t kernel_data_end() {
  uint64_t va = KERNEL_ADDRESS_DATA_BASE;
  const uint64_t limit = va + kDataSpanMax;

  while (va < limit) {
    unsigned long pa = 0, len = 0;

    if (kernel_proc_getpaddr(0, va, &pa, &len) || !pa || !len)
      break;

    va += len;
  }

  return va & ~(kPage - 1);
}

unsigned refs_offset() {
  const uint32_t version = kernel_get_fw_version() >> 16;

  return version < 0x300   ? 0x18
         : version < 0x700 ? 0x28
         : version < 0x900 ? 0x40
                           : 0x58;
}

app_layout record_layout() {
  const uint32_t version = kernel_get_fw_version() >> 16;

  return version < 0x105   ? app_layout{0x98, 0xd0, 0x48}
         : version < 0x200 ? app_layout{0xa0, 0xd8, 0x50}
         : version < 0x700 ? app_layout{0xa8, 0xe0, 0x50}
         : version < 0x800 ? app_layout{0xb0, 0xf0, 0x50}
         : version < 0x900 ? app_layout{0xb0, 0xf8, 0x50}
                           : app_layout{0xb0, 0x118, 0x50};
}

bool block_shape(const uint64_t *q, unsigned at, bool &anchored) {
  const uint64_t size = q[0];
  const uint64_t dmap = KERNEL_ADDRESS_DMAP_BASE;

  if (size && ((size & kAligned) || size > kTotalMax))
    return false;

  if (q[at] >= kRefsMax || (q[at + 1] & kAligned) || q[at + 1] < kTotalMin ||
      q[at + 1] > kTotalMax || (q[at + 2] & kAligned) ||
      q[at + 2] > q[at + 1] + size)
    return false;

  anchored = false;

  for (unsigned heap = 1; !anchored && heap + 3 < at; ++heap) {
    if (q[heap] < kHeapStart || q[heap] >= kHeapEnd)
      continue;

    unsigned run = heap + 1;

    while (run < at && q[run] >= dmap && q[run] < dmap + kDmapSpan)
      ++run;

    anchored = run >= heap + 4;
  }

  return true;
}

bool find_extended_block(extended_block &found) {
  const int64_t started = uptime_ms();
  const uint64_t end = kernel_data_end();
  const uint64_t data = KERNEL_ADDRESS_DATA_BASE;
  static uint8_t pages[2 * kPage];
  const unsigned at = refs_offset() / 8;
  extended_block loose{};
  bool above = false;
  int matches = 0, loose_matches = 0, read = 0, skipped = 0;

  hen_log(DEBUG, "[Memory] Searching kernel data+0 to data+%#lx", end - data);

  for (uint64_t va = end - kPage; va >= data; va -= kPage) {
    const bool mapped = read_kernel_page(va, pages);

    mapped ? ++read : ++skipped;
    const unsigned limit = above ? kPage : kPage - kBlockWords * 8;

    for (unsigned offset = 0; mapped && offset < limit; offset += 8) {
      uint64_t q[kBlockWords];
      bool anchored = false;

      memcpy(q, pages + offset, sizeof(q));

      if (!block_shape(q, at, anchored))
        continue;

      if (anchored)
        hen_log(DEBUG, "[Memory] Candidate at data+%#lx, references at +%#x",
                va + offset - data, at * 8);

      const extended_block block{va + offset, va + offset + at * 8};

      if (anchored && !matches++)
        found = block;

      if (!loose_matches++)
        loose = block;
    }

    memcpy(pages + kPage, pages, kPage);
    above = mapped;
  }

  hen_log(DEBUG, "[Memory] Read %d page(s), skipped %d unmapped, in %lld ms",
          read, skipped, (long long)(uptime_ms() - started));

  if (!matches && loose_matches == 1) {
    matches = 1;
    found = loose;
  }

  if (matches != 1) {
    hen_log(WARN,
            "[Memory] Kernel data ends at data+%#lx; found %d places that "
            "look like the extended memory size, so it is left alone",
            end - data, matches ? matches : loose_matches);
    return false;
  }

  hen_log(INFO,
          "[Memory] Extended memory size is at data+%#lx (references at "
          "+%#lx), found in %lld ms",
          found.size - data, found.refs - found.size,
          (long long)(uptime_ms() - started));
  return true;
}

bool game_sandbox(const char *name) {
  if (strlen(name) != 13 || name[9] != '_' || !strncmp(name, "NPXS", 4))
    return false;

  for (int i = 0; i < 13; ++i)
    if (i != 9 && !(i < 4 ? isupper((unsigned char)name[i])
                          : isdigit((unsigned char)name[i])))
      return false;

  return true;
}

std::set<std::string> game_sandboxes() {
  std::set<std::string> names;
  DIR *dir = opendir("/mnt/sandbox");

  if (!dir)
    return names;

  while (struct dirent *entry = readdir(dir))
    if (game_sandbox(entry->d_name))
      names.insert(entry->d_name);

  closedir(dir);
  return names;
}

int64_t realtime_us() {
  struct timespec now {};

  clock_gettime(CLOCK_REALTIME, &now);
  return (int64_t)now.tv_sec * 1000000 + now.tv_nsec / 1000;
}

uint32_t read_refs(const extended_block &block) {
  uint32_t refs = 0;

  return kernel_copyout(block.refs, &refs, sizeof(refs)) ? UINT32_MAX : refs;
}

std::string launching_title(const extended_block &block,
                            const std::set<std::string> &before,
                            int64_t wait_ms) {
  const int64_t since = realtime_us() - kRiseSlackUs;
  const int64_t started = uptime_ms();
  const int64_t deadline = started + wait_ms;
  int64_t next_scan = 0;

  do {
    if (!read_refs(block)) {
      hen_log(DEBUG,
              "[Memory] The app closed after %lld ms, before its title "
              "was found",
              (long long)(uptime_ms() - started));
      return "";
    }

    for (const std::string &name : game_sandboxes()) {
      const bool known = before.count(name);
      struct stat st {};

      if (known &&
          (stat(("/mnt/sandbox/" + name).c_str(), &st) ||
           (int64_t)st.st_mtim.tv_sec * 1000000 + st.st_mtim.tv_nsec / 1000 <
               since))
        continue;

      hen_log(DEBUG, "[Memory] Sandbox %s %s after %lld ms", name.c_str(),
              known ? "was reused" : "appeared",
              (long long)(uptime_ms() - started));
      return name.substr(0, 9);
    }

    if (uptime_ms() >= next_scan) {
      next_scan = uptime_ms() + kProcScanMs;

      for (const process_info &process : proc_list_light()) {
        if (process.start_seconds * 1000000 + process.start_microseconds <
            since)
          continue;

        const std::string tid = proc_tid(process.process_id);

        if (!valid_title_id(tid) || !tid.compare(0, 4, "NPXS"))
          continue;

        hen_log(DEBUG, "[Memory] PID %d (%s) is %s, found after %lld ms",
                (int)process.process_id, process.name.c_str(), tid.c_str(),
                (long long)(uptime_ms() - started));
        return tid;
      }
    }

    usleep(kTitlePollUs);
  } while (uptime_ms() < deadline);

  return "";
}

uint64_t wanted_extra() {
  return config_enabled("memory.ps4_games") ? kTotalMax : 0;
}

std::string size_text(uint64_t bytes) {
  char text[32];
  const uint64_t mib = bytes >> 20;

  if (mib < 1024)
    snprintf(text, sizeof(text), "%llu MB", (unsigned long long)mib);
  else if (mib % 1024 == 0)
    snprintf(text, sizeof(text), "%llu GB", (unsigned long long)(mib >> 10));
  else
    snprintf(text, sizeof(text), "%.1f GB", (double)mib / 1024);

  return text;
}

bool read_app_budget(const extended_block &block, app_budget &budget) {
  const uint64_t pointer = block.size - kAppPointerGap;
  const app_layout layout = record_layout();
  uint64_t backing = 0, fields[0x120 / 8];

  budget = {};

  if (kernel_copyout(pointer, &budget.record, sizeof(budget.record)) ||
      kernel_copyout(pointer - kBackingGap, &backing, sizeof(backing)) ||
      ((budget.record < kHeapStart || budget.record >= kHeapEnd) &&
       (budget.record < KERNEL_ADDRESS_DMAP_BASE ||
        budget.record >= KERNEL_ADDRESS_DMAP_BASE + kDmapSpan)) ||
      (budget.record & 7) ||
      kernel_copyout(budget.record, fields, sizeof(fields)))
    return false;

  const uint64_t limit = fields[0x80 / 8];

  if (backing < kTotalMin || (backing & kAligned) || (limit & kAligned) ||
      limit > kTotalMax || limit < backing)
    return false;

  budget.area = fields[0x38 / 8];
  budget.room = limit - backing;
  budget.used = fields[0x40 / 8];
  budget.flexible = fields[layout.flexible / 8];
  budget.flexible_field = budget.record + layout.flexible;
  budget.type = (uint32_t)fields[layout.type / 8];
  budget.ready = fields[layout.ready / 8] != 0;
  return true;
}

uint64_t add_memory(const extended_block &block, const std::string &tid) {
  uint64_t size = UINT64_MAX;
  const uint64_t wanted = wanted_extra();
  const char *name = tid.empty() ? "A PS4 game" : tid.c_str();
  app_budget budget{};

  if (read_refs(block) != 1 ||
      kernel_copyout(block.size, &size, sizeof(size)) || size) {
    hen_log(WARN,
            "[Memory] %s: left alone, another app is starting or the size is "
            "already %#lx",
            name, size);
    return 0;
  }

  uint64_t extra = std::min(wanted, kSafeExtra), shifted = 0;

  if (read_app_budget(block, budget) && !budget.area) {
    const auto known = stock_areas.find(tid);
    const uint64_t stock =
        kLateCarve + (known != stock_areas.end()
                          ? known->second
                          : kGuessBase + budget.flexible - budget.used);
    const uint64_t room =
        budget.room > stock ? (budget.room - stock) & ~kAligned : 0;

    extra = std::min(wanted, room);
    hen_log(DEBUG,
            "[Memory] %s: %llu MiB of room, stock %llu MiB (%s), %llu MiB "
            "free above it",
            name, (unsigned long long)(budget.room >> 20),
            (unsigned long long)(stock >> 20),
            known != stock_areas.end() ? "measured" : "estimated",
            (unsigned long long)(room >> 20));

    const uint64_t flexible = budget.flexible + kFlexibleShift;
    uint64_t check = 0;

    if (extra > kFlexibleShift && budget.flexible &&
        !(budget.flexible & kFlexibleAligned)) {
      if (!kernel_copyin(&flexible, budget.flexible_field,
                         sizeof(flexible)) &&
          !kernel_copyout(budget.flexible_field, &check,
                          sizeof(check)) &&
          check == flexible) {
        shifted = kFlexibleShift;
        extra -= shifted;
        hen_log(INFO,
                "[Memory] %s: flexible memory size raised from %llu to %llu "
                "MiB",
                name, (unsigned long long)(budget.flexible >> 20),
                (unsigned long long)(flexible >> 20));
      } else {
        kernel_copyin(&budget.flexible, budget.flexible_field,
                      sizeof(budget.flexible));
        hen_log(WARN, "[Memory] %s: could not raise the flexible memory size",
                name);
      }
    }
  } else {
    hen_log(WARN, "[Memory] %s: %s, so it gets at most %s", name,
            budget.area ? "the kernel already set the game's memory"
                        : "the game's memory record was not found",
            size_text(kSafeExtra).c_str());
  }

  if (!extra) {
    hen_log(WARN, "[Memory] %s: no room for extra memory", name);
    return 0;
  }

  if (kernel_copyin(&extra, block.size, sizeof(extra)) ||
      kernel_copyout(block.size, &size, sizeof(size)) || size != extra) {
    if (shifted)
      kernel_copyin(&budget.flexible, budget.flexible_field,
                    sizeof(budget.flexible));

    hen_log(ERROR, "[Memory] %s: could not raise the extended memory size",
            name);
    return 0;
  }

  hen_log(INFO, "[Memory] %s: added %llu MiB of direct memory (%s)",
          name, (unsigned long long)(extra >> 20),
          size_text(extra).c_str());
  return extra + shifted;
}

void learn_stock_area(const extended_block &block, const std::string &tid,
                      uint64_t extra) {
  app_budget budget{};

  if (!read_app_budget(block, budget) || budget.area <= extra)
    return;

  const uint64_t stock = budget.area - extra;

  if (stock < kSmallestStock) {
    hen_log(WARN,
            "[Memory] %s: the extra memory came too late, the game has %s",
            tid.c_str(), size_text(budget.area).c_str());
    return;
  }

  if (stock_areas[tid] != stock)
    hen_log(DEBUG, "[Memory] %s: stock memory area is %llu MiB", tid.c_str(),
            (unsigned long long)(stock >> 20));

  stock_areas[tid] = stock;
}

struct flexible_mib {
  int size[CTL_MAXNAME];
  int avail[CTL_MAXNAME];
  size_t length = 0;
};

bool flexible_names(flexible_mib &mib) {
  static int state = 0;
  static flexible_mib found;

  if (!state) {
    size_t length = CTL_MAXNAME, avail_length = CTL_MAXNAME;

    state = !sysctlnametomib("kern.app.fmem_size_pid", found.size, &length) &&
                    !sysctlnametomib("kern.app.fmem_avail_pid", found.avail,
                                     &avail_length) &&
                    length == avail_length && length < CTL_MAXNAME
                ? 1
                : -1;
    found.length = length;

    if (state < 0)
      hen_log(WARN, "[Memory] The flexible memory sysctl is missing");
  }

  mib = found;
  return state > 0;
}

bool flexible_read(int *mib, size_t length, int pid, uint64_t &value) {
  size_t size = sizeof(value);

  mib[length] = pid;
  value = 0;
  return !sysctl(mib, length + 1, &value, &size, nullptr, 0) &&
         size == sizeof(value);
}

int game_pid(const std::string &tid, int skip) {
  int pid = -1;
  int64_t newest = -1;

  for (const process_info &process : proc_list_light()) {
    const int64_t started =
        process.start_seconds * 1000000 + process.start_microseconds;

    if (started > newest && process.process_id != skip &&
        process.name != "SceSysCore.elf" &&
        proc_tid(process.process_id) == tid) {
      newest = started;
      pid = process.process_id;
    }
  }

  return pid;
}

bool flexible_slot(const uint64_t *q, uint64_t configured, uint64_t most) {
  return q[0] == q[2] && q[2] >= kFlexibleMin && q[2] <= configured &&
         !(q[2] & kFlexibleAligned) && q[3] <= q[2] && q[1] <= q[0] &&
         q[2] - q[3] <= most + kFlexibleSlack;
}

bool slot_matches(uint64_t va, flexible_mib &mib, int pid,
                  uint64_t configured) {
  uint64_t q[4], before = 0, after = 0;

  return flexible_read(mib.avail, mib.length, pid, before) &&
         !kernel_copyout(va - 0x10, q, sizeof(q)) &&
         flexible_read(mib.avail, mib.length, pid, after) && before == after &&
         flexible_slot(q, configured, before) && q[2] - q[3] == before;
}

uint64_t find_flexible_slot(flexible_mib &mib, int pid, uint64_t configured,
                            uint64_t most) {
  static uint64_t cached = 0;
  static uint8_t page[kPage];
  const uint64_t end = kernel_data_end();
  std::vector<uint64_t> candidates;
  uint64_t q[4], found = 0;
  size_t matches = 0;

  for (int check = 0; cached && check < kFlexibleChecks; ++check)
    if (slot_matches(cached, mib, pid, configured))
      return cached;

  for (uint64_t va = KERNEL_ADDRESS_DATA_BASE; va < end; va += kPage) {
    if (!read_kernel_page(va, page))
      continue;

    for (unsigned at = 0x10; at + 0x10 <= kPage; at += 0x10) {
      memcpy(q, page + at - 0x10, sizeof(q));

      if (flexible_slot(q, configured, most) &&
          candidates.size() < kFlexibleCandidates)
        candidates.push_back(va + at);
    }
  }

  for (int check = 0; check < kFlexibleChecks; ++check) {
    matches = 0;

    for (const uint64_t va : candidates)
      if (slot_matches(va, mib, pid, configured) && !matches++)
        found = va;

    if (matches == 1)
      break;

    usleep(kFlexiblePollUs);
  }

  if (matches != 1) {
    hen_log(WARN,
            "[Memory] Found %zu places that hold exactly the game's free "
            "flexible memory (%zu by shape), so it is left alone",
            matches, candidates.size());
    return 0;
  }

  cached = found;
  return found;
}

struct busy_scope {
  std::atomic<bool> &flag;

  explicit busy_scope(std::atomic<bool> &set) : flag(set) { flag = true; }
  ~busy_scope() { flag = false; }
};

bool wait_created(const extended_block &block, app_budget &budget) {
  const int64_t started = uptime_ms();

  while (uptime_ms() - started < kCreateWaitMs && read_refs(block)) {
    if (read_app_budget(block, budget) && budget.ready) {
      usleep(kCreateSettleUs);
      return read_app_budget(block, budget) && budget.ready;
    }

    usleep(kTitlePollUs);
  }

  return false;
}

bool ps4_game(uint32_t type) {
  return (type & 0xffff) == 0xf000 || type == 0xf100;
}

uint64_t raise_at_launch(const extended_block &block,
                         const std::set<std::string> &before,
                         std::string &tid) {
  app_budget budget{};
  const bool created =
      wait_created(block, budget) && ps4_game(budget.type);

  if (!created)
    hen_log(DEBUG,
            "[Memory] App type %#x is not a known PS4 game type, checking its "
            "title",
            budget.type);

  tid = launching_title(block, before, created ? 0 : kTitleWaitMs);

  const uint64_t extra =
      tid.starts_with("CUSA") || (created && tid.empty() && read_refs(block))
          ? add_memory(block, tid)
          : 0;

  if (tid.empty() && created)
    tid = launching_title(block, before, kTitleWaitMs);

  if (tid.empty())
    hen_log(WARN,
            "[Memory] An app started but its title was not found in time");
  else if (!tid.starts_with("CUSA"))
    hen_log(DEBUG, "[Memory] %s is not a PS4 game, left alone", tid.c_str());

  return extra;
}

int add_flexible(const extended_block &block, const std::string &tid,
                 int skip) {
  flexible_mib mib;
  int pid = -1;

  if (!flexible_names(mib))
    return pid;

  const int64_t started = uptime_ms();
  uint64_t configured = 0, avail = 0;

  while (uptime_ms() - started < kFlexibleWaitMs && read_refs(block)) {
    if (pid < 0)
      pid = game_pid(tid, skip);

    if (pid >= 0 && flexible_read(mib.size, mib.length, pid, configured) &&
        flexible_read(mib.avail, mib.length, pid, avail) && configured &&
        avail < configured)
      break;

    usleep(kFlexiblePollUs);
  }

  if (!read_refs(block))
    return pid;

  if (!configured || avail >= configured) {
    hen_log(WARN, "[Memory] %s: its flexible memory was not set in time",
            tid.c_str());
    return pid;
  }

  busy_scope busy(flexible_busy);
  const uint64_t limit_va = find_flexible_slot(mib, pid, configured, avail);
  uint64_t q[4], before = 0, after = 0;

  if (!limit_va || kernel_copyout(limit_va - 0x10, q, sizeof(q)) ||
      !flexible_read(mib.avail, mib.length, pid, before) ||
      !flexible_slot(q, configured, before))
    return pid;

  const uint64_t extra = configured - q[2];

  if (!extra) {
    hen_log(DEBUG, "[Memory] %s: already has all %llu MiB of its flexible memory",
            tid.c_str(), (unsigned long long)(configured >> 20));
    return pid;
  }

  const uint64_t old_limit = q[2];
  const uint64_t new_limit = old_limit + extra;

  if (kernel_copyin(&new_limit, limit_va, sizeof(new_limit)) ||
      kernel_copyin(&new_limit, limit_va - 0x10, sizeof(new_limit)) ||
      !flexible_read(mib.avail, mib.length, pid, after) ||
      after + kFlexibleSlack < before + extra) {
    kernel_copyin(&old_limit, limit_va, sizeof(old_limit));
    kernel_copyin(&old_limit, limit_va - 0x10, sizeof(old_limit));
    hen_log(ERROR,
            "[Memory] %s: the flexible limit at data+%#lx did not change "
            "what the game has free (%#lx then %#lx), so it was put back",
            tid.c_str(), limit_va - KERNEL_ADDRESS_DATA_BASE, before, after);
    return pid;
  }

  hen_log(INFO,
          "[Memory] %s: added %llu MiB of flexible memory (%llu to %llu MiB "
          "of %llu MiB reserved, limit at data+%#lx)",
          tid.c_str(), (unsigned long long)(extra >> 20),
          (unsigned long long)(old_limit >> 20),
          (unsigned long long)(new_limit >> 20),
          (unsigned long long)(configured >> 20),
          limit_va - KERNEL_ADDRESS_DATA_BASE);
  return pid;
}
}

void wait_game_flexible(pid_t pid) {
  const int64_t started = uptime_ms();

  if (!memory_pending)
    return;

  while (memory_pending && uptime_ms() - started <
                               (flexible_busy ? kFlexibleHoldMs : kPendingHoldMs))
    usleep(kPollUs);

  hen_log(DEBUG,
          "[Memory] PID %d waited %lld ms at its entry for its flexible "
          "memory",
          pid, (long long)(uptime_ms() - started));
}

void *game_memory_thread(void *) {
  extended_block block{};
  bool searched = false, found = false;
  uint32_t last = UINT32_MAX;
  std::set<std::string> idle;
  std::string game;
  int game_process = -1;

  while (true) {
    if (!wanted_extra()) {
      last = UINT32_MAX;
      usleep(kIdlePollUs);
      continue;
    }

    if (!searched) {
      searched = true;
      found = find_extended_block(block);
    }

    if (!found)
      return nullptr;

    const int64_t recheck = uptime_ms() + kIdlePollUs / 1000;

    while (uptime_ms() < recheck) {
      const uint32_t refs = read_refs(block);

      if (refs == UINT32_MAX) {
        hen_log(ERROR, "[Memory] Could not read the reference count");
        return nullptr;
      }

      if (refs > kRefsMax) {
        usleep(kPollUs);
        continue;
      }

      if (refs != last && last != UINT32_MAX)
        hen_log(DEBUG, "[Memory] References went from %u to %u", last, refs);

      if (!refs && last && last != UINT32_MAX) {
        uint64_t size = 0;

        usleep(kPollUs);

        if (!read_refs(block) &&
            !kernel_copyout(block.size, &size, sizeof(size)) && size) {
          hen_log(ERROR,
                  "[Memory] The size at data+%#lx stayed %#lx after the app "
                  "closed, so it is not the extended memory size; extra "
                  "memory is off until reboot",
                  block.size - KERNEL_ADDRESS_DATA_BASE, size);
          return nullptr;
        }
      }

      if (refs && last && last != UINT32_MAX && game_process >= 0 &&
          kill(game_process, 0)) {
        busy_scope pending(memory_pending);

        hen_log(DEBUG, "[Memory] %s: PID %d ended while the app is open",
                game.c_str(), game_process);
        game_process = add_flexible(block, game, game_process);
      }

      if (!refs) {
        idle = game_sandboxes();
        game_process = -1;
      } else if (!last) {
        busy_scope pending(memory_pending);
        std::string tid;
        const uint64_t extra = raise_at_launch(block, idle, tid);

        if (tid.starts_with("CUSA")) {
          game = tid;
          game_process = add_flexible(block, tid, -1);

          if (extra)
            learn_stock_area(block, tid, extra);
        }
      }

      last = refs;
      usleep(kPollUs);
    }
  }
}

#endif
