<!--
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
-->

# Changelog

Every release of nexHEN, newest first. Changes apply to both consoles unless marked **PS4** or **PS5**.

## Unreleased

### Language

- nexHEN is now translatable, and comes in Arabic (العربية) as well as English.
- **Configuration → Language**: Auto (System Language), English or Arabic. Auto follows the console's language and uses English when it isn't supported.
- On first start the language choice is shown at the top of the toolbox, and the welcome notification says which language is in use.

## v1.05

Itemzflow now works on PS5, folders on PS5 are far more reliable, and packages no longer need a `pkgs` folder on your drive.

### Apps

- **PS5:** Itemzflow now works with nexHEN, including its game dumper.

### Folders (PS5)

- Opening a running game again from a folder no longer closes it.
- A running game's Play button inside a folder now reads "Close Game" (or "Close Media") on newer firmware.
- Pressing the PS button to go home now selects the folder that holds the running game.
- In the Game Library, a folder's button now reads "Open" and opens the folder, instead of failing with "Can't start the game or app."
- Folders whose games aren't on the home row can be renamed, edited and deleted again.
- If the keyboard doesn't open when you name a new folder, nexHEN asks again.
- A new folder now appears on the home screen only after you name it, with its name already set, instead of showing as "Folder 1" first.
- Folder icons now show for games on an external drive.
- The hidden Installed tab inside a folder can no longer be selected by accident.

### Home screen

- **PS5:** The home screen no longer stays blank after nexHEN loads on newer firmware.
- **PS5:** Creating or deleting a folder no longer leaves the home screen grey until you press Circle.
- **PS5:** Circle on the home screen selects the leftmost tile again, not the second one.
- **PS4:** With Title IDs on, each tile's title ID and version sit below the tile on a dark backing, as on PS5, and stay below the selected tile's Start bar while scrolling.
- **PS4:** New toolbox setting, Hide PSN Tiles on Home Screen, removes What's New, PlayStation Store and Live from PlayStation from the home row, Friends, Events, Messages and Party from the top bar, the "Sign in to PlayStation Network" message, Friends, Online Status, Broadcast, Party and Share Play from the quick menu, the account section and Purchased from the Library, and System Software Update, Notifications When Friends Go Online, Saved Data in Online Storage, Auto-Upload and Transfer Data from Another PS4 from Settings. Off by default.
- **PS4:** Delete Update is now the last entry in a game's Options menu.

### Packages

- Packages in the root of a USB or external drive now show up, not just those in its `pkgs` folder. Each drive's page in the Package Installer lists both.
- **PS4:** A failed install now clears its entry from the system Downloads list, so retrying the same package no longer fails with error 0x80990086.
- **PS4:** If a package is still stuck in the system Downloads list from an earlier attempt, the installer removes that entry and tries again instead of failing with 0x80990086.

### Payloads

- **PS5:** Payloads installed with Payload Manager now show up under Installed Payloads, and can be started, stopped and loaded at startup like any other payload.

### Plugins

- Fixed plugins copied with another FTP client or file manager being refused with 0x8002000d. The system only loads a module that has execute permission, so nexHEN now adds it before loading.

### Cheats

- Cheat Source is now on both consoles, with OnionHEN's cheats (the HEN Cheats Collection) as a third choice beside etaHEN and GoldHEN.
- **PS4:** Cheat downloads skip PS5 titles. The PS5 downloads cheats for both consoles.
- **PS4:** Cheats already in GoldHEN's `/data/GoldHEN/cheats` folder are used too, so they don't need downloading again.
- **PS4:** Fixed cheat and update downloads failing from every source when the system's network libraries were not set up for nexHEN.

### Overlay

- **PS4:** The FPS counter now works on every supported firmware, not just 11.00.
- When the FPS counter shows no reading, the logs now say why: the game and overlay settings seen, the step that failed, and the first reading.

### Updates

- Update nexHEN now downloads from the official nexHEN releases instead of the testing repository.
- nexHEN checks for a new release once per boot and shows a notification when one is out, so you can update from the toolbox.

## v1.00

- First public release.
