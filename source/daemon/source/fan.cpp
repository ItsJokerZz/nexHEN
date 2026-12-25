/*
Copyright (C) 2025 etaHEN / LightningMods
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

/* The /dev/icc_fan interface comes from drakmor's fan_target (PS5) and
 * Scene-Collective/ps4-fan-threshold (PS4). */

#include "config.h"
#include "daemon.h"
#include "errors.h"
#include "globals.h"
#include "log.h"
#include "system.h"
#include "system_includes.h"

#include <sys/ioctl.h>
#include <time.h>

#ifdef __ORBIS__
#define FAN_OPEN_FLAGS O_RDONLY
#endif

#ifdef __PROSPERO__
#define FAN_OPEN_FLAGS 0x10002
#endif

#define FAN_GET_AUTOSERVO 0xC01C8F08UL
#define FAN_SET_AUTOSERVO 0xC01C8F07UL
#define FAN_CONFIG_SIZE 28
#define FAN_TARGET_BYTE 5
#define FAN_POLL_SECONDS 2
#define FAN_VERIFY_TRIES 10
#define FAN_VERIFY_WAIT 50000

static bool valid_target(unsigned value) {
  return value >= FAN_TARGET_MIN && value <= FAN_TARGET_MAX;
}

static bool write_target(int fd, const uint8_t *current, unsigned target,
                         std::string &error) {
  uint8_t request[FAN_CONFIG_SIZE], verified[FAN_CONFIG_SIZE]{};

  memcpy(request, current, sizeof(request));
  request[FAN_TARGET_BYTE] = (uint8_t)target;

  if (ioctl(fd, FAN_SET_AUTOSERVO, request)) {
    error = "The fan controller refused " + std::to_string(target) +
            " C: " + sce_error(errno);
    return false;
  }

  for (int attempt = 0; attempt < FAN_VERIFY_TRIES; ++attempt) {
    if (attempt)
      usleep(FAN_VERIFY_WAIT);

    if (!ioctl(fd, FAN_GET_AUTOSERVO, verified) &&
        verified[FAN_TARGET_BYTE] == target)
      return true;
  }

  error = "The fan controller kept " +
          std::to_string(verified[FAN_TARGET_BYTE]) + " C instead of " +
          std::to_string(target) + " C";

  return false;
}

static bool control(int requested, unsigned &target, unsigned &stock,
                    std::string &error) {
  config_map settings = read_config();

  int fd = open("/dev/icc_fan", FAN_OPEN_FLAGS);

  if (fd < 0) {
    error = "Cannot open fan controller: " + sce_error(errno);
    return false;
  }

  uint8_t current[FAN_CONFIG_SIZE]{};

  if (ioctl(fd, FAN_GET_AUTOSERVO, current) ||
      !valid_target(current[FAN_TARGET_BYTE])) {
    error = "Cannot read a valid fan temperature target";
    close(fd);
    return false;
  }

  stock = FAN_TARGET_STOCK;

  if ((unsigned)config_number(settings, "fan.stock", 0) != stock &&
      !set_config_int("fan.stock", stock)) {
    error = "Cannot save the original fan target";
    close(fd);
    return false;
  }

  static unsigned applied;
  unsigned saved = (unsigned)config_number(settings, "fan.target", 0);
  unsigned live = current[FAN_TARGET_BYTE];
  bool outside =
      requested < 0 && applied && live != applied && live != FAN_TARGET_STOCK;

  target = requested >= 0        ? (unsigned)requested
           : outside             ? live
           : valid_target(saved) ? saved
                                 : live;

  if (outside)
    hen_log(INFO, "[Fan] Something else set the fan target to %u C, keeping it",
            live);

  bool changed = current[FAN_TARGET_BYTE] != target;

  std::string ignored;

  if (changed && !write_target(fd, current, target, error)) {
    if (!write_target(fd, current, current[FAN_TARGET_BYTE], ignored))
      error += "; previous target could not be restored";

    close(fd);

    return false;
  }

  if (saved != target && !set_config_int("fan.target", target)) {
    error = "Cannot save fan target to config.ini";

    if (changed &&
        !write_target(fd, current, current[FAN_TARGET_BYTE], ignored))
      error += "; previous target could not be restored";

    close(fd);

    return false;
  }

  applied = target;
  close(fd);

  return true;
}

static bool read_fan_setting(bool original, unsigned &value,
                             std::string &error) {
  unsigned target, stock;

  if (!control(-1, target, stock, error))
    return false;

  value = original ? stock : target;

  return true;
}

bool set_fan_target(unsigned requested, std::string &error) {
  if (!valid_target(requested)) {
    error = "Fan target must be " + std::to_string(FAN_TARGET_MIN) + "-" +
            std::to_string(FAN_TARGET_MAX) + " C";
    return false;
  }

  unsigned target, stock;

  if (control((int)requested, target, stock, error))
    return true;

  hen_log(FAIL, "[Fan] %s", error.c_str());
  notify("%s", error.c_str());

  return false;
}

void update_fan_control() {
  static time_t next;
  static std::string reported;

  timespec now{};

  clock_gettime(CLOCK_MONOTONIC, &now);

  if (now.tv_sec < next)
    return;

  next = now.tv_sec + FAN_POLL_SECONDS;

  unsigned target;
  std::string error;

  if (!read_fan_setting(false, target, error) && error != reported)
    hen_log(INFO, "[Fan] %s", error.c_str());

  reported = error;
}
