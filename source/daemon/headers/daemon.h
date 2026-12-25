/*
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
*/

#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <sys/types.h>
#include <vector>

#include <sys/elf64.h>

#include "mounts.h"
#include "nineS.hpp"
#include "pkg.h"

#define UPDATE_URL                                                             \
  "https://github.com/ItsJokerZz/nexHEN/releases/latest/download/" NAME        \
  "-" PLATFORM_NAME ".elf"
#define NIGHTLY_URL                                                            \
  "https://nightly.link/ItsJokerZz/nexHEN/workflows/build.yml/nightly/" NAME   \
  "-" PLATFORM_NAME ".zip"

struct IpcListeners {
  int network = -1;
  int local = -1;
};

bool ipc_listen(IpcListeners &listeners);
void ipc_close(IpcListeners &listeners);
void ipc_serve(const IpcListeners &listeners);

bool spawn_thread(void *(*entry)(void *), void *argument = nullptr);
bool daemon_should_stop();
void daemon_idle();
void start_zombie_reaper();

void prepare_for_rest(const char *why);
bool rest_pending();
bool rest_active();
void start_rest_watch();

#ifdef __PROSPERO__
extern std::atomic_bool shellui_restart_requested;

void start_etahen_ipc();
bool decrypt_game_selfs(const std::string &target, int &decrypted, int &failed);
bool self_program_headers(const std::string &path,
                          std::vector<Elf64_Phdr> &phdrs);
#endif

bool restart_allowed(bool daemon, std::string &message);
void restart_now(bool daemon);

bool mount_drives(bool wanted, std::string &message);

void arm_disc_pass();
bool resolve_host(const char *host, uint32_t &address);
void begin_progress(const char *row, bool bytes);
void set_progress(uint64_t done, uint64_t total);
void end_progress();
void expect_entries(uint64_t count);
void unpack_progress(uint64_t done, uint64_t total);
uint64_t github_archive_entries(const std::string &url);
std::string progress_status();
bool sync_clock(std::string &message);
void sync_clock_at_start();

#ifdef __ORBIS__
bool revive_services();
#endif

void start_services();
int service_for_setting(const std::string &key);
bool set_service_enabled(int id, bool enabled, std::string &message);
void apply_elfldr_setting();

std::string list_payloads();
bool set_payload_autoload(const std::string &name, bool enabled);
bool set_payload_order(const std::string &names);
void autoload_payloads();
void *payload_watch_thread(void *);

bool set_payload_running(const std::string &name, int wanted,
                         std::string &message);
bool launch_payload(const std::string &name, const std::string &path,
                    std::string &message);

std::string read_package_sfo(const std::string &path);
std::string read_package_version(const std::string &path);
std::string read_package_content_id(const std::string &path);
uint64_t read_package_size(const std::string &path);

uint8_t *mc4_decrypt(const uint8_t *data, size_t size, size_t *out_size);
void sha256_digest(const uint8_t *data, size_t size, uint8_t digest[32]);
std::string sha256_hex(const uint8_t *data, size_t size);

int reap_zombies();
void unjail_app(pid_t override_pid = -1, bool announce = true);
void rejail_app(pid_t override_pid = -1, bool announce = true);
bool app_is_unjailed(pid_t pid);

std::string file_extension(const std::string &name);
bool payload_extension(const std::string &extension);
std::string find_packages();
std::vector<std::string> found_payloads();
std::vector<std::string> found_plugins();
void rescan_storage(bool limited = true);
void start_storage_scan();
void await_storage_scan();
std::string describe_packages(const std::string &list);

std::string list_plugins();
std::string list_processes();
void *process_autoload_thread(void *);
bool set_plugin(pid_t pid, const std::string &path, bool enabled,
                std::string &message);
bool set_plugin_rule(const std::string &name, const std::string &title,
                     bool enabled, std::string &message);
void log_plugin_call(const char *action, const std::string &path, pid_t pid,
                     const PluginCall &call);
void make_plugin_executable(const std::string &path);
std::string spoof_path(const std::string &path);

struct abi_spoof {
  std::vector<std::string> made;

  abi_spoof() = default;
  abi_spoof(const abi_spoof &) = delete;
  abi_spoof &operator=(const abi_spoof &) = delete;
  ~abi_spoof();

  std::string path_for(const std::string &path, const std::string &tid,
                       pid_t pid);
};
struct process_info;
bool plugin_visible(const process_info &game, const std::string &path);
void start_early_load_watch();
pid_t held_game_pid();
long module_call(bool load, pid_t pid, const char *path, uint32_t handle,
                 const char *source);
void start_module_service();

#ifdef __ORBIS__
void autoload_plugins();
#endif

void update_fan_control();
bool set_fan_target(unsigned target, std::string &error);

std::string json_text(const std::string &text);
void warm_cheats(const std::string &tid);
int reload_cheats();
std::string cheat_list_status();
std::string title_versions();
std::string installed_size(const std::string &tid);
std::vector<int> version_parts(const std::string &text);
std::string installed_version(const std::string &tid, const char *base = "");
bool installed_details(const std::string &tid, std::string &content,
                       std::string &version);
bool toggle_cheat(size_t index);
bool download_cheats(int source, const std::string &title_id = "",
                     bool everything = false);

std::string patch_list_status(const std::string &tid);
int each_zip_entry(
    const std::string &zip,
    const std::function<void(const std::string &, const std::string &)> &visit);
bool set_patch(const std::string &request, bool enabled);
bool download_patches(int source);
bool patches_wanted(const std::string &tid);
std::vector<std::string> pro_mode_titles();
struct process_info;
void apply_patches(const process_info &game);

#ifdef __PROSPERO__
bool wants_120hz(const std::string &tid);
constexpr size_t kHfrCodeRoom = 0x100;
constexpr size_t kHfrDataRoom = 0x30;
void enable_120hz(const process_info &game, uintptr_t code, uintptr_t address);
void update_launch_flags();
#endif

enum patch_result { PATCH_DONE, PATCH_UNVERIFIED, PATCH_FAILED };

patch_result write_patch(pid_t pid, uintptr_t addr,
                         const std::vector<uint8_t> &bytes, bool verify);

struct MappedFile {
  uint8_t *data = nullptr;
  size_t size = 0;

  MappedFile(const std::string &path, int flags);
  MappedFile(const MappedFile &) = delete;
  MappedFile &operator=(const MappedFile &) = delete;
  ~MappedFile();
};

class Downloader {
public:
  Downloader() = default;
  ~Downloader() = default;

  Downloader(const Downloader &) = delete;
  Downloader &operator=(const Downloader &) = delete;

  bool fetch(const char *url, const char *path, bool quiet = true);
  bool fetch_text(const char *url, std::string &text, size_t limit = 0);
};

bool start_update(const std::string &url, std::string &message);
void start_update_check();
bool apply_update(const char *path, std::string &message);

#ifdef __ORBIS__

extern std::atomic_bool daemon_stopping;
extern std::atomic_bool shellui_restarting;
extern std::atomic_bool shellui_online;
extern std::atomic_bool daemon_relaunch;
extern std::atomic_bool daemon_payload_takeover;
extern std::atomic_bool daemon_loader_reload;

bool ensure_binldr();
void run_pending_autoload();

void update_fps(unsigned options);
void stop_fps();

#endif

bool headset_loaded(pid_t pid);
bool headset_open(pid_t pid);
void *headset_thread(void *);
#ifdef __PROSPERO__
void *game_memory_thread(void *);
void wait_game_flexible(pid_t pid);
#endif
