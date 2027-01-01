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

# nexHEN files

Everything nexHEN keeps is in `/data/nexHEN/`. The toolbox writes these files for you, so you never have to touch them. Edit them by hand over FTP only if you want to; a missing file is created again with its defaults.

- [Folder layout](#folder-layout)
- [Where nexHEN looks for files](#where-nexhen-looks-for-files)
- [config.ini](#configini)
- [payloads.ini](#payloadsini)
- [plugins.ini](#pluginsini)
- [folders.json](#foldersjson-ps5)
- [title_names.json](#title_namesjson)

## Folder layout

```text
nexHEN/
├── config.ini      every toolbox setting
├── payloads.ini    payload order and autoload
├── plugins.ini     plugin rules per title
├── folders.json    home folders (PS5)
├── title_names.json  renamed games
├── playtime.dat    play time per game, kept by nexHEN
├── payloads/       your payloads
├── plugins/        your plugins
├── pkgs/           packages for the installer
├── cheats/         downloaded cheats, in a folder per source such as GoldHEN/
└── patches/        downloaded game patches, in a folder per source such as illusionyy/
```

## Where nexHEN looks for files

Payloads, plugins, packages, cheats and patches are found in several places, so files kept for another HEN or app, or on a USB drive, work where they are. For each kind, nexHEN searches these folders in order, where `<kind>` is the folder name in the table:

1. nexHEN's own folder, `/data/nexHEN/<kind>`
2. `/data/<kind>`
3. the `<kind>` folder of any HEN or app in `/data`, such as `/data/GoldHEN/<kind>`, `/data/etaHEN/<kind>` or `/data/pldmgr/<kind>`
4. `/mnt/usb#/<kind>` and `/mnt/ext#/<kind>` on each drive

| Kind | Folder name | Files |
| --- | --- | --- |
| Payloads | `payloads`, including two levels of folders inside | PS4: `.elf`, `.self`, `.bin` · PS5: `.elf`, `.self` |
| Plugins | `plugins` | `.prx`, `.sprx`, `.elf`, `.self` |
| Packages | `pkgs`, plus the root of each drive and the disc (`/mnt/disc`) | `.pkg` |
| Cheats | `cheats`, including the folders inside it | `.json`, `.shn`, `.mc4` |
| Game patches | `patches`, including the folders inside it | `.xml`, `.json`, `.yml`, named by title ID or by game |

"Each drive" means `/mnt/usb0` to `/mnt/usb7` and `/mnt/ext0` to `/mnt/ext7`. Packages are the only files read from the root of a drive. Each drive gets its own page in the Package Installer, listing packages from its root and its `pkgs` folder, and so does each HEN's or app's `pkgs` folder in `/data`. `eboot.bin` is never listed as a payload, and neither is nexHEN's own `payload.bin`; any other `payload.bin` is.

SELF payloads are handed to the ELF Loader as they are, so it must be on to start them. **PS4:** an ELF that needs no system libraries, such as one built with [PS4-Kernel-SDK](https://github.com/Prefixmodz/PS4-Kernel-SDK), is run like a BIN payload, with its pointers fixed up for wherever it is loaded. A plugin is loaded by what is inside the file, whatever its extension: a PRX, SPRX or SELF module is loaded by the game, and an unsigned module is signed as a fake SELF for firmware 3.50 first. A plain ELF, such as one built with the payload SDK or [PS4-CleanELF](https://github.com/iprintln/PS4-CleanELF), is started inside the game and stays loaded until it closes.

On PS5, payloads installed with [Payload Manager](https://github.com/itsPLK/ps5-payload-manager) are found this way too, in `/data/pldmgr/payloads`. A payload is known by its file name, so a file in an earlier folder wins over a copy with the same name. Loading one at startup in nexHEN is separate from Payload Manager's own autoload; turn on only one of them for each payload, or it starts twice.

## config.ini

Lines starting with `;` or `#` are comments. Values are `true`, `false` or whole numbers. When a setting changes, the toolbox rewrites the file and keeps only the comment lines that come with it.

### [services]

Each service starts with nexHEN when it is `true`.

| Key | Service | Default |
| --- | --- | --- |
| `elfldr` | ELF Loader | `true` |
| `binsrv` | BIN Loader (PS4) | `true` |
| `ftpsrv` | FTP Server | `true` |
| `klogsrv` | Kernel Log Server | `true` |
| `websrv` | Web Server | `false` |
| `shsrv` | Shell Server | `false` |
| `gdbsrv` | Debug Server | `false` |
| `rpcsrv` | Discord RPC Server | `false` |

### [overlay]

| Key | Toolbox option | Default |
| --- | --- | --- |
| `enable` | Show Overlay | `false` |
| `fps` | FPS | `false` |
| `frame_time` | Frame Time | `true` |
| `fps_min` | Lowest FPS | `true` |
| `fps_average` | Average FPS | `true` |
| `uptime` | Console Uptime | `true` |
| `runtime` | Play Time | `false` |
| `cpu_freq` | CPU Frequency | `false` |
| `cpu_average` | CPU Usage | `false` |
| `threads` | Thread Count | `false` |
| `ram`, `vram` | RAM Usage, VRAM Usage | `false` |
| `ram_size`, `vram_size` | Used / total in RAM Usage, VRAM Usage | `true` |
| `ram_percent`, `vram_percent` | Percentage in RAM Usage, VRAM Usage | `true` |
| `ip` | IP Address | `false` |
| `fan` | Fan Speed | `false` |
| `background` | Background | `false` |

The three RAM keys together pick what the toolbox calls RAM Usage (VRAM works the same way):

| `ram` | `ram_size` | `ram_percent` | RAM Usage |
| --- | --- | --- | --- |
| `false` | any | any | Off |
| `true` | `true` | `false` | Used / Total |
| `true` | `true` | `true` | Used / Total (%) |
| `true` | `false` | `true` | Percentage |
| `true` | `false` | `false` | Used |

### [overlay.colors]

Whole numbers from 0 to 255; `background.a` is the background opacity from 0 to 100.

| Keys | Toolbox option | Default |
| --- | --- | --- |
| `label.r`, `label.g`, `label.b` | Label Red / Green / Blue | 255, 0, 255 (magenta) |
| `value.r`, `value.g`, `value.b` | Value Red / Green / Blue | 255, 255, 255 (white) |
| `background.r`, `background.g`, `background.b`, `background.a` | Background Red / Green / Blue, Background Opacity | 0, 0, 0, 55 |

### [overlay.temperatures]

| Key | Toolbox option | Default |
| --- | --- | --- |
| `cpu` | CPU in Temperatures | `false` |
| `soc` | SoC in Temperatures | `false` |
| `fahrenheit` | Use Fahrenheit | `false` |

### [overlay.position]

| `bottom` | `center` | `right` | Position |
| --- | --- | --- | --- |
| `false` | `false` | `false` | Top Left (default) |
| `false` | `true` | `false` | Top Center |
| `false` | `false` | `true` | Top Right |
| `true` | `false` | `false` | Bottom Left |
| `true` | `true` | `false` | Bottom Center |
| `true` | `false` | `true` | Bottom Right |

### [overlay.layout]

| Key | Meaning | Default |
| --- | --- | --- |
| `order` | Display Order, stored as a number; set it from the toolbox | `0` |
| `text_size` | `0` Small, `1` Medium, `2` Large | `1` |

### [general]

| Key | Meaning | Default |
| --- | --- | --- |
| `fan.target` | Fan Target in °C, 45 to 95 on PS4 and 50 to 95 on PS5; `0` keeps the console's own. A target another app sets is kept and saved here | `0` |
| `fan.stock` | The console's own target, saved by nexHEN for Reset Fan Target | `0` |
| `mounts.external` | Mount USB and External Drives | `false` |
| `disc.close_player` | Close Disc Player on Load | `false` |
| `disc.eject` | Eject Disc on Load | `false` |
| `pkg.delete_after` | Not in the toolbox: delete packages after they install | `false` |
| `pkg.overwrite` | Overwrite Installed Packages (PS4) | `false` |
| `cheats.source` | Cheat Source: `0` etaHEN, `1` GoldHEN, `2` TeeKay87, `3` shadPS4 | PS4 `1`, PS5 `0` |
| `patches.source` | Patch Source: `0` illusionyy, `1` shadPS4, `2` NEO Enabler (PS5 only) | `0` |
| `datetime.source` | Update Source: `0` Google, `1` Fake Date, `2` NTP Pool, `3` Cloudflare, `4` Alibaba | `0` |
| `datetime.auto` | Update Automatically, at every load and after rest mode: `0` Off, `1` On | `0` |
| `video.120hz` | 120Hz for Games, PS5 only: covers PS4 and PS5 games | `false` |
| `memory.ps4_games` | Extra Memory for PS4 Games, PS5 only: gives a PS4 game all the extra direct memory the kernel allows, and more flexible memory, when it starts | `false` |
| `power.skip_rest` | Turn Off Instead of Rest Mode | `false` |

### [general.debug]

| Key | Meaning | Default |
| --- | --- | --- |
| `menu` | Debug Menu: `0` Off, `1` Mini Menu, `2` Full Menu | `2` |
| `warned` | `1` once the Debug Settings warning has been shown | `0` |
| `inject_shellui` | Load into ShellUI: `false` leaves ShellUI stock from the next load, without the toolbox | `true` |
| `load_latest` | Not in the toolbox: boot a newer downloaded update (`latest.elf`) instead of the build you send; `false` boots the build you send | `true` |
| `log_regmgr` | Log Registry Reads, PS5 only: log registry reads to the kernel log; turned off each time nexHEN loads | `false` |
| `debug_notis` | Debug Notifications, PS5 only: `false` hides the "Debug:" notifications payloads send, from the start of every load, and writes them to the ShellUI log | `true` |
| `debug_logs` | Debug Logs: writes detailed debug lines to the logs; turn it off to keep the logs short | `true` |
| `nightly` | Nightly Builds: updates and the update check use the latest build of the nightly branch instead of the latest release; set by the choice in **Update nexHEN** | `false` |
| `auto_update` | Auto Update: the first time nexHEN loads after a boot, a newer build of the chosen channel is downloaded and installed; `false` only shows a notification | `true` |
| `update_kstuff` | Keep kstuff Updated, PS5 only: turning it on downloads the newest [kstuff-ng](https://github.com/EchoStretch/kstuff-ng) build, and the first load after every boot downloads a newer one if there is one; a downloaded build is used from the next restart. `false` uses your own `assets/services/kstuff.elf`, or the built-in kstuff without one | `false` |
| `no_rest` | Disable Rest Mode Support: when the console wakes from rest, nexHEN unloads; ShellUI is left stock and the daemon exits | `false` |

### [general.home_screen]

| Key | Meaning | Default |
| --- | --- | --- |
| `show_title_ids` | Show Title IDs on Home Screen | PS4 `true`, PS5 `false` |
| `dev_panel` | Console Info Overlay | PS4 `true`, PS5 `false` |
| `hide_psn_tiles` | Hide PSN Tiles on Home Screen | `false` |
| `quick_menu_slot` | Not in the toolbox, PS5 only: slot of the toolbox entry in the quick menu | `0` |

### [general.shortcuts]

| Key | Toolbox option | Default |
| --- | --- | --- |
| `toolbox` | Open Toolbox | `0` |
| `cheats` | Open Cheats & Patches | `0` |

Both take `0` Off, `1` Hold Share / Create, `2` Tap Share / Create, and on PS4 also `3` Double-tap Share and `4` Double-press PS.

## payloads.ini

One payload file name per line, in the order they load at startup. Add `?autoload` to start that payload every time the console boots. Payloads that are not listed load last, in alphabetical order.

```ini
; Load at Startup order
ftpsrv-custom.elf?autoload
!5
my-tool.elf?autoload
manual-only.elf
```

On PS5, a line with `!` and a number from 1 to 999 waits that many seconds before the next payload that loads, on top of the second nexHEN always leaves between payloads. Above, `my-tool.elf` loads 5 seconds later than it would without the `!5`. Add as many of these lines as you need, anywhere in the list.

[Load at Startup](toolbox.md#pages) in the toolbox edits this file.

## plugins.ini

Plugins are listed under a section that names the titles they belong to. [Plugin Autoload](toolbox.md#pages) in the toolbox edits this file. A plugin whose file no longer exists is removed from it, except on a USB or extended storage drive, which may only be unplugged.

| Line | Meaning |
| --- | --- |
| `[DEFAULT]` | The plugins below apply to every title, including ones installed later |
| `[CUSA00001]` | The plugins below apply to that title only; repeat the header for more titles |
| `/path/plugin.prx` | Can be loaded by hand into those titles |
| `/path/plugin.prx?autoload` | Loads by itself when one of those titles starts |

```ini
[DEFAULT]
/data/nexHEN/plugins/everywhere.prx?autoload

[CUSA00001]
/data/nexHEN/plugins/game-fix.prx?autoload
/data/nexHEN/plugins/manual.prx
```

## folders.json (PS5)

Home folders, written by the toolbox when you add, edit, rename or delete a folder.

```json
{
  "folders": [
    {
      "name": "Racing",
      "titles": ["PPSA01234", "CUSA05678"],
      "icon": ""
    }
  ]
}
```

| Field | Meaning |
| --- | --- |
| `name` | The folder's name |
| `titles` | Title IDs inside the folder, in order |
| `icon` | Always saved empty; nexHEN picks the folder icon itself |

Up to 16 folders with up to 64 titles each. A folder with no name or no valid title is skipped. A title that is uninstalled is taken out of its folder, and a folder left with no titles is deleted.

## title_names.json

Game names set with **★ Rename** in a game's options menu, by title ID. Renaming a game back to its original name, or to nothing, removes its entry.

```json
{
  "CUSA00744": "Minecraft",
  "PPSA01234": "My Racing Game"
}
```

A name can be up to 128 bytes. **PS5:** the new name shows everywhere the system shows the game's name. **PS4:** it shows on the home screen, in the Library, on the game's Information page and in the toolbox.
