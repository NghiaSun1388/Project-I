#pragma once
#include "include/nlohmann/json.hpp"

using json = nlohmann::json;

json collectAllFeeds();
json collectFeed(const std::string& source, const std::string& url, const std::string& fallbackCategory);
json ingestRssXml(const std::string& source, const std::string& feedUrl,
                  const std::string& fallbackCategory, const std::string& xml);
