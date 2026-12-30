#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace nexus {

struct UiRect {
    int x=0, y=0, width=320, height=240;
};

class UiWindowLayout {
public:
    static constexpr std::size_t kWindowCount=5;
    static constexpr int kScreenWidth=1920, kScreenHeight=1080;
    static constexpr int kTitleHeight=30, kResizeGrip=16;
    enum class Window : std::uint8_t { playlist, rack, piano, mixer, browser };
    enum class Gesture : std::uint8_t { none, move, resize };

    struct Entry {
        UiRect bounds{};
        int z=0;
        bool visible=true;
    };

    struct SavedEntry {
        UiRect bounds{};
        bool visible=true;
    };
    struct SavedLayout {
        std::array<SavedEntry,kWindowCount> windows{};
        std::uint32_t version=1;
    };

    UiWindowLayout() noexcept {
        entries_[0]={{20,145,1200,590},0,true};
        entries_[1]={{1230,145,670,400},1,true};
        entries_[2]={{20,750,1200,295},2,true};
        entries_[3]={{1230,560,670,485},3,true};
        entries_[4]={{360,230,1100,700},4,false};
        normalizeZ();
    }

    SavedLayout save() const noexcept {
        SavedLayout state{};
        for(std::size_t i=0;i<entries_.size();++i) {
            state.windows[i].bounds=entries_[i].bounds;
            state.windows[i].visible=entries_[i].visible;
        }
        return state;
    }

    bool restore(const SavedLayout& state) noexcept {
        if(state.version!=1) return false;
        for(const auto& saved:state.windows) {
            if(saved.bounds.width<320 || saved.bounds.height<180 ||
               saved.bounds.width>kScreenWidth || saved.bounds.height>kScreenHeight)
                return false;
        }
        for(std::size_t i=0;i<entries_.size();++i) {
            entries_[i].bounds=state.windows[i].bounds;
            entries_[i].visible=state.windows[i].visible;
            clamp(entries_[i].bounds);
            entries_[i].z=static_cast<int>(i);
        }
        cancel();
        return true;
    }

    const Entry& get(Window id) const noexcept { return entries_[index(id)]; }
    Entry& get(Window id) noexcept { return entries_[index(id)]; }

    void setVisible(Window id,bool visible) noexcept {
        Entry& e=get(id); e.visible=visible;
        if(!visible && active_==id) cancel();
    }

    void focus(Window id) noexcept { if(get(id).visible){active_=id;raise(id);} }

    bool beginPointer(int x,int y) noexcept {
        cancel();
        const int hit=topmostAt(x,y);
        if(hit<0) return false;
        active_=static_cast<Window>(hit);
        raise(active_);
        Entry& e=get(active_);
        start_=e.bounds; anchorX_=x; anchorY_=y;
        const bool grip=x>=e.bounds.x+e.bounds.width-kResizeGrip &&
                        y>=e.bounds.y+e.bounds.height-kResizeGrip;
        if(grip) gesture_=Gesture::resize;
        else if(y<e.bounds.y+kTitleHeight && x<e.bounds.x+e.bounds.width-56) gesture_=Gesture::move;
        else { gesture_=Gesture::none; return false; }
        return true;
    }

    bool updatePointer(int x,int y) noexcept {
        if(gesture_==Gesture::none) return false;
        Entry& e=get(active_);
        const int dx=x-anchorX_,dy=y-anchorY_;
        if(gesture_==Gesture::move) {
            e.bounds.x=start_.x+dx; e.bounds.y=start_.y+dy;
        } else {
            e.bounds.width=start_.width+dx; e.bounds.height=start_.height+dy;
        }
        clamp(e.bounds);
        return true;
    }

    void endPointer() noexcept { cancel(); }
    Gesture gesture() const noexcept { return gesture_; }

    int topmostAt(int x,int y) const noexcept {
        int best=-1,bestZ=-1;
        for(std::size_t i=0;i<entries_.size();++i) {
            const Entry& e=entries_[i]; const UiRect& r=e.bounds;
            if(!e.visible || x<r.x || y<r.y || x>=r.x+r.width || y>=r.y+r.height) continue;
            if(e.z>bestZ){best=static_cast<int>(i);bestZ=e.z;}
        }
        return best;
    }

private:
    static constexpr std::size_t index(Window id) noexcept { return static_cast<std::size_t>(id); }
    static void clamp(UiRect& r) noexcept {
        r.width=std::clamp(r.width,320,kScreenWidth);
        r.height=std::clamp(r.height,180,kScreenHeight);
        r.x=std::clamp(r.x,0,kScreenWidth-r.width);
        r.y=std::clamp(r.y,0,kScreenHeight-r.height);
    }
    void raise(Window id) noexcept {
        int highest=0;
        for(const auto& e:entries_) highest=std::max(highest,e.z);
        get(id).z=highest+1;
        if(highest>1000) normalizeZ();
    }
    void normalizeZ() noexcept {
        for(std::size_t i=0;i<entries_.size();++i) entries_[i].z=static_cast<int>(i);
    }
    void cancel() noexcept { gesture_=Gesture::none; }
    std::array<Entry,kWindowCount> entries_{};
    Window active_=Window::playlist;
    Gesture gesture_=Gesture::none;
    UiRect start_{};
    int anchorX_=0,anchorY_=0;
};

} // namespace nexus
