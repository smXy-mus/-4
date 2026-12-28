#include "nexus/project_store.hpp"
#include "nexus/playlist_model.hpp"
#include "nexus/piano_roll_model.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>

int main() {
    const char* path="nexus_project_store_test.nxa";
    std::remove(path);
    nexus::ProjectData source{};
    source.bpm=137;
    source.metronome=1;
    source.clips[0]={2,4,3,1,1,17};
    source.notes[0]={12,3,64,111,1,42};
    source.notes[9]={220,12,127,1,1,77};
    source.steps[0][0]=1;
    source.steps[7][15]=1;
    assert(nexus::ProjectStore::save(path,source));

    nexus::ProjectData loaded{};
    assert(nexus::ProjectStore::load(path,loaded));
    assert(loaded.bpm==137 && loaded.metronome==1);
    assert(loaded.clips[0].start==2 && loaded.clips[0].length==4);
    assert(loaded.clips[0].track==3 && loaded.clips[0].kind==1);
    assert(loaded.clips[0].id==17 && loaded.clips[0].active==1);
    assert(loaded.notes[0].pitch==64 && loaded.notes[0].velocity==111);
    assert(loaded.notes[9].start==220 && loaded.notes[9].length==12);
    assert(loaded.steps[0][0]==1 && loaded.steps[7][15]==1);

    // Model snapshots restore authored data but intentionally clear editor selection.
    nexus::PlaylistModel playlist;
    std::array<nexus::PlaylistModel::Clip,nexus::PlaylistModel::kCapacity> clipState{};
    playlist.export_state(clipState);
    nexus::PlaylistModel restoredPlaylist;
    assert(restoredPlaylist.import_state(clipState));
    assert(restoredPlaylist.active_count()==playlist.active_count());
    nexus::PianoRollModel piano;
    assert(piano.create(31,72,5,96));
    std::array<nexus::PianoRollModel::Note,nexus::PianoRollModel::kCapacity> noteState{};
    piano.export_state(noteState);
    nexus::PianoRollModel restoredPiano;
    assert(restoredPiano.import_state(noteState));
    assert(restoredPiano.active_count()==1 && restoredPiano.at(0)->pitch==72);

    // Reject a checksum mismatch without changing the caller's output.
    std::FILE* f=std::fopen(path,"r+b");
    assert(f);
    assert(std::fseek(f,20,SEEK_SET)==0);
    const int original=std::fgetc(f);
    assert(original!=EOF);
    assert(std::fseek(f,20,SEEK_SET)==0);
    std::fputc(original^0x40,f);
    std::fclose(f);
    nexus::ProjectData sentinel{};
    sentinel.bpm=222;
    assert(!nexus::ProjectStore::load(path,sentinel));
    assert(sentinel.bpm==222);

    // Reject invalid model values before writing a file.
    source.bpm=0;
    assert(!nexus::ProjectStore::save(path,source));
    std::remove(path);
    return 0;
}
