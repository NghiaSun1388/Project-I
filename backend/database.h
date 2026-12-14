#pragma once

#include "include/nlohmann/json.hpp"
#include <sqlite3.h>
#include <string>

using json = nlohmann::json;

void initializeDatabase();
sqlite3* databaseHandle();
std::string canonicalizeUrl(const std::string& url);
int upsertNewsArticle(const json& article, bool* inserted = nullptr);
json summarizeNewsArticle(int articleId);
bool updateNewsSummary(int articleId, const std::string& summary, const std::string& status);
bool newsArticleExists(const std::string& canonicalUrl);
