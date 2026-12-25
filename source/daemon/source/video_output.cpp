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

#include <string_view>

#ifdef __PROSPERO__

extern "C" const uint8_t hfr_stub[], hfr_stub_regbuf[], hfr_stub_end[];
extern "C" const uint32_t hfr_stub_refs[], hfr_stub_refs_end[];
extern "C" const uint8_t resolution_stub[], resolution_stub_end[];
extern "C" const uint8_t hfr_flag_stub[], hfr_flag_info[], hfr_flag_call[],
    hfr_flag_next[], hfr_flag_field[], hfr_flag_stub_end[];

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
  .globl hfr_stub_refs
  .hidden hfr_stub_refs
  .globl hfr_stub_refs_end
  .hidden hfr_stub_refs_end
hfr_stub:
.Lhfr:
  push rbx
  call qword ptr [rip + .Lhfr + 0x4000]
.Lhfr_ref0:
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
.Lhfr_ref1:
.Lhfr_set:
  mov al, 1
  xchg byte ptr [rip + .Lhfr + 0x4021], al
.Lhfr_ref2:
  test al, al
  jnz 6f
  push rbx
  mov ebx, edi
  mov esi, 15
  xor edx, edx
  xor ecx, ecx
  xor r8d, r8d
  call qword ptr [rip + .Lhfr + 0x4010]
.Lhfr_ref3:
  mov dword ptr [rip + .Lhfr + 0x4024], eax
.Lhfr_ref4:
  test eax, eax
  jle 3f
  mov edi, ebx
  mov esi, 15
  xor edx, edx
  xor ecx, ecx
  xor r8d, r8d
  call qword ptr [rip + .Lhfr + 0x4018]
.Lhfr_ref5:
  mov dword ptr [rip + .Lhfr + 0x4028], eax
.Lhfr_ref6:
  mov ecx, 1
  test eax, eax
  jz 4f
  mov ecx, 3
  jmp 4f
3:
  mov ecx, 2
4:
  cmp byte ptr [rip + .Lhfr + 0x4020], 0
.Lhfr_ref7:
  jne 5f
  mov byte ptr [rip + .Lhfr + 0x4020], cl
.Lhfr_ref8:
5:
  pop rbx
6:
  ret
hfr_stub_end:
  .p2align 2
hfr_stub_refs:
  .long .Lhfr_ref0 - 4 - .Lhfr
  .long .Lhfr_ref1 - 4 - .Lhfr
  .long .Lhfr_ref2 - 4 - .Lhfr
  .long .Lhfr_ref3 - 4 - .Lhfr
  .long .Lhfr_ref4 - 4 - .Lhfr
  .long .Lhfr_ref5 - 4 - .Lhfr
  .long .Lhfr_ref6 - 4 - .Lhfr
  .long .Lhfr_ref7 - 5 - .Lhfr
  .long .Lhfr_ref8 - 4 - .Lhfr
hfr_stub_refs_end:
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

asm(R"(
  .pushsection .rodata
  .intel_syntax noprefix
  .p2align 4
  .globl hfr_flag_stub
  .hidden hfr_flag_stub
  .globl hfr_flag_info
  .hidden hfr_flag_info
  .globl hfr_flag_call
  .hidden hfr_flag_call
  .globl hfr_flag_next
  .hidden hfr_flag_next
  .globl hfr_flag_field
  .hidden hfr_flag_field
  .globl hfr_flag_stub_end
  .hidden hfr_flag_stub_end
hfr_flag_stub:
  push rdi
hfr_flag_info:
  push rdx
  push rax
hfr_flag_call:
  .byte 0xe8
  .long 0
  jmp 2f
hfr_flag_next:
  .rept 2
  push rdi
  push rdx
  push rax
  .byte 0xe8
  .long 0
  jmp 2f
  .endr
2:
  pop rcx
  pop rcx
  pop rdx
  test eax, eax
  js 3f
  test rcx, rcx
  je 3f
1:
  cmp byte ptr [rdx], 0
  je 3f
  cmp word ptr [rdx], 0x4153
  lea rdx, [rdx + 1]
  jne 1b
  .byte 0x81, 0x89
hfr_flag_field:
  .long 0
  .long 0x40040
3:
  ret
hfr_flag_stub_end:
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
constexpr size_t kScanChunk = 0x40000;
constexpr size_t kCallSize = 5;
constexpr size_t kLeaSize = 7;
constexpr size_t kFunctionReach = 0x2000;
constexpr size_t kAfterLea = 0x80;
constexpr uint8_t kPushRcx = 0x51;
constexpr uint32_t kFourArguments = 0x900;
constexpr uint64_t kFlagMagic = 0x0231524648584e00;
constexpr size_t kFlagCalls = 3;
constexpr size_t kFlagCallReach = 0x400;
constexpr int kFlagAttempts = 3;
constexpr char kShellCorePath[] = "/system/vsh/SceShellCore.elf";
constexpr char kAttributeName[] = "\0ATTRIBUTE3";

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
                  offsetof(hfr_data, configured) == 0x28 &&
                  sizeof(hfr_data) == kHfrDataRoom,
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

bool write_slot(pid_t pid, uintptr_t slot, uint64_t value, bool attached) {
  uint64_t written = 0;

  if (!attached)
    return !kernel_proc_copyin(pid, &value, slot, sizeof(value)) &&
           !kernel_proc_copyout(pid, slot, &written, sizeof(written)) &&
           written == value;

  if (!pt_copyin(pid, &value, slot, sizeof(value)))
    return true;

  kernel_mprotect(pid, slot & ~(kHfrPage - 1), kHfrPage,
                  PROT_READ | PROT_WRITE);

  return !pt_copyin(pid, &value, slot, sizeof(value));
}

uintptr_t map_hook(pid_t pid, const hfr_data &data) {
  const intptr_t stub = pt_mmap(pid, 0, 2 * kHfrPage, PROT_READ | PROT_WRITE,
                                MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);

  if (stub == -1 || !stub)
    return 0;

  std::vector<uint8_t> page(2 * kHfrPage, 0);

  memcpy(page.data(), hfr_stub, (size_t)(hfr_stub_end - hfr_stub));
  memcpy(page.data() + kHfrPage, &data, sizeof(data));

  if (!pt_copyin(pid, page.data(), stub, page.size()) &&
      !pt_mprotect(pid, stub, kHfrPage, PROT_READ) &&
      !kernel_mprotect(pid, stub, kHfrPage, PROT_READ | PROT_EXEC))
    return (uintptr_t)stub;

  pt_munmap(pid, stub, page.size());

  return 0;
}

bool place_hook(pid_t pid, const hfr_data &data, uintptr_t code,
                uintptr_t address) {
  std::vector<uint8_t> bytes(hfr_stub, hfr_stub_end);
  const int64_t shift = (int64_t)address - (int64_t)(code + kHfrPage);

  if (bytes.size() > kHfrCodeRoom)
    return false;

  for (const uint32_t *ref = hfr_stub_refs; ref < hfr_stub_refs_end; ++ref) {
    int32_t distance = 0;

    memcpy(&distance, &bytes[*ref], sizeof(distance));

    const int64_t moved = distance + shift;

    if (moved != (int32_t)moved)
      return false;

    distance = (int32_t)moved;
    memcpy(&bytes[*ref], &distance, sizeof(distance));
  }

  std::vector<uint8_t> written(bytes.size());

  return !kernel_proc_copyin(pid, &data, address, sizeof(data)) &&
         !kernel_proc_copyin(pid, bytes.data(), code, bytes.size()) &&
         !kernel_proc_copyout(pid, code, written.data(), written.size()) &&
         written == bytes;
}

struct flag_block {
  uint8_t code[72];
  uint64_t magic;
  uint32_t sites[kFlagCalls];
  uint32_t reserved;
};

static_assert(sizeof(flag_block) == 0x60, "fits the end of the last code page");

struct call_patch {
  uintptr_t site;
  uintptr_t from;
  uintptr_t to;
};

struct shellcore_image {
  pid_t pid = -1;
  uintptr_t base = 0;
  size_t text_start = 0, text_end = 0;
  std::vector<Elf64_Phdr> data;

  uintptr_t block() const {
    return base + ((text_end + kHfrPage - 1) & ~(kHfrPage - 1)) - sizeof(flag_block);
  }
};

struct app_info_function {
  size_t start = 0;
  uint32_t field = 0;
  std::vector<size_t> callers;
};

int32_t relative(const uint8_t *bytes) {
  int32_t value = 0;

  memcpy(&value, bytes, sizeof(value));

  return value;
}

template <typename F>
bool scan(const shellcore_image &image, size_t start, size_t end, size_t extra,
          F &&visit) {
  std::vector<uint8_t> bytes(kScanChunk + extra);

  for (size_t at = start; at < end; at += kScanChunk) {
    const size_t length = std::min(bytes.size(), end - at);

    if (kernel_proc_copyout(image.pid, image.base + at, bytes.data(), length))
      return false;

    visit(bytes.data(), at, std::min(kScanChunk, length), length);
  }

  return true;
}

bool open_shellcore(shellcore_image &image) {
  dynlib_obj_t module{};
  char path[PATH_MAX] = {};
  std::vector<Elf64_Phdr> phdrs;

  image.pid = find_proc_by_name("SceShellCore");

  if (image.pid <= 0 || kernel_dynlib_obj(image.pid, 0, &module) ||
      !module.mapbase ||
      (!self_program_headers(kShellCorePath, phdrs) &&
       (kernel_dynlib_path(image.pid, 0, path, sizeof(path)) ||
        !self_program_headers(path, phdrs))))
    return false;

  image.base = module.mapbase;

  for (const Elf64_Phdr &segment : phdrs) {
    if (segment.p_type == PT_LOAD && (segment.p_flags & PF_X)) {
      image.text_start = segment.p_vaddr;
      image.text_end = segment.p_vaddr + segment.p_memsz;
    } else if (segment.p_type == PT_LOAD && segment.p_filesz)
      image.data.push_back(segment);
  }

  return image.text_end > image.text_start && !image.data.empty();
}

std::vector<size_t> attribute_names(const shellcore_image &image) {
  std::vector<size_t> found;

  for (const Elf64_Phdr &segment : image.data)
    scan(image, segment.p_vaddr, segment.p_vaddr + segment.p_filesz,
         sizeof(kAttributeName),
         [&](const uint8_t *bytes, size_t at, size_t fresh, size_t length) {
           const std::string_view text((const char *)bytes, length);
           const std::string_view name(kAttributeName, sizeof(kAttributeName));

           for (size_t i = text.find(name); i < fresh;
                i = text.find(name, i + 1))
             found.push_back(at + i + 1);
         });

  return found;
}

bool contains(const uint8_t *bytes, size_t length, uint8_t first,
              uint8_t second) {
  for (size_t i = 0; i + 1 < length; ++i)
    if (bytes[i] == first && bytes[i + 1] == second)
      return true;

  return false;
}

uint32_t stored_field(const uint8_t *bytes, size_t length) {
  for (size_t i = 0; i + 8 <= length; ++i) {
    if (bytes[i] != 0x89)
      continue;

    const uint8_t mode = bytes[i + 1];

    if (mode == 0x84 && bytes[i + 2] == 0x24)
      return (uint32_t)relative(bytes + i + 3);

    if (mode >= 0x80 && mode <= 0x87 && mode != 0x84)
      return (uint32_t)relative(bytes + i + 2);
  }

  return 0;
}

bool read_function(const shellcore_image &image, size_t lea,
                   app_info_function &function) {
  static const uint8_t prologue[] = {0x55, 0x48, 0x89, 0xe5};
  const size_t before = std::min(lea - image.text_start, kFunctionReach);
  std::vector<uint8_t> bytes(before + kAfterLea);

  if (before < 24 || lea + kAfterLea > image.text_end ||
      kernel_proc_copyout(image.pid, image.base + lea - before, bytes.data(),
                          bytes.size()))
    return false;

  const uint8_t *here = bytes.data() + before;
  const uint8_t *call =
      (const uint8_t *)memchr(here + kLeaSize, 0xe8, 32 - kLeaSize);

  if (call && !contains(here - 12, (size_t)(call - here) + 12, 0x31, 0xc9) &&
      contains(here - 24, (size_t)(call - here) + 24, 0x31, 0xd2))
    function.field = stored_field(call + kCallSize, 60);

  if (function.field < 0x100 || function.field >= 0x1000)
    function.field = 0;

  for (size_t i = before - sizeof(prologue) + 1; i-- > 0;)
    if (!memcmp(bytes.data() + i, prologue, sizeof(prologue))) {
      function.start = lea - before + i;
      return true;
    }

  return false;
}

bool find_app_info_calls(const shellcore_image &image,
                         std::vector<size_t> &sites, uint32_t &field) {
  const std::vector<size_t> names = attribute_names(image);
  std::vector<app_info_function> functions;
  std::vector<size_t> uses;

  if (names.empty())
    return false;

  if (!scan(image, image.text_start, image.text_end, kLeaSize,
            [&](const uint8_t *bytes, size_t at, size_t fresh, size_t length) {
              for (size_t i = 0; i < fresh && i + kLeaSize <= length; ++i)
                if (bytes[i] == 0x48 && bytes[i + 1] == 0x8d &&
                    bytes[i + 2] == 0x35 &&
                    std::find(names.begin(), names.end(),
                              at + i + kLeaSize + relative(bytes + i + 3)) !=
                        names.end())
                  uses.push_back(at + i);
            }))
    return false;

  for (size_t use : uses) {
    app_info_function function;

    if (!read_function(image, use, function))
      continue;

    const auto known = std::find_if(
        functions.begin(), functions.end(),
        [&](const app_info_function &other) {
          return other.start == function.start;
        });

    if (known == functions.end())
      functions.push_back(std::move(function));
    else if (function.field)
      known->field = function.field;
  }

  if (functions.empty() ||
      !scan(image, image.text_start, image.text_end, kCallSize,
            [&](const uint8_t *bytes, size_t at, size_t fresh, size_t length) {
              for (size_t i = 0; i < fresh && i + kCallSize <= length; ++i) {
                if (bytes[i] != 0xe8)
                  continue;

                const size_t target =
                    at + i + kCallSize + relative(bytes + i + 1);

                for (app_info_function &function : functions)
                  if (function.start == target)
                    function.callers.push_back(at + i);
              }
            }))
    return false;

  int matches = 0;

  for (const app_info_function &function : functions)
    if (function.field && function.callers.size() == 1) {
      sites = {function.callers[0]};
      field = function.field;
      ++matches;
    }

  if (matches != 1)
    return false;

  const size_t first = sites[0];

  for (const app_info_function &function : functions)
    for (size_t caller : function.callers)
      if (caller > first && caller - first < kFlagCallReach)
        sites.push_back(caller);

  if (sites.size() > kFlagCalls)
    sites.resize(1);

  return true;
}

bool read_call(pid_t pid, uintptr_t address, uintptr_t &target) {
  uint8_t bytes[kCallSize];

  if (kernel_proc_copyout(pid, address, bytes, sizeof(bytes)) ||
      bytes[0] != 0xe8)
    return false;

  target = address + kCallSize + relative(bytes + 1);

  return true;
}

void encode_call(uint8_t *bytes, uintptr_t address, uintptr_t target) {
  const int32_t distance = (int32_t)(target - address - kCallSize);

  bytes[0] = 0xe8;
  memcpy(bytes + 1, &distance, sizeof(distance));
}

bool write_code(pid_t pid, uintptr_t address, const void *bytes,
                size_t length) {
  const uintptr_t page = address & ~(kHfrPage - 1);
  const size_t size =
      ((address + length + kHfrPage - 1) & ~(kHfrPage - 1)) - page;
  const int protection = kernel_get_vmem_protection(pid, page, size);
  std::vector<uint8_t> written(length);

  if (protection < 0 || !(protection & PROT_EXEC) ||
      kernel_mprotect(pid, page, size, PROT_READ | PROT_WRITE | PROT_EXEC))
    return false;

  const bool done = !pt_copyin(pid, bytes, address, length) &&
                    !pt_copyout(pid, address, written.data(), length) &&
                    !memcmp(written.data(), bytes, length);

  kernel_mprotect(pid, page, size, protection);

  return done;
}

bool write_call(pid_t pid, uintptr_t site, uintptr_t target) {
  uint8_t call[kCallSize];

  encode_call(call, site, target);

  return write_code(pid, site, call, sizeof(call));
}

bool write_attached(pid_t pid, const std::vector<call_patch> &patches,
                    uintptr_t address, const flag_block *block) {
  uintptr_t current = 0;
  bool done = true;

  if (pt_attach(pid)) {
    hen_log(WARN, "[120Hz] Could not attach to SceShellCore: %s",
            sce_error(errno).c_str());
    return false;
  }

  for (const call_patch &patch : patches)
    done = done && read_call(pid, patch.site, current) && current == patch.from;

  done = done && (!block || write_code(pid, address, block, sizeof(*block)));

  for (size_t i = 0; done && i < patches.size(); ++i) {
    done = write_call(pid, patches[i].site, patches[i].to);

    if (!done)
      for (size_t undo = i + 1; undo-- > 0;)
        write_call(pid, patches[undo].site, patches[undo].from);
  }

  if (pt_detach(pid, 0) && pt_detach(pid, 0))
    hen_log(ERROR, "[120Hz] Could not detach from SceShellCore: %s",
            sce_error(errno).c_str());

  return done;
}

size_t flag_entry(size_t index) {
  return index * (size_t)(hfr_flag_next - hfr_flag_stub);
}

size_t flag_call(size_t index) {
  return flag_entry(index) + (size_t)(hfr_flag_call - hfr_flag_stub);
}

bool set_flag_hook(bool on) {
  shellcore_image image;
  flag_block block{};
  uintptr_t target = 0;

  if (!open_shellcore(image)) {
    hen_log(WARN, "[120Hz] SceShellCore could not be read");
    return false;
  }

  const uintptr_t address = image.block();

  if (kernel_proc_copyout(image.pid, address, &block, sizeof(block))) {
    hen_log(WARN, "[120Hz] SceShellCore could not be read");
    return false;
  }

  std::vector<call_patch> patches;

  if (block.magic == kFlagMagic) {
    for (size_t i = 0; i < kFlagCalls; ++i) {
      const uintptr_t site = image.base + block.sites[i];
      const uintptr_t entry = address + flag_entry(i);
      const uintptr_t original = address + flag_call(i) + kCallSize +
                                 relative(block.code + flag_call(i) + 1);

      if (!block.sites[i])
        continue;

      if (!read_call(image.pid, site, target))
        return false;

      if (target == (on ? original : entry))
        patches.push_back({site, target, on ? entry : original});
    }

    return patches.empty() ||
           write_attached(image.pid, patches, address, nullptr);
  }

  if (!on)
    return true;

  static const flag_block empty{};
  std::vector<size_t> sites;
  uint32_t field = 0;

  if (memcmp(&block, &empty, sizeof(block))) {
    hen_log(WARN, "[120Hz] The room for the 120Hz flag in SceShellCore is "
                  "already in use");
    return false;
  }

  if (!find_app_info_calls(image, sites, field)) {
    hen_log(WARN, "[120Hz] SceShellCore's game information was not found");
    return false;
  }

  memcpy(block.code, hfr_flag_stub, (size_t)(hfr_flag_stub_end - hfr_flag_stub));
  memcpy(block.code + (hfr_flag_field - hfr_flag_stub), &field, sizeof(field));

  if (kernel_get_fw_version() >> 16 >= kFourArguments)
    block.code[hfr_flag_info - hfr_flag_stub] = kPushRcx;

  for (size_t i = 0; i < sites.size(); ++i) {
    const uintptr_t site = image.base + sites[i];

    if (!read_call(image.pid, site, target))
      return false;

    encode_call(block.code + flag_call(i), address + flag_call(i), target);
    block.sites[i] = (uint32_t)sites[i];
    patches.push_back({site, target, address + flag_entry(i)});
  }

  block.magic = kFlagMagic;

  hen_log(DEBUG, "[120Hz] SceShellCore calls %#x, %#x and %#x, flags at %#x, "
                 "hook at %#lx",
          block.sites[0], block.sites[1], block.sites[2], field,
          (unsigned long)(address - image.base));

  return write_attached(image.pid, patches, address, &block);
}

}

bool wants_120hz(const std::string &tid) {
  return (tid.starts_with("CUSA") || tid.starts_with("PPSA")) &&
         config_enabled("video.120hz");
}

void update_120hz_flag() {
  static bool applied = false;
  static int failures = 0;
  const bool wanted = config_enabled("video.120hz");

  if (wanted == applied || (wanted && failures >= kFlagAttempts))
    return;

  const bool done = set_flag_hook(wanted);

  hen_log(done ? INFO : WARN, "[120Hz] Games %s flagged for 120Hz%s",
          wanted ? "are" : "are no longer", done ? "" : ": failed");

  failures = done || !wanted ? 0 : failures + 1;
  applied = wanted && done;
}

void enable_120hz(const process_info &game, uintptr_t code, uintptr_t address) {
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

  const bool attached = !code;

  if (attached) {
    code = map_hook(pid, data);
    address = code + kHfrPage;
  } else if (!place_hook(pid, data, code, address))
    code = 0;

  if (!code) {
    hen_log(ERROR, "[120Hz] %s: could not write the hook", game.tid.c_str());
    return;
  }

  const uint64_t hooks[2] = {code,
                             code + (uint64_t)(hfr_stub_regbuf - hfr_stub)};
  int moved = 0, failed = 0;

  for (int i = 0; i < 2; ++i)
    for (uintptr_t slot : slots[i])
      write_slot(pid, slot, hooks[i], attached) ? ++moved : ++failed;

  hen_log(INFO,
          "[120Hz] %s: hooked %d import(s) of sceVideoOutOpen and "
          "sceVideoOutRegisterBuffers, %d failed",
          game.tid.c_str(), moved, failed);
  hen_log(DEBUG, "[120Hz] %s: hook at %#lx, %zu and %zu import slot(s)",
          game.tid.c_str(), (unsigned long)code, slots[0].size(),
          slots[1].size());

  if (!moved)
    return;

  pthread_t thread;
  hfr_watch *watch = new hfr_watch{pid, address, game.tid, {}};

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
    moved += write_slot(pid, slot, stub, true);

  hen_log(moved == slots[0].size() ? INFO : WARN,
          "[Resolution] %s: output above 1080p allowed, %zu of %zu import(s) "
          "hooked",
          tid, moved, slots[0].size());
}

#endif
