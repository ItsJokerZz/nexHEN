/*
Copyright (C) 2025 John Törnblom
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

#include <stddef.h>
#include <stdint.h>

#include "xz_unpack.h"

#include "packed_elf.c"
#include "packed_loader.c"

#define STREAM_DICT 0x400000
#define STREAM_CHUNK 0x10000
#define SCRATCH_SIZE (STREAM_DICT + 0x80000)
#define LOADER_ATTEMPTS 100

#define ELFX_SYS_write 4
#define ELFX_SYS_open 5
#define ELFX_SYS_close 6
#define ELFX_SYS_unlink 10
#define ELFX_SYS_rename 128
#define ELFX_SYS_socket 97
#define ELFX_SYS_connect 98
#define ELFX_SYS_sendto 133
#define ELFX_SYS_shutdown 134
#define ELFX_SYS_nanosleep 240
#define ELFX_ELFLDR_PORT 9021
#define ELFX_O_WRONLY 0x0001
#define ELFX_O_CREAT 0x0200
#define ELFX_O_TRUNC 0x0400
#define ELFX_SAVE_PATH "/data/payload.bin"
#define ELFX_SAVE_TEMP "/data/payload.bin.tmp"
#define ELFX_SAVE_CHUNK 0x10000

__attribute__((used, retain)) static const char platform_marker[] =
    "\"platform\":\"" PLATFORM_NAME "\",\"version\":\"" HEN_VERSION
    "\",\"build\":\"" HEN_BUILD "\"";

static unsigned char *arena;
static unsigned long arena_size;
static unsigned long arena_used;

void *memcpy(void *dest, const void *src, size_t size) {
  void *result = dest;

  __asm__ __volatile__("rep movsb"
                       : "+D"(dest), "+S"(src), "+c"(size)
                       :
                       : "memory");

  return result;
}

void *memmove(void *dest, const void *src, size_t size) {
  unsigned char *to = dest;
  const unsigned char *from = src;

  if (!size || to == from)
    return dest;

  if (to < from || to >= from + size)
    return memcpy(dest, src, size);

  to += size - 1;
  from += size - 1;

  __asm__ __volatile__("std\n\trep movsb\n\tcld"
                       : "+D"(to), "+S"(from), "+c"(size)
                       :
                       : "memory", "cc");

  return dest;
}

void *memset(void *dest, int value, size_t size) {
  void *result = dest;

  __asm__ __volatile__("rep stosb"
                       : "+D"(dest), "+c"(size)
                       : "a"(value)
                       : "memory");

  return result;
}

int memcmp(const void *a, const void *b, size_t size) {
  const unsigned char *left = a;
  const unsigned char *right = b;

  for (size_t i = 0; i < size; i++)
    if (left[i] != right[i])
      return left[i] - right[i];

  return 0;
}

void *malloc(size_t size) {
  size = (size + 15) & ~(size_t)15;

  if (!arena || arena_used + size > arena_size)
    return NULL;

  void *result = arena + arena_used;

  arena_used += size;

  return result;
}

void free(void *ptr) { (void)ptr; }

#include "elf_exec.h"

static void klog_value(const char *label, unsigned long value) {
  static const char digits[] = "0123456789abcdef";
  char line[96];
  unsigned long length = 0;
  int shift = 60;

  while (label[length] && length < 64) {
    line[length] = label[length];
    length++;
  }

  line[length++] = '0';
  line[length++] = 'x';

  while (shift > 0 && !((value >> shift) & 15))
    shift -= 4;

  for (; shift >= 0; shift -= 4)
    line[length++] = digits[(value >> shift) & 15];

  line[length++] = '\n';
  line[length] = 0;

  elfx_klog(line);
}

struct elfx_sockaddr_in {
  unsigned char length;
  unsigned char family;
  unsigned short port;
  unsigned int address;
  unsigned char zero[8];
};

static void elfx_sleep_ms(long ms) {
  long timespec[2] = {ms / 1000, (ms % 1000) * 1000000};

  elfx_sys(ELFX_SYS_nanosleep, (long)timespec, 0, 0, 0, 0, 0);
}

static long elfx_connect_loader(void) {
  struct elfx_sockaddr_in address = {0};
  long fd = elfx_sys(ELFX_SYS_socket, 2, 1, 0, 0, 0, 0);

  if (fd < 0)
    return fd;

  address.length = sizeof(address);
  address.family = 2;
  address.port =
      (unsigned short)((ELFX_ELFLDR_PORT << 8) | (ELFX_ELFLDR_PORT >> 8));
  address.address = 0x0100007f;

  if (elfx_sys(ELFX_SYS_connect, fd, (long)&address, sizeof(address), 0, 0, 0) <
      0) {
    elfx_sys(ELFX_SYS_close, fd, 0, 0, 0, 0, 0);
    return -1;
  }

  return fd;
}

static int send_all(long fd, const unsigned char *data, unsigned long size) {
  unsigned long sent = 0;

  while (sent < size) {
    long count = elfx_sys(ELFX_SYS_sendto, fd, (long)(data + sent), size - sent,
                          0, 0, 0);

    if (count <= 0)
      return -1;

    sent += (unsigned long)count;
  }

  return 0;
}

static const char stub_flag[] = "NEXHEN_STUB_LOADER=0";

static unsigned long flag_advance(unsigned long matched, unsigned char c) {
  for (unsigned long k = matched + 1; k > 0; k--) {
    if ((unsigned char)stub_flag[k - 1] == c &&
        !memcmp(stub_flag, stub_flag + matched + 1 - k, k - 1))
      return k;
  }

  return 0;
}

static int stream_elf(long fd, int stub_loader) {
  const unsigned long flag_length = sizeof(stub_flag) - 1;
  unsigned long total = 0;
  unsigned long matched = 0;
  int marked = !stub_loader;
  int failed = 0;
  struct xz_buf buf;
  struct xz_dec *dec;
  unsigned char *chunk;
  enum xz_ret ret;

  arena_used = 0;
  xz_crc32_init();
  dec = xz_dec_init(XZ_PREALLOC, STREAM_DICT);
  chunk = malloc(STREAM_CHUNK);

  if (!dec || !chunk) {
    elfx_klog(STUB_TAG "cannot set up the stream decoder\n");
    elfx_sys(ELFX_SYS_close, fd, 0, 0, 0, 0, 0);
    return -1;
  }

  buf.in = packed_elf;
  buf.in_pos = 0;
  buf.in_size = packed_elf_size;
  buf.out = chunk;
  buf.out_size = STREAM_CHUNK;

  do {
    buf.out_pos = 0;
    ret = xz_dec_run(dec, &buf);

    for (unsigned long i = 0; !marked && i < buf.out_pos; i++) {
      matched = flag_advance(matched, chunk[i]);

      if (matched == flag_length) {
        chunk[i] = '1';
        marked = 1;
      }
    }

    if (send_all(fd, chunk, buf.out_pos)) {
      failed = 1;
      break;
    }

    total += buf.out_pos;
  } while (ret == XZ_OK);

  xz_dec_end(dec);
  elfx_sys(ELFX_SYS_shutdown, fd, 1, 0, 0, 0, 0);
  elfx_sys(ELFX_SYS_close, fd, 0, 0, 0, 0, 0);

  if (failed) {
    klog_value(STUB_TAG "elfldr send failed, bytes sent ", total);
    return -1;
  }

  if (ret != XZ_STREAM_END) {
    klog_value(STUB_TAG "unpack failed, code ", (unsigned int)ret);
    return (int)ret;
  }

  if (!marked)
    elfx_klog(STUB_TAG "loader flag not found in the image\n");

  if (total != unpacked_elf_size) {
    klog_value(STUB_TAG "unpacked size mismatch ", total);
    return -2;
  }

  return 0;
}

static long start_loader(void) {
  unsigned long size = ELFX_ROUND_PG(unpacked_loader_size);
  unsigned char *loader = elfx_map(size, ELFX_PROT_READ | ELFX_PROT_WRITE);
  int result;
  long fd = -1;

  elfx_klog(STUB_TAG "no loader on port 9021, starting one\n");

  if (!loader) {
    elfx_klog(STUB_TAG "cannot map the loader buffer\n");
    return -1;
  }

  arena_used = 0;
  result =
      unpack(packed_loader, packed_loader_size, loader, unpacked_loader_size);

  if (result) {
    klog_value(STUB_TAG "loader unpack failed, code ", (unsigned int)result);
  } else {
    result = elfx_exec(loader);

    if (result)
      klog_value(STUB_TAG "loader returned ", (unsigned int)result);
  }

  elfx_sys(ELFX_SYS_munmap, (long)loader, (long)size, 0, 0, 0, 0);

  if (result)
    return -1;

  for (int attempt = 0; attempt < LOADER_ATTEMPTS && fd < 0; attempt++) {
    fd = elfx_connect_loader();

    if (fd < 0)
      elfx_sleep_ms(100);
  }

  return fd;
}

extern const unsigned char __bin_end[];

int _start(void);

static long elfx_write_file(const char *path, const unsigned char *data,
                            unsigned long size, unsigned char *buffer) {
  unsigned long written = 0;
  long fd =
      elfx_sys(ELFX_SYS_open, (long)path,
               ELFX_O_WRONLY | ELFX_O_CREAT | ELFX_O_TRUNC, 0777, 0, 0, 0);

  if (fd < 0)
    return fd;

  while (written < size) {
    unsigned long chunk = size - written;
    unsigned long done = 0;

    if (chunk > ELFX_SAVE_CHUNK)
      chunk = ELFX_SAVE_CHUNK;

    memcpy(buffer, data + written, chunk);

    while (done < chunk) {
      long count = elfx_sys(ELFX_SYS_write, fd, (long)(buffer + done),
                            chunk - done, 0, 0, 0);

      if (count <= 0) {
        elfx_sys(ELFX_SYS_close, fd, 0, 0, 0, 0, 0);

        return count ? count : -5;
      }

      done += (unsigned long)count;
    }

    written += chunk;
  }

  elfx_sys(ELFX_SYS_close, fd, 0, 0, 0, 0, 0);

  return 0;
}

static void elfx_save_image(void) {
  const unsigned char *image = (const unsigned char *)_start;
  unsigned long size = (unsigned long)(__bin_end - image);
  unsigned char *buffer =
      elfx_map(ELFX_SAVE_CHUNK, ELFX_PROT_READ | ELFX_PROT_WRITE);
  long result;

  if (!buffer) {
    elfx_klog(STUB_TAG "cannot map a buffer to save the image\n");

    return;
  }

  result = elfx_write_file(ELFX_SAVE_TEMP, image, size, buffer);

  if (!result)
    result = elfx_sys(ELFX_SYS_rename, (long)ELFX_SAVE_TEMP,
                      (long)ELFX_SAVE_PATH, 0, 0, 0, 0);

  elfx_sys(ELFX_SYS_munmap, (long)buffer, ELFX_SAVE_CHUNK, 0, 0, 0, 0);

  if (result < 0) {
    elfx_sys(ELFX_SYS_unlink, (long)ELFX_SAVE_TEMP, 0, 0, 0, 0, 0);
    klog_value(STUB_TAG "the image was not saved, errno ",
               (unsigned long)-result);
  }
}

__attribute__((section(".text._start"))) int _start(void) {
  unsigned char *scratch;
  int stub_loader = 0;
  int result = -1;
  long fd;

  scratch = elfx_map(SCRATCH_SIZE, ELFX_PROT_READ | ELFX_PROT_WRITE);

  if (!scratch) {
    elfx_klog(STUB_TAG "cannot map the unpack buffers\n");
    elfx_save_image();
    return -3;
  }

  arena = scratch;
  arena_size = SCRATCH_SIZE;
  arena_used = 0;

  fd = elfx_connect_loader();

  if (fd < 0) {
    fd = start_loader();
    stub_loader = fd >= 0;
  }

  if (fd < 0) {
    elfx_klog(STUB_TAG "cannot reach the ELF loader on port 9021\n");
  } else {
    result = stream_elf(fd, stub_loader);

    if (!result)
      elfx_klog(STUB_TAG "handed to the loader\n");
  }

  elfx_sys(ELFX_SYS_munmap, (long)scratch, SCRATCH_SIZE, 0, 0, 0, 0);
  elfx_save_image();

  return result;
}
