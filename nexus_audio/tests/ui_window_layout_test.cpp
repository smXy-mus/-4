#include "nexus/ui_window_layout.hpp"
#include <cassert>

int main() {
    using Layout=nexus::UiWindowLayout;
    using Window=Layout::Window;
    Layout layout;

    // Highest visible window wins hit testing and becomes frontmost on press.
    assert(layout.topmostAt(50,160)==static_cast<int>(Window::browser));
    assert(layout.beginPointer(50,160));
    assert(layout.gesture()==Layout::Gesture::move);
    assert(layout.updatePointer(150,210));
    assert(layout.get(Window::browser).bounds.x==120);
    assert(layout.get(Window::browser).bounds.y==195);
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
    e.bounds={1900,1070,500,500};
    assert(layout.beginPointer(1910,1075));
    assert(layout.updatePointer(2500,1800));
    const auto clamped=layout.get(Window::browser).bounds;
    assert(clamped.x>=0 && clamped.y>=0);
    assert(clamped.x+clamped.width<=Layout::kScreenWidth);
    assert(clamped.y+clamped.height<=Layout::kScreenHeight);
    layout.endPointer();

    // Hidden windows cannot receive pointer events.
    layout.setVisible(Window::browser,false);
    assert(layout.topmostAt(clamped.x+1,clamped.y+1)!=static_cast<int>(Window::browser));
    assert(!layout.beginPointer(clamped.x+1,clamped.y+1));
    return 0;
}
