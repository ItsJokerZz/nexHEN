/*
 * Read-only console DNS inspection.
 * This reports the DNS addresses exposed by libSceNetCtl; it does not change
 * network settings or claim that the console is routing through nanoDNS.
 */
#include "log.h"
#include "sdk_defs.h"
#include "system_includes.h"

#if defined(__ORBIS__) || defined(__PROSPERO__)

static const char *read_dns_address(int code, char (&value)[16]) {
  SceNetCtlInfo info{};

  if (sceNetCtlGetInfo(code, &info) < 0)
    return "unavailable";

  memcpy(value, info.ip_address, sizeof(value));
  value[sizeof(value) - 1] = '\0';

  return value[0] ? value : "empty";
}

void log_console_dns_settings() {
#ifdef __ORBIS__
  // PS4 does not initialize NetCtl in the daemon startup path.
  const int initialized = sceNetCtlInit();
  if (initialized < 0) {
    hen_log(WARN, "[DNS] NetCtl initialization failed: 0x%x", initialized);
    return;
  }
#endif

  // PS5 initializes NetCtl in main.cpp before this diagnostic runs.

  char primary[16]{};
  char secondary[16]{};

  const char *primary_value =
      read_dns_address(NET_CTL_INFO_PRIMARY_DNS, primary);
  const char *secondary_value =
      read_dns_address(NET_CTL_INFO_SECONDARY_DNS, secondary);

  hen_log(INFO, "[DNS] Read-only console DNS: primary=%s secondary=%s",
          primary_value, secondary_value);
}

#else

void log_console_dns_settings() {}

#endif
