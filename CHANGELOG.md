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

<details>
<summary><strong>v1.50 [NIGHTLY]</strong></summary>

### Firmware support

- **PS5:** Full support for firmware 14.00 to 14.42.

### Cheats & Patches

- Cheats is now **Cheats & Patches** everywhere it appears: the toolbox, the quick menu, the Control Center, the controller shortcut, and a game's options menu, where the entry is now **★ Cheats & Patches**.
- New **Patches** page inside Cheats & Patches, with a switch for each patch that fits the installed version of the game. A patch you turn on is applied the next time the game starts, before any plugin loads, and a notification says how many were applied. ([#84](https://github.com/ItsJokerZz/nexHEN/issues/84), [#48](https://github.com/ItsJokerZz/nexHEN/issues/48))
- Patches use the XML format of [ps-patch-system](https://github.com/illusionyy/ps-patch-system) and GoldHEN, so existing patch files work as they are. Every line type is supported, including pattern searches and code caves.
- The older JSON and YML patch files from PS-Game-Patch work too. A patch file can be named by title ID, or by game with the title IDs listed inside it, such as `EldenRing-Orbis.yml`.
- **Download Patches** gets the latest patches into `/data/nexHEN/patches` from the new **Patch Source** setting: illusionyy's [PS-Game-Patch](https://github.com/illusionyy/PS-Game-Patch) or [shadPS4's patches](https://github.com/shadps4-emu/ps4_cheats). From illusionyy, the PS4 keeps the PS4 patches and the PS5 keeps the patches for both consoles. Each source has its own folder, and downloading from one removes the patches downloaded from the other, so the same patch isn't listed twice.
- Cheat Source has shadPS4's cheats as a fourth choice.
- Downloaded cheats are saved in a folder for their source, such as `/data/nexHEN/cheats/GoldHEN`, so cheats from different sources no longer overwrite each other.
- Patch files are also read from any `patches` folder in `/data`, in another HEN's or app's folder, or on a drive, and from the folders inside it, such as `/data/GoldHEN/patches/xml` and `/data/user/patches/xml_prospero`.
- Opened from a game's options menu, the Patches page shows that game's patches even when it isn't running. Opened any other way, it shows the running game's.
- On the Cheats & Patches page, **Download Cheats** is shown while a game is running and **Download All Cheats** when none is, and **Download Patches** is now inside the Patches page.
- The patches you turn on are kept until the console is turned off or restarted. They are applied to a game while it runs and stay applied until that game closes; turning one off stops it being applied the next time the game starts, without undoing it in the running game.

### Package installer

- Packages on a disc are listed under **Disc** in the Package Installer and install like packages on a USB drive.
- A package's row now updates while it installs and shows when it's done, instead of staying on its first status.
- A drive with more than 64 packages now has **Previous Page** and **Next Page** rows, so every package can be picked. Before, only the first 64 were listed. ([#83](https://github.com/ItsJokerZz/nexHEN/issues/83))
- Package uploads show their upload speed, and packages installed from a URL show their download speed, both on the web page and in the toolbox Package Queue.
- **PS5:** PS5 packages now show their title ID, name and version in the Package Installer, as PS4 packages do, instead of only the file name.
- **PS4:** Plugins and homebrew written for GoldHEN or ps4-hen can use their syscalls: syscall 500 (SDK version, klog, jailbreak, process info, memory read and write, and module load and unload in another process), and syscalls 107, 108 and 198 (process list and process memory). This fixes plugins such as the YouTube ad skip plugin doing nothing. ([#88](https://github.com/ItsJokerZz/nexHEN/issues/88), [#91](https://github.com/ItsJokerZz/nexHEN/issues/91), [#98](https://github.com/ItsJokerZz/nexHEN/issues/98))

### Toolbox

- **PS5:** The development kit info panel on the home screen now reads every value the way a real kit's panel does. HDD shows free space first, then the total, as a kit does; it used to show the space in use. System Software shows the short version (for example `4.03`). Release Check Mode, TRC Check Notifications, Operation Mode and DHCP Host Name come from the same system settings a kit reads, Operation Mode uses the same words as the firmware's own panel (`Base`, `Neo` or `Native` on older firmware; `PS4 Base`, `PS4 Neo`, `PS5 Base`, `PS5 Boost`, `Trinity` or `None` on newer firmware such as 12.20), the serial number has its dashes, and a new **M.2** row shows the M.2 drive's free space and total, like HDD, or its status when it can't be used (for example `Not connected` or `Not formatted`). **DHCP Host Name** and **System Name** stay listed even when they are empty, and the **NP Debug** row is gone.
- The **Debug** page has moved out of Configuration. Its rows are now a **nexHEN** section, with the nexHEN logo, at the top of the console's own Debug Settings. **PS4:** the section is a **nexHEN** row that opens its own page, with each row's icon.
- **PS5:** Dump System UI Bundles under Debug Settings > nexHEN is now a button instead of a switch. It runs [rnps-dumper](https://github.com/ps-payload-dev/rnps-dumper), which decrypts every system UI bundle on the console to `/data/rnps_dumps/` in a few seconds, without reloading anything. The `dump_rnps` setting is gone.
- **PS5:** New **120Hz for PS4 Games** switch under Configuration > System (the `video.120hz` setting). When a PS4 game starts, nexHEN asks the display for 120Hz output, the way [ps-patch-system](https://github.com/illusionyy/ps-patch-system) does, without any firmware-specific patches. A notification says whether the display switched. Off by default. ([#48](https://github.com/ItsJokerZz/nexHEN/issues/48))
- **PS5:** New **Extra Memory for PS4 Games** switch under Configuration > System (the `memory.ps4_games` setting). When a PS4 game starts and the switch is on, nexHEN gives it all the extra direct memory the kernel allows for that game, for patches that need more than the stock amount. It reads how much room there is and gives exactly what fits, so the game still starts: about 5.7 GB more on 4.03, for about 11.4 GB in all. 256 MB of that goes to the game's flexible memory, where plugins and the game's heap live, and the game may use all of its larger flexible memory, not just the amount it asked for: about 370 MB more flexible memory for Black Ops 3. It finds what it changes in the kernel by itself, so it needs no firmware-specific offsets, no kernel patches and no hypervisor exploit, and the console puts the memory back when the game closes. A notification says when a game gets the memory. Off by default.
- New **Turn Off Instead of Rest Mode** switch under Configuration > System (the `power.skip_rest` setting). When it's on, the console turns off whenever it would go into rest mode, from the power menu or the rest timer. Off by default.
- New **Disable Rest Mode Support** switch in Debug Settings (the `no_rest` setting). When it's on and the console wakes from rest, nexHEN unloads itself: ShellUI is left stock and the daemon exits. Off by default.
- New **Running Processes** page under Plugins. It lists the system processes that are running, such as ShellUI, with how many plugins each has loaded; open one to load or unload any plugin in it, the way the folder pages do for the running game.
- New **System Processes** page in Plugin Autoload, under Every title. Pick a process, such as ShellUI, then press a plugin to load it into that process by itself whenever the process starts, such as after ShellUI restarts. These are saved in `plugins.ini` under the process name, such as `[SCESHELLUI]`; plugins under `[DEFAULT]` still load only into games.
- **PS5:** Toolbox sliders (Fan Target, overlay colours) now move with left and right on the D-pad or left stick as soon as their row is highlighted, instead of needing three presses of X to focus, select and set them.
- New **Debug Logs** switch under Debug Settings > nexHEN, for the new `debug_logs` setting. Detailed lines, such as the step-by-step folder traces, are only written to the logs while it is on; turn it off to keep the logs short. On by default.
- **PS5:** New **Debug Notifications** switch under Debug Settings > nexHEN, for the `debug_notis` setting. Turned off, the "Debug:" notifications that payloads send, such as the ELF loader, kstuff and the FTP and other service messages, are no longer shown and are written to the ShellUI log instead. It takes effect right away, and from the start of every load while it stays off. Other notifications are not affected. On by default.
- **PS5:** The **Fan Target** slider now shows a fan target set by another app, such as Breeze or NexusFramework, and nexHEN keeps that target instead of putting its own back. **PS4:** Fan Target now goes down to 45 °C (50 °C on PS5). ([#116](https://github.com/ItsJokerZz/nexHEN/issues/116))
- **Update nexHEN** asks **NIGHTLY** or **RELEASE** instead of Yes or No. RELEASE gets the latest release as before; NIGHTLY gets the latest build of the nightly branch. Back cancels. The choice is remembered in the new **Nightly Builds** switch under Debug Settings > nexHEN (the `nightly` setting), which the update check follows too.
- Nightly builds are now downloaded from the nightly branch's latest GitHub Actions build through [nightly.link](https://nightly.link), so no GitHub account is needed; there is no longer a "nightly" release.
- New **Auto Update** switch under Debug Settings > nexHEN (the `auto_update` setting). The first time nexHEN loads after a boot, it downloads and installs a newer build of the chosen channel, release or nightly, instead of only saying one is available. On by default.
- Downloading cheats, patches or an update, and installing a package, now shows a progress bar on its row, with how much has been downloaded, the speed and the percentage under it, the way GoldHEN does.
- **Download All Cheats** now downloads the cheat repository as one archive and unpacks it, so it takes seconds instead of minutes; if the archive cannot be downloaded it falls back to getting each file. Its progress bar fills from the first download, and shows **Unpacking** with a file count while the files are written.
- Date and Time's **Update Source** has three more time servers: NTP Pool (pool.ntp.org), Cloudflare (time.cloudflare.com) and Alibaba (ntp.aliyun.com), for networks where Google's time server doesn't answer. Network is now called Google (time.google.com). ([#113](https://github.com/ItsJokerZz/nexHEN/issues/113))
- **PS5:** A `kstuff.elf` placed in `/data/nexHEN/assets/services` is loaded instead of the bundled kstuff-ng, so a newer kstuff can be used without waiting for a nexHEN release. ([#115](https://github.com/ItsJokerZz/nexHEN/issues/115))

### Home screen (PS4)

- **Hide PSN Tiles on Home Screen** now also hides Account Management in Settings, and Upload/Download Saved Data and Check for Update in a game's options menu.
- A game's options menu no longer lists Health and Safety Information or Intellectual Property Notices.

### Game names

- New **★ Rename** entry in a game's options menu, on both consoles. It opens the keyboard with the game's current name; the new name can be up to 128 bytes. Leave it empty, or type the original name, to go back to the original. Names are saved in `/data/nexHEN/title_names.json`.
- **PS5:** A renamed game shows its new name everywhere the system shows a game's name: home screen tiles, the name under the selected tile, the game's hub, the Game Library and folders.
- A renamed game shows its new name in the toolbox too, such as in Plugin Autoload.
- **PS4:** A renamed game shows its new name on home screen tiles and in the Library.
- Plugin Autoload now shows each game's icon next to its name.
- A renamed game's Information page shows its new name too.

### Play time

- nexHEN now keeps track of how long each game is played, counting only while the game is open and the console is not in rest mode. The times are saved in `/data/nexHEN/playtime.dat`. ([#101](https://github.com/ItsJokerZz/nexHEN/issues/101))
- Play time is shown in years, months, days, hours, minutes and seconds, starting from the largest one that isn't zero, such as `2D 3H 0M 15S`.
- A game's Information page shows its **Play time** as the first row.

### Information page

- A game's Information page now shows the version that is installed, including any update, the same version as the title ID label on the home screen. It used to show the version of the base game.
- The **Download status** and **Starting the app** rows are gone from a game's Information page. **PS4:** these are **Download Status** and **Application Starting**.
- **PS4:** A game's **Size** is now the size of its installed game, update and add-on files. Fake packages could report a wrong size, such as 500.5 GB for a 64 GB game.

### Payloads and services

- At [John Törnblom](https://github.com/john-tornblom)'s request, the bundled ELF loader and FTP, kernel log, web, shell and debug servers are now their own renamed projects: elfldr-nxg, ftpsrv-nxg, klogsrv-nxg, websrv-nxg, shsrv-nxg and gdbsrv-nxg. Problems with a service belong in that service's own repository unless nexHEN is clearly the cause, and never with [John](https://github.com/john-tornblom) or the [ps4-payload-dev](https://github.com/ps4-payload-dev) and [ps5-payload-dev](https://github.com/ps5-payload-dev) projects. Their files carry the new names too, such as `ftpsrv_nxg.elf`, and every bundled service now lives in `/data/nexHEN/assets/services`. The old copies in `/data/nexHEN/assets` are removed. The names they run under on the console are unchanged. ([#100](https://github.com/ItsJokerZz/nexHEN/issues/100))
- Old copies of those payloads in `/data/nexHEN/payloads` or `/data/payloads` (for example `ftpsrv-ps5.elf` or `elfldr-ps4.bin`) are replaced with the matching `_nxg` file when nexHEN loads, and their autoload setting moves to the new name.
- Payloads and Plugins now have a page for each folder they come from, instead of one long list. For example, **nexHEN Payloads** holds `/data/nexHEN/payloads`, and another app's folder such as `/data/recompstore/payloads` gets a page of its own. Each folder's row shows how many payloads or plugins it holds. Load at Startup still lists every payload in one list, so the load order stays the same across folders. ELF plugins in `/data/nexHEN/plugins` are no longer listed as payloads.
- Payloads, plugins, packages, cheats and patches are all found the same way: in nexHEN's own folder, in `/data/<kind>`, in any HEN's or app's folder such as `/data/GoldHEN/<kind>` or `/data/etaHEN/<kind>`, and in `/mnt/usb#/<kind>` and `/mnt/ext#/<kind>`, where `<kind>` is `payloads`, `plugins`, `pkgs`, `cheats` or `patches`. Packages are still found in the root of a drive too; nothing else is.
- **PS5:** The Payload Manager page is gone. Payload Manager's payloads in `/data/pldmgr/payloads` now get a folder page under Payloads like any other app's.
- Cheats are read from every `cheats` folder above, not just nexHEN's and GoldHEN's.
- When loading nexHEN brings a newer version of a service, a copy of that service that was already running is stopped so the new one takes over. Before, the old copy kept running until the next reboot. The ELF loader is not restarted this way, since nexHEN itself is loaded through it.

### Logs

- Error codes in the logs now come with their name and meaning, from an error table for each console that nexHEN installs as `/data/nexHEN/assets/errors.table`, for example `0x80020002 SCE_KERNEL_ERROR_ENOENT (No such file or directory)` instead of a bare number. This covers every system call nexHEN checks, including thread and file errors.
- Failures that used to be ignored silently, such as a system library call returning an error, are now logged. Calls that repeat every second, such as the overlay readings, log only their first failure.

### Folders (PS5)

- Folder icons now have the same translucent card behind them as the Media Gallery and Game Library tiles, instead of a flat grey square.
- A game that is uninstalled is taken out of its folder within a few seconds, and a folder left with no games is deleted.

### Fixes

- **PS4:** Starting nexHEN's `payload.bin` from a Vue exploit works again. The payload now hands nexHEN to the ELF loader first and saves itself afterwards, so it finishes before Vue closes it. ([#120](https://github.com/ItsJokerZz/nexHEN/issues/120))
- **PS4:** Opening the Package Installer no longer crashes ShellUI.
- **PS4:** Finishing or cancelling **★ Rename** now goes back to where you were. Before, it left an empty Settings screen that only the PS button closed.
- **PS4:** The download progress text under a progress bar fits on one line instead of wrapping onto a second.
- **PS5:** Installing a package that updates an installed game no longer crashes nexHEN, which sent you back to the home screen and restarted nexHEN.
- If nexHEN's background process has to be restarted, it no longer sends you back to the home screen.
- `/system_tmp` is grown to 128 MB and 8,192 files when nexHEN loads. On retail consoles it holds only 256 KB, so a payload's or app's files there could fill it and make others fail with "No space left on device".
- Payloads set to load at startup now start once per boot. Sending nexHEN again, or updating it, no longer starts a second copy of a payload that replaced itself, such as BetterLAN after its own update. On PS5 that second copy could freeze ShellUI while a game was running.
- **PS5:** Deleting the game or app you have selected on the home screen now moves the selection to the next tile. Before, the home screen kept showing the deleted title's name and buttons.
- The overlay's RAM and VRAM totals are now the running game's own memory, such as about 11.4 GB for a PS4 game with extra memory or 12.4 GB for a PS5 game, instead of a fixed 8 GB, 10 GB or 16 GB that was not the game's memory.
- **PS5:** Pressing X on a game in a folder now starts it right away. On some firmware, such as 4.03, it opened the game's hub instead.
- **PS5:** If nexHEN can't add folders to a home screen row, the row is now shown as normal instead of being left empty. ([#87](https://github.com/ItsJokerZz/nexHEN/issues/87))
- Loading a plugin from the toolbox right after a game starts no longer fails with "No such file or directory". The game could not see `/data` yet, so nexHEN now makes `/data` available to the game before loading the plugin.
- Opening Plugins right after starting a game no longer leaves the page empty until it is reopened. A plugin page opened while the game is still starting now fills in by itself once the game is ready.
- Turning on the web server no longer fails with "websrv did not open port 8080". On PS5, nexHEN looked for the server under the wrong name, so it never saw it running and turned the switch back off, and turning it off did not stop it. On consoles where it takes more than a few seconds to start, it is left running and opens the port once it is ready. ([#73](https://github.com/ItsJokerZz/nexHEN/issues/73))
- **PS5:** The game overlay is now hidden while a game has a PS VR or PS VR2 headset open. Before, nexHEN could not read the headset state of a PS5 game, so the overlay kept drawing in VR, and PS VR2 games were not checked at all. The overlay is only hidden while the game itself has the headset open, not whenever a headset is connected.
- **PS5:** nexHEN's own notifications no longer go missing on consoles set to a time zone ahead of UTC. Their 5-minute expiry was counted from UTC, so a console that compares it against local time could treat them as already expired. ([#73](https://github.com/ItsJokerZz/nexHEN/issues/73))
- **PS5:** Deleting the last folder no longer removes the Game Library tile from the home screen. ([#86](https://github.com/ItsJokerZz/nexHEN/issues/86))
- **PS4:** Highlighting the USB Music Player tile no longer crashes ShellUI (CE-36329-3) when music is on a USB drive. nexHEN's options menu hook didn't pass back the menu item the system returns, and the music player's menu uses it. ([#50](https://github.com/ItsJokerZz/nexHEN/issues/50), [#120](https://github.com/ItsJokerZz/nexHEN/issues/120))
- **PS4:** Closing a game, or a game restarting itself (such as Call of Duty: Ghosts going from single player to multiplayer, or Devil May Cry HD Collection starting DMC1), no longer causes a kernel panic while the FPS counter is on. ([#109](https://github.com/ItsJokerZz/nexHEN/issues/109), [#96](https://github.com/ItsJokerZz/nexHEN/issues/96))
- **PS5:** Title IDs now show on home screen tiles on firmware 5.xx and 6.xx, where turning on **Show Title IDs on Home Screen** changed nothing. Those home screens read the setting through a different part of the system than 4.xx does. ([#124](https://github.com/ItsJokerZz/nexHEN/issues/124))
- **PS5:** With **Show Title IDs on Home Screen** on, newer firmware such as 14.40 now shows the title ID and version under the selected tile, as 4.03 does. Before, the title ID covered the top of every tile.
- **PS5:** **Hide PSN Tiles on Home Screen** is now on PS5 too. It removes PlayStation Plus, PlayStation Store, Welcome, Discover and Live TV on PS5 from the home screen, and is off by default. Before, the PlayStation Store tile was always hidden.
- **PS4:** The **★ nexHEN Toolbox** caption is centered under the toolbox icon on the home screen again. It had drifted to the right since the title got wider.
- **PS4:** On a console that isn't signed in, the toolbox icon on the home screen shows the toolbox caption instead of "Sign in to PlayStation Network and join PlayStation Plus".
- **PS4:** Title ID labels under home tiles keep the version when the tile isn't selected. Some labels were a few pixels too wide and dropped it.
- With **Mount USB and External Drives** on, closing a game no longer leaves its sandbox folder behind in `/mnt/sandbox`. The drives are now released the moment the game exits, before the system cleans up the sandbox. Before, the cleanup also looked through the mounted drive and could delete empty folders on it.
- Sandbox folders left behind by a closed game are now removed automatically on both consoles, without touching anything on a drive that is still mounted inside them.
- **PS4:** With **Hide PSN Tiles on Home Screen** on, returning to a game no longer makes the home screen reload its rows over and over in the background, which slowed the system until the game was closed.
- **Update nexHEN**, the update check and cheat downloads no longer fail with "sceSslInit is missing". nexHEN only searched the first 199 loaded libraries for the system's secure connection library, and on some consoles (seen on 11.00 and 14.02) it is loaded far past that. ([#99](https://github.com/ItsJokerZz/nexHEN/issues/99))
- **PS5:** The plugin Autoload list now includes games installed on an external drive. Only games on the internal SSD were listed. ([#90](https://github.com/ItsJokerZz/nexHEN/issues/90))
- Turning on a plugin no longer logs a false "Unable to open" error for the copy it is about to make.
- **PS5:** Trying to make a 17th folder now shows a message that 16 is the most nexHEN supports. Before, the folder was silently not created after you named it. ([#85](https://github.com/ItsJokerZz/nexHEN/issues/85))
- **PS5:** A folder's icon now updates when one of its games gets a new icon. Before, it kept showing the old icon, even after a reboot.
- **PS5:** Closing a game started from a folder no longer leaves you stuck in the folder's games. Circle and Up now take you back to the home row; before, Circle did nothing and Up left the home screen drawn wrong until you changed pages. ([#85](https://github.com/ItsJokerZz/nexHEN/issues/85))
- Payloads set to load at startup, such as NanoDNS, no longer fail with "The loader did not start the payload" when the ELF Loader is still starting. nexHEN now waits for the loader to accept payloads first. ([#75](https://github.com/ItsJokerZz/nexHEN/issues/75))
- A cheat whose original bytes don't match the running game is no longer applied, and a notification says it doesn't match this version of the game. Writing it anyway could freeze the game. ([#70](https://github.com/ItsJokerZz/nexHEN/issues/70))
- A service switched off in the toolbox, such as the web server, no longer turns itself back on the next time nexHEN loads. If it was still running, it is stopped. Before, a service that was running, or any program using its port, made nexHEN switch it back on.
- **PS5:** Uninstalling a game from an open folder in the Game Library no longer closes the folder. The folder stays open and the game drops out of it.
- **PS5:** When the home row updates, for example after a game is uninstalled or a folder changes, the tile you had selected stays selected instead of the selection jumping back to the first tile.
- **PS5:** Putting the console in rest mode within 30 seconds of loading nexHEN no longer leaves the toolbox and other nexHEN features missing after it wakes. ShellUI restarts when the console rests, and nexHEN took that restart for a crash. ([#121](https://github.com/ItsJokerZz/nexHEN/issues/121))
- **Download All Cheats** now shows how many files it has downloaded every 500 files, since getting every cheat takes several minutes. Pressing a download button while a download is running now says so instead of doing nothing. ([#75](https://github.com/ItsJokerZz/nexHEN/issues/75))
- Calls nexHEN makes inside ShellUI or a running game no longer overwrite the memory just below the stack of the thread they run on. That memory can still be in use by the thread, so a call could corrupt it and freeze ShellUI or the game.
- **PS5:** Loading nexHEN again while it is already running no longer leaves ShellUI frozen when loading into it fails. Reading the failure's error code overwrote memory in a running ShellUI thread, and ShellUI hung until the system restarted it.

</details>

<br>

<details>
<summary><strong>v1.10</strong></summary>

### Package installer

- **PS4:** Packages selected under `/data`, including web uploads, are now registered with the installer using its `/user/data` path. Local updates use the installed game's primary slot.
- **PS4:** When a local install hits duplicate-task error `0x80990015` or `0x80990086`, nexHEN checks whether the matching task failed before removing it and retrying once. Active downloads are preserved.
- **PS4:** If a task disappears from system Downloads, the queue keeps its error message. Failed tasks now log the transfer and copy progress for troubleshooting.
- **PS5:** A failed status poll near the end of an install no longer marks it complete. A stalled install reports the last known progress without assuming the base game is missing.
- **PS5:** An update no longer shows as installed the moment it starts. The game it updates is already playable, so nexHEN now waits for the update itself to finish.
- Stop now cancels an install that is paused, instead of only removing it from the queue while the console kept installing.
- Resuming a paused install no longer risks the queue starting a second copy of it.
- Retry only appears on installs that failed. In the toolbox queue, pressing a finished install no longer installs it again.
- Links sent to the package installer are followed through any redirects first, and the installer gets the final address. If that address doesn't end in `.pkg`, `?.pkg` is added to it (`&.pkg` when it already has a query), so the system accepts it as a package.

### Folders and home screen (PS5)

- Folder actions recognize more title URLs and can be selected even when Check for Update is disabled. Opening a second title's menu quickly no longer suppresses its entries.
- After a folder refresh, focus follows the selected tile if it moved. Incomplete rows are left intact while the home screen loads, and Game Library and Media Library tiles stay outside custom folders.
- The folder UI checks that the required Recoil functions are available before using them. On firmware where the home screen has no Recoil, such as 5.10, 9.00 and 9.20, it threw `TypeError: undefined is not a function` on the first render, the system UI crashed while nexHEN loaded, and the toolbox never appeared. ([#42](https://github.com/ItsJokerZz/nexHEN/issues/42), [#40](https://github.com/ItsJokerZz/nexHEN/issues/40), [#57](https://github.com/ItsJokerZz/nexHEN/issues/57), [#71](https://github.com/ItsJokerZz/nexHEN/issues/71), [#72](https://github.com/ItsJokerZz/nexHEN/issues/72), [#26](https://github.com/ItsJokerZz/nexHEN/issues/26), [#59](https://github.com/ItsJokerZz/nexHEN/issues/59))
- Folders now work on firmware 6.xx and 7.xx, where Add to Folder never appeared in a game's Options menu. ([#44](https://github.com/ItsJokerZz/nexHEN/issues/44), [#38](https://github.com/ItsJokerZz/nexHEN/issues/38), [#51](https://github.com/ItsJokerZz/nexHEN/issues/51), [#9](https://github.com/ItsJokerZz/nexHEN/issues/9))
- The nexHEN entry in the Control Center now appears on firmware 6.xx and 7.xx, where it was left out.
- Folders now load on firmware 8.xx, where the home screen is built differently and nexHEN never reached it, so Add to New Folder was missing. ([#80](https://github.com/ItsJokerZz/nexHEN/issues/80))
- Web app tiles, such as a payload manager or an exploit host, now open from inside a folder. Before, folders gave every title the game launch link, so these tiles failed with CE-105573-3 there while working from the home screen. ([#82](https://github.com/ItsJokerZz/nexHEN/issues/82))
- The home row no longer grows past the number of tiles the system can show. Extra folders used to push the Game Library tile off the row and leave its name drawn over the folders; now the oldest games that aren't in a folder make room instead, and stay in the Game Library. ([#74](https://github.com/ItsJokerZz/nexHEN/issues/74), [#76](https://github.com/ItsJokerZz/nexHEN/issues/76), [#55](https://github.com/ItsJokerZz/nexHEN/issues/55))
- Games put in a folder no longer leave the home row short. On firmware 6.xx and later, games that had moved to the Game Library because the row was full come back to fill the free spots.

### Loading (PS5)

- Loading into the system UI no longer logs "Could not inject into SceShellUI" when it actually worked.
- When nexHEN can't confirm it loaded into the system UI, it checks whether it actually started before doing anything else. If it did, it is kept rather than loaded a second time. If it didn't, nexHEN tries again up to three times, 5 seconds apart.
- nexHEN now loads into the system UI on firmware 3.xx, where it used to give up and leave no toolbox. That firmware has an older version of the function nexHEN uses to open the toolbox and folder pages, and nexHEN now uses it there. ([#58](https://github.com/ItsJokerZz/nexHEN/issues/58))
- Notifications stay queued for up to 5 minutes instead of 30 seconds, so a busy notification queue on 13.60 no longer drops them or shows them late. ([#73](https://github.com/ItsJokerZz/nexHEN/issues/73))

### Payloads and services (PS4)

- BIN payloads go straight to the BIN loader instead of being copied to `/system_tmp` first, so large BINs no longer fail for lack of space. ([#19](https://github.com/ItsJokerZz/nexHEN/issues/19), [#22](https://github.com/ItsJokerZz/nexHEN/issues/22))
- Starting a payload while the ELF Loader is off now tells you to turn it on in the toolbox, instead of saying the loader did not start the payload. ([#75](https://github.com/ItsJokerZz/nexHEN/issues/75))
- Turning the ELF Loader back on, or starting a service that needs it, no longer leaves nexHEN's daemon dead. Payloads and services work again afterwards without re-running the exploit. ([#62](https://github.com/ItsJokerZz/nexHEN/issues/62), [#63](https://github.com/ItsJokerZz/nexHEN/issues/63))

### Home screen (PS4)

- Title ID labels under home tiles use a smaller font on 6.xx and earlier, where they were drawn larger than on newer firmware and ran into each other.
- Title ID labels that are wider than their tile now show just the title ID, so they no longer run into the next tile. The version still shows when the tile is selected and has room for it.
- In the Console Info Overlay, the nexHEN version is always the last line. On 6.xx it used to appear above Model Name.
- Hide PSN Tiles on Home Screen now removes What's New, PlayStation Store and Live from PlayStation from the home row on 9.00 and other firmware whose home row query takes no arguments. Before, the setting left those tiles in place there. ([#52](https://github.com/ItsJokerZz/nexHEN/issues/52))
- Hide PSN Tiles on Home Screen also hides the PlayStation Video and PS Plus apps on firmware that has them on the home row.

### Overlay

- The game overlay now stays inside the display area set in the system's screen settings. Before, it always drew at the edge of a full 1920×1080 screen, so on a TV with a smaller display area it could be cut off.
- **PS4:** The FPS counter no longer pauses the game once a second to read its frame count, which caused regular frame drops while it was on. ([#47](https://github.com/ItsJokerZz/nexHEN/issues/47))

### Payloads

- **PS5:** Payloads found in Payload Manager's folders (`/data/pldmgr/payloads`) now have their own Payload Manager page under Payloads, instead of filling the Installed Payloads list. The page only appears when there are any.
- A payload that finishes right after you start it, like a one-shot BIN, now shows a notice that it ran and finished. Before, its switch just turned itself off again, which looked like the payload had failed.
- Any `payloads` or `plugins` folder one level down in `/data` or on a drive is now searched, such as `/data/GoldHEN/plugins` or `/data/etaHEN/payloads`, so payloads and plugins from another HEN show up where they are.
- **PS4:** A payload named `payload.bin` is now listed and can be started, as long as it isn't nexHEN itself. Payloads built with [PS4-Kernel-SDK](https://github.com/Prefixmodz/PS4-Kernel-SDK) keep that name.
- **PS4:** Legacy ELF payloads that need relocating, such as position-independent builds, now start correctly instead of crashing. BIN and legacy ELF payloads no longer have a 32 MiB size limit.
- SELF payloads can now be started on both consoles. They are handed to the ELF Loader as they are, which must be on. **PS4:** `.self` payloads are now listed alongside `.elf` and `.bin`.

### Plugins

- Switching a plugin off while its game is running still unloads it, but if the game crashes during or right after the unload, nexHEN now makes sure the game isn't left paused. A paused game kept the crash message from showing and froze the console. A game can still crash if its plugin doesn't handle being unloaded. ([#65](https://github.com/ItsJokerZz/nexHEN/issues/65))
- Plugins are now recognized by what is inside the file, not only by its extension. A plain ELF plugin is started inside the game, whether it was built with the payload SDK or without a runtime like [PS4-CleanELF](https://github.com/iprintln/PS4-CleanELF). A SELF plugin is always loaded as a module.
- Unsigned `.prx` and `.sprx` modules are signed as fake SELFs for firmware 3.50 on the console before they load, so a plain module build no longer fails with `0x80020008`.

### FTP

- Plugins and other signed files now upload and download unchanged. The FTP server used to report them at their decrypted size, so FTP apps flagged a size mismatch after uploading a plugin, and a downloaded plugin came back as a plain ELF the console wouldn't load. Send `SELF` to the server to switch the old decrypted downloads back on.

### Plugin Autoload (PS5)

- Game names in the plugin Autoload list use the game's default language, instead of whichever language its metadata lists first (some showed in Arabic). ([#64](https://github.com/ItsJokerZz/nexHEN/issues/64))

### Toolbox

- Configuration > Debug has a Load into ShellUI switch for the `inject_shellui` setting. Turn it off to leave ShellUI stock from the next load; the toolbox is gone until it is turned back on in `config.ini`.
- **PS5:** The titles on the Support page are centered over their QR codes at any text size. They used to sit slightly to the left.
- **PS5:** Configuration > Debug has Dump System UI Bundles and Log Registry Reads switches for the `dump_rnps` and `log_regmgr` settings. Both take effect right away and turn themselves off the next time nexHEN loads.

### Updates

- New `load_latest` setting under `[general.debug]` in `config.ini`. Set it to `false` to boot the build you send instead of a newer downloaded update (`latest.elf`). On by default.

</details>

<br>

<details>
<summary><strong>v1.05</strong></summary>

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

- **PS5:** The home screen no longer stays blank after nexHEN loads on newer firmware. ([#3](https://github.com/ItsJokerZz/nexHEN/issues/3), [#33](https://github.com/ItsJokerZz/nexHEN/issues/33))
- **PS5:** Creating or deleting a folder no longer leaves the home screen grey until you press Circle.
- **PS5:** Circle on the home screen selects the leftmost tile again, not the second one. ([#3](https://github.com/ItsJokerZz/nexHEN/issues/3))
- **PS4:** With Title IDs on, each tile's title ID and version sit below the tile on a dark backing, as on PS5, and stay below the selected tile's Start bar while scrolling.
- **PS4:** New toolbox setting, Hide PSN Tiles on Home Screen, removes What's New, PlayStation Store and Live from PlayStation from the home row, Friends, Events, Messages and Party from the top bar, the "Sign in to PlayStation Network" message, Friends, Online Status, Broadcast, Party and Share Play from the quick menu, the account section and Purchased from the Library, and System Software Update, Notifications When Friends Go Online, Saved Data in Online Storage, Auto-Upload and Transfer Data from Another PS4 from Settings. Off by default.
- **PS4:** Delete Update is now the last entry in a game's Options menu.

### Packages

- Packages in the root of a USB or external drive now show up, not just those in its `pkgs` folder. Each drive's page in the Package Installer lists both. ([#31](https://github.com/ItsJokerZz/nexHEN/issues/31))
- **PS4:** A failed install now clears its entry from the system Downloads list, so retrying the same package no longer fails with error 0x80990086. ([#1](https://github.com/ItsJokerZz/nexHEN/issues/1))
- **PS4:** If a package is still stuck in the system Downloads list from an earlier attempt, the installer removes that entry and tries again instead of failing with 0x80990086.

### Payloads

- **PS5:** Payloads installed with Payload Manager now show up under Installed Payloads, and can be started, stopped and loaded at startup like any other payload.

### Plugins

- Fixed plugins copied with another FTP client or file manager being refused with 0x8002000d. The system only loads a module that has execute permission, so nexHEN now adds it before loading. ([#6](https://github.com/ItsJokerZz/nexHEN/issues/6), [#22](https://github.com/ItsJokerZz/nexHEN/issues/22))

### Cheats

- Cheat Source is now on both consoles, with OnionHEN's cheats (the HEN Cheats Collection) as a third choice beside etaHEN and GoldHEN. ([#2](https://github.com/ItsJokerZz/nexHEN/issues/2))
- **PS4:** Cheat downloads skip PS5 titles. The PS5 downloads cheats for both consoles.
- **PS4:** Cheats already in GoldHEN's `/data/GoldHEN/cheats` folder are used too, so they don't need downloading again.
- **PS4:** Fixed cheat and update downloads failing from every source when the system's network libraries were not set up for nexHEN. ([#28](https://github.com/ItsJokerZz/nexHEN/issues/28), [#78](https://github.com/ItsJokerZz/nexHEN/issues/78))

### Overlay

- **PS4:** The FPS counter now works on every supported firmware, not just 11.00. ([#29](https://github.com/ItsJokerZz/nexHEN/issues/29), [#78](https://github.com/ItsJokerZz/nexHEN/issues/78))
- When the FPS counter shows no reading, the logs now say why: the game and overlay settings seen, the step that failed, and the first reading.

### Updates

- Update nexHEN now downloads from the official nexHEN releases instead of the testing repository.
- nexHEN checks for a new release once per boot and shows a notification when one is out, so you can update from the toolbox.

</details>

## v1.00

- First public release.
