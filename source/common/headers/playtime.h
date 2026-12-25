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

#include <map>
#include <stdint.h>
#include <string>

struct play_record {
  uint64_t seconds = 0;
  uint32_t sessions = 0;
  int64_t last = 0;
};

bool played_title(const std::string &id);
std::map<std::string, play_record> load_play_time();
bool save_play_time(const std::map<std::string, play_record> &records);
std::string play_time_text(uint64_t seconds);
