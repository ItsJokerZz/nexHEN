/*
Copyright (C) 2025 etaHEN / LightningMods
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

#include "errors.h"
#include "globals.h"
#include "log.h"
#include "payload.h"
#include "sdk_defs.h"
#include "shellui.h"
#include "system.h"
#include "system_includes.h"

#include "daemon.h"

DECLARE_ASSET(ca_roots_pem)

#define DOWNLOAD_LIMIT (64u * 1024u * 1024u)
#define UPDATE_CHECK_BYTES (128u * 1024u)
#define UPDATE_CHECK_ATTEMPTS 6
#define UPDATE_CHECK_DELAY 20

struct download_sink {
  int file;
  std::string *text;
  size_t total;
  bool failed;
  size_t limit;
};

static size_t on_download_data(char *data, size_t size, size_t count,
                               void *user) {
  download_sink *sink = static_cast<download_sink *>(user);
  size_t bytes = size * count;

  if (sink->total + bytes > DOWNLOAD_LIMIT) {
    hen_log(ERROR, "[HTTP] Download is larger than the %u byte limit",
            (unsigned)DOWNLOAD_LIMIT);
    sink->failed = true;
    return 0;
  }

  if (sink->text) {
    sink->text->append(data, bytes);
    sink->total += bytes;

    return bytes;
  }

  if (!write_all(sink->file, data, bytes)) {
    hen_log(ERROR, "[HTTP] Download write failed after %zu bytes: %s",
            sink->total, sce_error(errno).c_str());
    sink->failed = true;
    return 0;
  }

  sink->total += bytes;

  return bytes;
}

static std::mutex download_lock;

struct progress_entry {
  std::string row;
  int kind;
  uint64_t done = 0;
  uint64_t total = 0;
  uint64_t received = 0;
  uint64_t entries = 0;
  uint64_t expected_entries = 0;
  uint32_t window = 0;
  std::chrono::steady_clock::time_point started =
      std::chrono::steady_clock::now();
};

static std::mutex progress_lock;
static std::vector<progress_entry> progress_entries;
static thread_local const char *progress_row;

static progress_entry *current_progress() {
  for (progress_entry &entry : progress_entries)
    if (progress_row && entry.row == progress_row)
      return &entry;

  return nullptr;
}

void begin_progress(const char *row, bool bytes) {
  std::lock_guard<std::mutex> guard(progress_lock);

  std::erase_if(progress_entries,
                [&](const progress_entry &entry) { return entry.row == row; });
  progress_entries.push_back({row, bytes ? PROGRESS_BYTES : PROGRESS_FILES});
  progress_row = row;
}

static void update_progress(bool bytes, uint64_t done, uint64_t total) {
  std::lock_guard<std::mutex> guard(progress_lock);
  progress_entry *entry = current_progress();

  if (!entry || entry->kind != (bytes ? PROGRESS_BYTES : PROGRESS_FILES))
    return;

  entry->done = done;
  entry->total = total;
}

static void add_received(const char *data, size_t count) {
  std::lock_guard<std::mutex> guard(progress_lock);
  progress_entry *entry = current_progress();

  if (!entry)
    return;

  entry->received += count;

  for (size_t i = 0; i < count; ++i) {
    entry->window = entry->window >> 8 | (uint32_t)(uint8_t)data[i] << 24;

    if (entry->window == 0x04034b50)
      ++entry->entries;
  }
}

void expect_entries(uint64_t count) {
  std::lock_guard<std::mutex> guard(progress_lock);

  if (progress_entry *entry = current_progress())
    entry->expected_entries = count;
}

void set_progress(uint64_t done, uint64_t total) {
  update_progress(false, done, total);
}

void unpack_progress(uint64_t done, uint64_t total) {
  std::lock_guard<std::mutex> guard(progress_lock);

  if (progress_entry *entry = current_progress()) {
    entry->kind = PROGRESS_UNPACK;
    entry->done = done;
    entry->total = total;
  }
}

void end_progress() {
  std::lock_guard<std::mutex> guard(progress_lock);

  std::erase_if(progress_entries, [](const progress_entry &entry) {
    return progress_row && entry.row == progress_row;
  });
  progress_row = nullptr;
}

std::string progress_status() {
  std::lock_guard<std::mutex> guard(progress_lock);
  std::string status;
  const auto now = std::chrono::steady_clock::now();

  for (const progress_entry &entry : progress_entries) {
    const uint64_t elapsed =
        std::chrono::duration_cast<std::chrono::milliseconds>(now -
                                                              entry.started)
            .count();
    const uint64_t rate = entry.kind != PROGRESS_UNPACK && elapsed >= 1000
                              ? entry.received * 1000 / elapsed
                              : 0;
    int64_t permille = -1;

    if (entry.total)
      permille = (int64_t)std::min<uint64_t>(
          1000, entry.done * 1000 / entry.total);
    else if (entry.expected_entries)
      permille = (int64_t)std::min<uint64_t>(
          1000, entry.entries * 1000 / entry.expected_entries);

    status += entry.row + "\t" + std::to_string(entry.kind) + "\t" +
              std::to_string(entry.done) + "\t" +
              std::to_string(entry.total) + "\t" + std::to_string(rate) +
              "\t" + std::to_string(permille) + "\n";
  }

  return status;
}

struct sce_http_api {
  int context = -1;
  int pool = -1;

  sceNetInitFn net_init = nullptr;
  sceNetPoolCreateFn net_pool_create = nullptr;
  sceNetResolverCreateFn resolver_create = nullptr;
  sceNetResolverStartNtoaFn resolver_ntoa = nullptr;
  sceNetResolverDestroyFn resolver_destroy = nullptr;
  sceSslInitFn ssl_init = nullptr;
  sceHttpInitFn http_init = nullptr;
  sceHttpCreateTemplateFn create_template = nullptr;
  sceHttpDeleteTemplateFn delete_template = nullptr;
  sceHttpCreateConnectionWithURLFn create_connection = nullptr;
  sceHttpDeleteConnectionFn delete_connection = nullptr;
  sceHttpCreateRequestWithURLFn create_request = nullptr;
  sceHttpDeleteRequestFn delete_request = nullptr;
  sceHttpSendRequestFn send_request = nullptr;
  sceHttpGetStatusCodeFn status_code = nullptr;
  sceHttpReadDataFn read_data = nullptr;
  sceHttpGetResponseContentLengthFn content_length = nullptr;
  sceHttpGetAllResponseHeadersFn all_headers = nullptr;
  sceHttpParseResponseHeaderFn parse_header = nullptr;
  sceHttpSetAutoRedirectFn auto_redirect = nullptr;
  sceHttpsSetSslCallbackFn ssl_callback = nullptr;
  sceHttpSetResponseHeaderMaxSizeFn header_max = nullptr;
  sceHttpSetResolveTimeOutFn resolve_timeout = nullptr;
  sceHttpSetConnectTimeOutFn connect_timeout = nullptr;
  sceHttpSetSendTimeOutFn send_timeout = nullptr;
  sceHttpSetRecvTimeOutFn recv_timeout = nullptr;
  sceHttpsLoadCertFn load_cert = nullptr;
};

static std::vector<std::string> pem_entries(const char *pem, size_t size) {
  static const char begin[] = "-----BEGIN CERTIFICATE-----";
  static const char end[] = "-----END CERTIFICATE-----";

  std::vector<std::string> entries;
  std::string_view text(pem, size);
  size_t position = 0;

  while ((position = text.find(begin, position)) != std::string_view::npos) {
    size_t stop = text.find(end, position);

    if (stop == std::string_view::npos)
      break;

    stop += sizeof(end) - 1;

    if (stop < text.size() && text[stop] == '\n')
      ++stop;

    entries.emplace_back(text.substr(position, stop - position));
    position = stop;
  }

  return entries;
}

static void trust_bundle(const sce_http_api &api) {
  static std::vector<std::string> certificates;
  static std::vector<SceSslData> data;
  static std::vector<const SceSslData *> list;

  if (!api.load_cert)
    return;

  certificates =
      pem_entries((const char *)ca_roots_pem_start, ca_roots_pem_size);

  for (auto &pem : certificates) {
    data.push_back({pem.data(), pem.size()});
  }

  for (const SceSslData &entry : data)
    list.push_back(&entry);

  int rc = api.load_cert(api.context, (int)list.size(), list.data(), nullptr,
                         nullptr);

  if (rc < 0)
    hen_log(WARN, "[HTTP] Loading %zu trusted roots failed (%s)", list.size(),
            sce_error(rc).c_str());
}

static int accept_certificate() { return 0; }

static const sce_http_api *sce_http_client() {
  static sce_http_api api;
  static bool attempted = false;
  static bool ready = false;

  if (attempted)
    return ready ? &api : nullptr;

  attempted = true;

  static const struct {
    uint32_t id;
    const char *name;
  } modules[] = {
      {0x8000001c, "libSceNet.sprx"},
      {0x80000009, "libSceNetCtl.sprx"},
      {0x8000000b, "libSceSsl.sprx"},
      {0x8000000a, "libSceHttp.sprx"},
  };

  int handles[4] = {-1, -1, -1, -1};

  for (unsigned i = 0; i < 4; ++i) {
    uint32_t handle = 0;
    int rc = sceSysmoduleLoadModuleInternal(modules[i].id);

    if (rc)
      hen_log(WARN, "[HTTP] sysmodule 0x%x did not load (%s)", modules[i].id,
              sce_error(rc).c_str());

    if (!kernel_dynlib_handle(getpid(), modules[i].name, &handle))
      handles[i] = (int)handle;

    hen_log(DEBUG, "[HTTP] sysmodule 0x%x loaded; %s handle %d", modules[i].id,
            modules[i].name, handles[i]);
  }

  int net = handles[0];
  int ssl = handles[2];
  int http = handles[3];

  if (!resolve_sdk_function(net, "sceNetInit", api.net_init, "HTTP") ||
      !resolve_sdk_function(net, "sceNetPoolCreate", api.net_pool_create, "HTTP") ||
      !resolve_sdk_function(ssl, "sceSslInit", api.ssl_init, "HTTP") ||
      !resolve_sdk_function(http, "sceHttpInit", api.http_init, "HTTP") ||
      !resolve_sdk_function(http, "sceHttpCreateTemplate", api.create_template, "HTTP") ||
      !resolve_sdk_function(http, "sceHttpDeleteTemplate", api.delete_template, "HTTP") ||
      !resolve_sdk_function(http, "sceHttpCreateConnectionWithURL", api.create_connection, "HTTP") ||
      !resolve_sdk_function(http, "sceHttpDeleteConnection", api.delete_connection, "HTTP") ||
      !resolve_sdk_function(http, "sceHttpCreateRequestWithURL", api.create_request, "HTTP") ||
      !resolve_sdk_function(http, "sceHttpDeleteRequest", api.delete_request, "HTTP") ||
      !resolve_sdk_function(http, "sceHttpSendRequest", api.send_request, "HTTP") ||
      !resolve_sdk_function(http, "sceHttpGetStatusCode", api.status_code, "HTTP") ||
      !resolve_sdk_function(http, "sceHttpReadData", api.read_data, "HTTP"))
    return nullptr;

  if (!resolve_sdk_function(http, "sceHttpGetAllResponseHeaders",
                            api.all_headers, "HTTP") ||
      !resolve_sdk_function(http, "sceHttpParseResponseHeader",
                            api.parse_header, "HTTP"))
    api.all_headers = nullptr;

  resolve_sdk_function(http, "sceHttpSetAutoRedirect", api.auto_redirect);
  resolve_sdk_function(http, "sceHttpGetResponseContentLength",
                       api.content_length);
  resolve_sdk_function(http, "sceHttpsSetSslCallback", api.ssl_callback);
  resolve_sdk_function(http, "sceHttpSetResponseHeaderMaxSize", api.header_max);
  resolve_sdk_function(http, "sceHttpSetResolveTimeOut", api.resolve_timeout);
  resolve_sdk_function(http, "sceHttpSetConnectTimeOut", api.connect_timeout);
  resolve_sdk_function(http, "sceHttpSetSendTimeOut", api.send_timeout);
  resolve_sdk_function(http, "sceHttpSetRecvTimeOut", api.recv_timeout);
  resolve_sdk_function(http, "sceHttpsLoadCert", api.load_cert);
  resolve_sdk_function(net, "sceNetResolverCreate", api.resolver_create);
  resolve_sdk_function(net, "sceNetResolverStartNtoa", api.resolver_ntoa);
  resolve_sdk_function(net, "sceNetResolverDestroy", api.resolver_destroy);

  int net_rc = api.net_init();

  if (net_rc < 0)
    hen_log(DEBUG, "[HTTP] sceNetInit failed (%s)", sce_error(net_rc).c_str());

  int pool = api.net_pool_create(NAME, SCE_NET_POOL_SIZE, 0);

  api.pool = pool;

  if (pool < 0) {
    hen_log(ERROR, "[HTTP] sceNetPoolCreate failed (%s)",
            sce_error(pool).c_str());
    return nullptr;
  }

  int tls = api.ssl_init(SCE_SSL_POOL_SIZE);

  if (tls < 0) {
    hen_log(ERROR, "[HTTP] sceSslInit failed (%s)", sce_error(tls).c_str());
    return nullptr;
  }

  api.context = api.http_init(pool, tls, SCE_HTTP_POOL_SIZE);

  if (api.context < 0) {
    hen_log(ERROR, "[HTTP] sceHttpInit failed (%s)",
            sce_error(api.context).c_str());
    return nullptr;
  }

  trust_bundle(api);

  ready = true;

  return &api;
}

static std::string redirect_target(const std::string &from,
                                   const std::string &location) {
  if (location.starts_with("http://") || location.starts_with("https://"))
    return location;

  size_t scheme = from.find("://");

  if (scheme == std::string::npos)
    return location;

  size_t host_end = from.find('/', scheme + 3);
  std::string origin =
      host_end == std::string::npos ? from : from.substr(0, host_end);

  if (location.starts_with("/"))
    return origin + location;

  return origin + "/" + location;
}

static bool run_sce_download(const sce_http_api *api, const char *source,
                             download_sink &sink,
                             std::string *reached = nullptr) {
  std::string url = source;

  for (int hop = 0; hop <= SCE_HTTP_MAX_REDIRECTS; ++hop) {
    int tmpl =
        api->create_template(api->context, NAME, SCE_HTTP_VERSION_1_1, 1);
    int connection = -1;
    int request = -1;
    int status = 0;
    int result = tmpl;
    std::string next;
    bool done = false;

    if (tmpl >= 0) {
      if (api->auto_redirect) {
        int rc = api->auto_redirect(tmpl, api->all_headers ? 0 : 1);

        if (rc < 0)
          hen_log(DEBUG, "[HTTP] sceHttpSetAutoRedirect failed (%s)",
                  sce_error(rc).c_str());
      }

      if (api->header_max) {
        int rc = api->header_max(tmpl, SCE_HTTP_HEADER_MAX);

        if (rc < 0)
          hen_log(DEBUG, "[HTTP] sceHttpSetResponseHeaderMaxSize failed (%s)",
                  sce_error(rc).c_str());
      }

      if (api->ssl_callback) {
        int rc = api->ssl_callback(
            tmpl, reinterpret_cast<void *>(&accept_certificate), nullptr);

        if (rc < 0)
          hen_log(DEBUG, "[HTTP] sceHttpsSetSslCallback failed (%s)",
                  sce_error(rc).c_str());
      }

      connection = api->create_connection(tmpl, url.c_str(), 0);
      result = connection;
    }

    if (connection >= 0) {
      request = api->create_request(
          connection, reached ? SCE_HTTP_METHOD_HEAD : SCE_HTTP_METHOD_GET,
          url.c_str(), 0);
      result = request;
    }

    if (request >= 0) {
      if (api->resolve_timeout) {
        int rc = api->resolve_timeout(request, SCE_HTTP_TIMEOUT_RESOLVE);

        if (rc < 0)
          hen_log(DEBUG, "[HTTP] sceHttpSetResolveTimeOut failed (%s)",
                  sce_error(rc).c_str());
      }

      if (api->connect_timeout) {
        int rc = api->connect_timeout(request, SCE_HTTP_TIMEOUT_CONNECT);

        if (rc < 0)
          hen_log(DEBUG, "[HTTP] sceHttpSetConnectTimeOut failed (%s)",
                  sce_error(rc).c_str());
      }

      if (api->send_timeout) {
        int rc = api->send_timeout(request, SCE_HTTP_TIMEOUT_IO);

        if (rc < 0)
          hen_log(DEBUG, "[HTTP] sceHttpSetSendTimeOut failed (%s)",
                  sce_error(rc).c_str());
      }

      if (api->recv_timeout) {
        int rc = api->recv_timeout(request, SCE_HTTP_TIMEOUT_IO);

        if (rc < 0)
          hen_log(DEBUG, "[HTTP] sceHttpSetRecvTimeOut failed (%s)",
                  sce_error(rc).c_str());
      }

      result = api->send_request(request, nullptr, 0);
    }

    if (request >= 0 && result >= 0) {
      result = api->status_code(request, &status);

      if (result >= 0 && status >= 300 && status < 400) {
        char *headers = nullptr;
        size_t size = 0;
        const char *value = nullptr;
        size_t length = 0;

        if (api->all_headers &&
            api->all_headers(request, &headers, &size) >= 0 && headers &&
            api->parse_header(headers, size, "Location", &value, &length) >=
                0 &&
            value && length)
          next =
              redirect_target(url, std::string(value, strnlen(value, length)));
        else
          status = -1;
      } else if (result >= 0 && reached) {
        *reached = url;
        done = true;
      } else if (result >= 0 && status == 200) {
        char buffer[0x4000];
        int count;
        int known = -1;
        uint64_t length = 0;

        if (!api->content_length ||
            api->content_length(request, &known, &length) < 0 || known != 0)
          length = 0;

        while ((count = api->read_data(request, buffer, sizeof(buffer))) > 0) {
          if (on_download_data(buffer, 1, (size_t)count, &sink) !=
              (size_t)count) {
            result = -1;
            break;
          }

          if (!sink.text)
            add_received(buffer, (size_t)count);

          update_progress(true, sink.total, length);

          if (sink.limit && sink.total >= sink.limit) {
            count = 0;
            break;
          }
        }

        if (count < 0)
          result = count;

        done = result >= 0;
      }
    }

    if (request >= 0)
      api->delete_request(request);

    if (connection >= 0)
      api->delete_connection(connection);

    if (tmpl >= 0)
      api->delete_template(tmpl);

    if (done && (reached || sink.total))
      return true;

    if (!next.empty() && result >= 0) {
      url = next;
      continue;
    }

    hen_log(ERROR, "[HTTP] %s failed (status %d, code %s)", url.c_str(),
            status, sce_error(result).c_str());

    return false;
  }

  hen_log(ERROR, "[HTTP] %s redirected too many times", source);

  return false;
}
static bool perform_download(const char *url, download_sink &sink) {
  const sce_http_api *api = sce_http_client();

  return api && run_sce_download(api, url, sink);
}

bool resolve_host(const char *host, uint32_t &address) {
  const sce_http_api *api = sce_http_client();

  if (!api || !api->resolver_create || !api->resolver_ntoa ||
      !api->resolver_destroy)
    return false;

  const int resolver = api->resolver_create(NAME, api->pool, 0);

  if (resolver < 0) {
    hen_log(ERROR, "[HTTP] sceNetResolverCreate failed (%s)",
            sce_error(resolver).c_str());
    return false;
  }

  const int rc = api->resolver_ntoa(resolver, host, &address, 2000000, 2, 0);

  api->resolver_destroy(resolver);

  if (rc < 0)
    hen_log(ERROR, "[HTTP] Could not resolve %s (%s)", host,
            sce_error(rc).c_str());

  return rc >= 0;
}

bool Downloader::fetch(const char *url, const char *path, bool quiet) {
  std::lock_guard<std::mutex> guard(download_lock);

  int file = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0777);

  if (file < 0) {
    hen_log(ERROR, "[HTTP] Could not open %s: %s", path,
            sce_error(errno).c_str());
    return false;
  }

  download_sink sink{file, nullptr, 0, false, 0};
  bool ok = perform_download(url, sink);

  close(file);

  if (!ok) {
    remove(path);
    return false;
  }

  return true;
}

bool Downloader::fetch_text(const char *url, std::string &text, size_t limit) {
  std::lock_guard<std::mutex> guard(download_lock);

  text.clear();

  download_sink sink{-1, &text, 0, false, limit};

  if (perform_download(url, sink))
    return true;

  text.clear();

  return false;
}

std::string package_url(const std::string &url) {
  std::string reached;

  {
    std::lock_guard<std::mutex> guard(download_lock);
    const sce_http_api *api = sce_http_client();
    download_sink sink{-1, nullptr, 0, false, 0};

    if (!api || !run_sce_download(api, url.c_str(), sink, &reached))
      reached.clear();
  }

  if (reached.empty())
    reached = url;
  else if (reached != url)
    hen_log(INFO, "[PKG] %s redirects to %s", url.c_str(), reached.c_str());

  if (reached.size() < 4 ||
      strcasecmp(reached.c_str() + reached.size() - 4, ".pkg"))
    reached += reached.find('?') == std::string::npos ? "?.pkg" : "&.pkg";

  return reached;
}

uint64_t github_archive_entries(const std::string &url) {
  const std::string prefix = "https://github.com/";
  const size_t archive = url.find("/archive/");

  if (!url.starts_with(prefix) || archive == std::string::npos)
    return 0;

  const std::string tree = "https://api.github.com/repos/" +
                           url.substr(prefix.size(), archive - prefix.size()) +
                           "/git/trees/HEAD?recursive=1";
  Downloader downloader;
  std::string text;

  if (!downloader.fetch_text(tree.c_str(), text) ||
      text.find("\"truncated\":false") == std::string::npos) {
    hen_log(WARN, "[HTTP] Could not count the files in %s", url.c_str());
    return 0;
  }

  uint64_t count = 1;

  for (size_t at = 0; (at = text.find("\"path\":", at)) != std::string::npos;
       at += 7)
    ++count;

  return count;
}

static bool download_to(const char *url, const char *path) {
  Downloader downloader;

  return downloader.fetch(url, path, false);
}

static bool download_update(const std::string &url, const char *path) {
  if (!download_to(url.c_str(), path))
    return false;

  const std::string zip = read_text_file(path);

  if (!zip.starts_with("PK\x03\x04"))
    return true;

  std::string elf;

  each_zip_entry(zip, [&](const std::string &name, const std::string &data) {
    if (name == NAME "-" PLATFORM_NAME ".elf")
      elf = data;
  });

  if (!elf.empty() &&
      write_asset(path, (const uint8_t *)elf.data(), elf.size()))
    return true;

  hen_log(ERROR, "[Update] %s has no " NAME "-" PLATFORM_NAME ".elf",
          url.c_str());
  remove(path);

  return false;
}

static std::atomic<bool> update_running{false};
static std::string update_source;

static void *update_thread(void *) {
  std::string url = update_source;
  std::string message;

  hen_log(INFO, "[Update] Downloading %s", url.c_str());
  notify("Downloading the latest " NAME_SYM "...");
  begin_progress(SHELLUI_ROW_UPDATE, true);

  const bool downloaded = download_update(url, UPDATE_FILE ".tmp");

  end_progress();

  if (!downloaded) {
    notify("The update download failed");
  } else if (!apply_update(UPDATE_FILE ".tmp", message)) {
    hen_log(INFO, "[Update] %s", message.c_str());
    notify("%s", message.c_str());
    remove(UPDATE_FILE ".tmp");
  }

  update_running = false;

  return nullptr;
}

bool start_update(const std::string &url, std::string &message) {
  if (!url.empty() && !url.starts_with("http://") &&
      !url.starts_with("https://")) {
    message = "Expected an http or https link";
    return false;
  }

  if (update_running.exchange(true)) {
    message = "An update is already running";
    return false;
  }

  update_source = url.empty() ? UPDATE_URL : url;

  pthread_t thread;

  int rc = pthread_create(&thread, nullptr, update_thread, nullptr);

  if (rc != 0) {
    update_running = false;
    hen_log(ERROR, "[Update] Could not start the update thread: %s",
            sce_error(rc).c_str());
    message = "Could not start the update thread";

    return false;
  }

  pthread_detach(thread);
  message = "Downloading " + update_source;

  return true;
}

static void *update_check_thread(void *) {
  const bool nightly = config_enabled("debug.nightly");
  const char *channel = nightly ? "nightly" : "release";
  std::string head;
  Downloader downloader;
  bool fetched = false;

  for (int attempt = 0; attempt < UPDATE_CHECK_ATTEMPTS && !fetched;
       ++attempt) {
    if (attempt)
      sleep(UPDATE_CHECK_DELAY);

    fetched = nightly ? download_update(NIGHTLY_URL, UPDATE_FILE ".tmp")
                      : downloader.fetch_text(UPDATE_URL, head,
                                              UPDATE_CHECK_BYTES);
  }

  if (!fetched) {
    hen_log(WARN, "[Update] Could not check for a newer %s build", channel);
    return nullptr;
  }

  if (nightly)
    head = read_text_file(UPDATE_FILE ".tmp");

  const release_tag latest = image_release(
      reinterpret_cast<const uint8_t *>(head.data()), head.size());
  const release_tag running = running_release();

  head.clear();

  if (latest.build < 0 || compare_release(latest, running) <= 0) {
    if (latest.build < 0)
      hen_log(WARN, "[Update] The latest %s build has no " PLATFORM_NAME
                    " tag", channel);
    else
      hen_log(INFO, "[Update] Up to date (%s, latest %s %s)",
              release_text(running).c_str(), channel,
              release_text(latest).c_str());

    remove(UPDATE_FILE ".tmp");
    return nullptr;
  }

  hen_log(PASS, "[Update] %s %s is available, running %s", channel,
          release_text(latest).c_str(), release_text(running).c_str());

  if (!config_enabled("debug.auto_update")) {
    remove(UPDATE_FILE ".tmp");
    notify(NAME_SYM " %s is available. Update it from the toolbox",
           release_text(latest).c_str());
    return nullptr;
  }

  std::string message;

  if (!nightly) {
    if (!start_update(UPDATE_URL, message))
      hen_log(WARN, "[Update] %s", message.c_str());

    return nullptr;
  }

  notify("Updating " NAME_SYM " to %s...", release_text(latest).c_str());

  if (!apply_update(UPDATE_FILE ".tmp", message)) {
    hen_log(WARN, "[Update] %s", message.c_str());
    notify("%s", message.c_str());
    remove(UPDATE_FILE ".tmp");
  }

  return nullptr;
}

void start_update_check() {
  if (!access(UPDATE_CHECKED_MARKER, F_OK) ||
      !touch_file(UPDATE_CHECKED_MARKER))
    return;

  spawn_thread(update_check_thread);
}
