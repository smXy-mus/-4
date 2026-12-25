#pragma once
#include "download.hpp"
#include <string>
namespace hub {
// Persist a queue using a temporary sibling file and an atomic rename.
// The parent directory must already exist and be writable.
bool save_queue_file(const std::string& path, const Queue& queue);
// A failed read or validation never mutates the destination queue.
bool load_queue_file(const std::string& path, Queue& queue);
}
