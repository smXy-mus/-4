#include "multi_file_torrent_storage.hpp"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

int main() {
    hub::TorrentMeta meta;
    meta.name = "multi";
    meta.files = {{"first.bin", 2}, {"empty.bin", 0}, {"nested/second.bin", 2}};
    meta.total_size = 4;
    meta.piece_length = 4;
    const std::string hash("\x4a\xd5\x83\xaf\x22\xc2\xe7\xd4\x0c\x1c\x91\x6b\x29\x20\x29\x91\x55\xa4\x64\x64", 20);
    meta.piece_hashes.assign(hash.begin(), hash.end());
    meta.info_hash_hex = "0123456789abcdef0123456789abcdef01234567";

    char temp[] = "/tmp/hub-multifile-XXXXXX";
    char* root = ::mkdtemp(temp);
    assert(root != nullptr);
    const std::string directory(root);

    hub::MultiFileTorrentStorage storage;
    assert(storage.create(directory, meta));
    const std::vector<std::uint8_t> good = {'x','x','x','x'};
    const std::vector<std::uint8_t> bad = {'y','y','y','y'};
    assert(!storage.write_piece(meta, 0, bad));
    assert(storage.write_piece(meta, 0, good));
    assert(storage.flush());

    std::vector<std::uint8_t> read_back;
    assert(storage.read_piece(meta, 0, read_back) && read_back == good);
    std::vector<std::uint8_t> bits;
    assert(storage.recheck(meta, bits) && bits.size() == 1 && bits[0] == 1);
    storage.close();

    std::ifstream a(directory + "/first.bin", std::ios::binary);
    const std::string first((std::istreambuf_iterator<char>(a)), {});
    std::ifstream b(directory + "/nested/second.bin", std::ios::binary);
    const std::string second((std::istreambuf_iterator<char>(b)), {});
    assert(first == "xx" && second == "xx");

    assert(storage.open_existing(directory, meta));
    assert(storage.recheck(meta, bits) && bits[0] == 1);
    storage.close();

    // Simulate an interrupted multi-file creation: reuse existing files and
    // create only the missing payload instead of leaving the job unrecoverable.
    assert(::unlink((directory + "/nested/second.bin").c_str()) == 0);
    assert(storage.create(directory, meta));
    assert(::access((directory + "/nested/second.bin").c_str(), F_OK) == 0);
    storage.close();

    // A symlink in a torrent-controlled directory component must not be followed.
    const std::string outside = directory + "-outside";
    assert(::mkdir(outside.c_str(), 0700) == 0);
    assert(::symlink(outside.c_str(), (directory + "/linked").c_str()) == 0);
    hub::TorrentMeta unsafe = meta;
    unsafe.files = {{"linked/escape.bin", 4}};
    assert(!storage.create(directory, unsafe));
    assert(::access((outside + "/escape.bin").c_str(), F_OK) != 0);

    ::unlink((directory + "/linked").c_str());
    ::unlink((directory + "/first.bin").c_str());
    ::unlink((directory + "/empty.bin").c_str());
    ::unlink((directory + "/nested/second.bin").c_str());
    ::rmdir((directory + "/nested").c_str());
    ::rmdir(directory.c_str());
    ::rmdir(outside.c_str());
}
