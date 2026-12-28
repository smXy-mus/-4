#include "nexus/fixed_history.hpp"
#include <cassert>

int main() {
    nexus::FixedHistory<int, 3> history;
    int value = 0;
    assert(!history.can_undo());
    assert(!history.undo(value));

    history.push(10);
    history.push(20);
    history.push(30);
    assert(history.size() == 3);
    assert(history.undo(value) && value == 20);
    assert(history.undo(value) && value == 10);
    assert(!history.can_undo());
    assert(history.redo(value) && value == 20);

    // A new edit after undo discards the old redo branch.
    history.push(25);
    assert(!history.can_redo());
    assert(history.undo(value) && value == 20);
    assert(history.redo(value) && value == 25);

    // Capacity is bounded; oldest snapshot is discarded.
    history.push(40);
    assert(history.size() == 3);
    assert(history.undo(value) && value == 25);
    assert(history.undo(value) && value == 20);
    assert(!history.can_undo());
    return 0;
}
