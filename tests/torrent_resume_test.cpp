#include "torrent_metainfo.hpp"
#include "torrent_resume.hpp"
#include <cassert>
#include <cstdio>
#include <string>
#include <vector>
#include <unistd.h>

static std::vector<std::uint8_t> bytes(const std::string& s) { return {s.begin(), s.end()}; }

int main() {
    const std::string hash("\\x4a\\xd5\\x83\\xaf\\x22\\xc2\\xe7\\xd4\\x0c\\x1c\\x91\\x6b\\x29\\x20\\x29\\x91\\x55\\xa4\\x64\\x64", 20);
    const std::string info = "d6:lengthi4e4:name8:demo.bin12:piece lengthi4e6:pieces20:" + hash + "e";
    const std::string torrent = "d4:info" + info + "e";
    hub::TorrentMeta meta;
    assert(hub::parse_torrent_metainfo(bytes(torrent), meta));
    const std::vector<std::uint8_t> hints{1};
    const std::string path = "resume-test.bin";
    std::remove(path.c_str());
    const std::string temporary = path + ".tmp-" + std::to_string(::getpid());
    const std::string sentinel = "resume-sentinel.txt";
    std::remove(temporary.c_str());
    std::remove(sentinel.c_str());
    {
        std::FILE* f = std::fopen(sentinel.c_str(), "wb");
        assert(f != nullptr);
        assert(std::fwrite("preserve", 1, 8, f) == 8);
        assert(std::fclose(f) == 0);
    }
    assert(::symlink(sentinel.c_str(), temporary.c_str()) == 0);
    assert(!hub::save_torrent_resume(path, meta, hints));
    {
        char contents[9]{};
        std::FILE* f = std::fopen(sentinel.c_str(), "rb");
        assert(f != nullptr);
        assert(std::fread(contents, 1, 8, f) == 8);
        assert(std::fclose(f) == 0);
        assert(std::string(contents, 8) == "preserve");
    }
    std::remove(temporary.c_str());
    std::remove(sentinel.c_str());
    assert(hub::save_torrent_resume(path, meta, hints));
    std::vector<std::uint8_t> loaded;
    assert(hub::load_torrent_resume(path, meta, loaded));
    assert(loaded == hints);

    // Resume readers must reject symlinked sidecars instead of following them.
    const std::string sidecar_link = path + ".link";
    const std::string reader_sentinel = "resume-reader-sentinel.txt";
    {
        std::FILE* f = std::fopen(reader_sentinel.c_str(), "wb");
        assert(f != nullptr);
        assert(std::fwrite("safe", 1, 4, f) == 4);
        assert(std::fclose(f) == 0);
    }
    assert(::symlink(reader_sentinel.c_str(), sidecar_link.c_str()) == 0);
    assert(!hub::load_torrent_resume(sidecar_link, meta, loaded));
    {
        char contents[5]{};
        std::FILE* f = std::fopen(reader_sentinel.c_str(), "rb");
        assert(f != nullptr);
        assert(std::fread(contents, 1, 4, f) == 4);
        assert(std::fclose(f) == 0);
        assert(std::string(contents, 4) == "safe");
    }
    std::remove(sidecar_link.c_str());
    std::remove(reader_sentinel.c_str());

    hub::TorrentMeta other = meta;
    other.info_hash_hex[0] = other.info_hash_hex[0] == '0' ? '1' : '0';
    assert(!hub::load_torrent_resume(path, other, loaded));
    assert(loaded.empty());

    std::FILE* f = std::fopen(path.c_str(), "r+b");
    assert(f != nullptr);
    assert(std::fseek(f, 65, SEEK_SET) == 0);
    const int byte = std::fgetc(f);
    assert(byte != EOF);
    assert(std::fseek(f, 65, SEEK_SET) == 0);
    assert(std::fputc(byte ^ 0x01, f) != EOF);
    assert(std::fclose(f) == 0);
    assert(!hub::load_torrent_resume(path, meta, loaded));
    std::remove(path.c_str());

    const std::vector<std::uint8_t> invalid_bits{0x81};
    assert(!hub::save_torrent_resume(path, meta, invalid_bits));
}
