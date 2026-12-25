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

#pragma once

#include "config.h"
#include "defs.h"
#include "errors.h"
#include "funcs.h"
#include "log.h"
#include "overlay.h"
#include "process.h"
#include "sdk_defs.h"
#include "shellui.h"
#include "shellui_hooks.h"
#include "system_includes.h"
#include "utilities.h"
#include <time.h>

namespace overlay_detail {

inline constexpr size_t kReadingSize = 64;

inline constexpr unsigned kFanDutyFull = 1024;

struct CpuLoad {
  int threads;
  bool measured;
  float average;
};

bool fan_duty(unsigned &duty);

bool soc_temperature(int &celsius);

int running_app();

bool fps_reading(int app, float &fps);
bool fps_headset(int app);

int game_vm();

int game_memory_mb(int pid);
void write_memory(char *text, int vm, int type, unsigned choice, int game_mb);

bool cpu_load(CpuLoad &load);

inline bool cpu_temperature(int &celsius) {
#ifdef __ORBIS__
  if (!api->cpu_temperature)
    return false;

  int result = api->cpu_temperature(&celsius);
#endif
#ifdef __PROSPERO__
  int result = sceKernelGetCpuTemperature(&celsius);
#endif
  static bool reported = false;

  if (result && !reported) {
    reported = true;
    hen_log(WARN, "[Overlay] sceKernelGetCpuTemperature failed: %s",
            sce_error(result).c_str());
  }

  return result == 0;
}

#ifdef __ORBIS__
inline const char *fps_placeholder() { return "N/A"; }
#endif

#ifdef __PROSPERO__
inline const char *fps_placeholder() {
  static unsigned step = 0;
  static const char *const frames[] = {"LOADING.", "LOADING..", "LOADING..."};

  return frames[step++ % 3];
}
#endif

inline void write_degrees(char *text, int celsius, bool fahrenheit) {
  snprintf(text, kReadingSize, "%d °%c",
           fahrenheit ? celsius * 9 / 5 + 32 : celsius, fahrenheit ? 'F' : 'C');
}

inline void write_runtime(char *text, unsigned long seconds) {
  if (seconds >= 3600)
    snprintf(text, kReadingSize, "%02lu:%02lu:%02lu", seconds / 3600,
             seconds / 60 % 60, seconds % 60);
  else
    snprintf(text, kReadingSize, "%02lu:%02lu", seconds / 60, seconds % 60);
}

}
