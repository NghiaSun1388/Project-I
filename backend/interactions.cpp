#include "interactions.h"
#include "database.h"
#include <sqlite3.h>
#include <stdexcept>

namespace {
void check(int rc, sqlite3* db, const char* action) {
    if (rc != SQLITE_OK && rc != SQLITE_ROW && rc != SQLITE_DONE)
        throw std::runtime_error(std::string(action) + ": " + sqlite3_errmsg(db));
}
std::string columnText(sqlite3_stmt* stmt, int index) {
    const auto* value = sqlite3_column_text(stmt, index);
    return value ? reinterpret_cast<const char*>(value) : "";
}
}

json getUserInteractions(const std::string& userId) {
    sqlite3* db = databaseHandle(); sqlite3_stmt* stmt = nullptr;
    check(sqlite3_prepare_v2(db, "SELECT news_id,type,duration_ms,active,created_at FROM interactions WHERE user_id=? ORDER BY id", -1, &stmt, nullptr), db, "Prepare user interactions");
    sqlite3_bind_text(stmt, 1, userId.c_str(), -1, SQLITE_TRANSIENT);
    json result = json::array();
    while (true) {
        int rc = sqlite3_step(stmt); if (rc == SQLITE_DONE) break;
        check(rc, db, "Read interactions");
        result.push_back({{"newsId", sqlite3_column_int(stmt, 0)}, {"type", columnText(stmt, 1)},
            {"durationMs", sqlite3_column_int(stmt, 2)}, {"active", sqlite3_column_int(stmt, 3) != 0},
            {"updatedAt", columnText(stmt, 4)}});
    }
    sqlite3_finalize(stmt);
    return result;
}

json recordInteraction(const std::string& userId, int newsId, const std::string& type, int durationMs) {
    if (userId.empty() || userId.size() > 80) throw std::invalid_argument("Invalid userId");
    if (type != "view" && type != "dwell" && type != "like" && type != "unlike" &&
        type != "bookmark" && type != "unbookmark" && type != "share")
        throw std::invalid_argument("Unsupported interaction type");
    if (durationMs < 0 || durationMs > 3600000) throw std::invalid_argument("Invalid durationMs");
    sqlite3* db = databaseHandle(); sqlite3_stmt* stmt = nullptr;
    const bool toggleLike = type == "like" || type == "unlike";
    const bool toggleBookmark = type == "bookmark" || type == "unbookmark";
    const bool stateChange = toggleLike || toggleBookmark;
    const std::string stateType = toggleLike ? "like" : "bookmark";
    const bool active = type == "like" || type == "bookmark";
    if (stateChange) {
        check(sqlite3_prepare_v2(db, "INSERT INTO interactions(user_id,news_id,type,duration_ms,active) VALUES(?,?,?,?,?) ON CONFLICT(user_id,news_id,type) WHERE type IN ('like','bookmark') DO UPDATE SET active=excluded.active,created_at=CURRENT_TIMESTAMP", -1, &stmt, nullptr), db, "Prepare interaction state update");
        sqlite3_bind_text(stmt, 1, userId.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(stmt, 2, newsId);
        sqlite3_bind_text(stmt, 3, stateType.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(stmt, 4, durationMs);
        sqlite3_bind_int(stmt, 5, active ? 1 : 0);
    } else {
        check(sqlite3_prepare_v2(db, "INSERT INTO interactions(user_id,news_id,type,duration_ms,active) VALUES(?,?,?,?,1)", -1, &stmt, nullptr), db, "Prepare interaction insert");
        sqlite3_bind_text(stmt, 1, userId.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(stmt, 2, newsId);
        sqlite3_bind_text(stmt, 3, type.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(stmt, 4, durationMs);
    }
    check(sqlite3_step(stmt), db, "Store interaction");
    sqlite3_finalize(stmt);
    return {{"newsId", newsId}, {"type", stateChange ? stateType : type},
        {"durationMs", durationMs}, {"active", stateChange ? active : true}};
}
