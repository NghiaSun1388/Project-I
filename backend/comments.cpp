#include "comments.h"
#include "database.h"
#include <sqlite3.h>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace {
void check(int rc, sqlite3* db, const char* action) {
    if (rc != SQLITE_OK && rc != SQLITE_ROW && rc != SQLITE_DONE)
        throw std::runtime_error(std::string(action) + ": " + sqlite3_errmsg(db));
}
std::string clean(const std::string& value) {
    const auto first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return "";
    return value.substr(first, value.find_last_not_of(" \t\r\n") - first + 1);
}
int utf8Length(const std::string& value) {
    int count = 0;
    for (unsigned char c : value) if ((c & 0xC0) != 0x80) ++count;
    return count;
}
std::string nowText() {
    const std::time_t now = std::time(nullptr); std::tm local{};
    localtime_s(&local, &now);
    std::ostringstream out; out << std::put_time(&local, "%d/%m/%Y %H:%M");
    return out.str();
}
std::string columnText(sqlite3_stmt* stmt, int index) {
    const auto* value = sqlite3_column_text(stmt, index);
    return value ? reinterpret_cast<const char*>(value) : "";
}
}

json loadComments() {
    sqlite3* db = databaseHandle(); sqlite3_stmt* stmt = nullptr;
    check(sqlite3_prepare_v2(db, "SELECT news_id,id,name,text,created_at FROM comments ORDER BY id", -1, &stmt, nullptr), db, "Prepare comments");
    json result = json::object();
    while (true) {
        const int rc = sqlite3_step(stmt); if (rc == SQLITE_DONE) break;
        check(rc, db, "Read comments");
        const int newsId = sqlite3_column_int(stmt, 0);
        result[std::to_string(newsId)].push_back({{"id", sqlite3_column_int(stmt, 1)}, {"name", columnText(stmt, 2)},
            {"text", columnText(stmt, 3)}, {"createdAt", columnText(stmt, 4)}, {"time", columnText(stmt, 4)}});
    }
    sqlite3_finalize(stmt);
    return result;
}

void saveComments(const json&) {
    throw std::logic_error("Comments are stored in SQLite; saveComments is no longer supported");
}

json getCommentsByNewsId(int newsId) {
    sqlite3* db = databaseHandle(); sqlite3_stmt* stmt = nullptr;
    check(sqlite3_prepare_v2(db, "SELECT id,name,text,created_at FROM comments WHERE news_id=? ORDER BY id", -1, &stmt, nullptr), db, "Prepare article comments");
    sqlite3_bind_int(stmt, 1, newsId);
    json result = json::array();
    while (true) {
        const int rc = sqlite3_step(stmt); if (rc == SQLITE_DONE) break;
        check(rc, db, "Read article comments");
        const std::string created = columnText(stmt, 3);
        result.push_back({{"id", sqlite3_column_int(stmt, 0)}, {"name", columnText(stmt, 1)},
            {"text", columnText(stmt, 2)}, {"createdAt", created}, {"time", created}});
    }
    sqlite3_finalize(stmt);
    return result;
}

json addComment(int newsId, const std::string& name, const std::string& text) {
    std::string cleanName = clean(name), cleanText = clean(text);
    if (cleanName.empty()) cleanName = "Nguoi doc NewsTok";
    if (cleanText.empty()) throw std::invalid_argument("Comment cannot be empty");
    if (utf8Length(cleanName) > 30) throw std::invalid_argument("Name must not exceed 30 characters");
    if (utf8Length(cleanText) > 500) throw std::invalid_argument("Comment must not exceed 500 characters");
    sqlite3* db = databaseHandle(); sqlite3_stmt* stmt = nullptr;
    const std::string created = nowText();
    check(sqlite3_prepare_v2(db, "INSERT INTO comments(news_id,name,text,created_at) VALUES(?,?,?,?)", -1, &stmt, nullptr), db, "Prepare insert comment");
    sqlite3_bind_int(stmt, 1, newsId);
    sqlite3_bind_text(stmt, 2, cleanName.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, cleanText.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, created.c_str(), -1, SQLITE_TRANSIENT);
    check(sqlite3_step(stmt), db, "Insert comment");
    const int id = static_cast<int>(sqlite3_last_insert_rowid(db));
    sqlite3_finalize(stmt);
    return {{"id", id}, {"name", cleanName}, {"text", cleanText}, {"createdAt", created}, {"time", created}};
}
