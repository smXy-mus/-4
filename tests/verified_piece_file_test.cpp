#include "torrent_metainfo.hpp"
#include "verified_piece_file.hpp"
#include <cassert>
#include <cstdio>
#include <fcntl.h>
#include <unistd.h>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

static std::vector<std::uint8_t> bytes(const std::string& s) { return {s.begin(), s.end()}; }

int main() {
    const std::string hash("\x4a\xd5\x83\xaf\x22\xc2\xe7\xd4\x0c\x1c\x91\x6b\x29\x20\x29\x91\x55\xa4\x64\x64", 20);
    const std::string info = "d6:lengthi4e4:name8:demo.bin12:piece lengthi4e6:pieces20:" + hash + "e";
    const std::string torrent = "d4:info" + info + "e";
    hub::TorrentMeta meta;
    assert(hub::parse_torrent_metainfo(bytes(torrent), meta));

    const std::string path = "demo.bin";
    std::remove(path.c_str());
    // Starting a new transfer must not truncate an unrelated existing file.
    {
        std::FILE* existing = std::fopen(path.c_str(), "wb");
        assert(existing != nullptr);
        assert(std::fwrite("keep", 1, 4, existing) == 4);
        assert(std::fclose(existing) == 0);
    }
    hub::VerifiedPieceFile output;
    assert(!output.open(".", meta));
    {
        char preserved[5]{};
        std::FILE* existing = std::fopen(path.c_str(), "rb");
        assert(existing != nullptr);
        assert(std::fread(preserved, 1, 4, existing) == 4);
        assert(std::fclose(existing) == 0);
        assert(std::string(preserved, 4) == "keep");
    }
    std::remove(path.c_str());
    assert(output.open(".", meta));
    const std::vector<std::uint8_t> good(4, static_cast<std::uint8_t>('x'));
    const std::vector<std::uint8_t> bad(4, static_cast<std::uint8_t>('y'));
    assert(!output.write_piece(meta, 0, bad));
    assert(output.write_piece(meta, 0, good));
    assert(output.flush());
    std::vector<std::uint8_t> checked;
    assert(output.recheck(meta, checked));
    assert(checked.size() == 1 && checked[0] == 1);
    std::vector<std::uint8_t> read_back;
    assert(output.read_piece(meta, 0, read_back) && read_back == good);
    const std::string written_path = output.path();
    output.close();

    std::ifstream in(written_path, std::ios::binary);
    const std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    assert(content == "xxxx");

    std::FILE* corrupt = std::fopen(written_path.c_str(), "r+b");
    assert(corrupt != nullptr);
    assert(std::fputc('y', corrupt) != EOF);
    assert(std::fclose(corrupt) == 0);
    assert(output.open_existing(written_path, meta));
    assert(output.recheck(meta, checked));
    assert(checked.size() == 1 && checked[0] == 0);
    assert(output.write_piece(meta, 0, good));
    assert(output.recheck(meta, checked) && checked[0] == 1);
    output.close();
    std::remove(written_path.c_str());

    hub::TorrentMeta unsafe = meta;
    unsafe.name = "../escape.bin";
    assert(!output.open(".", unsafe));
    assert(!output.is_open());
}
