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

#include "ipc.h"
#include "log.h"
#include "system_includes.h"

#include "defs.h"
#include "funcs.h"
#include "helpers.h"
#include "utilities.h"

static constexpr unsigned kUpdatePromptLimit = 36000;

static uint32_t update_dialog;
static bool update_dialog_shown;
static unsigned update_dialog_frames;

void open_update_prompt(MonoObject *scene) {
  if (update_dialog)
    return;

  MonoObject *dialog = show_message_dialog(scene, "Update " NAME,
                                           update_prompt_text, "RELEASE",
                                           "NIGHTLY");

  if (!dialog) {
    send_update(UPDATE_RELEASE);
    return;
  }

  update_dialog = mono_gchandle_new(dialog, 0);
  update_dialog_shown = false;
  update_dialog_frames = 0;
}

void poll_update_prompt() {
  if (!update_dialog)
    return;

  const int choice =
      alert_dialog_choice(handle_target(update_dialog), update_dialog_shown);

  if (choice == -1 && ++update_dialog_frames < kUpdatePromptLimit)
    return;

  release_handle(&update_dialog);

  if (choice == 0)
    send_update(UPDATE_RELEASE);
  else if (choice == 1)
    send_update(UPDATE_NIGHTLY);
}
