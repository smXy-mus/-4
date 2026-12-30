#include "nexus/ui_window_layout.hpp"
#include <cassert>

int main() {
    using Layout=nexus::UiWindowLayout;
    using Window=Layout::Window;
    Layout layout;
    assert(layout.get(Window::playlist).visible&&layout.get(Window::rack).visible&&!layout.get(Window::piano).visible&&layout.get(Window::mixer).visible);
    assert(!layout.get(Window::browser).visible);
    assert(layout.topmostAt(900,600)==static_cast<int>(Window::mixer));
    assert(layout.topmostAt(800,300)==static_cast<int>(Window::rack));
    assert(layout.topmostAt(50,160)==static_cast<int>(Window::playlist));
    assert(layout.topmostAt(50,160)==static_cast<int>(Window::playlist));
    layout.setVisible(Window::browser,true);
    assert(layout.get(Window::playlist).bounds.width!=layout.get(Window::rack).bounds.width);
    layout.focus(Window::rack);
    assert(layout.get(Window::rack).z>layout.get(Window::playlist).z);
    layout.focus(Window::playlist);

    // Highest visible window wins hit testing and becomes frontmost on press.
    layout.get(Window::browser).bounds={100,100,1000,700};
    assert(layout.topmostAt(120,110)==static_cast<int>(Window::browser));
    assert(layout.beginPointer(120,110));
    assert(layout.gesture()==Layout::Gesture::move);
    assert(layout.updatePointer(220,160));
    assert(layout.get(Window::browser).bounds.x==200);
    assert(layout.get(Window::browser).bounds.y==150);
    layout.endPointer();

    // Bottom-right grip resizes and enforces minimum dimensions.
    const auto r=layout.get(Window::browser).bounds;
    assert(layout.beginPointer(r.x+r.width-2,r.y+r.height-2));
    assert(layout.gesture()==Layout::Gesture::resize);
    assert(layout.updatePointer(r.x+r.width-500,r.y+r.height-500));
    assert(layout.get(Window::browser).bounds.width>=320);
    assert(layout.get(Window::browser).bounds.height>=180);
    layout.endPointer();

    // Geometry is clamped to the virtual 1920x1080 workspace.
    auto& e=layout.get(Window::browser);
    e.bounds={1400,700,500,300};
    assert(layout.beginPointer(1898,998));
    assert(layout.updatePointer(2500,1800));
    const auto clamped=layout.get(Window::browser).bounds;
    assert(clamped.x>=0 && clamped.y>=0);
    assert(clamped.x+clamped.width<=Layout::kScreenWidth);
    assert(clamped.y+clamped.height<=Layout::kScreenHeight);
    layout.endPointer();

    // Layout state round-trips geometry and visibility; invalid versions/sizes are rejected.
    layout.setVisible(Window::browser,false);
    auto saved=layout.save();
    Layout restored;
    assert(restored.restore(saved));
    assert(restored.get(Window::browser).bounds.x==saved.windows[4].bounds.x);
    assert(!restored.get(Window::browser).visible);
    auto badVersion=saved;
    badVersion.version=99;
    assert(!restored.restore(badVersion));
    auto badSize=saved;
    badSize.windows[0].bounds.width=12;
    assert(!restored.restore(badSize));

    // Restoring a layout cancels an in-progress pointer gesture and clamps
    // persisted coordinates before they can participate in hit testing.
    auto offscreen=saved;
    offscreen.windows[4].visible=true;
    offscreen.windows[4].bounds.x=-5000;
    offscreen.windows[4].bounds.y=9000;
    assert(restored.beginPointer(25,155));
    assert(restored.restore(offscreen));
    assert(restored.gesture()==Layout::Gesture::none);
    assert(restored.get(Window::browser).bounds.x==0);
    assert(restored.get(Window::browser).bounds.y==
           Layout::kScreenHeight-restored.get(Window::browser).bounds.height);

    // A moved, visible workspace only owns its actual rectangle; empty
    // screen regions must not be treated as workspace hit targets.
    Layout isolated;
    for(std::size_t i=0;i<Layout::kWindowCount;++i)
        isolated.setVisible(static_cast<Window>(i),false);
    isolated.get(Window::browser).bounds={320,260,900,600};
    isolated.setVisible(Window::browser,true);
    assert(isolated.topmostAt(319,500)==-1);
    assert(isolated.topmostAt(1220,500)==-1);
    assert(isolated.topmostAt(500,259)==-1);
    assert(isolated.topmostAt(500,860)==-1);
    assert(isolated.topmostAt(500,500)==static_cast<int>(Window::browser));
    // A content press raises the selected workspace even when it starts no
    // move/resize gesture.
    assert(!isolated.beginPointer(500,500));
    assert(isolated.get(Window::browser).z>0);

    // Hide every window to prove an invisible Browser cannot be hit-tested.
    for(std::size_t i=0;i<Layout::kWindowCount;++i)
        layout.setVisible(static_cast<Window>(i),false);
    assert(layout.topmostAt(clamped.x+1,clamped.y+1)==-1);
    assert(!layout.beginPointer(clamped.x+1,clamped.y+1));
    return 0;
}
