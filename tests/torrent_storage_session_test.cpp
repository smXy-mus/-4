#include "torrent_metainfo.hpp"
#include "torrent_storage_session.hpp"
#include <cassert>
#include <cstdio>
#include <string>
#include <cstdlib>
#include <vector>
#include <unistd.h>

static std::vector<std::uint8_t> bytes(const std::string& s) { return {s.begin(), s.end()}; }

int main() {
    const std::string hash("\x4a\xd5\x83\xaf\x22\xc2\xe7\xd4\x0c\x1c\x91\x6b\x29\x20\x29\x91\x55\xa4\x64\x64", 20);
    const std::string info = "d6:lengthi4e4:name16:session-demo.bin12:piece lengthi4e6:pieces20:" + hash + "e";
    hub::TorrentMeta meta;
    assert(hub::parse_torrent_metainfo(bytes("d4:info" + info + "e"), meta));

    const std::string payload = "session-demo.bin";
    const std::string resume = "session-demo.resume";
    std::remove(payload.c_str());
    std::remove(resume.c_str());
    std::remove((resume + ".tmp").c_str());

    // A pre-existing target (including a symlink) must not be truncated.
    const std::string sentinel = "session-sentinel.txt";
    {
        std::FILE* f = std::fopen(sentinel.c_str(), "wb");
        assert(f != nullptr);
        assert(std::fwrite("keep", 1, 4, f) == 4);
        assert(std::fclose(f) == 0);
    }
    assert(::symlink(sentinel.c_str(), payload.c_str()) == 0);
    hub::TorrentStorageSession rejected;
    assert(!rejected.create(".", resume, meta));
    {
        char contents[5]{};
        std::FILE* f = std::fopen(sentinel.c_str(), "rb");
        assert(f != nullptr);
        assert(std::fread(contents, 1, 4, f) == 4);
        assert(std::fclose(f) == 0);
        assert(std::string(contents, 4) == "keep");
    }
    std::remove(payload.c_str());
    std::remove(sentinel.c_str());

    hub::TorrentStorageSession first;
    assert(first.create(".", resume, meta));
    const std::vector<std::uint8_t> bad(4, 'z');
    const std::vector<std::uint8_t> good(4, 'x');
    assert(!first.accept_piece(0, bad));
    assert(first.accept_piece(0, good));
    assert(first.verified_piece_count() == 1);
    assert(first.checkpoint());
    first.close();

    hub::TorrentStorageSession recovered;
    assert(recovered.recover(payload, resume, meta));
    assert(recovered.verified_piece_count() == 1);
    recovered.close();

    // Damage payload after checkpoint: recovery must discard the saved bit.
    std::FILE* f = std::fopen(payload.c_str(), "r+b");
    assert(f != nullptr);
    assert(std::fputc('z', f) != EOF);
    assert(std::fclose(f) == 0);
    assert(recovered.recover(payload, resume, meta));
    assert(recovered.verified_piece_count() == 0);
    recovered.close();

    std::remove(payload.c_str());
    std::remove(resume.c_str());
    std::remove(sentinel.c_str());

    // Multi-file session uses the same verified-piece and resume lifecycle.
    hub::TorrentMeta multi;
    multi.name = "multi-session";
    multi.files = {{"one.bin", 2}, {"empty.bin", 0}, {"sub/two.bin", 2}};
    multi.total_size = 4;
    multi.piece_length = 4;
    multi.piece_hashes.assign(hash.begin(), hash.end());
    multi.info_hash_hex = "0123456789abcdef0123456789abcdef01234567";
    char root_template[] = "/tmp/hub-session-multi-XXXXXX";
    char* root_ptr = ::mkdtemp(root_template);
    assert(root_ptr != nullptr);
    const std::string root(root_ptr);
    const std::string multi_resume = root + "/multi.resume";

    hub::TorrentStorageSession multi_session;
    assert(multi_session.create_multi(root, multi_resume, multi));
    assert(multi_session.accept_piece(0, good));
    assert(multi_session.checkpoint());
    multi_session.close();

    hub::TorrentStorageSession multi_recovered;
    assert(multi_recovered.recover_multi(root, multi_resume, multi));
    assert(multi_recovered.verified_piece_count() == 1);
    multi_recovered.close();
    ::unlink((root + "/one.bin").c_str());
    ::unlink((root + "/empty.bin").c_str());
    ::unlink((root + "/sub/two.bin").c_str());
    ::unlink(multi_resume.c_str());
    ::rmdir((root + "/sub").c_str());
    ::rmdir(root.c_str());
}
