/*
SPDX-License-Identifier: GPL-3.0-or-later

nanoDNS service for nexHEN. Enabled with nanodns = true under [services] in
config.ini. Success is reported only after UDP queries are answered; this does
not prove that the console itself is using 127.0.0.1.
*/

#include "config.h"
#include "log.h"
#include "payload.h"
#include "process.h"
#include "system.h"
#include "system_includes.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/stat.h>

// The daemon Makefile builds nanoDNS and embeds it in this binary.
#ifdef __ORBIS__
#define DNS_PROCESS "nanodns-ps4.elf"
extern "C" const uint8_t _binary_nanodns_ps4_elf_start[];
extern "C" const uint8_t _binary_nanodns_ps4_elf_end[];
#define DNS_BLOB_START _binary_nanodns_ps4_elf_start
#define DNS_BLOB_END _binary_nanodns_ps4_elf_end
#else
#define DNS_PROCESS "nanodns.elf"
extern "C" const uint8_t _binary_nanodns_elf_start[];
extern "C" const uint8_t _binary_nanodns_elf_end[];
#define DNS_BLOB_START _binary_nanodns_elf_start
#define DNS_BLOB_END _binary_nanodns_elf_end
#endif

#ifndef NEXHEN_DNS_PORT
#define NEXHEN_DNS_PORT 53
#endif

#define DNS_DIR DATA_DIR "nanodns"
#define DNS_CONFIG DNS_DIR "/nanodns.ini"

static const char *const kDefaultConfig =
    "[general]\n"
    "log=" DNS_DIR "/nanodns.log\n"
    "debug=0\n"
    "quiet=1\n"
    "bind=127.0.0.1\n"
    "bind6=::1\n"
    "\n"
    "[upstream]\n"
    "server=62.210.38.117\n"
    "timeout_ms=1500\n"
    "\n"
    "[overrides]\n"
    "health.nexhen.invalid=127.0.0.2\n"
    "playstation.com=0.0.0.0\n"
    "*.playstation.com=0.0.0.0\n"
    "*.playstation.com.*=0.0.0.0\n"
    "playstation.net=0.0.0.0\n"
    "*.playstation.net=0.0.0.0\n"
    "*.playstation.net.*=0.0.0.0\n"
    "psndl.net=0.0.0.0\n"
    "*.psndl.net=0.0.0.0\n"
    "\n"
    "[exceptions]\n"
    "feature.api.playstation.com\n"
    "*.stun.playstation.net\n"
    "stun.*.playstation.net\n"
    "ena.net.playstation.net\n"
    "post.net.playstation.net\n"
    "gst.prod.dl.playstation.net\n";

static sockaddr_in local_dns() {
  sockaddr_in address{};

  address.sin_family = AF_INET;
  address.sin_port = htons(NEXHEN_DNS_PORT);
  address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

  return address;
}

// Sends one A query to the local engine. With expected set, the answer must
// be that address; otherwise any successful answer counts.
static bool dns_query(const char *name, const char *expected, int timeout_ms) {
  uint8_t packet[512] = {0x4e, 0x58, 0x01, 0x00, 0x00, 0x01};
  size_t length = 12;

  for (const char *label = name; *label;) {
    const char *dot = strchr(label, '.');
    size_t size = dot ? (size_t)(dot - label) : strlen(label);

    if (!size || size > 63 || length + size + 6 > sizeof(packet))
      return false;

    packet[length++] = (uint8_t)size;
    memcpy(packet + length, label, size);
    length += size;
    label += size + (dot ? 1 : 0);
  }

  const uint8_t tail[] = {0, 0, 1, 0, 1};
  memcpy(packet + length, tail, sizeof(tail));
  length += sizeof(tail);

  int fd = socket(AF_INET, SOCK_DGRAM, 0);

  if (fd < 0)
    return false;

  sockaddr_in address = local_dns();
  uint8_t reply[512];
  ssize_t count = -1;

  if (!connect(fd, (sockaddr *)&address, sizeof(address)) &&
      send(fd, packet, length, 0) == (ssize_t)length) {
    pollfd waiting{fd, POLLIN, 0};

    if (poll(&waiting, 1, timeout_ms) > 0)
      count = recv(fd, reply, sizeof(reply), 0);
  }

  close(fd);

  if (count < 16 || reply[0] != 0x4e || reply[1] != 0x58 ||
      !(reply[2] & 0x80) || (reply[3] & 0x0f) || !(reply[6] | reply[7]))
    return false;

  if (!expected)
    return true;

  in_addr wanted{};

  return inet_pton(AF_INET, expected, &wanted) == 1 &&
         !memcmp(reply + count - 4, &wanted, 4);
}

static bool port_taken() {
  int fd = socket(AF_INET, SOCK_DGRAM, 0);

  // If the socket cannot be inspected, fail closed instead of launching a
  // second server that is likely to collide with an existing listener.
  if (fd < 0)
    return true;

  sockaddr_in address = local_dns();
  const bool taken = bind(fd, (sockaddr *)&address, sizeof(address)) != 0;

  close(fd);

  return taken;
}

// Never overwrites a config the user already has.
static void write_default_config() {
  mkdir(DNS_DIR, 0777);

  if (path_exists(DNS_CONFIG))
    return;

  FILE *file = fopen(DNS_CONFIG, "w");

  if (!file)
    return;

  fputs(kDefaultConfig, file);
  fclose(file);
}

static void report(const char *message) {
  hen_log(INFO, "[DNS] %s", message);
  notify("%s", message);
}

extern "C" {
int sceNetInit(void);
int sceNetPoolCreate(const char *, int, int);
int sceNetPoolDestroy(int);
int sceNetResolverCreate(const char *, int, int);
int sceNetResolverStartNtoa(int, const char *, struct in_addr *, int, int, int);
int sceNetResolverDestroy(int);
}

static std::string console_dns(int code) {
  SceNetCtlInfo info{};

  if (sceNetCtlGetInfo(code, &info) < 0)
    return "unknown";

  const char *text = (const char *)info._pad;

  return std::string(text, strnlen(text, 16));
}

// Resolves the health name through the system resolver, not through our own
// socket: only an answer of 127.0.0.2 shows the console is using nanoDNS.
static bool console_routed() {
  sceNetInit();

  const int pool = sceNetPoolCreate("nexhen-dns", 16 * 1024, 0);

  if (pool < 0)
    return false;

  const int resolver = sceNetResolverCreate("nexhen-dns", pool, 0);
  bool routed = false;

  if (resolver >= 0) {
    in_addr answer{};
    in_addr wanted{};

    routed = inet_pton(AF_INET, "127.0.0.2", &wanted) == 1 &&
             sceNetResolverStartNtoa(resolver, "health.nexhen.invalid", &answer,
                                     2 * 1000 * 1000, 1, 0) >= 0 &&
             answer.s_addr == wanted.s_addr;

    sceNetResolverDestroy(resolver);
  }

  sceNetPoolDestroy(pool);

  return routed;
}

static std::atomic_bool dns_check_running{false};

static void *dns_check_thread(void *launched_flag) {
  struct CheckGuard {
    ~CheckGuard() { dns_check_running.store(false); }
  } guard;

  const bool launched = launched_flag != nullptr;
  bool healthy = false;

  for (int i = 0; i < 10 && !healthy; ++i) {
    healthy = dns_query("health.nexhen.invalid", "127.0.0.2", 500);

    if (!healthy)
      usleep(200000);
  }

  if (!healthy) {
    pid_t pid = find_proc_by_name(DNS_PROCESS);

    if (launched && pid > 0)
      kill(pid, SIGTERM);

    report("nanoDNS failed the local test (check the health rule in " DNS_CONFIG
           ")");
    return nullptr;
  }

  if (!dns_query("example.com", nullptr, 3000)) {
    report("nanoDNS answers locally, but the upstream DNS test failed");
    return nullptr;
  }

  const std::string primary = console_dns(NET_CTL_INFO_PRIMARY_DNS);
  const std::string secondary = console_dns(NET_CTL_INFO_SECONDARY_DNS);

  hen_log(INFO, "[DNS] Console DNS: primary=%s secondary=%s", primary.c_str(),
          secondary.c_str());

  if (console_routed())
    report("nanoDNS is active: the console resolves through it");
  else
    notify("nanoDNS is running, but the console is not confirmed to use it "
           "(primary DNS: %s)",
           primary.c_str());

  return nullptr;
}

// Serialize startup so repeated service initialization cannot create
// multiple network-wait or health-check threads.
static pthread_mutex_t dns_start_lock = PTHREAD_MUTEX_INITIALIZER;
static bool dns_waiting_for_network = false;

static bool console_online() {
  const std::string ip = console_dns(NET_CTL_INFO_IP_ADDRESS);

  return !ip.empty() && ip != "unknown" && ip != "0.0.0.0";
}

// The spawn stays on the caller's thread so it never races the other payloads.
static void launch_dns() {
  pid_t running = find_proc_by_name(DNS_PROCESS);
  bool launched = false;

  if (running <= 0) {
    if (port_taken()) {
      report("nanoDNS not started: UDP port 53 is already in use");
      return;
    }

    write_default_config();

    if (spawn_payload(DNS_PROCESS, const_cast<uint8_t *>(DNS_BLOB_START),
                      (size_t)(DNS_BLOB_END - DNS_BLOB_START)) <= 0) {
      report("nanoDNS failed to start");
      return;
    }

    launched = true;
  }

  if (dns_check_running.exchange(true))
    return;

  pthread_t thread;

  if (pthread_create(&thread, nullptr, dns_check_thread,
                     launched ? (void *)1 : nullptr)) {
    dns_check_running.store(false);

    if (launched) {
      pid_t pid = find_proc_by_name(DNS_PROCESS);
      if (pid > 0)
        kill(pid, SIGTERM);
    }

    hen_log(WARN, "[DNS] Could not create the check thread");
    return;
  }

  pthread_detach(thread);
}

static void *dns_wait_thread(void *) {
  while (config_enabled("services.nanodns") && !console_online())
    usleep(10 * 1000 * 1000);

  pthread_mutex_lock(&dns_start_lock);
  dns_waiting_for_network = false;

  // Recheck both conditions after acquiring the lock.
  if (config_enabled("services.nanodns") && console_online())
    launch_dns();

  pthread_mutex_unlock(&dns_start_lock);
  return nullptr;
}

void start_dns_service() {
  if (!config_enabled("services.nanodns")) {
    pthread_mutex_lock(&dns_start_lock);
    pid_t running = find_proc_by_name(DNS_PROCESS);

    if (running > 0) {
      if (kill(running, SIGTERM) && errno != ESRCH) {
        hen_log(WARN, "[DNS] Could not request nanoDNS shutdown: errno=%d",
                errno);
      } else {
        for (int i = 0; i < 50 && find_proc_by_name(DNS_PROCESS) == running;
             ++i)
          usleep(100000);
      }

      if (find_proc_by_name(DNS_PROCESS) == running) {
        hen_log(WARN, "[DNS] nanoDNS did not stop after SIGTERM; forcing exit");
        if (kill(running, SIGKILL) && errno != ESRCH)
          hen_log(ERROR, "[DNS] Could not force nanoDNS shutdown: errno=%d",
                  errno);

        for (int i = 0; i < 20 && find_proc_by_name(DNS_PROCESS) == running;
             ++i)
          usleep(100000);
      }

      if (find_proc_by_name(DNS_PROCESS) == running)
        hen_log(ERROR, "[DNS] nanoDNS is still running after shutdown");
      else
        hen_log(INFO, "[DNS] nanoDNS stopped");
    }

    pthread_mutex_unlock(&dns_start_lock);
    return;
  }

  sceNetCtlInit();

  pthread_mutex_lock(&dns_start_lock);

  if (console_online()) {
    launch_dns();
    pthread_mutex_unlock(&dns_start_lock);
    return;
  }

  if (dns_waiting_for_network) {
    pthread_mutex_unlock(&dns_start_lock);
    return;
  }

  dns_waiting_for_network = true;
  pthread_t thread;

  if (pthread_create(&thread, nullptr, dns_wait_thread, nullptr)) {
    dns_waiting_for_network = false;
    hen_log(WARN, "[DNS] Could not create the network-wait thread");
    pthread_mutex_unlock(&dns_start_lock);
    return;
  }

  pthread_detach(thread);
  hen_log(INFO, "[DNS] Console is offline; waiting for network connectivity");
  pthread_mutex_unlock(&dns_start_lock);
}

bool set_dns_service_enabled(bool wanted, std::string &message) {
  bool saved = false;

  if (!set_config_bool("services.nanodns", wanted ? 1 : 0, saved)) {
    message = "Could not save nanoDNS setting";
    return false;
  }

  start_dns_service();

  if (!wanted) {
    message = "nanoDNS disabled";
    return true;
  }

  if (!console_online()) {
    message = "nanoDNS enabled; waiting for network connectivity";
    return true;
  }

  if (find_proc_by_name(DNS_PROCESS) > 0) {
    message = "nanoDNS enabled; service startup confirmed";
    return true;
  }

  bool rolled_back = false;
  set_config_bool("services.nanodns", 0, rolled_back);
  message = "nanoDNS could not start; check UDP port 53 and the daemon log";
  return false;
}
