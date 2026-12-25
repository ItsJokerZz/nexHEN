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

Every release of nexHEN, newest first. Each version is split into changes for both consoles, PS5 only and PS4 only, with fixes listed separately under each area.

<details>
<summary><strong>v2.00 [NIGHTLY]</strong></summary>

### Both consoles

#### Cheats & Patches fixes

- Cheats that use spare memory for their own code or values, such as many master codes, are no longer refused because that memory doesn't match the cheat file. The game's own code is still checked. ([#146](https://github.com/ItsJokerZz/nexHEN/issues/146))

#### Toolbox fixes

- **Fan Target** now says why when the console doesn't take the new target, instead of quietly going back to the old one. ([#150](https://github.com/ItsJokerZz/nexHEN/issues/150))

<br>

### PS5

#### Cheats & Patches fixes

- Turning a cheat on or off no longer pauses the game or changes the protection of its code, which could freeze or crash games. The game is only paused when a cheat needs memory the game doesn't have yet. ([#152](https://github.com/ItsJokerZz/nexHEN/issues/152))
- Patches are written the same way, so applying one no longer changes the protection of the game's code either.
- On 14.00 and later the console can lock the code of PS5 games so nothing can read or change it. Cheats and patches for a locked game are now refused with a notification. Before, cheats said the game was still loading, and writing to locked code could crash the console. ([#152](https://github.com/ItsJokerZz/nexHEN/issues/152))
- Turning on a cheat before the game has loaded that part of its code now says to try again in a moment.
- Cheats that change a system library are refused, because every running app shares those files.
- If a game doesn't start in Pro mode, patches that need Pro mode are left out and a notification says to start the game again. Applying them anyway could hang the game, such as Driveclub.

#### Folder fixes

- Web apps, such as ShadowMount+ and Payload Manager, open from inside a folder the way they do from the home screen. Before, the folder sent them to a game page they don't have, and they failed with CE-105773-3 or CE-107938-8. ([#157](https://github.com/ItsJokerZz/nexHEN/issues/157))

#### Overlay fixes

- Checking whether a PS VR headset is in use no longer pauses the game or changes the protection of a system library.

#### Toolbox

- **120Hz for PS4 Games** is now **120Hz for Games** and covers PS5 games too, including games run from a mounted folder. Turn it on before starting the game.
- **Patch Source**, inside the **Patches** page, has [NEO Enabler](https://github.com/gasb07/NeoEnabler) as a third choice. It has patches by gasb07 that run PS4 games above 1080p. Choose it, use **Download Patches**, and turn on the patch for your game; nexHEN then starts that game in PS4 Pro mode by itself. Games without such a patch are left alone, and Cheat Source is unchanged. This replaces the 4.03-only way of allowing output above 1080p, which showed a broken picture in some games. ([#140](https://github.com/ItsJokerZz/nexHEN/issues/140))

#### Toolbox fixes

- **Fan Target** is put back when the console goes back to its own 91 °C. Before, nexHEN took that for another app's choice and saved it over yours. **Reset Fan Target** now goes to 91 °C too, instead of 95 °C. ([#150](https://github.com/ItsJokerZz/nexHEN/issues/150))
- The button prompts at the bottom of toolbox pages have the same dark background as the console's own.
- Extra Memory for PS4 Games now reaches games that start quickly, such as Driveclub and Minecraft. It was added after the console had already set the game's memory, so patches that need it could crash the game. On 7.00 and up, the part that goes to flexible memory was also written to the wrong place. It also no longer asks for more memory than the console has left, which stopped games such as BO3 from starting.
- Games are now marked as able to run at 120Hz in the system itself. Without that, the console could refuse 120Hz and nexHEN said the display does not support it, and plugins that ask for 120Hz themselves were refused too. ([#149](https://github.com/ItsJokerZz/nexHEN/issues/149))

#### Plugins

- Plugins built with the GoldHEN SDK can use its calls (syscall 500) on PS5 as they do on PS4: log messages, jailbreak, game info, reading and writing game memory, and loading or unloading modules. nexHEN answers the calls itself, so the plugin file doesn't need to change.

#### Plugin fixes

- The log no longer warns about a plugin that is set for a different game.

#### Payload and service fixes

- The FTP server and the RNPS dumper can decrypt system files on 14.40 and 14.42.
- The GDB server uses the right startup address on 14.00 and later.

<br>

### PS4

#### Plugin fixes

- Apps that load their own module into the home screen through syscall 500, such as SSPI for background downloads, are no longer refused with a permission error. The home screen keeps its own view of the console's folders while the module loads. ([#88](https://github.com/ItsJokerZz/nexHEN/issues/88))

#### Overlay fixes

- The FPS counter no longer depends on firmware 11.00. It finds what it needs in the console's own video library, so it can work on other firmware too, including older ones such as 4.73 and 5.05, where that library is built differently. ([#144](https://github.com/ItsJokerZz/nexHEN/issues/144))

</details>

<br>

<details>
<summary><strong>v1.50</strong></summary>

### Both consoles

#### Cheats & Patches

- Cheats is now **Cheats & Patches** everywhere: the toolbox, the quick menu, the Control Center, the controller shortcut and a game's options menu.
- New **Patches** page with a switch for each patch that fits the installed version of the game. Patches are applied the next time the game starts, before any plugin loads, and a notification says how many were applied. ([#84](https://github.com/ItsJokerZz/nexHEN/issues/84), [#48](https://github.com/ItsJokerZz/nexHEN/issues/48))
- Works with existing patch files: the XML format of [ps-patch-system](https://github.com/illusionyy/ps-patch-system) and GoldHEN, with every line type including pattern searches and code caves, and the older JSON and YML files from PS-Game-Patch. Files can be named by title ID or by game.
- **Download Patches** gets the latest patches from the new **Patch Source** setting: illusionyy's [PS-Game-Patch](https://github.com/illusionyy/PS-Game-Patch) or [shadPS4's patches](https://github.com/shadps4-emu/ps4_cheats). Downloading from one source removes the patches downloaded from the other, so nothing is listed twice.
- Opened from a game's options menu, the Patches page shows that game's patches even when it isn't running. Otherwise it shows the running game's.
- Patches you turn on are kept until the console is turned off or restarted. Turning one off takes effect the next time the game starts.
- Cheat Source has shadPS4's cheats as a fourth choice.
- Each cheat source has its own folder, such as `/data/nexHEN/cheats/GoldHEN`, so sources no longer overwrite each other.
- **Download All Cheats** takes seconds instead of minutes: it downloads one archive and unpacks it, and falls back to getting each file if that fails.
- The Cheats & Patches page shows **Download Cheats** while a game is running and **Download All Cheats** when none is.

#### Cheats & Patches fixes

- A cheat whose original bytes don't match the running game is no longer applied, and a notification says so. Writing it anyway could freeze the game. ([#70](https://github.com/ItsJokerZz/nexHEN/issues/70))
- Pressing a download button while a download is running now says so instead of doing nothing. ([#75](https://github.com/ItsJokerZz/nexHEN/issues/75))

#### Toolbox

- Downloads and package installs show a progress bar on their row, with the size, speed and percentage.
- The **Debug** page moved out of Configuration into a **nexHEN** section at the top of the console's own Debug Settings.
- New **Turn Off Instead of Rest Mode** switch under Configuration > System (`power.skip_rest`). The console turns off whenever it would go into rest mode. Off by default.
- New **Disable Rest Mode Support** switch in Debug Settings (`no_rest`). nexHEN unloads itself when the console wakes from rest. Off by default.
- New **Debug Logs** switch in Debug Settings (`debug_logs`). Turn it off to keep the logs short. On by default.
- Date and Time's **Update Source** adds NTP Pool, Cloudflare and Alibaba, for networks where Google's time server doesn't answer. Network is now called Google. ([#113](https://github.com/ItsJokerZz/nexHEN/issues/113))

#### Updates

- **Update nexHEN** asks **NIGHTLY** or **RELEASE** instead of Yes or No. The choice is remembered in the new **Nightly Builds** switch (`nightly`), which the update check follows too.
- New **Auto Update** switch (`auto_update`). The first time nexHEN loads after a boot, it installs a newer build of the chosen channel. On by default.
- Nightly builds come from the nightly branch's latest GitHub Actions build through [nightly.link](https://nightly.link), so no GitHub account is needed. There is no longer a "nightly" release.

#### Update fixes

- **Update nexHEN**, the update check and cheat downloads no longer fail with "sceSslInit is missing" on some consoles (seen on 11.00 and 14.02). ([#99](https://github.com/ItsJokerZz/nexHEN/issues/99))

#### Package installer

- Packages on a disc are listed under **Disc** and install like packages on a USB drive.
- A package's row updates while it installs and shows when it's done.
- Drives with more than 64 packages have **Previous Page** and **Next Page** rows, so every package can be picked. ([#83](https://github.com/ItsJokerZz/nexHEN/issues/83))
- Package uploads and packages installed from a URL show their speed on the web page and in the Package Queue.

#### Package installer fixes

- An update the console accepts but never installs is now reported as failed and its package is kept, instead of being marked done.

#### Game names

- New **★ Rename** entry in a game's options menu, for names up to 128 bytes. Leave it empty, or type the original name, to go back to the original. Names are saved in `/data/nexHEN/title_names.json`.
- The new name also shows in the toolbox and on the game's Information page.

#### Play time

- nexHEN tracks how long each game is played, counting only while the game is open and the console is not in rest mode. Times are saved in `/data/nexHEN/playtime.dat`. ([#101](https://github.com/ItsJokerZz/nexHEN/issues/101))
- **Play time** is the first row of a game's Information page, shown like `2D 3H 0M 15S`.

#### Information page

- Shows the installed version, including any update, instead of the base game's version.
- The download status and app start rows are gone.

#### Plugins

- New **Running Processes** page under Plugins: load or unload any plugin in a running system process, such as ShellUI.
- New **System Processes** page in Plugin Autoload, to load a plugin into a system process whenever it starts. Saved in `plugins.ini` under the process name, such as `[SCESHELLUI]`.
- Plugin Autoload shows each game's icon next to its name.
- New **Plugins** row in a game's Cheats & Patches, opened from its options menu or while it's running, to choose the plugins that load with that game. The page is then titled **Plugins, Cheats & Patches** with the game's title ID. ([#139](https://github.com/ItsJokerZz/nexHEN/issues/139))

#### Plugin fixes

- Loading a plugin right after a game starts no longer fails with "No such file or directory".
- Opening Plugins right after starting a game no longer leaves the page empty. It fills in once the game is ready.
- Turning on a plugin no longer logs a false "Unable to open" error.

#### Payloads and services

- At [John Törnblom](https://github.com/john-tornblom)'s request, the bundled services are now their own renamed projects: elfldr-nxg, ftpsrv-nxg, klogsrv-nxg, websrv-nxg, shsrv-nxg and gdbsrv-nxg. Report problems with a service in its own repository unless nexHEN is clearly the cause, and never to [John](https://github.com/john-tornblom), [ps4-payload-dev](https://github.com/ps4-payload-dev) or [ps5-payload-dev](https://github.com/ps5-payload-dev). ([#100](https://github.com/ItsJokerZz/nexHEN/issues/100))
- Bundled services now live in `/data/nexHEN/assets/services` under their new names, such as `ftpsrv_nxg.elf`, and the old copies in `/data/nexHEN/assets` are removed. The names they run under are unchanged.
- Old copies in `/data/nexHEN/payloads` or `/data/payloads` are replaced with the matching `_nxg` file, and their autoload setting moves with them.
- Payloads and Plugins have a page for each folder they come from, with a count on each row. Load at Startup still lists every payload in one list. ELF plugins in `/data/nexHEN/plugins` are no longer listed as payloads.
- Payloads, plugins, packages, cheats and patches are all found the same way: in nexHEN's own folder, `/data/<kind>`, any app's folder such as `/data/GoldHEN/<kind>`, `/mnt/usb#/<kind>` and `/mnt/ext#/<kind>`. `<kind>` is `payloads`, `plugins`, `pkgs`, `cheats` or `patches`. Patches in folders inside those, such as `/data/GoldHEN/patches/xml`, are found too, and packages are still found in the root of a drive.
- When a load brings a newer version of a service, the old copy is stopped so the new one takes over without a reboot. The ELF loader is the exception.

#### Payload and service fixes

- A payload that renames itself, or updates itself and comes back as a new process, such as BetterLAN, still shows as running and can be turned off.
- Payloads set to load at startup start once per boot. Loading nexHEN again no longer starts a second copy of a payload that replaced itself, which could freeze ShellUI on PS5.
- Payloads set to load at startup no longer fail with "The loader did not start the payload" while the ELF Loader is still starting. ([#75](https://github.com/ItsJokerZz/nexHEN/issues/75))
- Turning on the web server no longer fails with "websrv did not open port 8080", and turning it off stops it. ([#73](https://github.com/ItsJokerZz/nexHEN/issues/73))
- A service switched off in the toolbox no longer turns itself back on the next time nexHEN loads.

#### Overlay fixes

- RAM and VRAM totals are now the running game's own memory instead of a fixed 8 GB, 10 GB or 16 GB.

#### Logs

- Error codes come with their name and meaning, for example `0x80020002 SCE_KERNEL_ERROR_ENOENT (No such file or directory)`.
- Failures that used to be ignored silently are now logged. Calls that repeat every second log only their first failure.

#### Stability fixes

- If nexHEN's background process has to be restarted, it no longer sends you back to the home screen.
- `/system_tmp` is grown to 128 MB and 8,192 files when nexHEN loads. Retail consoles give it only 256 KB, so it could fill up and make apps fail with "No space left on device".
- With **Mount USB and External Drives** on, closing a game no longer leaves its sandbox folder behind, and the cleanup can no longer delete empty folders on a mounted drive.
- Sandbox folders left behind by a closed game are removed automatically, without touching a drive still mounted inside them.
- Calls nexHEN makes inside ShellUI or a running game no longer overwrite memory the thread may still be using, which could freeze either one.

<br>

### PS5

#### Firmware support

- Full support for firmware 14.00 to 14.42.

#### Toolbox

- New **Hide PSN Tiles on Home Screen** switch. It removes PlayStation Plus, PlayStation Store, Welcome, Discover and Live TV on PS5 from the home screen. Off by default. Before, the PlayStation Store tile was always hidden.
- New **120Hz for PS4 Games** switch under Configuration > System (`video.120hz`). It asks the display for 120Hz when a PS4 game starts, the way [ps-patch-system](https://github.com/illusionyy/ps-patch-system) does, on any firmware. A notification says when it is on, once if the display does not support 120Hz, and at every start of a game that cannot run at it. Off by default. ([#48](https://github.com/ItsJokerZz/nexHEN/issues/48))
- New **Extra Memory for PS4 Games** switch under Configuration > System (`memory.ps4_games`). It gives a PS4 game all the extra memory the kernel allows, for patches that need more than the stock amount: about 5.7 GB more on 4.03, for about 11.4 GB in all, with 256 MB of it going to flexible memory. It needs no firmware-specific offsets, kernel patches or hypervisor exploit, and the memory goes back when the game closes. Off by default.
- PS4 games with a patch turned on can output above 1080p, up to 4K, without PS4 Pro support. Only on 4.03 for now, and some games, such as Minecraft, show a broken picture with it. ([#140](https://github.com/ItsJokerZz/nexHEN/issues/140))
- New **Debug Notifications** switch in Debug Settings (`debug_notis`). Turned off, the "Debug:" notifications payloads send go to the ShellUI log instead. On by default.
- Sliders move with left and right as soon as their row is highlighted, instead of needing three presses of X.
- **Fan Target** shows and keeps a target set by another app, such as Breeze or NexusFramework. ([#116](https://github.com/ItsJokerZz/nexHEN/issues/116))
- **Dump System UI Bundles** is now a button. It runs [rnps-dumper](https://github.com/ps-payload-dev/rnps-dumper), which decrypts every bundle to `/data/rnps_dumps/` in a few seconds. The `dump_rnps` setting is gone.

#### Console Info Overlay

- Every value is now read the way a real development kit's panel does: HDD shows free space then the total, System Software shows the short version, and the serial number has its dashes.
- Release Check Mode, TRC Check Notifications, Operation Mode and DHCP Host Name come from the same system settings a kit reads.
- New **M.2** row with the drive's free space and total, or its status when it can't be used.
- DHCP Host Name and System Name stay listed when empty, and the NP Debug row is gone.

#### Home screen

- A renamed game shows its new name everywhere: tiles, the name under the selected tile, the game's hub, the quick menu's Switcher, the Game Library and folders.

#### Home screen fixes

- Title IDs show under the selected tile on newer firmware such as 14.40, as on 4.03, instead of covering the top of every tile.
- Title IDs now show on firmware 5.xx and 6.xx, where the setting changed nothing. ([#124](https://github.com/ItsJokerZz/nexHEN/issues/124))
- Deleting the selected game or app moves the selection to the next tile, instead of leaving the deleted title's name and buttons on screen.
- The selected tile stays selected when the home row updates, instead of jumping back to the first tile.

#### Folders

- Folder icons have the same translucent card behind them as the Media Gallery and Game Library tiles.
- An uninstalled game is taken out of its folder within a few seconds, and a folder left with no games is deleted.

#### Folder fixes

- Pressing X on a game in a folder starts it right away. On some firmware, such as 4.03, it opened the game's hub.
- A game started from a folder shows **Close Game** right away on newer firmware such as 13.40, instead of only after reopening the folder. ([#138](https://github.com/ItsJokerZz/nexHEN/issues/138))
- Closing a game started from a folder no longer leaves you stuck in the folder's games. ([#85](https://github.com/ItsJokerZz/nexHEN/issues/85))
- Trying to make a 17th folder shows a message that 16 is the most nexHEN supports, instead of silently not creating it. ([#85](https://github.com/ItsJokerZz/nexHEN/issues/85))
- Deleting the last folder no longer removes the Game Library tile. ([#86](https://github.com/ItsJokerZz/nexHEN/issues/86))
- If folders can't be added to a home screen row, the row shows as normal instead of being left empty. ([#87](https://github.com/ItsJokerZz/nexHEN/issues/87))
- A folder's icon updates when one of its games gets a new icon.
- Uninstalling a game from an open folder in the Game Library no longer closes the folder.

#### Package installer

- PS5 packages show their title ID, name and version instead of only the file name, and an incomplete download is caught before it installs.

#### Package installer fixes

- Installing a package that updates an installed game no longer crashes nexHEN and sends you back to the home screen.
- Installing a package no longer fails with `0x80B21401` on newer firmware such as 13.60.
- On firmware 10.00 and newer, an install no longer adds a title without its content.

#### Plugin fixes

- Plugin Autoload includes games installed on an external drive. ([#90](https://github.com/ItsJokerZz/nexHEN/issues/90))
- PS4 plugins loaded into a PS5 game are given the module details a PS5 game expects, matching that game's SDK version.

#### Payloads and services

- A `kstuff.elf` in `/data/nexHEN/assets/services` is loaded instead of the bundled kstuff-ng. ([#115](https://github.com/ItsJokerZz/nexHEN/issues/115))
- The Payload Manager page is gone. Its payloads in `/data/pldmgr/payloads` get a folder page like any other app's.

#### Overlay fixes

- The game overlay is hidden while a game has a PS VR or PS VR2 headset open. Before, it kept drawing in VR.

#### Loading and notification fixes

- Two parts of nexHEN using the kernel at the same moment could leave it stuck, which could freeze the console when switching games.
- Putting the console in rest mode within 30 seconds of loading nexHEN no longer leaves the toolbox missing after it wakes. ([#121](https://github.com/ItsJokerZz/nexHEN/issues/121))
- Loading nexHEN again while it is running no longer leaves ShellUI frozen when loading into it fails.
- nexHEN's notifications no longer go missing on consoles set to a time zone ahead of UTC. ([#73](https://github.com/ItsJokerZz/nexHEN/issues/73))

<br>

### PS4

#### Plugins

- Plugins and homebrew written for GoldHEN or ps4-hen can use their syscalls: 500, 107, 108 and 198. This fixes plugins such as the YouTube ad skip plugin doing nothing. ([#88](https://github.com/ItsJokerZz/nexHEN/issues/88), [#91](https://github.com/ItsJokerZz/nexHEN/issues/91), [#98](https://github.com/ItsJokerZz/nexHEN/issues/98))

#### Toolbox

- **Fan Target** goes down to 45 °C. ([#116](https://github.com/ItsJokerZz/nexHEN/issues/116))

#### Toolbox fixes

- Opening the Package Installer no longer crashes ShellUI.
- Finishing or cancelling **★ Rename** goes back to where you were, instead of an empty Settings screen.
- The download progress text fits on one line.

#### Home screen

- A renamed game shows its new name on home screen tiles and in the Library.
- **Hide PSN Tiles on Home Screen** also hides Account Management in Settings, and Upload/Download Saved Data and Check for Update in a game's options menu.
- A game's options menu no longer lists Health and Safety Information or Intellectual Property Notices.

#### Home screen fixes

- With **Hide PSN Tiles on Home Screen** on, returning to a game no longer makes the home screen reload over and over in the background, which slowed the system.
- Highlighting the USB Music Player tile no longer crashes ShellUI (CE-36329-3) when music is on a USB drive. ([#50](https://github.com/ItsJokerZz/nexHEN/issues/50), [#120](https://github.com/ItsJokerZz/nexHEN/issues/120))
- The **★ nexHEN Toolbox** caption is centered under its icon again.
- On a console that isn't signed in, the toolbox icon shows its own caption instead of the "Sign in to PlayStation Network" text.
- Title ID labels keep the version when the tile isn't selected.

#### Information page fixes

- **Size** is now the size of the installed game, update and add-on files. Fake packages could report a wrong size, such as 500.5 GB for a 64 GB game.

#### Overlay fixes

- Closing or restarting a game no longer causes a kernel panic while the FPS counter is on, such as Call of Duty: Ghosts going from single player to multiplayer. ([#109](https://github.com/ItsJokerZz/nexHEN/issues/109), [#96](https://github.com/ItsJokerZz/nexHEN/issues/96))

#### Loading fixes

- Starting nexHEN's `payload.bin` from a Vue exploit works again. ([#120](https://github.com/ItsJokerZz/nexHEN/issues/120))

</details>

<br>

<details>
<summary><strong>v1.10</strong></summary>

### Both consoles

#### Package installer

- Links are followed through any redirects first, and the installer gets the final address. `?.pkg` is added when it doesn't end in `.pkg`, so the system accepts it.

#### Package installer fixes

- Stop cancels a paused install, instead of only removing it from the queue.
- Resuming a paused install no longer risks starting a second copy of it.
- Retry only appears on installs that failed, and pressing a finished install in the queue no longer installs it again.

#### Payloads

- SELF payloads can be started. They are handed to the ELF Loader, which must be on.
- Any `payloads` or `plugins` folder one level down in `/data` or on a drive is searched, such as `/data/GoldHEN/plugins`.
- A payload that finishes right after you start it shows a notice that it ran and finished.

#### Plugins

- Plugins are recognized by what is inside the file, not only its extension. A plain ELF plugin is started inside the game, including builds without a runtime like [PS4-CleanELF](https://github.com/iprintln/PS4-CleanELF).
- Unsigned `.prx` and `.sprx` modules are signed on the console before they load, so a plain module build no longer fails with `0x80020008`.

#### Plugin fixes

- If a game crashes while a plugin is being switched off, it is no longer left paused, which froze the console. ([#65](https://github.com/ItsJokerZz/nexHEN/issues/65))

#### FTP fixes

- Plugins and other signed files upload and download unchanged. Before, they were reported at their decrypted size and downloaded as plain ELFs. Send `SELF` to the server to switch the old behavior back on.

#### Overlay fixes

- The game overlay stays inside the display area set in the system's screen settings, so it is no longer cut off on some TVs.

#### Settings

- New **Load into ShellUI** switch under Configuration > Debug (`inject_shellui`). Turned off, ShellUI is left stock from the next load, and the toolbox is gone until it is turned back on in `config.ini`.
- New `load_latest` setting in `config.ini`. Set it to `false` to boot the build you send instead of a newer downloaded update. On by default.

<br>

### PS5

#### Folders

- Folders work on firmware 6.xx and 7.xx, where Add to Folder never appeared. ([#44](https://github.com/ItsJokerZz/nexHEN/issues/44), [#38](https://github.com/ItsJokerZz/nexHEN/issues/38), [#51](https://github.com/ItsJokerZz/nexHEN/issues/51), [#9](https://github.com/ItsJokerZz/nexHEN/issues/9))
- Folders load on firmware 8.xx, where Add to New Folder was missing. ([#80](https://github.com/ItsJokerZz/nexHEN/issues/80))

#### Folder fixes

- On firmware whose home screen has no Recoil, such as 5.10, 9.00 and 9.20, the system UI no longer crashes while nexHEN loads. ([#42](https://github.com/ItsJokerZz/nexHEN/issues/42), [#40](https://github.com/ItsJokerZz/nexHEN/issues/40), [#57](https://github.com/ItsJokerZz/nexHEN/issues/57), [#71](https://github.com/ItsJokerZz/nexHEN/issues/71), [#72](https://github.com/ItsJokerZz/nexHEN/issues/72), [#26](https://github.com/ItsJokerZz/nexHEN/issues/26), [#59](https://github.com/ItsJokerZz/nexHEN/issues/59))
- Web app tiles, such as a payload manager or an exploit host, open from inside a folder instead of failing with CE-105573-3. ([#82](https://github.com/ItsJokerZz/nexHEN/issues/82))
- The home row no longer grows past the number of tiles the system can show, which pushed the Game Library tile off the row. ([#74](https://github.com/ItsJokerZz/nexHEN/issues/74), [#76](https://github.com/ItsJokerZz/nexHEN/issues/76), [#55](https://github.com/ItsJokerZz/nexHEN/issues/55))
- Games put in a folder no longer leave the home row short on firmware 6.xx and later.
- Folder actions recognize more titles, and work when Check for Update is disabled. Opening a second title's menu quickly no longer hides its entries.
- Focus follows the selected tile after a folder refresh, and the Game Library and Media Library tiles stay outside custom folders.

#### Control Center fixes

- The nexHEN entry appears on firmware 6.xx and 7.xx.

#### Toolbox

- New **Dump System UI Bundles** and **Log Registry Reads** switches under Configuration > Debug (`dump_rnps` and `log_regmgr`). Both turn themselves off the next time nexHEN loads.
- Payloads found in Payload Manager's folders have their own page under Payloads.

#### Toolbox fixes

- The titles on the Support page are centered over their QR codes at any text size.
- Plugin Autoload shows game names in the game's default language. ([#64](https://github.com/ItsJokerZz/nexHEN/issues/64))

#### Package installer fixes

- A failed status check near the end of an install no longer marks it complete, and a stalled install reports its last known progress.
- An update no longer shows as installed the moment it starts.

#### Loading fixes

- nexHEN loads into the system UI on firmware 3.xx, where it used to give up and leave no toolbox. ([#58](https://github.com/ItsJokerZz/nexHEN/issues/58))
- Loading no longer logs "Could not inject into SceShellUI" when it worked. When nexHEN can't confirm it loaded, it checks first, then tries again up to three times.
- Notifications stay queued for up to 5 minutes instead of 30 seconds, so a busy queue on 13.60 no longer drops them. ([#73](https://github.com/ItsJokerZz/nexHEN/issues/73))

<br>

### PS4

#### Package installer fixes

- Packages under `/data`, including web uploads, are registered using the installer's `/user/data` path, and local updates use the installed game's primary slot.
- On duplicate-task error `0x80990015` or `0x80990086`, nexHEN removes the matching failed task and retries once. Active downloads are kept.
- If a task disappears from system Downloads, the queue keeps its error message. Failed tasks log their transfer and copy progress.

#### Payloads

- `.self` payloads are listed alongside `.elf` and `.bin`.
- A payload named `payload.bin`, such as one built with [PS4-Kernel-SDK](https://github.com/Prefixmodz/PS4-Kernel-SDK), is listed and can be started, as long as it isn't nexHEN itself.

#### Payload and service fixes

- BIN payloads go straight to the BIN loader, so large ones no longer fail for lack of space. ([#19](https://github.com/ItsJokerZz/nexHEN/issues/19), [#22](https://github.com/ItsJokerZz/nexHEN/issues/22))
- Legacy ELF payloads that need relocating start correctly instead of crashing. BIN and legacy ELF payloads no longer have a 32 MiB limit.
- Starting a payload while the ELF Loader is off tells you to turn it on. ([#75](https://github.com/ItsJokerZz/nexHEN/issues/75))
- Turning the ELF Loader back on no longer leaves nexHEN's daemon dead. ([#62](https://github.com/ItsJokerZz/nexHEN/issues/62), [#63](https://github.com/ItsJokerZz/nexHEN/issues/63))

#### Home screen fixes

- **Hide PSN Tiles on Home Screen** works on the home row on 9.00 and similar firmware. ([#52](https://github.com/ItsJokerZz/nexHEN/issues/52))
- **Hide PSN Tiles on Home Screen** also hides the PlayStation Video and PS Plus apps.
- Title ID labels use a smaller font on 6.xx and earlier, where they ran into each other.
- Title ID labels wider than their tile show just the title ID.
- The nexHEN version is always the last line of the Console Info Overlay.

#### Overlay fixes

- The FPS counter no longer causes regular frame drops. ([#47](https://github.com/ItsJokerZz/nexHEN/issues/47))

</details>

<br>

<details>
<summary><strong>v1.05</strong></summary>

Itemzflow now works on PS5, folders on PS5 are far more reliable, and packages no longer need a `pkgs` folder on your drive.

### Both consoles

#### Package installer

- Packages in the root of a USB or external drive show up, not just those in its `pkgs` folder. ([#31](https://github.com/ItsJokerZz/nexHEN/issues/31))

#### Cheats

- Cheat Source is on both consoles, with OnionHEN's cheats (the HEN Cheats Collection) as a third choice beside etaHEN and GoldHEN. ([#2](https://github.com/ItsJokerZz/nexHEN/issues/2))

#### Plugin fixes

- Plugins copied with another FTP client or file manager are no longer refused with `0x8002000d`. ([#6](https://github.com/ItsJokerZz/nexHEN/issues/6), [#22](https://github.com/ItsJokerZz/nexHEN/issues/22))

#### Updates

- Update nexHEN downloads from the official nexHEN releases instead of the testing repository.
- nexHEN checks for a new release once per boot and shows a notification when one is out.

#### Logs

- When the FPS counter shows no reading, the logs say why.

<br>

### PS5

#### Apps

- Itemzflow works with nexHEN, including its game dumper.

#### Folders

- Pressing the PS button to go home selects the folder that holds the running game.
- A new folder appears on the home screen only after you name it, instead of showing as "Folder 1" first.
- A running game's Play button inside a folder reads "Close Game" or "Close Media" on newer firmware.

#### Folder fixes

- Opening a running game again from a folder no longer closes it.
- In the Game Library, a folder's button reads "Open" and opens the folder, instead of failing with "Can't start the game or app."
- Folders whose games aren't on the home row can be renamed, edited and deleted again.
- If the keyboard doesn't open when you name a new folder, nexHEN asks again.
- Folder icons show for games on an external drive.
- The hidden Installed tab inside a folder can no longer be selected by accident.

#### Home screen fixes

- The home screen no longer stays blank after nexHEN loads on newer firmware. ([#3](https://github.com/ItsJokerZz/nexHEN/issues/3), [#33](https://github.com/ItsJokerZz/nexHEN/issues/33))
- Creating or deleting a folder no longer leaves the home screen grey until you press Circle.
- Circle selects the leftmost tile again, not the second one. ([#3](https://github.com/ItsJokerZz/nexHEN/issues/3))

#### Payloads

- Payloads installed with Payload Manager show up under Installed Payloads and work like any other payload.

<br>

### PS4

#### Home screen

- New **Hide PSN Tiles on Home Screen** switch. Off by default. It removes:
  - **Home row:** What's New, PlayStation Store and Live from PlayStation.
  - **Top bar:** Friends, Events, Messages, Party and the "Sign in to PlayStation Network" message.
  - **Quick menu:** Friends, Online Status, Broadcast, Party and Share Play.
  - **Library:** the account section and Purchased.
  - **Settings:** System Software Update, Notifications When Friends Go Online, Saved Data in Online Storage, Auto-Upload and Transfer Data from Another PS4.
- Title IDs and versions sit below each tile on a dark backing, as on PS5.
- Delete Update is the last entry in a game's options menu.

#### Package installer fixes

- A failed install clears its entry from system Downloads, so retrying the same package no longer fails with `0x80990086`. ([#1](https://github.com/ItsJokerZz/nexHEN/issues/1))
- A package stuck in system Downloads from an earlier attempt is removed and tried again.

#### Cheats

- Cheat downloads skip PS5 titles. The PS5 downloads cheats for both consoles.
- Cheats already in `/data/GoldHEN/cheats` are used too.

#### Cheat and update fixes

- Cheat and update downloads no longer fail from every source when the system's network libraries were not set up. ([#28](https://github.com/ItsJokerZz/nexHEN/issues/28), [#78](https://github.com/ItsJokerZz/nexHEN/issues/78))

#### Overlay fixes

- The FPS counter works on every supported firmware, not just 11.00. ([#29](https://github.com/ItsJokerZz/nexHEN/issues/29), [#78](https://github.com/ItsJokerZz/nexHEN/issues/78))

</details>

<br>

<details>
<summary><strong>v1.00</strong></summary>

- First public release.

</details>
