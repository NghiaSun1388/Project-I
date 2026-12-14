#include "database.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <stdexcept>

namespace {
sqlite3* g_db = nullptr;
std::recursive_mutex g_dbMutex;

void check(int rc, sqlite3* db, const char* action) {
    if (rc != SQLITE_OK && rc != SQLITE_DONE && rc != SQLITE_ROW)
        throw std::runtime_error(std::string(action) + ": " + sqlite3_errmsg(db));
}

void exec(const char* sql) {
    char* error = nullptr;
    if (sqlite3_exec(g_db, sql, nullptr, nullptr, &error) != SQLITE_OK) {
        std::string message = error ? error : sqlite3_errmsg(g_db);
        sqlite3_free(error);
        throw std::runtime_error("SQLite: " + message);
    }
}

std::string columnText(sqlite3_stmt* stmt, int index) {
    const auto* value = sqlite3_column_text(stmt, index);
    return value ? reinterpret_cast<const char*>(value) : "";
}

void importLegacyFiles() {
    sqlite3_stmt* countStmt = nullptr;
    check(sqlite3_prepare_v2(g_db, "SELECT COUNT(*) FROM news", -1, &countStmt, nullptr), g_db, "Prepare news count");
    check(sqlite3_step(countStmt), g_db, "Read news count");
    const bool emptyNews = sqlite3_column_int(countStmt, 0) == 0;
    sqlite3_finalize(countStmt);
    if (emptyNews) {
        std::ifstream input("data/news.json");
        if (input) {
            json rows; input >> rows;
            if (rows.is_array()) {
                for (const auto& row : rows) upsertNewsArticle(row);
            }
        }
    }

    sqlite3_stmt* commentsCount = nullptr;
    check(sqlite3_prepare_v2(g_db, "SELECT COUNT(*) FROM comments", -1, &commentsCount, nullptr), g_db, "Prepare comment count");
    check(sqlite3_step(commentsCount), g_db, "Read comment count");
    const bool emptyComments = sqlite3_column_int(commentsCount, 0) == 0;
    sqlite3_finalize(commentsCount);
    if (emptyComments) {
        std::ifstream input("data/comments.json");
        if (input) {
            json legacy; input >> legacy;
            if (legacy.is_object()) {
                exec("BEGIN IMMEDIATE");
                try {
                    sqlite3_stmt* insert = nullptr;
                    check(sqlite3_prepare_v2(g_db,
                        "INSERT INTO comments(news_id,name,text,created_at) VALUES(?,?,?,?)", -1, &insert, nullptr), g_db, "Prepare legacy comment import");
                    for (auto it = legacy.begin(); it != legacy.end(); ++it) {
                        int newsId = 0;
                        try { newsId = std::stoi(it.key()); } catch (...) { continue; }
                        if (!it.value().is_array()) continue;
                        for (const auto& item : it.value()) {
                            sqlite3_reset(insert); sqlite3_clear_bindings(insert);
                            sqlite3_bind_int(insert, 1, newsId);
                            sqlite3_bind_text(insert, 2, item.value("name", "").c_str(), -1, SQLITE_TRANSIENT);
                            sqlite3_bind_text(insert, 3, item.value("text", "").c_str(), -1, SQLITE_TRANSIENT);
                            const std::string created = item.value("createdAt", item.value("time", ""));
                            sqlite3_bind_text(insert, 4, created.c_str(), -1, SQLITE_TRANSIENT);
                            check(sqlite3_step(insert), g_db, "Import legacy comment");
                        }
                    }
                    sqlite3_finalize(insert);
                    exec("COMMIT");
                } catch (...) { exec("ROLLBACK"); throw; }
            }
        }
    }
}
}

sqlite3* databaseHandle() { return g_db; }

void initializeDatabase() {
    std::lock_guard<std::recursive_mutex> lock(g_dbMutex);
    if (g_db) return;
    const char* configuredPath = std::getenv("NEWSTOK_DB_PATH");
    const std::string path = configuredPath && *configuredPath ? configuredPath : "data/newstok.db";
    const auto parent = std::filesystem::path(path).parent_path();
    if (!parent.empty()) std::filesystem::create_directories(parent);
    if (sqlite3_open_v2(path.c_str(), &g_db, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX, nullptr) != SQLITE_OK) {
        std::string message = g_db ? sqlite3_errmsg(g_db) : "sqlite open failed";
        if (g_db) sqlite3_close(g_db);
        g_db = nullptr;
        throw std::runtime_error("Cannot open SQLite database: " + message);
    }
    sqlite3_busy_timeout(g_db, 5000);
    exec("PRAGMA journal_mode=WAL; PRAGMA foreign_keys=ON; PRAGMA synchronous=NORMAL;");
    exec(R"SQL(
      CREATE TABLE IF NOT EXISTS news (
        id INTEGER PRIMARY KEY AUTOINCREMENT,
        canonical_url TEXT NOT NULL UNIQUE,
        title TEXT NOT NULL,
        category TEXT NOT NULL DEFAULT '',
        summary TEXT NOT NULL DEFAULT '',
        content TEXT NOT NULL DEFAULT '',
        source TEXT NOT NULL DEFAULT '',
        published_at TEXT NOT NULL DEFAULT '',
        image TEXT NOT NULL DEFAULT '',
        url TEXT NOT NULL,
        tags_json TEXT NOT NULL DEFAULT '[]',
        summary_status TEXT NOT NULL DEFAULT 'ready',
        metadata_json TEXT NOT NULL DEFAULT '{}',
        created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,
        updated_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP
      );
      CREATE INDEX IF NOT EXISTS news_feed_idx ON news(published_at DESC, id DESC);
      CREATE INDEX IF NOT EXISTS news_category_feed_idx ON news(category, published_at DESC, id DESC);
      CREATE TABLE IF NOT EXISTS comments (
        id INTEGER PRIMARY KEY AUTOINCREMENT,
        news_id INTEGER NOT NULL REFERENCES news(id) ON DELETE CASCADE,
        name TEXT NOT NULL,
        text TEXT NOT NULL,
        created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP
      );
      CREATE INDEX IF NOT EXISTS comments_article_time_idx ON comments(news_id, id DESC);
      CREATE TABLE IF NOT EXISTS interactions (
        id INTEGER PRIMARY KEY AUTOINCREMENT,
        user_id TEXT NOT NULL,
        news_id INTEGER NOT NULL REFERENCES news(id) ON DELETE CASCADE,
        type TEXT NOT NULL,
        duration_ms INTEGER NOT NULL DEFAULT 0,
        active INTEGER NOT NULL DEFAULT 1,
        created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP
      );
      CREATE INDEX IF NOT EXISTS interactions_user_article_type_idx ON interactions(user_id, news_id, type, id DESC);
      CREATE UNIQUE INDEX IF NOT EXISTS interactions_state_unique_idx ON interactions(user_id,news_id,type) WHERE type IN ('like','bookmark');
      CREATE TABLE IF NOT EXISTS collector_runs (
        id INTEGER PRIMARY KEY AUTOINCREMENT,
        source TEXT NOT NULL,
        status TEXT NOT NULL,
        inserted_count INTEGER NOT NULL DEFAULT 0,
        error TEXT NOT NULL DEFAULT '',
        created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP
      );
    )SQL");
    importLegacyFiles();
}

std::string canonicalizeUrl(const std::string& input) {
    std::string url = input;
    const auto fragment = url.find('#'); if (fragment != std::string::npos) url.erase(fragment);
    const auto schemeEnd = url.find("://");
    const auto authorityStart = schemeEnd == std::string::npos ? 0 : schemeEnd + 3;
    auto authorityEnd = url.find_first_of("/?", authorityStart);
    if (authorityEnd == std::string::npos) authorityEnd = url.size();
    std::transform(url.begin(), url.begin() + authorityEnd, url.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    const auto queryStart = url.find('?');
    std::string path = queryStart == std::string::npos ? url : url.substr(0, queryStart);
    std::string query = queryStart == std::string::npos ? "" : url.substr(queryStart + 1);
    while (path.size() > authorityEnd && path.back() == '/') path.pop_back();
    if (!query.empty()) {
        std::string kept; size_t start = 0;
        while (start <= query.size()) {
            const size_t end = query.find('&', start);
            const std::string part = query.substr(start, end == std::string::npos ? std::string::npos : end - start);
            const std::string key = part.substr(0, part.find('='));
            std::string lowerKey = key;
            std::transform(lowerKey.begin(), lowerKey.end(), lowerKey.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            const bool tracking = lowerKey.rfind("utm_", 0) == 0 || lowerKey == "fbclid" || lowerKey == "gclid" || lowerKey == "mc_cid" || lowerKey == "mc_eid";
            if (!tracking && !part.empty()) { if (!kept.empty()) kept += '&'; kept += part; }
            if (end == std::string::npos) break;
            start = end + 1;
        }
        if (!kept.empty()) path += '?' + kept;
    }
    return path;
}

int upsertNewsArticle(const json& article, bool* inserted) {
    if (!article.is_object() || !article.contains("title") || !article["title"].is_string() ||
        !article.contains("url") || !article["url"].is_string())
        throw std::invalid_argument("Article requires string title and url");
    sqlite3* db = databaseHandle();
    std::lock_guard<std::recursive_mutex> lock(g_dbMutex);
    const std::string url = article["url"].get<std::string>();
    const std::string canonical = article.value("canonicalUrl", canonicalizeUrl(url));
    const std::string title = article["title"].get<std::string>();
    const std::string category = article.value("category", "Tin tức");
    const std::string summary = article.value("summary", "");
    const std::string content = article.value("content", summary);
    const std::string source = article.value("source", "");
    const std::string pub = article.value("publishedAt", article.value("time", ""));
    const std::string image = article.value("image", "");
    const json tags = article.value("tags", json::array());
    const std::string status = article.value("summaryStatus", summary.empty() ? "pending" : "ready");
    const std::string metadata = article.dump();
    sqlite3_stmt* stmt = nullptr;
    check(sqlite3_prepare_v2(db, "SELECT 1 FROM news WHERE canonical_url=?", -1, &stmt, nullptr), db, "Prepare dedup check");
    sqlite3_bind_text(stmt, 1, canonical.c_str(), -1, SQLITE_TRANSIENT);
    const bool existed = sqlite3_step(stmt) == SQLITE_ROW;
    sqlite3_finalize(stmt); stmt = nullptr;
    check(sqlite3_prepare_v2(db, R"SQL(INSERT INTO news(canonical_url,title,category,summary,content,source,published_at,image,url,tags_json,summary_status,metadata_json)
      VALUES(?,?,?,?,?,?,?,?,?,?,?,?) ON CONFLICT(canonical_url) DO NOTHING)SQL", -1, &stmt, nullptr), db, "Prepare insert news");
    auto bind = [&](int index, const std::string& value) { check(sqlite3_bind_text(stmt, index, value.c_str(), -1, SQLITE_TRANSIENT), db, "Bind article"); };
    bind(1, canonical); bind(2, title); bind(3, category); bind(4, summary); bind(5, content);
    bind(6, source); bind(7, pub); bind(8, image); bind(9, url); bind(10, tags.dump()); bind(11, status); bind(12, metadata);
    check(sqlite3_step(stmt), db, "Upsert article");
    const bool wasInserted = !existed;
    sqlite3_finalize(stmt);
    sqlite3_stmt* idStmt = nullptr;
    check(sqlite3_prepare_v2(db, "SELECT id FROM news WHERE canonical_url=?", -1, &idStmt, nullptr), db, "Prepare article ID");
    sqlite3_bind_text(idStmt, 1, canonical.c_str(), -1, SQLITE_TRANSIENT);
    check(sqlite3_step(idStmt), db, "Read article ID");
    const int id = sqlite3_column_int(idStmt, 0);
    sqlite3_finalize(idStmt);
    if (inserted) *inserted = wasInserted;
    return id;
}

json summarizeNewsArticle(int articleId) {
    std::lock_guard<std::recursive_mutex> lock(g_dbMutex);
    sqlite3_stmt* stmt = nullptr;
    check(sqlite3_prepare_v2(g_db, "SELECT id,title,summary,content,source,url,summary_status FROM news WHERE id=?", -1, &stmt, nullptr), g_db, "Prepare summary article");
    sqlite3_bind_int(stmt, 1, articleId);
    if (sqlite3_step(stmt) != SQLITE_ROW) { sqlite3_finalize(stmt); return nullptr; }
    json result = {{"id", sqlite3_column_int(stmt,0)}, {"title", columnText(stmt,1)},
        {"summary", columnText(stmt,2)}, {"content", columnText(stmt,3)}, {"source", columnText(stmt,4)},
        {"url", columnText(stmt,5)}, {"summaryStatus", columnText(stmt,6)}};
    sqlite3_finalize(stmt);
    return result;
}

bool updateNewsSummary(int articleId, const std::string& summary, const std::string& status) {
    std::lock_guard<std::recursive_mutex> lock(g_dbMutex);
    sqlite3_stmt* stmt = nullptr;
    check(sqlite3_prepare_v2(g_db, "UPDATE news SET summary=?,summary_status=?,updated_at=CURRENT_TIMESTAMP WHERE id=?", -1, &stmt, nullptr), g_db, "Prepare summary update");
    sqlite3_bind_text(stmt, 1, summary.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, status.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 3, articleId);
    check(sqlite3_step(stmt), g_db, "Update summary");
    const bool updated = sqlite3_changes(g_db) > 0;
    sqlite3_finalize(stmt);
    return updated;
}

bool newsArticleExists(const std::string& canonicalUrl) {
    std::lock_guard<std::recursive_mutex> lock(g_dbMutex);
    sqlite3_stmt* stmt = nullptr;
    check(sqlite3_prepare_v2(g_db, "SELECT 1 FROM news WHERE canonical_url=?", -1, &stmt, nullptr), g_db, "Prepare canonical URL lookup");
    sqlite3_bind_text(stmt, 1, canonicalUrl.c_str(), -1, SQLITE_TRANSIENT);
    const int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (rc != SQLITE_ROW && rc != SQLITE_DONE) check(rc, g_db, "Read canonical URL lookup");
    return rc == SQLITE_ROW;
}
