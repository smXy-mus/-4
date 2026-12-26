#include "torrent_inbox.hpp"
#include "torrent_queue.hpp"
#include <dirent.h>
#include <sys/stat.h>
#include <cerrno>
#include <string>

namespace hub {
bool import_torrent_inbox(const std::string& inbox_directory,
                          const std::string& metainfo_directory,
                          Queue& queue, std::size_t& imported_count,
                          std::string* error) {
    imported_count = 0;
    if (error) error->clear();
    if (inbox_directory.empty() || metainfo_directory.empty()) {
        if (error) *error = "inbox or metainfo directory is empty";
        return false;
    }
    DIR* directory = ::opendir(inbox_directory.c_str());
    if (!directory) { if (error) *error = "cannot open torrent inbox"; return false; }
    bool ok = true;
    std::size_t inspected = 0;
    while (dirent* entry = ::readdir(directory)) {
        const std::string name(entry->d_name);
        if (name == "." || name == ".." || name.size() < 8u) continue;
        std::string extension = name.substr(name.size() - 8u);
        for (char& ch : extension)
            if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
        if (extension != ".torrent") continue;
        if (++inspected > 128u) {
            if (error) *error = "torrent inbox limit reached (128 files per scan)";
            break;
        }
        const std::string path = inbox_directory + "/" + name;
        struct stat info {};
        if (::lstat(path.c_str(), &info) != 0 || !S_ISREG(info.st_mode)) continue;
        std::string item_error;
        const std::size_t queue_size_before = queue.items().size();
        if (enqueue_torrent_file(path, metainfo_directory, queue, nullptr, &item_error)) {
            if (queue.items().size() > queue_size_before) ++imported_count;
        } else if (error && error->empty()) {
            *error = name + ": " + item_error;
        }
    }
    if (::closedir(directory) != 0) ok = false;
    return ok;
}
}
