
#include <bits/stdc++.h>
#include "include/httplib.h"
#include "news.h"
#include "comments.h"
#include "interactions.h"
#include "database.h"
#include "collector.h"
#include "summarizer.h"

using namespace std;

using json = nlohmann::json;

void sendJson(httplib::Response& res, int status, const json& body) {
    res.status = status;
    res.set_content(body.dump(4), "application/json; charset=utf-8");
}

bool isAuthorizedAdmin(const httplib::Request& req) {
    const char* configured = std::getenv("NEWSTOK_ADMIN_TOKEN");
    if (!configured || !*configured || !req.has_header("X-Admin-Token")) return false;
    const std::string expected(configured), supplied = req.get_header_value("X-Admin-Token");
    if (expected.size() != supplied.size()) return false;
    unsigned char difference = 0;
    for (size_t i = 0; i < expected.size(); ++i) difference |= static_cast<unsigned char>(expected[i] ^ supplied[i]);
    return difference == 0;
}

int main(int argc, char** argv) {
    try { initializeDatabase(); }
    catch (const exception& e) { cerr << "Database initialization failed: " << e.what() << "\n"; return 1; }

    if (argc > 1 && string(argv[1]) == "--collect-once") {
        cout << collectAllFeeds().dump(2) << "\n";
        return 0;
    }

    httplib::Server server;

    // Small per-process guardrail for the local MVP; use a shared Redis limiter in production.
    mutex rateMutex;
    unordered_map<string, pair<chrono::steady_clock::time_point, int>> rateBuckets;
    server.set_pre_routing_handler([&](const httplib::Request& req, httplib::Response& res) {
        const auto now = chrono::steady_clock::now();
        lock_guard<mutex> lock(rateMutex);
        auto& bucket = rateBuckets[req.remote_addr];
        if (bucket.second == 0 || now - bucket.first >= chrono::minutes(1)) bucket = {now, 0};
        if (++bucket.second > 120) {
            sendJson(res, 429, {{"status", "error"}, {"message", "Rate limit exceeded"}});
            res.set_header("Retry-After", "60");
            return httplib::Server::HandlerResponse::Handled;
        }
        return httplib::Server::HandlerResponse::Unhandled;
    });

    server.set_default_headers({
        {"Access-Control-Allow-Origin", "*"},
        {"Access-Control-Allow-Methods", "GET, POST, OPTIONS"},
        {"Access-Control-Allow-Headers", "Content-Type"}
    });

    server.Options(R"(.*)", [](const httplib::Request& req,
                               httplib::Response& res) {
        res.status = 204;
    });

    server.Get("/api/health", [](const httplib::Request& req,
                                 httplib::Response& res) {
        json response = {
            {"status", "success"},
            {"message", "Backend NewsTok is running!"}
        };

        sendJson(res, 200, response);
    });

    server.Get("/api/news/(\\d+)/summary", [](const httplib::Request& req, httplib::Response& res) {
        try {
            const int id = stoi(req.matches[1].str());
            const json article = summarizeNewsArticle(id);
            if (article.is_null()) { sendJson(res, 404, {{"status","error"},{"message","News not found"}}); return; }
            sendJson(res, 200, {{"status","success"},{"data",{{"id",id},{"summary",article.value("summary","")},{"summaryStatus",article.value("summaryStatus", "pending")}}}});
        } catch (const exception& e) { sendJson(res, 500, {{"status","error"},{"message",e.what()}}); }
    });

    server.Post("/api/admin/collect", [](const httplib::Request& req, httplib::Response& res) {
        if (!isAuthorizedAdmin(req)) { sendJson(res, 401, {{"status","error"},{"message","Admin authentication required"}}); return; }
        try { sendJson(res, 200, collectAllFeeds()); }
        catch (const exception& e) { sendJson(res, 502, {{"status","error"},{"message",e.what()}}); }
    });

    server.Get("/api/admin/collector/runs", [](const httplib::Request& req, httplib::Response& res) {
        if (!isAuthorizedAdmin(req)) { sendJson(res, 401, {{"status","error"},{"message","Admin authentication required"}}); return; }
        try {
            sqlite3_stmt* stmt = nullptr;
            sqlite3* db = databaseHandle();
            if (sqlite3_prepare_v2(db, "SELECT id,source,status,inserted_count,error,created_at FROM collector_runs ORDER BY id DESC LIMIT 50", -1, &stmt, nullptr) != SQLITE_OK)
                throw runtime_error(sqlite3_errmsg(db));
            json rows = json::array();
            while (sqlite3_step(stmt) == SQLITE_ROW) {
                auto col = [&](int i) { const auto* p = sqlite3_column_text(stmt, i); return p ? reinterpret_cast<const char*>(p) : ""; };
                rows.push_back({{"id",sqlite3_column_int(stmt,0)},{"source",col(1)},{"status",col(2)},
                    {"inserted",sqlite3_column_int(stmt,3)},{"error",col(4)},{"createdAt",col(5)}});
            }
            sqlite3_finalize(stmt);
            sendJson(res, 200, {{"status","success"},{"data",rows}});
        } catch (const exception& e) { sendJson(res, 500, {{"status","error"},{"message",e.what()}}); }
    });

    server.Post(R"(/api/admin/news/(\d+)/summarize)", [](const httplib::Request& req, httplib::Response& res) {
        if (!isAuthorizedAdmin(req)) { sendJson(res, 401, {{"status","error"},{"message","Admin authentication required"}}); return; }
        try {
            const int id = stoi(req.matches[1].str());
            const json article = summarizeNewsArticle(id);
            if (article.is_null()) { sendJson(res, 404, {{"status","error"},{"message","News not found"}}); return; }
            const string content = article.value("content", "");
            const SummaryResult result = summarizeArticle(article.value("title", ""), content);
            if (!result.ok) {
                updateNewsSummary(id, article.value("summary", ""), "pending");
                sendJson(res, 502, {{"status","error"},{"message",result.error},{"summaryStatus","pending"}}); return;
            }
            updateNewsSummary(id, result.text, "ready");
            sendJson(res, 200, {{"status","success"},{"data",{{"id",id},{"summary",result.text},{"summaryStatus","ready"}}}});
        } catch (const exception& e) { sendJson(res, 500, {{"status","error"},{"message",e.what()}}); }
    });

    // Cursor feed. `userId` is a demo identifier until real auth is integrated.
    server.Get("/api/feed", [](const httplib::Request& req, httplib::Response& res) {
        try {
            const string userId = req.has_param("userId") ? req.get_param_value("userId") : "guest";
            int limit = req.has_param("limit") ? stoi(req.get_param_value("limit")) : 10;
            if (limit < 1 || limit > 50) throw invalid_argument("limit must be between 1 and 50");
            const int afterId = req.has_param("cursor") ? stoi(req.get_param_value("cursor")) : 0;
            const json events = getUserInteractions(userId);
            set<int> seen;
            map<string, int> categoryAffinity;
            for (const auto& event : events) {
                if (event.value("type", "") == "view") seen.insert(event.value("newsId", -1));
                if (event.value("type", "") == "like" && event.value("active", false)) {
                    json liked = getNewsById(event.value("newsId", -1));
                    if (!liked.is_null()) categoryAffinity[liked.value("category", "")]++;
                }
            }
            json candidates = getAllNews();
            vector<json> ranked;
            for (const auto& item : candidates) ranked.push_back(item);
            stable_sort(ranked.begin(), ranked.end(), [&](const json& a, const json& b) {
                int as = categoryAffinity[a.value("category", "")], bs = categoryAffinity[b.value("category", "")];
                return as == bs ? a.value("id", 0) > b.value("id", 0) : as > bs;
            });
            size_t start = 0;
            if (afterId != 0) {
                auto it = find_if(ranked.begin(), ranked.end(), [&](const json& n) { return n.value("id", 0) == afterId; });
                if (it == ranked.end()) throw invalid_argument("cursor is invalid or expired");
                start = static_cast<size_t>(it - ranked.begin()) + 1;
            }
            json page = json::array();
            size_t nextIndex = start;
            for (; nextIndex < ranked.size() && page.size() < static_cast<size_t>(limit); ++nextIndex) {
                if (!seen.count(ranked[nextIndex].value("id", -1))) page.push_back(ranked[nextIndex]);
            }
            bool more = false;
            for (size_t i = nextIndex; i < ranked.size(); ++i) {
                if (!seen.count(ranked[i].value("id", -1))) { more = true; break; }
            }
            sendJson(res, 200, {{"status", "success"}, {"data", page},
                {"nextCursor", more && !page.empty() ? to_string(page.back().value("id", 0)) : ""}, {"hasMore", more}});
        } catch (const invalid_argument& e) {
            sendJson(res, 400, {{"status", "error"}, {"message", e.what()}});
        } catch (const exception& e) {
            sendJson(res, 500, {{"status", "error"}, {"message", e.what()}});
        }
    });

    server.Post("/api/interactions", [](const httplib::Request& req, httplib::Response& res) {
        try {
            const json body = json::parse(req.body);
            if (!body.is_object() || !body.contains("userId") || !body["userId"].is_string() ||
                !body.contains("newsId") || !body["newsId"].is_number_integer() ||
                !body.contains("type") || !body["type"].is_string())
                throw invalid_argument("userId, integer newsId, and type are required");
            const int newsId = body["newsId"].get<int>();
            if (getNewsById(newsId).is_null()) {
                sendJson(res, 404, {{"status", "error"}, {"message", "News not found"}}); return;
            }
            const int duration = body.value("durationMs", 0);
            const json result = recordInteraction(body["userId"].get<string>(), newsId,
                                                   body["type"].get<string>(), duration);
            sendJson(res, 201, {{"status", "success"}, {"data", result}});
        } catch (const json::parse_error&) {
            sendJson(res, 400, {{"status", "error"}, {"message", "Invalid JSON format"}});
        } catch (const invalid_argument& e) {
            sendJson(res, 400, {{"status", "error"}, {"message", e.what()}});
        } catch (const exception& e) {
            sendJson(res, 500, {{"status", "error"}, {"message", e.what()}});
        }
    });

    server.Get("/api/news", [](const httplib::Request& req,
                               httplib::Response& res) {
        try {
            json news;

            const string category = req.has_param("category") ? req.get_param_value("category") : "";
            if (req.has_param("search")) news = searchNews(req.get_param_value("search"), category);
            else if (!category.empty()) news = filterNewsByCategory(category);
            else news = getAllNews();

            json response = {
                {"status", "success"},
                {"count", news.size()},
                {"data", news}
            };

            sendJson(res, 200, response);
        }
        catch (const exception& e) {
            sendJson(res, 500, {
                {"status", "error"},
                {"message", e.what()}
            });
        }
    });

    server.Get(R"(/api/news/(\d+))",
        [](const httplib::Request& req, httplib::Response& res) {
            try {
                int id = stoi(req.matches[1].str());

                json news = getNewsById(id);

                if (news.is_null()) {
                    sendJson(res, 404, {
                        {"status", "error"},
                        {"message", "News not found"}
                    });
                    return;
                }

                sendJson(res, 200, {
                    {"status", "success"},
                    {"data", news}
                });
            }
            catch (const exception& e) {
                sendJson(res, 500, {
                    {"status", "error"},
                    {"message", e.what()}
                });
            }
        }
    );

    server.Get(R"(/api/news/(\d+)/comments)",
        [](const httplib::Request& req, httplib::Response& res) {
            try {
                int newsId = stoi(req.matches[1].str());

                json news = getNewsById(newsId);

                if (news.is_null()) {
                    sendJson(res, 404, {
                        {"status", "error"},
                        {"message", "News not found"}
                    });
                    return;
                }

                json comments = getCommentsByNewsId(newsId);

                sendJson(res, 200, {
                    {"status", "success"},
                    {"count", comments.size()},
                    {"data", comments}
                });
            }
            catch (const exception& e) {
                sendJson(res, 500, {
                    {"status", "error"},
                    {"message", e.what()}
                });
            }
        }
    );

    server.Post(R"(/api/news/(\d+)/comments)",
        [](const httplib::Request& req, httplib::Response& res) {
            try {
                int newsId = stoi(req.matches[1].str());

                json news = getNewsById(newsId);

                if (news.is_null()) {
                    sendJson(res, 404, {
                        {"status", "error"},
                        {"message", "News not found"}
                    });
                    return;
                }

                json body;

                try {
                    body = json::parse(req.body);
                }
                catch (const json::parse_error&) {
                    sendJson(res, 400, {
                        {"status", "error"},
                        {"message", "Invalid JSON format"}
                    });
                    return;
                }

                if (!body.is_object() ||
                    !body.contains("text") ||
                    !body["text"].is_string()) {

                    sendJson(res, 400, {
                        {"status", "error"},
                        {"message", "Comment text is required"}
                    });
                    return;
                }

                string name = "Nguoi doc NewsTok";

                if (body.contains("name")) {
                    if (!body["name"].is_string()) {
                        sendJson(res, 400, {
                            {"status", "error"},
                            {"message", "Name must be a string"}
                        });
                        return;
                    }

                    name = body["name"].get<string>();
                }

                string text = body["text"].get<string>();

                json newComment = addComment(newsId, name, text);

                sendJson(res, 201, {
                    {"status", "success"},
                    {"message", "Comment added successfully"},
                    {"data", newComment}
                });
            }
            catch (const invalid_argument& e) {
                sendJson(res, 400, {
                    {"status", "error"},
                    {"message", e.what()}
                });
            }
            catch (const exception& e) {
                sendJson(res, 500, {
                    {"status", "error"},
                    {"message", e.what()}
                });
            }
        }
    );

    const char* disableCollector = getenv("NEWSTOK_DISABLE_AUTO_COLLECT");
    if (!disableCollector || string(disableCollector) != "1") {
        const char* configuredInterval = getenv("RSS_AUTO_COLLECT_MINUTES");
        int intervalMinutes = configuredInterval ? atoi(configuredInterval) : 60;
        intervalMinutes = max(5, intervalMinutes);
        thread([intervalMinutes]() {
            while (true) {
                try { cerr << "RSS collection: " << collectAllFeeds().dump() << "\n"; }
                catch (const exception& e) { cerr << "RSS collection failed: " << e.what() << "\n"; }
                this_thread::sleep_for(chrono::minutes(intervalMinutes));
            }
        }).detach();
    }

    cout << "Starting NewsTok Backend...\n";

    if (!server.listen("127.0.0.1", 8080)) {
        cerr << "Cannot start server on port 8080!\n";
        return 1;
    }

    return 0;
}
