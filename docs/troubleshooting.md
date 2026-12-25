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

# Troubleshooting

## Try this first

- **Reload ShellUI** or **Restart Daemon** in **Debug Settings > nexHEN** fixes most problems without a reboot.
- If the toolbox is gone after rest mode or a crash, load nexHEN again; it takes over from the copy that was running.

## Logs

nexHEN writes its logs to `/data/nexHEN/logs/`. Grab them over FTP on port 2121; the logs from the previous load are in `previous/`.

| File | What is in it |
| --- | --- |
| `bootstrapper.txt` | Loading nexHEN and starting the services |
| `daemon.txt` | The background service: payloads, plugins, packages, the overlay |
| `shellui.txt` | The toolbox and the home screen changes |

Errors are written with their code, name and meaning, such as `0x80020002 SCE_KERNEL_ERROR_ENOENT (No such file or directory)`, so you can usually tell what went wrong from the log alone. Turn on **Debug Logs** under **Debug Settings > nexHEN** to include detailed lines such as the step-by-step folder traces; turn it off to keep the logs short.

## Kernel log

For crashes and kernel panics, the kernel log shows what happened right before. Make sure **Kernel Log Server** is on in **Configuration > Services**, connect a klog viewer or any TCP client to port 3232 on the console, then do whatever causes the problem and save everything up to the crash.

## Reporting a problem

[Open a bug report](https://github.com/ItsJokerZz/nexHEN/issues/new/choose) with your console, firmware, nexHEN version and build, the steps that cause it, and the logs above.

A problem with one of the bundled services (the ELF and BIN loaders and the FTP, kernel log, web, shell, debug and Discord RPC servers) goes to that service's own repository, listed under [services](features.md#services), unless you are sure nexHEN causes it. Never report them to John Törnblom or the ps4-payload-dev and ps5-payload-dev projects.
