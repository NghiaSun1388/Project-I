#include "news.h"
#include "database.h"
#include <sqlite3.h>
#include <algorithm>
#include <cctype>
#include <stdexcept>

namespace {
std::string text(sqlite3_stmt* stmt, int col) {
    const auto* value = sqlite3_column_text(stmt, col);
    return value ? reinterpret_cast<const char*>(value) : "";
}
void check(int rc, sqlite3* db, const char* action) {
    if (rc != SQLITE_OK && rc != SQLITE_ROW && rc != SQLITE_DONE)
        throw std::runtime_error(std::string(action) + ": " + sqlite3_errmsg(db));
}
json rowToJson(sqlite3_stmt* stmt) {
    json item = json::object();
    try { item = json::parse(text(stmt, 11)); } catch (...) { }
    item["id"] = sqlite3_column_int(stmt, 0);
    item["title"] = text(stmt, 1);
    item["category"] = text(stmt, 2);
    item["summary"] = text(stmt, 3);
    item["content"] = text(stmt, 4);
    item["source"] = text(stmt, 5);
    item["publishedAt"] = text(stmt, 6);
    item["image"] = text(stmt, 7);
    item["url"] = text(stmt, 8);
    try { item["tags"] = json::parse(text(stmt, 9)); } catch (...) { item["tags"] = json::array(); }
    item["summaryStatus"] = text(stmt, 10);
    if (!item.contains("time") || item["time"].get<std::string>().empty()) item["time"] = text(stmt, 6);
    return item;
}
json queryNews(const std::string& sql, const std::string& value = "", bool bindValue = false) {
    sqlite3* db = databaseHandle();
    sqlite3_stmt* stmt = nullptr;
    check(sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr), db, "Prepare news query");
    if (bindValue) sqlite3_bind_text(stmt, 1, value.c_str(), -1, SQLITE_TRANSIENT);
    json result = json::array();
    while (true) {
        const int rc = sqlite3_step(stmt);
        if (rc == SQLITE_DONE) break;
        check(rc, db, "Read news");
        result.push_back(rowToJson(stmt));
    }
    sqlite3_finalize(stmt);
    return result;
}
const std::string kColumns = "SELECT id,title,category,summary,content,source,published_at,image,url,tags_json,summary_status,metadata_json FROM news ";
}

json loadNews() { return getAllNews(); }
json getAllNews() { return queryNews(kColumns + "ORDER BY published_at DESC,id DESC"); }
json getNewsById(int id) {
    auto rows = queryNews(kColumns + "WHERE id=?", std::to_string(id), true);
    // Query helper binds text; SQLite converts the numeric text value correctly.
    return rows.empty() ? json(nullptr) : rows[0];
}
json filterNewsByCategory(const std::string& category) {
    return queryNews(kColumns + "WHERE category=? ORDER BY published_at DESC,id DESC", category, true);
}
json searchNews(const std::string& keyword) { return searchNews(keyword, ""); }
json searchNews(const std::string& keyword, const std::string& category) {
    std::string sql = kColumns + "WHERE (lower(title) LIKE ? OR lower(summary) LIKE ? OR lower(source) LIKE ? OR lower(category) LIKE ?)";
    if (!category.empty()) sql += " AND category=?";
    sql += " ORDER BY published_at DESC,id DESC";
    sqlite3* db = databaseHandle(); sqlite3_stmt* stmt = nullptr;
    check(sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr), db, "Prepare search");
    std::string needle = "%" + keyword + "%";
    for (int i = 1; i <= 4; ++i) sqlite3_bind_text(stmt, i, needle.c_str(), -1, SQLITE_TRANSIENT);
    if (!category.empty()) sqlite3_bind_text(stmt, 5, category.c_str(), -1, SQLITE_TRANSIENT);
    json result = json::array();
    while (true) { int rc = sqlite3_step(stmt); if (rc == SQLITE_DONE) break; check(rc, db, "Search news"); result.push_back(rowToJson(stmt)); }
    sqlite3_finalize(stmt);
    return result;
}
