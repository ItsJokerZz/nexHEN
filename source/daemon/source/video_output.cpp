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

extern "C" const uint8_t hfr_stub[], hfr_stub_regbuf[], hfr_stub_end[];
extern "C" const uint8_t resolution_stub[], resolution_stub_end[];

asm(R"(
  .pushsection .rodata
  .intel_syntax noprefix
  .p2align 4
  .globl hfr_stub
  .hidden hfr_stub
  .globl hfr_stub_regbuf
  .hidden hfr_stub_regbuf
  .globl hfr_stub_end
  .hidden hfr_stub_end
hfr_stub:
.Lhfr:
  push rbx
  call qword ptr [rip + .Lhfr + 0x4000]
  mov ebx, eax
  test eax, eax
  jle 1f
  mov edi, eax
  call .Lhfr_set
1:
  mov eax, ebx
  pop rbx
  ret
hfr_stub_regbuf:
  push rdi
  push rsi
  push rdx
  push rcx
  push r8
  call .Lhfr_set
  pop r8
  pop rcx
  pop rdx
  pop rsi
  pop rdi
  jmp qword ptr [rip + .Lhfr + 0x4008]
.Lhfr_set:
  mov al, 1
  xchg byte ptr [rip + .Lhfr + 0x4021], al
  test al, al
  jnz 6f
  push rbx
  mov ebx, edi
  mov esi, 15
  xor edx, edx
  xor ecx, ecx
  xor r8d, r8d
  call qword ptr [rip + .Lhfr + 0x4010]
  mov dword ptr [rip + .Lhfr + 0x4024], eax
  test eax, eax
  jle 3f
  mov edi, ebx
  mov esi, 15
  xor edx, edx
  xor ecx, ecx
  xor r8d, r8d
  call qword ptr [rip + .Lhfr + 0x4018]
  mov dword ptr [rip + .Lhfr + 0x4028], eax
  mov ecx, 1
  test eax, eax
  jz 4f
  mov ecx, 3
  jmp 4f
3:
  mov ecx, 2
4:
  cmp byte ptr [rip + .Lhfr + 0x4020], 0
  jne 5f
  mov byte ptr [rip + .Lhfr + 0x4020], cl
5:
  pop rbx
6:
  ret
hfr_stub_end:
  .att_syntax prefix
  .popsection
)");

asm(R"(
  .pushsection .rodata
  .intel_syntax noprefix
  .p2align 4
  .globl resolution_stub
  .hidden resolution_stub
  .globl resolution_stub_end
  .hidden resolution_stub_end
resolution_stub:
.Lres:
  mov rax, qword ptr [rsp]
  cmp rax, qword ptr [rip + .Lres + 0x100]
  jne 1f
  mov eax, 1
  ret
1:
  jmp qword ptr [rip + .Lres + 0x108]
resolution_stub_end:
  .att_syntax prefix
  .popsection
)");

namespace {

constexpr size_t kHfrPage = 0x4000;
constexpr int kHfrDataCount = 4;
constexpr int kHfrWatchSteps = 240;
constexpr useconds_t kHfrWatchUs = 500000;
constexpr uint32_t kResolutionFirmware = 0x403;
constexpr uint64_t kResolutionRead = 0x2d0;
constexpr size_t kResolutionValues = 0x100;

struct hfr_data {
  uint64_t functions[kHfrDataCount];
  uint8_t result;
  uint8_t attempted;
  int32_t supported;
  int32_t configured;
};

static_assert(offsetof(hfr_data, result) == 0x20 &&
                  offsetof(hfr_data, attempted) == 0x21 &&
                  offsetof(hfr_data, supported) == 0x24 &&
                  offsetof(hfr_data, configured) == 0x28,
              "offsets used by the stub");

struct hfr_watch {
  pid_t pid;
  uintptr_t data;
  std::string tid;
  std::vector<std::pair<uintptr_t, uint64_t>> slots;
};

constexpr uint8_t kHfrOn = 1;

std::atomic<bool> display_has_120hz{false}, display_notified{false};

void report_120hz(const hfr_data &data, const char *tid) {
  if (data.supported > 0)
    display_has_120hz = true;

  if (data.result == kHfrOn) {
    hen_log(INFO, "[120Hz] %s: 120Hz is on", tid);
    notify("120Hz is on for %s", tid);
  } else if (!data.supported && !display_has_120hz) {
    hen_log(INFO, "[120Hz] %s: this display does not support 120Hz", tid);

    if (!display_notified.exchange(true))
      notify("This display does not support 120Hz");
  } else {
    hen_log(INFO, "[120Hz] %s: this game cannot run at 120Hz", tid);
    notify("%s cannot run at 120Hz", tid);
  }
}

void import_slots(pid_t pid, uint32_t skip, const char *const (&names)[2],
                  std::vector<uintptr_t> (&slots)[2],
                  uint32_t only = UINT32_MAX) {
  char nids[2][12] = {};

  for (int i = 0; i < 2; ++i)
    nid_encode(names[i], nids[i]);

  for (uint32_t handle = 0; handle < 0x200; ++handle) {
    dynlib_obj_t module{};
    dynlib_dynsec_t dynsec{};
    char path[256] = {};

    if (handle == skip || (only != UINT32_MAX && handle != only) ||
        kernel_dynlib_obj(pid, handle, &module) ||
        !module.mapbase || !module.dynsec ||
        kernel_dynlib_path(pid, handle, path, sizeof(path)) ||
        (only == UINT32_MAX && strstr(path, "/system")) ||
        kernel_copyout(module.dynsec, &dynsec, sizeof(dynsec)) < 0)
      continue;

    std::vector<Elf64_Sym> symbols(dynsec.symtabsize / sizeof(Elf64_Sym));
    std::vector<char> strings(dynsec.strtabsize + 1, 0);

    if (symbols.empty() || !dynsec.strtabsize ||
        kernel_copyout(dynsec.symtab, symbols.data(),
                       symbols.size() * sizeof(Elf64_Sym)) < 0 ||
        kernel_copyout(dynsec.strtab, strings.data(), dynsec.strtabsize) < 0)
      continue;

    const unsigned long tables[2][2] = {{dynsec.pltrela, dynsec.pltrelasize},
                                        {dynsec.rela, dynsec.relasize}};

    for (const auto &table : tables) {
      std::vector<Elf64_Rela> relocs(table[1] / sizeof(Elf64_Rela));

      if (relocs.empty() ||
          kernel_copyout(table[0], relocs.data(),
                         relocs.size() * sizeof(Elf64_Rela)) < 0)
        continue;

      for (const Elf64_Rela &rela : relocs) {
        const uint64_t index = ELF64_R_SYM(rela.r_info);

        if (!index || index >= symbols.size() ||
            symbols[index].st_name >= dynsec.strtabsize)
          continue;

        const char *name = strings.data() + symbols[index].st_name;

        for (int i = 0; i < 2; ++i)
          if (!strncmp(name, nids[i], 11))
            slots[i].push_back(module.mapbase + rela.r_offset);
      }
    }
  }
}

void *watch_120hz(void *arg) {
  std::unique_ptr<hfr_watch> watch(static_cast<hfr_watch *>(arg));
  const char *tid = watch->tid.c_str();

  hen_log(DEBUG, "[120Hz] %s: waiting for the game to open video output", tid);

  hfr_data data{};

  for (int step = 0; step < kHfrWatchSteps; ++step) {
    usleep(kHfrWatchUs);

    if (kernel_proc_copyout(watch->pid, watch->data, &data, sizeof(data))) {
      hen_log(DEBUG, "[120Hz] %s: PID %d is gone before video output opened",
              tid, (int)watch->pid);
      return nullptr;
    }

    if (data.result) {
      report_120hz(data, tid);
      hen_log(DEBUG,
              "[120Hz] %s: sceVideoOutIsOutputSupported returned %d, "
              "sceVideoOutConfigureOutput returned %#x, after %d ms",
              tid, data.supported, (unsigned)data.configured,
              (step + 1) * (int)(kHfrWatchUs / 1000));
      return nullptr;
    }
  }

  if (data.attempted)
    hen_log(WARN,
            "[120Hz] %s: sceVideoOutConfigureOutput did not return within %d s",
            tid, kHfrWatchSteps * (int)(kHfrWatchUs / 1000) / 1000);
  else
    hen_log(DEBUG, "[120Hz] %s: video output was not opened within %d s", tid,
            kHfrWatchSteps * (int)(kHfrWatchUs / 1000) / 1000);

  for (const auto &[slot, hook] : watch->slots) {
    uint64_t now = 0;

    if (kernel_proc_copyout(watch->pid, slot, &now, sizeof(now)))
      hen_log(DEBUG, "[120Hz] %s: import slot %#lx could not be read", tid,
              (unsigned long)slot);
    else
      hen_log(DEBUG,
              "[120Hz] %s: import slot %#lx holds %#lx, the hook is %#lx", tid,
              (unsigned long)slot, (unsigned long)now, (unsigned long)hook);
  }

  return nullptr;
}

bool write_slot(pid_t pid, uintptr_t slot, uint64_t value) {
  if (!pt_copyin(pid, &value, slot, sizeof(value)))
    return true;

  kernel_mprotect(pid, slot & ~(kHfrPage - 1), kHfrPage,
                  PROT_READ | PROT_WRITE);

  return !pt_copyin(pid, &value, slot, sizeof(value));
}

}

bool wants_120hz(const std::string &tid) {
  return tid.starts_with("CUSA") && config_enabled("video.120hz");
}

void enable_120hz(const process_info &game) {
  const pid_t pid = game.process_id;
  uint32_t videoout = 0;

  if (!wants_120hz(game.tid))
    return;

  if (kernel_dynlib_handle(pid, "libSceVideoOut.sprx", &videoout)) {
    hen_log(WARN, "[120Hz] %s has no libSceVideoOut.sprx loaded at its entry",
            game.tid.c_str());
    return;
  }

  const char *const names[kHfrDataCount] = {
      "sceVideoOutOpen", "sceVideoOutRegisterBuffers",
      "sceVideoOutIsOutputSupported", "sceVideoOutConfigureOutput"};
  hfr_data data{};

  for (int i = 0; i < kHfrDataCount; ++i) {
    data.functions[i] = kernel_dynlib_dlsym(pid, videoout, names[i]);

    if (!data.functions[i]) {
      hen_log(WARN, "[120Hz] %s: %s was not found", game.tid.c_str(), names[i]);
      return;
    }
  }

  std::vector<uintptr_t> slots[2];

  import_slots(pid, videoout, {names[0], names[1]}, slots);

  if (slots[0].empty() && slots[1].empty()) {
    hen_log(WARN,
            "[120Hz] %s: no imports of sceVideoOutOpen or "
            "sceVideoOutRegisterBuffers were found",
            game.tid.c_str());
    return;
  }

  const intptr_t stub = pt_mmap(pid, 0, 2 * kHfrPage, PROT_READ | PROT_WRITE,
                                MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);

  if (stub == -1 || !stub) {
    hen_log(ERROR, "[120Hz] %s: could not map the hook", game.tid.c_str());
    return;
  }

  std::vector<uint8_t> page(2 * kHfrPage, 0);

  memcpy(page.data(), hfr_stub, (size_t)(hfr_stub_end - hfr_stub));
  memcpy(page.data() + kHfrPage, &data, sizeof(data));

  if (pt_copyin(pid, page.data(), stub, page.size()) ||
      pt_mprotect(pid, stub, kHfrPage, PROT_READ) ||
      kernel_mprotect(pid, stub, kHfrPage, PROT_READ | PROT_EXEC)) {
    hen_log(ERROR, "[120Hz] %s: could not write the hook", game.tid.c_str());
    pt_munmap(pid, stub, page.size());
    return;
  }

  const uint64_t hooks[2] = {
      (uint64_t)stub, (uint64_t)stub + (uint64_t)(hfr_stub_regbuf - hfr_stub)};
  int moved = 0, failed = 0;

  for (int i = 0; i < 2; ++i)
    for (uintptr_t slot : slots[i])
      write_slot(pid, slot, hooks[i]) ? ++moved : ++failed;

  hen_log(INFO,
          "[120Hz] %s: hooked %d import(s) of sceVideoOutOpen and "
          "sceVideoOutRegisterBuffers, %d failed",
          game.tid.c_str(), moved, failed);
  hen_log(DEBUG, "[120Hz] %s: hook at %#lx, %zu and %zu import slot(s)",
          game.tid.c_str(), (unsigned long)stub, slots[0].size(),
          slots[1].size());

  if (!moved)
    return;

  pthread_t thread;
  hfr_watch *watch =
      new hfr_watch{pid, (uintptr_t)stub + kHfrPage, game.tid, {}};

  for (int i = 0; i < 2; ++i)
    for (uintptr_t slot : slots[i])
      watch->slots.emplace_back(slot, hooks[i]);

  const int rc = pthread_create(&thread, nullptr, watch_120hz, watch);

  if (rc) {
    hen_log(WARN, "[120Hz] %s: no thread to report the result: %s",
            game.tid.c_str(), sce_error(rc).c_str());
    delete watch;
    return;
  }

  pthread_detach(thread);
}

void allow_high_resolution(const process_info &game) {
  const pid_t pid = game.process_id;
  const char *tid = game.tid.c_str();
  uint32_t videoout = 0, kernel = 0;

  if (!game.tid.starts_with("CUSA") || !patches_wanted(game.tid))
    return;

  if (kernel_get_fw_version() >> 16 != kResolutionFirmware) {
    hen_log(INFO, "[Resolution] %s: output above 1080p is only unlocked on 4.03",
            tid);
    return;
  }

  if (kernel_dynlib_handle(pid, "libSceVideoOut.sprx", &videoout) ||
      kernel_dynlib_handle(pid, "libkernel.sprx", &kernel)) {
    hen_log(WARN, "[Resolution] %s: a system library is not loaded", tid);
    return;
  }

  const char *const name = "sceKernelIsNeoMode";
  const uint64_t values[2] = {
      (uint64_t)kernel_dynlib_mapbase_addr(pid, videoout) + kResolutionRead,
      (uint64_t)kernel_dynlib_dlsym(pid, kernel, name)};
  std::vector<uintptr_t> slots[2];

  import_slots(pid, UINT32_MAX, {name, name}, slots, videoout);

  if (!values[1] || slots[0].empty()) {
    hen_log(WARN, "[Resolution] %s: %s was not found", tid, name);
    return;
  }

  std::vector<uint8_t> page(kHfrPage, 0);

  memcpy(page.data(), resolution_stub,
         (size_t)(resolution_stub_end - resolution_stub));
  memcpy(page.data() + kResolutionValues, values, sizeof(values));

  const intptr_t stub = pt_mmap(pid, 0, page.size(), PROT_READ | PROT_WRITE,
                                MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);

  if (stub == -1 || !stub) {
    hen_log(ERROR, "[Resolution] %s: could not map the hook", tid);
    return;
  }

  if (pt_copyin(pid, page.data(), stub, page.size()) ||
      pt_mprotect(pid, stub, kHfrPage, PROT_READ) ||
      kernel_mprotect(pid, stub, kHfrPage, PROT_READ | PROT_EXEC)) {
    hen_log(ERROR, "[Resolution] %s: could not write the hook", tid);
    pt_munmap(pid, stub, page.size());
    return;
  }

  size_t moved = 0;

  for (uintptr_t slot : slots[0])
    moved += write_slot(pid, slot, stub);

  hen_log(moved == slots[0].size() ? INFO : WARN,
          "[Resolution] %s: output above 1080p allowed, %zu of %zu import(s) "
          "hooked",
          tid, moved, slots[0].size());
}

#endif
