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

# nexHEN features

Everything works on both consoles unless it is marked **PS4** or **PS5**. Every toolbox page and option is listed in [toolbox.md](toolbox.md).

- [Why nexHEN](#why-nexhen)
- [Switching to nexHEN](#switching-to-nexhen)
- [Toolbox](#toolbox)
- [Home screen and library](#home-screen-and-library)
- [Game overlay](#game-overlay)
- [Payloads and plugins](#payloads-and-plugins)
- [Cheats and patches](#cheats-and-patches)
- [Package installer](#package-installer)
- [Services](#services)
- [System tools](#system-tools)

## Why nexHEN

- **One HEN for PS4 and PS5.** The same toolbox, settings and features on both consoles, built from one codebase.
- **Plugins load instantly.** When a game starts, nexHEN holds it at its entry point, loads its plugins, then lets it go. Plugins are in place before the game runs any of its own code, so ones that patch start-up, menus or early checks work too, not just the ones that can wait until the game is already running.
- **Per-game plugins from the toolbox.** Pick a game, press a plugin, done. No ini files to edit.
- **Folders on the PS5 home screen**, something the system never had.
- **No reboots to recover.** Reload ShellUI or restart nexHEN from the toolbox, and it comes back by itself after rest mode.

## Switching to nexHEN

nexHEN speaks the same language as the HENs you already use, so your tools keep working:

- **PS5**: loading nexHEN over etaHEN, PIZZA-HEN or onionHEN takes their place, with no reboot.
- Homebrew that asks etaHEN to jailbreak it over port 9028 gets the same answer from nexHEN.
- **PS5**: apps that send packages to etaHEN's installer on port 9090 send them to nexHEN unchanged. **PS4**: the installer is on 12800, and the BIN loader on 9090 as with GoldHEN.
- The Discord RPC server uses etaHEN's protocol, so the same PC client works, now for PS4 games too.
- `plugins.ini` keeps the familiar `[DEFAULT]`, title ID and `?autoload` layout, and GoldHEN-style plugins get their `plugin_load` and `plugin_unload` calls.
- Plugins built with the GoldHEN SDK can use its calls (syscall 500) for log messages, jailbreak, game info, game memory and loading modules. **PS5**: this covers the plugins nexHEN loads.
- Cheats come from your pick of etaHEN's, GoldHEN's or OnionHEN's cheat repositories.
- Game patches use the same XML files as GoldHEN and ps-patch-system, and the older JSON and YML patch files still work.
- Payloads, plugins and packages you already have from another HEN are found where they are, such as `/data/GoldHEN/plugins` or `/data/etaHEN/payloads` ([where nexHEN looks](configuration.md#where-nexhen-looks-for-files)).

## Toolbox

- Native pages in the system Settings and the quick menu, reachable from anywhere with a controller shortcut.
- Close the running app, reload ShellUI or restart nexHEN without rebooting.
- The console's own Debug Settings and Debug Menu.
- Built-in updater. It checks for a new release once per boot and lets you know when one is out, ready to download from the toolbox.

> [!NOTE]
> Before v1.05 the updater downloaded from a testing repository instead of the official nexHEN releases. This is fixed in v1.05, and the testing repository is kept up to date until 2027 so older versions can still update.

## Home screen and library

- Title IDs on each game tile.
- Console Info Overlay on the home screen: model, serial number, operation mode and more.
- A game's options menu gains **★ Cheats & Patches**, **★ Rename**, **★ Delete Update** and **Go to Game Hub**.
- Rename any game. **PS5**: the new name shows on the home screen, in the game's hub, the Game Library, folders and the game's Information page. **PS4**: it shows on the home screen, in the Library, the game's Information page and the toolbox.
- Play time for every game, in the first row of its Information page. That page also shows the installed version, update included. **PS4**: its size is the size of the installed files.
- **PS5**: home folders. Use **Add to New Folder** or **Add to Existing Folder** from a game's options, then **Edit**, **Rename** or **Delete Folder** from the folder's own options. Uninstalled games leave their folder by themselves.
- **PS5**: a **Folder Default** sort in the library, and library search on firmware without a native one, keeping the stock sort and filter.

## Game overlay

- Frame rate, CPU, memory, temperatures, fan speed and more, drawn over any game.
- Placed, sized, coloured and ordered how you like.
- Hidden while a game has a PS VR or PS VR2 headset open.

## Payloads and plugins

- Start or stop any payload, or load it at startup in the order you choose.
- ELF and SELF payloads on both consoles; **PS4**: BIN and legacy ELF payloads too, such as ones built with [PS4-Kernel-SDK](https://github.com/Prefixmodz/PS4-Kernel-SDK).
- Load or unload plugins in the running game: signed or unsigned PRX and SPRX modules, and ELF plugins started inside the game.
- Load or unload plugins in a running system process, such as ShellUI, and autoload them whenever that process starts.
- Autoload plugins for every title or chosen titles.
- Finds `payloads` and `plugins` folders in `/data` and on drives, including ones left by other HENs.

## Cheats and patches

- Cheats and master codes for the running game, from the toolbox, a game's options menu or a shortcut.
- Download the latest cheats for the running game, or every cheat at once.
- Game patches are applied before any plugin loads when the game starts and stay applied in that game until it closes. Turning a patch off stops it being applied the next time the game starts; it does not undo it in the running game. Turn them on for any installed game from its options menu, and download the latest patches from the toolbox.
- **PS5 on 14.00 and later**: the console can lock the code of PS5 games. Cheats and patches for a locked game are refused with a notification.
- **PS5**: NEO Enabler patches, which run PS4 games above 1080p. nexHEN starts a game in PS4 Pro mode by itself when one of its patches needs it.

## Package installer

- Finds packages on internal storage, every connected drive and the disc, and lists a disc as its own group.
- Install one, or queue several and install them all.
- Install from a URL, a path on the console or a web upload page. URLs are followed through redirects first.
- A drive with more than 64 packages paginates, so every package can be picked; uploads and URL downloads show their speeds.

## Services

Turn each one on or off in **Configuration > Services**; defaults are in [configuration.md](configuration.md#services).

| Service | Port |
| --- | --- |
| ELF Loader ([elfldr-nxg](https://github.com/ps-payload-dev/elfldr-nxg)) | 9021 |
| BIN Loader ([binldr](https://github.com/ps-payload-dev/binldr)), **PS4** | 9090 |
| FTP Server ([ftpsrv-nxg](https://github.com/ps-payload-dev/ftpsrv-nxg)) | 2121 |
| Kernel Log Server ([klogsrv-nxg](https://github.com/ps-payload-dev/klogsrv-nxg)) | 3232 |
| Web Server ([websrv-nxg](https://github.com/ps-payload-dev/websrv-nxg)) | 8080 |
| Shell Server ([shsrv-nxg](https://github.com/ps-payload-dev/shsrv-nxg)) | 2323 |
| Debug Server ([gdbsrv-nxg](https://github.com/ps-payload-dev/gdbsrv-nxg)) | 2159 |
| Discord RPC Server ([rpcsrv](https://github.com/ps-payload-dev/rpcsrv)) | 8000 |

**PS5**: kstuff-ng is bundled and loaded with nexHEN. To use another kstuff build, put it at `/data/nexHEN/assets/services/kstuff.elf`.

> [!IMPORTANT]
> Each service is its own project. Report a problem with a service in that service's repository, linked above, unless you are sure nexHEN causes it; those go to the [nexHEN issues](https://github.com/ItsJokerZz/nexHEN/issues/new/choose). Never report them to John Törnblom or the ps4-payload-dev and ps5-payload-dev projects.

## System tools

- Fan target, which keeps a target set by another app.
- USB and external drives inside apps and games.
- Close the disc player or eject the disc nexHEN was loaded from.
- **PS5**: 120Hz output for PS4 and PS5 games, on any firmware.
- **PS5**: Extra Memory for PS4 Games, which gives a PS4 game more direct and flexible memory when it starts.
- Detailed debug logging, which can be turned off to keep the logs short.
- Clock sync.
- Remote Play pairing.
