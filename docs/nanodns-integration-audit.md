# nanoDNS integration audit

Date: 2026-12-14
Base: `release` at `673f6f6a2c13efe412a8072b923419988b94b077`

## Verified repository state

- `source/daemon/source/dns_status.cpp` is explicitly read-only. It calls `sceNetCtlGetInfo` for primary and secondary DNS and logs the values. On PS4 it initializes NetCtl locally; PS5 relies on initialization in the daemon startup path.
- `source/daemon/headers/daemon.h` exposes `log_console_dns_settings()`; this is diagnostic plumbing, not a DNS setter.
- `source/common/headers/payload.h` defines the daemon's managed payload-service table. Its entries are ordinary service payloads with IDs, config keys, filenames and ports; nanoDNS is not registered there.
- `docs/configuration.md` documents the existing `[services]` keys, and currently has no nanoDNS setting.
- PS4 and PS5 have distinct payload launch paths in the source. nanoDNS upstream likewise ships distinct PS4 and PS5 build targets.

## Upstream nanoDNS facts

Upstream: https://github.com/drakmor/nanoDNS

The upstream README/source describes nanoDNS 0.4 as a PS4/PS5 payload that binds DNS port 53, listens on configurable local IPv4/IPv6 addresses, applies local domain overrides, and forwards other queries to configured upstream resolvers. Its default config is written under `/data/nanodns/nanodns.ini`. The upstream release notes list PS4 1.00–14.02 and PS5 1.00–13.60.

Upstream source is GPL-3.0. Preserve its license and notices if source is vendored or modified.

## Important integration distinction

Starting a DNS proxy on loopback does not, by itself, route the console's DNS requests to it. The current nexHEN DNS code only reads the configured resolver addresses. No verified setter or supported network-configuration transaction was found in the current repository snapshot. Therefore the current code cannot honestly claim automatic console-wide DNS activation.

## Safe implementation sequence

1. Vendor or pin an upstream nanoDNS revision and preserve its GPL-3.0 notices and source provenance.
2. Add separate PS4 and PS5 build targets using the upstream SDK/toolchain requirements; do not reuse one platform ELF on the other.
3. Integrate the resulting payload through nexHEN's existing platform-specific payload launch mechanisms, with duplicate-instance prevention and explicit stop/restart handling.
4. Before claiming automatic routing, identify and verify a supported console network configuration API for each platform/firmware. If none exists, document the required manual network DNS setting to loopback and do not silently alter the user's network.
5. Keep upstream resolver addresses user-configurable. Do not silently replace them with public DNS providers.
6. Add startup health checks: bind success on port 53, upstream resolution test, and clean shutdown. If startup or health checks fail, stop nanoDNS and leave the console's existing network configuration unchanged.
7. Add PS4/PS5 CI jobs and test the resulting ELFs on hardware before release.

## Status of this audit

This document records verified findings and a safe integration sequence. It does not claim that nanoDNS has been merged, that console DNS is automatically redirected, or that either platform build has passed. Those changes require platform-specific implementation and SDK-backed build/test evidence.
