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

<p align="center">
  <img src="source/bootstrapper/assets/images/icons/logo.png" alt="nexHEN logo" width="180">
</p>

<h1 align="center">nexHEN</h1>

<p align="center">
  One homebrew enabler for PS4 and PS5: a native toolbox, instant plugins and everything else you need, on both consoles.
</p>

<p align="center">
  <a href="https://github.com/ItsJokerZz/nexHEN/releases/latest"><img src="https://img.shields.io/github/v/release/ItsJokerZz/nexHEN?include_prereleases&style=flat-square&label=version&color=8957e5" alt="Latest version"></a>
  <a href="https://github.com/ItsJokerZz/nexHEN/releases"><img src="https://img.shields.io/github/downloads/ItsJokerZz/nexHEN/total?style=flat-square&label=downloads&color=2ea44f" alt="Downloads"></a>
  <a href="https://github.com/ItsJokerZz/nexHEN/actions/workflows/build.yml"><img src="https://img.shields.io/github/actions/workflow/status/ItsJokerZz/nexHEN/build.yml?branch=release&style=flat-square&label=build" alt="Build status"></a>
  <img src="https://img.shields.io/badge/PS4-003791?style=flat-square" alt="PS4">
  <img src="https://img.shields.io/badge/PS5-0070d1?style=flat-square" alt="PS5">
  <a href="LICENSE"><img src="https://img.shields.io/badge/GPLv3%2B-d73a49?style=flat-square" alt="License: GPLv3+"></a>
  <a href="https://discord.gg/RjG4Whf"><img src="https://img.shields.io/badge/Discord-5865f2?style=flat-square&logo=discord&logoColor=white" alt="Discord"></a>
</p>

<p align="center">
  <a href="#getting-started">Getting started</a> ·
  <a href="docs/features.md">Features</a> ·
  <a href="docs/toolbox.md">Toolbox</a> ·
  <a href="docs/troubleshooting.md">Troubleshooting</a> ·
  <a href="CHANGELOG.md">Changelog</a>
</p>

---

## Highlights

- **One HEN for PS4 and PS5**, with the same toolbox and settings on both.
- **Plugins load before the game runs**, so start-up and menu patches work too. Pick them per game from the toolbox, no ini editing.
- **A native toolbox** in Settings and the quick menu: payloads, plugins, cheats and patches, a package installer, a game overlay and more.
- **Folders on the PS5 home screen.**
- **Drop-in for other HENs**: their ports, plugins, cheats and folders keep working.
- **No reboots to recover**: reload ShellUI or restart nexHEN from the toolbox.

Everything else is in [features](docs/features.md).

## Getting started

| Console | Firmware |
| --- | --- |
| PS4 | 4.74 to 14.04 (Usable 5.xx+) |
| PS5 | Any with a kernel exploit |

Core HEN features such as fake PKG support rely on kstuff on both consoles.

1. Run the exploit for your console and firmware.
2. Load nexHEN:
   - **PS4**: load `payload.bin` from your exploit host or USB, or send `nexHEN-PS4.elf` to an ELF loader on port 9021.
   - **PS5**: send `nexHEN-PS5.elf` to an ELF loader on port 9021.
3. Open **Settings > ★ nexHEN Toolbox**, or the toolbox entry in the quick menu.

Put payloads, plugins and packages in `/data/nexHEN/payloads`, `plugins` and `pkgs` over FTP (port 2121). Files you already have from another HEN are found where they are; see [where nexHEN looks](docs/configuration.md#where-nexhen-looks-for-files).

## Reporting problems

Check [troubleshooting](docs/troubleshooting.md) first, then [open a bug report](https://github.com/ItsJokerZz/nexHEN/issues/new/choose) with the logs from `/data/nexHEN/logs/`.

> [!IMPORTANT]
> Each bundled service is its own project in [ps-payload-dev](https://github.com/ps-payload-dev). Report a problem with a service in that service's repository ([list](docs/features.md#services)), unless you are sure nexHEN causes it. **Never** report them to John Törnblom or the ps4-payload-dev and ps5-payload-dev projects.

## Documentation

| Document | What is in it |
| --- | --- |
| [Features](docs/features.md) | Everything nexHEN does, and how it fits in with other HENs |
| [Toolbox](docs/toolbox.md) | Every toolbox page and option |
| [Configuration](docs/configuration.md) | Defaults, folders and every file nexHEN keeps |
| [Troubleshooting](docs/troubleshooting.md) | Logs, the kernel log and reporting a problem |
| [Building](docs/building.md) | Building nexHEN from source |
| [Changelog](CHANGELOG.md) | What changed in each release |

## Credits

nexHEN is made by [ItsJokerZz](https://github.com/ItsJokerZz), standing on the shoulders of the PlayStation homebrew scene.

<details>
<summary><strong>Thanks to</strong></summary>
<br>

<table>
  <tr><td><a href="https://github.com/LightningMods">LightningMods</a></td><td><a href="https://github.com/john-tornblom">John Törnblom</a></td><td><a href="https://github.com/EchoStretch">EchoStretch</a></td><td><a href="https://github.com/Cryptogenic">Specter</a></td><td><a href="https://github.com/sleirsgoevy">Sleirsgoevy</a></td></tr>
  <tr><td><a href="https://github.com/earthonion">earthonion</a></td><td><a href="https://github.com/OSM-Made">OSM (Master Odin)</a></td><td><a href="https://github.com/SiSTR0">SiSTRo</a></td><td><a href="https://github.com/flatz">Flatz</a></td><td><a href="https://github.com/qwertyoruiopz">qwertyoruiopz</a></td></tr>
  <tr><td><a href="https://github.com/fail0verflow">fail0verflow</a></td><td><a href="https://github.com/kiwidoggie">Kiwidog</a></td><td><a href="https://github.com/ChendoChap">ChendoChap</a></td><td><a href="https://github.com/drakmor">Drakmor</a></td><td><a href="https://github.com/buzzer-re">Buzzer-re</a></td></tr>
  <tr><td><a href="https://x.com/Znullptr">Znullptr</a></td><td><a href="https://github.com/Al-Azif">Al-Azif</a></td><td><a href="https://github.com/BestPig">BestPig</a></td><td><a href="https://github.com/soniciso1">Sonic-Iso</a></td><td><a href="https://github.com/zecoxao">zecoxao</a></td></tr>
  <tr><td><a href="https://github.com/SocraticBliss">SocraticBliss</a></td><td><a href="https://github.com/Biorn1950">Biorn1950</a></td><td><a href="https://github.com/idc">idc</a></td><td><a href="https://github.com/Joonie86">Joonie</a></td><td><a href="https://github.com/xvortex">xvortex</a></td></tr>
  <tr><td><a href="https://github.com/red-prig">red_prig</a></td><td><a href="https://github.com/Backporter">Kernel Panic</a></td><td><a href="https://github.com/TheMagicalBlob">TheMagịcalBlob</a></td><td><a href="https://github.com/nlohmann">Niels Lohmann</a></td><td><a href="https://github.com/leethomason">Lee Thomason</a></td></tr>
  <tr><td><a href="https://github.com/kokke">kokke</a></td><td><a href="https://github.com/Larhzu">Lasse Collin</a></td><td><a href="https://github.com/ip7z">Igor Pavlov</a></td><td><a href="https://github.com/TsudaKageyu">Tsuda Kageyu</a></td><td><a href="https://github.com/m417z">Michael Maltsev</a></td></tr>
  <tr><td><a href="https://github.com/uniskz">Andrey Unis</a></td><td><a href="https://github.com/vpatkov">Vyacheslav Patkov</a></td><td><a href="https://github.com/illusionyy">illusionyy</a></td><td><a href="https://github.com/bucanero">Bucanero</a></td></tr>
</table>

…and everyone else who helped along the way <3

</details>

<details>
<summary><strong>Testers</strong></summary>
<br>

<table>
  <tr><td><a href="https://github.com/ArabPixel">ArabPixel</a></td><td><a href="https://github.com/kalaposfos">kalaposfos</a></td><td><a href="https://github.com/Zorian1337">zReal</a></td><td>Grum</td></tr>
  <tr><td><a href="https://github.com/gotay2423-sys">GOTAY</a></td><td><a href="https://github.com/RaringM">RaringM</a></td><td>Nobody64</td><td><a href="https://github.com/Optus-IV">Optus</a></td></tr>
  <tr><td><a href="https://codeberg.org/BasilBasil">Basil</a></td><td><a href="https://github.com/earthonion">earthonion</a></td><td>TRESOP</td></tr>
</table>

</details>

<details>
<summary><strong>Built on</strong></summary>
<br>

| Project | Used for |
| --- | --- |
| [etaHEN](https://github.com/etaHEN/etaHEN) and its forks, [PS4-HEN](https://github.com/Scene-Collective/ps4-hen), [Orbis Toolbox](https://github.com/OSM-Made/Orbis-Toolbox) | Reference for the HEN, toolbox and ShellUI work |
| [PS4](https://github.com/ps4-payload-dev/sdk) and [PS5](https://github.com/ps5-payload-dev/sdk) Payload SDKs, [OpenOrbis](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain), [StubMaker](https://github.com/OSM-Made/StubMaker) | Toolchains and library stubs |
| [elfldr-nxg](https://github.com/ps-payload-dev/elfldr-nxg), [NineS](https://github.com/ps-payload-dev/NineS), kstuff ([kstuff-ng](https://github.com/EchoStretch/kstuff-ng)) | Loading payloads, injection and kernel patches |
| [binldr](https://github.com/ps-payload-dev/binldr), [ftpsrv-nxg](https://github.com/ps-payload-dev/ftpsrv-nxg), [klogsrv-nxg](https://github.com/ps-payload-dev/klogsrv-nxg), [websrv-nxg](https://github.com/ps-payload-dev/websrv-nxg), [shsrv-nxg](https://github.com/ps-payload-dev/shsrv-nxg), [gdbsrv-nxg](https://github.com/ps-payload-dev/gdbsrv-nxg), [rpcsrv](https://github.com/ps-payload-dev/rpcsrv) | The BIN loader and the FTP, kernel log, web, shell, debug and Discord RPC servers |
| [ps-patch-system](https://github.com/illusionyy/ps-patch-system), [PS-Game-Patch](https://github.com/illusionyy/PS-Game-Patch) | Reference for game patches and 120Hz output, and the patch downloads |
| [NEO Enabler](https://github.com/gasb07/NeoEnabler) by gasb07 | Reference for PS4 Pro mode on PS5, and its patch downloads |
| [MinHook](https://github.com/TsudaKageyu/minhook), [nlohmann/json](https://github.com/nlohmann/json), [TinyXML-2](https://github.com/leethomason/tinyxml2), [tiny-AES-c](https://github.com/kokke/tiny-AES-c), [XZ Embedded](https://github.com/tukaani-project/xz-embedded), [zlib](https://github.com/madler/zlib) | Hooks, JSON, XML, AES and compression |
| [psdevwiki.com](https://www.psdevwiki.com) | Documentation |

</details>

## Support

- **Bugs and ideas**: [open an issue](https://github.com/ItsJokerZz/nexHEN/issues/new/choose).
- **Community**: the [Discord](https://discord.gg/RjG4Whf), which is not a support server.
- **Donations**: [GitHub Sponsors](https://www.github.com/sponsors/ItsJokerZz) <3

## License

GNU General Public License v3.0 or later; see [LICENSE](LICENSE) and [REUSE.toml](REUSE.toml).
