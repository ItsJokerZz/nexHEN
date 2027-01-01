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

# nexHEN toolbox

The ★ nexHEN Toolbox lives in the system Settings and the quick menu. On PS4 the quick menu also has shortcuts straight to Toolbox, Payloads, Plugins, Cheats & Patches, Package Installer and Configuration. Defaults and the `config.ini` keys behind each option are in [configuration.md](configuration.md#configini).

- [Pages](#pages)
- [Configuration](#configuration)
  - [Services](#services)
  - [Game Overlay](#game-overlay)
  - [System](#system)
  - [Date and Time](#date-and-time)
  - [Controller Shortcuts](#controller-shortcuts)
- [Debug Settings](#debug-settings)

## Pages

- **Package Installer**: every package found, grouped by where it is ([where nexHEN looks](configuration.md#where-nexhen-looks-for-files))
  - **Install All**: installs every package in that group, except the ones nexHEN already installed since it started and that are still on the console
  - **Overwrite Installed Packages** (PS4): installs over a game, update or add-on that is already installed. The installed copy is removed first, and the game is closed if it is running. Packages installed from a URL are not covered. The PS5 already does this by itself
  - Each package: press to install or queue it; its row updates while it installs and shows Queued, Installing with a progress bar, Paused, Installed or Install failed; press a finished one to install it again
  - A drive with more than 64 packages gets **Previous Page** and **Next Page** rows, so every package can be picked
  - The address to upload a package or add a link from a browser; uploads show their speed, and packages installed from a URL show their download speed, in the web page and the toolbox Package Queue
  - **Installation Queue**: waiting, installing and finished packages
    - **Clear Queue**: removes every entry and cancels the one installing
    - Each entry: press a failed one to retry it; remove it with Square
- **Payloads**
  - A page for each folder with payloads: **nexHEN Payloads** (`/data/nexHEN/payloads`), **Data Payloads** (`/data/payloads`), a drive's `payloads` folder, or another HEN's or app's folder such as `/data/recompstore/payloads` or Payload Manager's `/data/pldmgr/payloads`; press a payload to start or stop it
  - **Load at Startup**: every payload, from any folder; press one to load it whenever nexHEN loads; reorder with L1 and R1
    - **Wait** rows (PS5): Square on a payload adds a 5-second wait after it, for a payload that needs time before the next one loads. Move the row with L1 and R1, press it to step through 1, 3, 5, 10, 15, 30 and 60 seconds, change it by one second with Left and Right, and remove it with Square or by going below 1 second
- **Plugins**
  - **Plugin Autoload**: pick **Every title** or an installed game, listed with its icon, then press a plugin to load it by itself when that title starts. **System Processes**, under Every title, does the same for a process such as ShellUI, loading the plugin whenever that process starts (saved in `plugins.ini` under the process name, such as `[SCESHELLUI]`; `[DEFAULT]` plugins never load into processes)
  - **Running Processes**: the system processes that are running, such as ShellUI, with how many plugins each has loaded; open one and press a plugin to load or unload it in that process
  - A page for each folder with plugins, such as **nexHEN Plugins** (`/data/nexHEN/plugins`) or `/data/GoldHEN/plugins`; with a game running, press a plugin to load or unload it. ELF plugins stay loaded until the game closes
- **Cheats & Patches**: the cheats for the running game; press one to turn it on or off, switch cheat files with L1 and R1
  - **Plugins**: the same page as the game's row in Plugin Autoload. Opened from a game's options menu, this is for that game, running or not
  - **Patches**: the patches for the game's installed version, in the format of illusionyy's [ps-patch-system](https://github.com/illusionyy/ps-patch-system); press one to turn it on or off. It applies the next time the game starts and stays applied in that game until it closes. Turning it off stops it being applied the next time the game starts; it does not undo it in the running game. Opened from a game's options menu, this shows that game's patches, running or not
    - **Download Patches**: the latest patches from the Patch Source, into its own folder in `/data/nexHEN/patches`. Downloading from one source removes the patches downloaded from the other
    - **Patch Source**: illusionyy ([PS-Game-Patch](https://github.com/illusionyy/PS-Game-Patch)), [shadPS4](https://github.com/shadps4-emu/ps4_cheats) or, on PS5, [NEO Enabler](https://github.com/gasb07/NeoEnabler). From illusionyy, the PS4 keeps the PS4 patches and the PS5 keeps the patches for both consoles; shadPS4 has PS4 patches only. NEO Enabler has patches that run PS4 games above 1080p: when one that needs PS4 Pro mode is on, the game starts in that mode, for up to 16 games at once. If a game did not start in that mode, those patches are left out and a notification says to start it again. Turn on only one resolution per game, and Extra Memory for PS4 Games too when the patch asks for 8 GiB. Its patches for Prey and Titanfall 2 are not supported
  - **Download Cheats**: shown while a game is running; the latest cheats for that game, saved in a folder for the Cheat Source, such as `/data/nexHEN/cheats/GoldHEN`. Cheats already in any other `cheats` folder, such as `/data/GoldHEN/cheats`, are read too
  - **Download All Cheats**: shown when no game is running; every cheat there is
  - While cheats, patches or an update download, their row shows a progress bar with how much has been downloaded, the speed and the percentage
  - **Cheat Source**: etaHEN, GoldHEN, [TeeKay87](https://github.com/TeeKay87/HEN-Cheats-Collection) or [shadPS4](https://github.com/shadps4-emu/ps4_cheats). The PS4 skips PS5 titles; the PS5 gets cheats for both consoles
- **Configuration**: [Services](#services), [Game Overlay](#game-overlay), [System](#system), [Date and Time](#date-and-time), [Controller Shortcuts](#controller-shortcuts)
- **Debug Settings**: the console's own debug settings, behind a one-time warning, with a **nexHEN** section at the top
- **Update nexHEN**: asks **NIGHTLY** or **RELEASE**, remembers the choice in **Nightly Builds**, then downloads `nexHEN-PS4.elf` or `nexHEN-PS5.elf` from the latest nightly build (through [nightly.link](https://nightly.link)) or the latest GitHub release and loads it only when its version and build are newer than the running one (needs the ELF Loader on)
  - Once per boot nexHEN checks the latest release in the background and shows a notification when it is newer than the running one
  - The download is kept as `/data/nexHEN/latest.elf`. Each time nexHEN loads, it starts that file instead if it is newer, and deletes it if it is older, so a build you send yourself is never replaced by a stale one
  - To boot the build you send even when `latest.elf` is newer, set [`load_latest`](configuration.md#generaldebug) to `false`
- **About**: version and build
  - **Credits**, **Testers**, **References**
  - **Support**: QR codes to donate, report issues and join the Discord

## Configuration

### Services

A switch for each service in the [service list](features.md#services); each one starts with nexHEN while it is on.

### Game Overlay

| Option | What it does |
| --- | --- |
| Show Overlay | Turns the whole overlay on or off |
| Position | Top Left, Top Center, Top Right, Bottom Left, Bottom Center or Bottom Right |
| Text Size | Small, Medium or Large |
| Display Order | Which stats come first; reorder with L1 and R1 |
| Colors | Label Red / Green / Blue, Value Red / Green / Blue, Background Red / Green / Blue and Background Opacity |
| FPS | Frame rate of the running game. On PS5, while FGNG reports added frames, **FPS** includes them and **Native FPS** shows the game's own rate. |
| Frame Time | How long each frame takes, in milliseconds |
| Lowest FPS, Average FPS | Lowest and average frame rate since the game opened |
| Play Time | How long the running game has been open |
| Console Uptime | How long the console has been on |
| CPU Frequency | Current CPU clock speed |
| CPU Usage | How busy the CPU is, averaged across all cores |
| Thread Count | Threads running on the console |
| RAM Usage, VRAM Usage | Off, Used / Total, Used / Total (%), Percentage or Used |
| Temperatures | None, CPU, SoC or Both |
| Use Fahrenheit | Temperatures in °F |
| IP Address | Network address of the console |
| Fan Speed | Cooling fan duty cycle |
| Background | Translucent panel behind the overlay |

### System

| Option | What it does |
| --- | --- |
| Fan Target | Temperature the fan works to hold, 45 to 95 °C on PS4 and 50 to 95 °C on PS5. A target another app sets is shown here and kept. If the console does not take a new target, a notification says why |
| Reset Fan Target | Restores the stock temperature target |
| Console Info Overlay | Console information on the home screen |
| Mount USB and External Drives | Makes connected drives available to apps |
| Show Title IDs on Home Screen | Title ID on each game tile |
| Hide PSN Tiles on Home Screen | PS5: removes PlayStation Plus, PlayStation Store, Welcome, Discover and Live TV on PS5 from the home screen. PS4: removes What's New, PlayStation Store and Live from PlayStation from the home row, Friends, Events, Messages and Party from the top bar, the "Sign in to PlayStation Network" message, Friends, Online Status, Broadcast, Party and Share Play from the quick menu, the account section and Purchased from the Library, and System Software Update, Notifications When Friends Go Online, Saved Data in Online Storage, Auto-Upload and Transfer Data from Another PS4 from Settings |
| Close Disc Player on Load | Closes the disc player once nexHEN has loaded from it |
| Eject Disc on Load | Ejects the disc nexHEN was loaded from |
| 120Hz for Games | PS5 only: asks the display for 120Hz when a PS4 or PS5 game starts, so turn it on before opening the game. A notification says when it is on, once if the display does not support it, and at every start of a game that cannot run at it |
| Extra Memory for PS4 Games | PS5 only: when on, gives a PS4 game all the extra memory the kernel allows when it starts (about 5.2 GB on 4.03, 256 MB of it as flexible memory); off by default |
| Turn Off Instead of Rest Mode | The console turns off whenever it would go into rest mode, from the power menu or the rest timer. Off by default |
| Remote Play | Pair a phone, PC or handheld with the console |
| Debug Menu | Off, Mini Menu or Full Menu of the console's own debug menu |

### Date and Time

| Option | What it does |
| --- | --- |
| Update Date and Time | Sets the clock now from the chosen source |
| Update Source | Google (time.google.com), Fake Date (2027/12/31), NTP Pool (pool.ntp.org), Cloudflare (time.cloudflare.com) or Alibaba (ntp.aliyun.com) |
| Update Automatically | Sets the clock every time nexHEN loads and after the console wakes from rest mode |

### Controller Shortcuts

| Option | What it does |
| --- | --- |
| Open Toolbox | Opens the toolbox, even in a game |
| Open Cheats & Patches | Opens cheats and patches for the running game |

Both take Off, Hold Share / Create or Tap Share / Create; PS4 also has Double-tap Share and Double-press PS.

### Debug Settings

The console's own debug settings, behind a one-time warning. A **nexHEN** section, with the nexHEN logo, appears at the top of that page. **PS4**: it is a **nexHEN** row that opens its own page.

| Option | What it does |
| --- | --- |
| Close Running App | Closes the app in the foreground |
| Reload ShellUI | Reloads ShellUI with nexHEN in it |
| Restart Daemon | Restarts nexHEN while keeping service payloads running |
| Load into ShellUI | Off leaves ShellUI stock from the next load, without the toolbox; turn it back on in `config.ini` |
| Debug Logs | Writes detailed debug lines to the logs; off keeps the logs short. On by default |
| Nightly Builds | Updates install the latest nightly build instead of the latest release. **Update nexHEN** turns it on or off to match the channel you pick. Off by default |
| Auto Update | The first time nexHEN loads after a boot, a newer build of the chosen channel is downloaded and installed; off only shows a notification. On by default |
| Keep kstuff Updated | **PS5:** turning it on downloads the newest kstuff-ng build, and nexHEN looks for a newer one the first time it loads after a boot. A new build is used from the next restart. Off uses your own kstuff, or the built-in one. Off by default |
| Disable Rest Mode Support | When the console wakes from rest, nexHEN unloads: ShellUI is left stock and the daemon exits. Off by default |
| Dump System UI Bundles | **PS5:** runs [rnps-dumper](https://github.com/ps-payload-dev/rnps-dumper), which decrypts every system UI bundle to `/data/rnps_dumps/`; a notification says when it is done |
| Log Registry Reads | **PS5:** logs every registry key ShellUI reads; off again the next time nexHEN loads |
| Debug Notifications | **PS5:** off hides the "Debug:" notifications payloads send and writes them to the ShellUI log instead, from the start of every load |
