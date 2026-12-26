#include "browser.hpp"
#include "catalog_json.hpp"
#include "download.hpp"
#include "pixel_text.hpp"
#include "queue_file.hpp"
#include "torrent_inbox.hpp"
#if defined(__ORBIS__) || defined(PS4)
#include "ps4_torrent_engine.hpp"
#include "ps4_catalog_http.hpp"
#endif
#include <SDL.h>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <string>
#include <mutex>
#include <vector>
#include <unistd.h>
#include <sys/stat.h>
#include <cerrno>
#include <chrono>

int main(int argc, char** argv) {
    std::string storage_detail;
    auto storage_error = [&](const char* operation, int err) {
        if (storage_detail.empty()) storage_detail = std::string(operation) + " ERRNO " + std::to_string(err);
    };
    bool save_directory_ready = true;
    bool torrent_directories_ready = true;
    std::string torrent_inbox_path;
    std::string torrent_metainfo_path;
#if defined(__ORBIS__) || defined(PS4)
    const std::string queue_path = argc > 1 ? argv[1] : "/user/data/HUBS00001/PS4GameHub/queue.snapshot";
    torrent_inbox_path = "/user/data/HUBS00001/PS4GameHub/inbox";
    torrent_metainfo_path = "/user/data/HUBS00001/PS4GameHub/torrents";
    // PS4 title data belongs under /user/data/<TITLE_ID>. Create each
    // component explicitly: mkdir() does not create missing parent folders.
    auto ensure_directory_tree = [&](const std::string& path, const char* label) {
        std::size_t pos = 1;
        while (pos <= path.size()) {
            const std::size_t slash = path.find('/', pos);
            const std::string part = path.substr(0, slash);
            if (!part.empty() && mkdir(part.c_str(), 0777) != 0 && errno != EEXIST) {
                storage_error(label, errno);
                return false;
            }
            if (slash == std::string::npos) break;
            pos = slash + 1;
        }
        struct stat info {};
        if (::stat(path.c_str(), &info) != 0) {
            storage_error((std::string(label) + " STAT").c_str(), errno);
            return false;
        }
        if (!S_ISDIR(info.st_mode)) {
            storage_error(label, ENOTDIR);
            return false;
        }
        return true;
    };
    if (!ensure_directory_tree("/user/data/HUBS00001/PS4GameHub", "MKDIR DATA"))
        save_directory_ready = false;
    struct stat save_dir_info {};
    if (stat("/user/data/HUBS00001/PS4GameHub", &save_dir_info) != 0) {
        storage_error("STAT ROOT", errno);
        save_directory_ready = false;
    } else if (!S_ISDIR(save_dir_info.st_mode)) {
        storage_error("ROOT NOT DIR", ENOTDIR);
        save_directory_ready = false;
    }
    if (!save_directory_ready)
        std::fprintf(stderr, "Save directory unavailable: /user/data/HUBS00001/PS4GameHub (errno=%d)\\n", errno);
    auto prepare_dir = [&](const std::string& path, const char* label) {
        if (mkdir(path.c_str(), 0777) != 0 && errno != EEXIST) {
            storage_error((std::string(label) + " MKDIR").c_str(), errno);
            torrent_directories_ready = false;
            return;
        }
        struct stat info {};
        if (::stat(path.c_str(), &info) != 0) {
            storage_error((std::string(label) + " STAT").c_str(), errno);
            torrent_directories_ready = false;
        } else if (!S_ISDIR(info.st_mode)) {
            storage_error(label, ENOTDIR);
            torrent_directories_ready = false;
        }
    };
    prepare_dir(torrent_inbox_path, "INBOX DIR");
    prepare_dir(torrent_metainfo_path, "TORRENTS DIR");
#else
    const std::string queue_path = argc > 1 ? argv[1] : "queue.snapshot";
    torrent_inbox_path = argc > 3 ? argv[3] : "torrents-inbox";
    torrent_metainfo_path = argc > 4 ? argv[4] : "torrent-store";
    if ((mkdir(torrent_inbox_path.c_str(), 0700) != 0 && errno != EEXIST) ||
        (mkdir(torrent_metainfo_path.c_str(), 0700) != 0 && errno != EEXIST))
        torrent_directories_ready = false;
    struct stat inbox_info {}, metainfo_info {};
    if (::lstat(torrent_inbox_path.c_str(), &inbox_info) != 0 || !S_ISDIR(inbox_info.st_mode) ||
        ::lstat(torrent_metainfo_path.c_str(), &metainfo_info) != 0 || !S_ISDIR(metainfo_info.st_mode))
        torrent_directories_ready = false;
#endif
    // Probe the exact target directory before showing the app as writable.
    // This catches sandbox/path failures before the first queue mutation.
    if (save_directory_ready) {
        // Use an exclusive, process-specific probe. fopen("wb") could follow
        // a pre-existing symlink and truncate an unrelated file.
        const std::string probe_path = queue_path + ".write-test-" +
            std::to_string(static_cast<long long>(::getpid()));
        int probe_flags = O_WRONLY | O_CREAT | O_EXCL;
#ifdef O_CLOEXEC
        probe_flags |= O_CLOEXEC;
#endif
#ifdef O_NOFOLLOW
        probe_flags |= O_NOFOLLOW;
#endif
        const int probe_fd = ::open(probe_path.c_str(), probe_flags, 0600);
        if (probe_fd < 0) {
            storage_error("OPEN PROBE", errno);
            save_directory_ready = false;
        } else {
            const char marker = '1';
            bool probe_ok = ::write(probe_fd, &marker, 1) == 1;
            // Some PS4 filesystem implementations do not support fsync on probes.
            // A successful write and close are sufficient for this capability check.
#if !defined(__ORBIS__) && !defined(PS4)
            if (probe_ok && ::fsync(probe_fd) != 0) probe_ok = false;
#endif
            if (::close(probe_fd) != 0) probe_ok = false;
            if (::unlink(probe_path.c_str()) != 0) probe_ok = false;
            if (!probe_ok) {
                storage_error("WRITE PROBE", errno);
                save_directory_ready = false;
            }
        }
    }
    std::setvbuf(stdout, nullptr, _IONBF, 0);
#if defined(__ORBIS__) || defined(PS4)
    const Uint32 init_flags = SDL_INIT_VIDEO | SDL_INIT_JOYSTICK;
#else
    const Uint32 init_flags = SDL_INIT_VIDEO | SDL_INIT_JOYSTICK | SDL_INIT_GAMECONTROLLER;
#endif
    if (SDL_Init(init_flags) != 0) {
        std::fprintf(stderr, "SDL_Init failed: %s\\n", SDL_GetError());
        return 1;
    }

    SDL_Window* w = SDL_CreateWindow("PS4 Game Hub", SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED, 1280, 720, SDL_WINDOW_SHOWN);
    if (!w) {
        std::fprintf(stderr, "SDL_CreateWindow failed: %s\\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    SDL_Renderer* r = nullptr;
#if defined(__ORBIS__) || defined(PS4)
    // The OpenOrbis SDL2 port's sample uses a software renderer over the
    // window surface; do not assume an accelerated renderer is available.
    SDL_Surface* screen = SDL_GetWindowSurface(w);
    if (screen) r = SDL_CreateSoftwareRenderer(screen);
#else
    r = SDL_CreateRenderer(w, -1, SDL_RENDERER_ACCELERATED);
    if (!r) r = SDL_CreateRenderer(w, -1, SDL_RENDERER_SOFTWARE);
#endif
    if (!r) {
        std::fprintf(stderr, "SDL renderer creation failed: %s\\n", SDL_GetError());
        SDL_DestroyWindow(w);
        SDL_Quit();
        return 1;
    }
    SDL_RenderSetLogicalSize(r, 1280, 720);

#if defined(__ORBIS__) || defined(PS4)
    // OpenOrbis' PS4 SDL driver exposes the DualShock 4 through SDL_Joystick.
    SDL_Joystick* pad = nullptr;
    SDL_JoystickEventState(SDL_ENABLE);
    auto open_pad = [&]() {
        if (!pad && SDL_NumJoysticks() > 0) pad = SDL_JoystickOpen(0);
    };
#else
    SDL_GameController* pad = nullptr;
    auto open_pad = [&]() {
        if (pad) return;
        for (int i = 0; i < SDL_NumJoysticks(); ++i)
            if (SDL_IsGameController(i) && (pad = SDL_GameControllerOpen(i))) break;
    };
#endif
    open_pad();

    hub::Catalog catalog;
#if defined(__ORBIS__) || defined(PS4)
    const std::string catalog_path = "/user/data/HUBS00001/PS4GameHub/catalog.json";
#else
    const std::string catalog_path = argc > 2 ? argv[2] : "catalog.json";
#endif
    // Load only a user-provided manifest. Never display fake entries or
    // pretend that a documentation URL is a downloadable package.
    bool catalog_loaded = false;
    bool catalog_file_found = false;
    bool catalog_seeded = false;
    int catalog_io_error = 0;
    {
        int flags = O_RDONLY;
#ifdef O_CLOEXEC
        flags |= O_CLOEXEC;
#endif
#ifdef O_NOFOLLOW
        flags |= O_NOFOLLOW;
#endif
        int catalog_fd = ::open(catalog_path.c_str(), flags);
        if (catalog_fd < 0) catalog_io_error = errno;
#if defined(__ORBIS__) || defined(PS4)
        // First launch has no user catalog yet. Seed a valid empty schema so
        // the UI reports an empty catalog rather than CATALOG.JSON NOT FOUND.
        if (catalog_fd < 0 && errno == ENOENT) {
            const char* initial_catalog = "{\n  \"schema_version\": 1,\n  \"games\": []\n}\n";
            int create_flags = O_WRONLY | O_CREAT | O_EXCL;
#ifdef O_CLOEXEC
            create_flags |= O_CLOEXEC;
#endif
#ifdef O_NOFOLLOW
            create_flags |= O_NOFOLLOW;
#endif
            const int seed_fd = ::open(catalog_path.c_str(), create_flags, 0600);
            if (seed_fd < 0) catalog_io_error = errno;
            if (seed_fd >= 0) {
                const std::size_t seed_size = std::strlen(initial_catalog);
                std::size_t seed_offset = 0;
                while (seed_offset < seed_size) {
                    const auto written = ::write(seed_fd, initial_catalog + seed_offset,
                                                 seed_size - seed_offset);
                    if (written < 0 && errno == EINTR) continue;
                    if (written <= 0) break;
                    seed_offset += static_cast<std::size_t>(written);
                }
                const bool seed_ok = seed_offset == seed_size;
                ::close(seed_fd);
                if (!seed_ok) { catalog_io_error = errno ? errno : EIO; ::unlink(catalog_path.c_str()); }
                else catalog_seeded = true;
            }
            catalog_fd = ::open(catalog_path.c_str(), flags);
            if (catalog_fd < 0) catalog_io_error = errno;
        }
#endif
        if (catalog_fd >= 0) {
            struct stat catalog_info {};
            if (::fstat(catalog_fd, &catalog_info) == 0 && S_ISREG(catalog_info.st_mode)) {
                catalog_io_error = 0;
                catalog_file_found = true;
                if (catalog_info.st_size >= 0 && catalog_info.st_size <= 1024 * 1024) {
                    std::string document(static_cast<std::size_t>(catalog_info.st_size), '\0');
                    std::size_t offset = 0;
                    bool read_ok = true;
                    while (offset < document.size()) {
                        const auto n = ::read(catalog_fd, &document[offset], document.size() - offset);
                        if (n < 0 && errno == EINTR) continue;
                        if (n <= 0) { read_ok = false; break; }
                        offset += static_cast<std::size_t>(n);
                    }
                    if (read_ok && offset == document.size()) {
                        catalog_loaded = hub::parse_catalog_json(document, catalog);
#if defined(__ORBIS__) || defined(PS4)
                        // Recover only the exact empty manifest emitted by the
                        // earlier broken seed (literal backslash-n sequences).
                        // Never rewrite a user-supplied catalog.
                        const std::string legacy_seed =
                            "{\\n  \"schema_version\": 1,\\n  \"games\": []\\n}\\n";
                        if (!catalog_loaded && document == legacy_seed) {
                            const char* repaired =
                                "{\n  \"schema_version\": 1,\n  \"games\": []\n}\n";
                            int repair_flags = O_WRONLY | O_TRUNC;
#ifdef O_CLOEXEC
                            repair_flags |= O_CLOEXEC;
#endif
#ifdef O_NOFOLLOW
                            repair_flags |= O_NOFOLLOW;
#endif
                            const int repair_fd = ::open(catalog_path.c_str(), repair_flags);
                            if (repair_fd >= 0) {
                                const std::size_t repair_size = std::strlen(repaired);
                                std::size_t repair_offset = 0;
                                while (repair_offset < repair_size) {
                                    const auto written = ::write(repair_fd, repaired + repair_offset,
                                                                 repair_size - repair_offset);
                                    if (written < 0 && errno == EINTR) continue;
                                    if (written <= 0) break;
                                    repair_offset += static_cast<std::size_t>(written);
                                }
                                const bool repair_ok = repair_offset == repair_size;
                                ::close(repair_fd);
                                if (repair_ok) {
                                    hub::Catalog recovered;
                                    catalog_loaded = hub::parse_catalog_json(repaired, recovered);
                                    if (catalog_loaded) catalog = std::move(recovered);
                                }
                            }
                        }
#endif
                    }
                }
            } else {
                catalog_io_error = errno ? errno : EINVAL;
            }
            ::close(catalog_fd);
        }
    }
#if defined(__ORBIS__) || defined(PS4)
    bool remote_catalog_loaded = false;
    bool remote_catalog_failed = false;
    // Optional HTTPS catalog endpoint configured by the user. A user-created local
    // catalog.json wins; the auto-generated empty first-run seed is a placeholder.
    if (!catalog_file_found || catalog_seeded) {
        const std::string source_path = "/user/data/HUBS00001/PS4GameHub/catalog-url.txt";
        int source_fd = ::open(source_path.c_str(), O_RDONLY
#ifdef O_CLOEXEC
                               | O_CLOEXEC
#endif
#ifdef O_NOFOLLOW
                               | O_NOFOLLOW
#endif
        );
        if (source_fd >= 0) {
            std::string endpoint;
            char source_buffer[512];
            bool source_ok = true;
            for (;;) {
                const auto n = ::read(source_fd, source_buffer, sizeof(source_buffer));
                if (n < 0 && errno == EINTR) continue;
                if (n < 0) { source_ok = false; break; }
                if (n == 0) break;
                if (endpoint.size() + static_cast<std::size_t>(n) > 2048) {
                    source_ok = false;
                    break;
                }
                endpoint.append(source_buffer, static_cast<std::size_t>(n));
            }
            ::close(source_fd);
            while (!endpoint.empty() &&
                   (endpoint.back() == '\n' || endpoint.back() == '\r' ||
                    endpoint.back() == ' ' || endpoint.back() == '\t'))
                endpoint.pop_back();
            std::size_t first = 0;
            while (first < endpoint.size() &&
                   (endpoint[first] == ' ' || endpoint[first] == '\t' ||
                    endpoint[first] == '\r' || endpoint[first] == '\n'))
                ++first;
            endpoint.erase(0, first);
            if (source_ok && !endpoint.empty()) {
                hub::CatalogSource source;
                source.id = "user-catalog";
                source.name = "User HTTPS catalog";
                source.endpoint = endpoint;
                hub::Ps4CatalogHttp transport;
                hub::CatalogRefreshError refresh_error = hub::CatalogRefreshError::none;
                remote_catalog_loaded = hub::refresh_catalog_from_source(
                    source, transport.callback(), catalog, &refresh_error);
                transport.shutdown();
                if (remote_catalog_loaded) {
                    catalog_file_found = true;
                    catalog_loaded = true;
                } else {
                    remote_catalog_failed = true;
                }
            }
        }
    }
#endif
    hub::Browser browser(catalog);
    hub::Queue queue;
    std::mutex queue_mutex;
    const bool snapshot_exists = ::access(queue_path.c_str(), F_OK) == 0;
    const bool restored = hub::load_queue_file(queue_path, queue);
    // Never overwrite an existing snapshot that failed validation. It may
    // contain recoverable user data from a newer or partially damaged build.
    const bool persistence_blocked = snapshot_exists && !restored;
    if (persistence_blocked && storage_detail.empty()) storage_detail = "QUEUE SNAPSHOT READ OR FORMAT ERROR";
    std::size_t imported_torrents = 0;
    std::string torrent_import_error;
    bool torrent_queue_save_failed = false;
    if (save_directory_ready && torrent_directories_ready && !persistence_blocked) {
        if (hub::import_torrent_inbox(torrent_inbox_path, torrent_metainfo_path,
                                      queue, imported_torrents, &torrent_import_error) &&
            imported_torrents > 0) {
            torrent_queue_save_failed = !hub::save_queue_file(queue_path, queue);
        }
    }
    bool storage_warning = !save_directory_ready || !torrent_directories_ready || persistence_blocked || torrent_queue_save_failed;
    std::string status_message = persistence_blocked
        ? "SAVE BLOCKED - EXISTING SNAPSHOT INVALID"
        : (torrent_queue_save_failed ? "TORRENT IMPORTED - QUEUE SAVE FAILED"
          : (storage_warning ? "STORAGE DIRECTORY UNAVAILABLE" : "TORRENT CLIENT READY"));
    if (imported_torrents > 0 && !torrent_queue_save_failed)
        status_message = "IMPORTED " + std::to_string(imported_torrents) + " TORRENT(S)";
    else if (!torrent_queue_save_failed && !torrent_import_error.empty())
        status_message = "TORRENT REJECTED: " + torrent_import_error.substr(0, 64);
    else if (!storage_warning && imported_torrents == 0)
        status_message = "INBOX READY - DROP .TORRENT";
#if defined(__ORBIS__) || defined(PS4)
    if (remote_catalog_loaded && catalog_loaded)
        status_message = catalog.items().empty() ? "REMOTE CATALOG EMPTY" : "REMOTE CATALOG LOADED";
#endif
    if (!storage_detail.empty()) status_message = storage_detail;
    auto persist = [&]() {
        std::lock_guard<std::mutex> queue_lock(queue_mutex);
        if (persistence_blocked) {
            storage_warning = true;
            if (storage_detail.empty()) storage_detail = "SAVE BLOCKED - EXISTING SNAPSHOT INVALID";
            status_message = storage_detail;
            return;
        }
        errno = 0;
        if (!hub::save_queue_file(queue_path, queue)) {
            storage_warning = true;
            storage_detail = "QUEUE SAVE ERRNO " + std::to_string(errno);
            status_message = storage_detail;
        } else {
            storage_warning = false;
            storage_detail.clear();
            status_message = "QUEUE SAVED";
        }
    };
#if defined(__ORBIS__) || defined(PS4)
    bool has_torrent_jobs = false;
    {
        std::lock_guard<std::mutex> queue_lock(queue_mutex);
        for (const auto& item : queue.items())
            if (hub::is_torrent_job_url(item.url)) { has_torrent_jobs = true; break; }
    }
    hub::Ps4TorrentEngine torrent_engine(
        queue, queue_mutex, queue_path, torrent_metainfo_path,
        "/user/data/HUBS00001/PS4GameHub/downloads");
    if (has_torrent_jobs && !torrent_engine.start())
        status_message = "TORRENT ENGINE START FAILED - QUEUE KEPT";
#endif
#if defined(__ORBIS__) || defined(PS4)
    // Keep the inbox live while the app is open. FTP transfers commonly finish
    // after launch, so a startup-only scan silently misses those torrents.
    auto next_inbox_scan_at = std::chrono::steady_clock::now() + std::chrono::seconds(3);
    auto next_engine_start_at = std::chrono::steady_clock::now();
#endif
    bool running = true;
    bool queue_focus = false;
    std::size_t queue_index = 0;
    auto move = [&](int delta) {
        if (!queue_focus) {
            if (delta < 0) browser.up(); else browser.down();
            return;
        }
        std::lock_guard<std::mutex> queue_lock(queue_mutex);
        if (delta < 0 && queue_index > 0) --queue_index;
        if (delta > 0 && queue_index + 1 < queue.items().size()) ++queue_index;
    };
    auto toggle = [&]() {
        if (!queue_focus) return;
        bool changed = false;
        {
            std::lock_guard<std::mutex> queue_lock(queue_mutex);
            if (queue_index >= queue.items().size()) return;
            const auto d = queue.items()[queue_index];
            if (d.state == hub::State::paused || d.state == hub::State::failed) changed = queue.resume(d.id);
            else if (d.state == hub::State::queued || d.state == hub::State::active) changed = queue.pause(d.id);
        }
        if (changed) persist();
    };
    auto erase_selected = [&]() {
        if (!queue_focus || queue_index >= queue.items().size()) return;
        bool removed = false;
        {
            std::lock_guard<std::mutex> queue_lock(queue_mutex);
            if (queue_index < queue.items().size()) {
                const auto id = queue.items()[queue_index].id;
                removed = queue.remove(id);
                if (removed && queue_index >= queue.items().size() && queue_index > 0) --queue_index;
            }
        }
        if (removed) persist();
    };
    auto switch_focus = [&]() { queue_focus = !queue_focus; };
    auto enqueue = [&]() {
        if (const auto* g = browser.selected())
            status_message = g->title + " - DOWNLOAD ENGINE NOT IMPLEMENTED";
        else
            status_message = "NO CATALOG ENTRY SELECTED";
    };
    auto button = [&](int b) {
        if (b == SDL_CONTROLLER_BUTTON_DPAD_UP) move(-1);
        if (b == SDL_CONTROLLER_BUTTON_DPAD_DOWN) move(1);
        if (b == SDL_CONTROLLER_BUTTON_A) { if (queue_focus) toggle(); else enqueue(); }
        if (b == SDL_CONTROLLER_BUTTON_X) erase_selected();
        if (b == SDL_CONTROLLER_BUTTON_DPAD_LEFT || b == SDL_CONTROLLER_BUTTON_DPAD_RIGHT) switch_focus();
        if (b == SDL_CONTROLLER_BUTTON_B) running = false;
    };

    while (running) {
#if defined(__ORBIS__) || defined(PS4)
        const auto inbox_now = std::chrono::steady_clock::now();
        if (inbox_now >= next_inbox_scan_at) {
            next_inbox_scan_at = inbox_now + std::chrono::seconds(5);
            if (save_directory_ready && torrent_directories_ready && !persistence_blocked) {
                std::size_t runtime_imported = 0;
                bool pending_torrent = false;
                {
                    std::lock_guard<std::mutex> queue_lock(queue_mutex);
                    std::string scan_error;
                    const bool inbox_scan_ok = hub::import_torrent_inbox(
                        torrent_inbox_path, torrent_metainfo_path, queue, runtime_imported, &scan_error);
                    if (inbox_scan_ok && (runtime_imported > 0 || torrent_queue_save_failed)) {
                        torrent_queue_save_failed = !hub::save_queue_file(queue_path, queue);
                        if (runtime_imported > 0 && !torrent_queue_save_failed)
                            status_message = "IMPORTED " + std::to_string(runtime_imported) + " TORRENT(S)";
                        else if (runtime_imported > 0)
                            status_message = "TORRENT IMPORTED - QUEUE SAVE FAILED";
                        else if (!torrent_queue_save_failed)
                            status_message = "QUEUE SAVE RETRIED";
                    } else if (!inbox_scan_ok) {
                        status_message = "INBOX SCAN FAILED: " + scan_error.substr(0, 58);
                    } else if (!scan_error.empty()) {
                        status_message = "TORRENT REJECTED: " + scan_error.substr(0, 58);
                    }
                    for (const auto& item : queue.items()) {
                        if (item.state == hub::State::queued && hub::is_torrent_job_url(item.url)) {
                            pending_torrent = true;
                            break;
                        }
                    }
                }
                // Retry engine startup after transient network initialization
                // failures; newly imported jobs must not remain queued forever.
                if (pending_torrent && !torrent_engine.is_running() &&
                    inbox_now >= next_engine_start_at) {
                    if (!torrent_engine.start()) {
                        status_message = "TORRENT ENGINE START FAILED - QUEUE KEPT";
                        next_engine_start_at = inbox_now + std::chrono::seconds(15);
                    } else {
                        status_message = runtime_imported > 0
                            ? "TORRENT ENGINE STARTED" : "TORRENT ENGINE READY";
                    }
                }
            }
        }
#endif
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) running = false;
#if defined(__ORBIS__) || defined(PS4)
            if (e.type == SDL_JOYDEVICEADDED) open_pad();
            if (e.type == SDL_JOYDEVICEREMOVED && pad &&
                SDL_JoystickInstanceID(pad) == e.jdevice.which) {
                SDL_JoystickClose(pad);
                pad = nullptr;
                open_pad();
            }
            if (e.type == SDL_JOYBUTTONDOWN && pad &&
                SDL_JoystickInstanceID(pad) == e.jbutton.which) {
                // OpenOrbis SDL-PS4 maps Cross=0, Circle=1, Square=2,
                // L1=4 and R1=5. D-pad is consumed through the hat below.
                if (e.jbutton.button == 0) { if (queue_focus) toggle(); else enqueue(); }
                if (e.jbutton.button == 1) {
                    // Circle is Back, not Exit. At the root screen it is a no-op.
                    queue_focus = false;
                    queue_index = 0;
                    status_message = "BACK";
                }
                if (e.jbutton.button == 2) erase_selected();
                if (e.jbutton.button == 4 || e.jbutton.button == 5) switch_focus();
            }
            if (e.type == SDL_JOYHATMOTION && pad &&
                SDL_JoystickInstanceID(pad) == e.jhat.which && e.jhat.hat == 0) {
                if (e.jhat.value & SDL_HAT_UP) move(-1);
                if (e.jhat.value & SDL_HAT_DOWN) move(1);
                if (e.jhat.value & SDL_HAT_LEFT) switch_focus();
                if (e.jhat.value & SDL_HAT_RIGHT) switch_focus();
            }
#else
            if (e.type == SDL_CONTROLLERDEVICEADDED) open_pad();
            if (e.type == SDL_CONTROLLERDEVICEREMOVED && pad &&
                SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad)) == e.cdevice.which) {
                SDL_GameControllerClose(pad);
                pad = nullptr;
                open_pad();
            }
            if (e.type == SDL_CONTROLLERBUTTONDOWN && pad &&
                SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad)) == e.cbutton.which)
                button(e.cbutton.button);
#endif
            if (e.type == SDL_KEYDOWN && !e.key.repeat) {
                if (e.key.keysym.sym == SDLK_UP) move(-1);
                if (e.key.keysym.sym == SDLK_DOWN) move(1);
                if (e.key.keysym.sym == SDLK_RETURN) { if (queue_focus) toggle(); else enqueue(); }
                if (e.key.keysym.sym == SDLK_DELETE) erase_selected();
                if (e.key.keysym.sym == SDLK_LEFT || e.key.keysym.sym == SDLK_RIGHT) switch_focus();
                if (e.key.keysym.sym == SDLK_ESCAPE) running = false;
            }
        }

        SDL_SetRenderDrawColor(r, 18, 22, 30, 255);
        SDL_RenderClear(r);
        const auto& games = browser.games();
        SDL_SetRenderDrawColor(r, 235, 240, 248, 255);
        hubui::text(r, 80, 30, "PS4 GAME HUB", 4);
        hubui::text(r, 850, 45, "QUEUE", 3);
        if (games.empty()) {
            hubui::text(r, 105, 125, "TORRENT CLIENT - DROP .TORRENT INTO:", 2);
#if defined(__ORBIS__) || defined(PS4)
            hubui::text(r, 105, 160, "/USER/DATA/PS4GAMEHUB/INBOX", 2);
#endif
        }
        std::vector<hub::Download> queue_items;
        {
            std::lock_guard<std::mutex> queue_lock(queue_mutex);
            queue_items = queue.items();
        }
        if (queue_items.empty()) hubui::text(r, 850, 105, "QUEUE EMPTY", 2);
        if (restored) hubui::text(r, 850, 75, "QUEUE RESTORED", 2);
        if (storage_warning) {
            hubui::text(r, 850, 565, "STORAGE ERROR", 2);
            hubui::text(r, 80, 570, storage_detail.empty() ? "CHECK QUEUE SNAPSHOT" : storage_detail, 2);
#if defined(__ORBIS__) || defined(PS4)
            hubui::text(r, 80, 540, "/USER/DATA/PS4GAMEHUB", 2);
#endif
        }
        hubui::text(r, 80, 610, status_message, 2);
        // The catalog parser accepts up to 500 entries, but the fixed 720p
        // layout has room for five rows. Keep the current selection in view.
        constexpr std::size_t kVisibleGameRows = 5;
        const std::size_t game_start = browser.index() >= kVisibleGameRows
            ? browser.index() - (kVisibleGameRows - 1) : 0;
        const std::size_t game_end = games.size() < game_start + kVisibleGameRows
            ? games.size() : game_start + kVisibleGameRows;
        if (!games.empty()) {
            hubui::text(r, 80, 78,
                "GAMES " + std::to_string(game_start + 1) + "-" +
                std::to_string(game_end) + " / " + std::to_string(games.size()), 2);
        }
        for (std::size_t i = game_start; i < game_end; ++i) {
            const int row_number = static_cast<int>(i - game_start);
            SDL_Rect row{80, 100 + row_number * 90, 700, 70};
            if (!queue_focus && i == browser.index()) SDL_SetRenderDrawColor(r, 52, 115, 180, 255);
            else SDL_SetRenderDrawColor(r, 42, 49, 60, 255);
            SDL_RenderFillRect(r, &row);
            SDL_SetRenderDrawColor(r, 245, 245, 245, 255);
            hubui::text(r, 105, row.y + 23, games[i].title, 3);
        }
        // Keep the selected queue row inside the fixed ten-row viewport.
        const std::size_t queue_start = queue_index >= 10 ? queue_index - 9 : 0;
        const std::size_t queue_end = queue_items.size() < queue_start + 10
            ? queue_items.size() : queue_start + 10;
        for (std::size_t i = queue_start; i < queue_end; ++i) {
            const int row = static_cast<int>(i - queue_start);
            if (queue_focus && i == queue_index) SDL_SetRenderDrawColor(r, 52, 115, 180, 255);
            else SDL_SetRenderDrawColor(r, 90, 175, 125, 255);
            SDL_Rect bar{850, 100 + row * 40, 300, 32};
            SDL_RenderFillRect(r, &bar);
            SDL_SetRenderDrawColor(r, 18, 22, 30, 255);
            const auto& item = queue_items[i];
            const char* state = item.state == hub::State::queued ? "QUEUE" :
                item.state == hub::State::active ? "ACTIVE" :
                item.state == hub::State::paused ? "PAUSE" :
                item.state == hub::State::complete ? "DONE" : "FAILED";
            const std::string name = item.filename.size() > 12
                ? item.filename.substr(0, 12) : item.filename;
            const std::string progress = item.total
                ? std::to_string((item.received * 100u) / item.total) + "%"
                : "--";
            hubui::text(r, 860, 108 + row * 40, name + " " + progress + " " + state, 2);
        }
        SDL_SetRenderDrawColor(r, 235, 240, 248, 255);
        hubui::text(r, 80, 650, "TORRENT CLIENT - TRIANGLE IMPORT - CIRCLE BACK", 2);
        SDL_RenderPresent(r);
#if defined(__ORBIS__) || defined(PS4)
        if (SDL_UpdateWindowSurface(w) != 0)
            std::fprintf(stderr, "SDL_UpdateWindowSurface failed: %s\\n", SDL_GetError());
#endif
        SDL_Delay(16);
    }

#if defined(__ORBIS__) || defined(PS4)
    torrent_engine.stop();
#endif
    persist();
#if defined(__ORBIS__) || defined(PS4)
    if (pad) SDL_JoystickClose(pad);
#else
    if (pad) SDL_GameControllerClose(pad);
#endif
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(w);
    SDL_Quit();
    return 0;
}
