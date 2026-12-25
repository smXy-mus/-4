#pragma once
#include "catalog.hpp"
#include <string>

namespace hub {
// Parse the versioned catalog JSON format. On any syntax, schema, bounds or
// validation error, the destination catalog is left unchanged.
bool parse_catalog_json(const std::string& json, Catalog& catalog);
}
