#pragma once
#include "download.hpp"
#include <string>
namespace hub {
// Length-prefixed, versioned format; safe for arbitrary UTF-8 metadata.
std::string serialize_queue(const Queue& queue);
bool deserialize_queue(const std::string& data, Queue& queue);
}
