#include "nexus/wav_reader.hpp"
#include <array>
#include <cassert>
#include <cstdio>
#include <cstdint>
#include <vector>

static void put16(std::vector<unsigned char>& b, std::uint16_t v) {
    b.push_back(static_cast<unsigned char>(v)); b.push_back(static_cast<unsigned char>(v >> 8));
}
static void put32(std::vector<unsigned char>& b, std::uint32_t v) {
    for (int i=0;i<4;++i) b.push_back(static_cast<unsigned char>(v >> (8*i)));
}
static void tag(std::vector<unsigned char>& b,const char* s) {
    b.insert(b.end(),s,s+4);
}
static std::vector<unsigned char> make_wav(bool oddJunk=false) {
    std::vector<unsigned char> b; tag(b,"RIFF"); put32(b,0); tag(b,"WAVE");
    if (oddJunk) { tag(b,"JUNK"); put32(b,1); b.push_back(0x7f); b.push_back(0); }
    tag(b,"data"); put32(b,8); for(int i=0;i<8;++i)b.push_back(0);
    tag(b,"fmt "); put32(b,16); put16(b,1); put16(b,2); put32(b,48000);
    put32(b,192000); put16(b,4); put16(b,16);
    const std::uint32_t riffSize=static_cast<std::uint32_t>(b.size()-8);
    for(int i=0;i<4;++i)b[4+i]=static_cast<unsigned char>(riffSize>>(8*i));
    return b;
}
static bool parse(const std::vector<unsigned char>& bytes,nexus::WavInfo& info) {
    std::FILE* f=std::tmpfile(); assert(f);
    assert(std::fwrite(bytes.data(),1,bytes.size(),f)==bytes.size());
    std::rewind(f); const bool ok=nexus::read_wav_info(f,info);
    std::fclose(f); return ok;
}
int main() {
    nexus::WavInfo info{};
    auto wav=make_wav();
    assert(parse(wav,info)); assert(info.valid && info.format==1);
    assert(info.channels==2 && info.rate==48000 && info.bits==16 && info.dataBytes==8);
    auto reordered=make_wav(true);
    assert(parse(reordered,info)); // data may precede fmt; odd chunks are padded.
    auto truncated=wav; truncated.pop_back();
    assert(!parse(truncated,info) && !info.valid);
    auto badAlign=wav; badAlign[48]=2; badAlign[49]=0;
    assert(!parse(badAlign,info));
    auto badRiff=wav; badRiff[4]=0xff; badRiff[5]=0xff; badRiff[6]=0xff; badRiff[7]=0x7f;
    assert(!parse(badRiff,info));
    auto unsupported=wav; unsupported[36]=6; unsupported[37]=0;
    assert(!parse(unsupported,info));
    return 0;
}
