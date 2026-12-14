# Vendored nanoDNS source

- Upstream: https://github.com/drakmor/nanoDNS
- Upstream revision: 21edab7
- Upstream release: 0.4
- Source file: main.c (verbatim import)
- License: GPL-3.0; see LICENSE in this directory.
- Imported on: 2026-12-14

The PS4 and PS5 makefiles are kept separate and build against their respective
payload SDKs. The nexHEN daemon Makefile builds the platform-specific ELF and
embeds it in the daemon asset object. This source/build integration does not
yet start the payload or redirect console DNS traffic. Those runtime steps must
be implemented separately; do not treat this vendoring step as DNS activation.
