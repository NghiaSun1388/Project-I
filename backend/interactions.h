#pragma once

#include "include/nlohmann/json.hpp"
#include <string>

using json = nlohmann::json;

// JSON-file persistence for the single-machine MVP. Replace with a transactional DB
// before running multiple server processes.
json recordInteraction(const std::string& userId, int newsId,
                      const std::string& type, int durationMs = 0);
json getUserInteractions(const std::string& userId);
