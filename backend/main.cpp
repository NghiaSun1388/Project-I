#include <bits/stdc++.h>
#include "include/httplib.h"
#include "news.h"

using namespace std;

using json = nlohmann::json;

int main() {
    httplib::Server server;

    // Cau hinh CORS de Frontend co the goi Backend
    server.set_default_headers({
        {"Access-Control-Allow-Origin", "*"},
        {"Access-Control-Allow-Methods", "GET, POST, OPTIONS"},
        {"Access-Control-Allow-Headers", "Content-Type"}
    });

    // Xu ly preflight request
    server.Options(R"(.*)", [](const httplib::Request& req,
                               httplib::Response& res) {
        res.status = 204;
    });

    // API kiem tra trang thai Server
    server.Get("/api/health", [](const httplib::Request& req,
                                 httplib::Response& res) {
        json response = {
            {"status", "success"},
            {"message", "Backend NewsTok is running!"}
        };

        res.set_content(response.dump(4), "application/json");
    });

    // API lay danh sach tin tuc, tim kiem va loc danh muc
    server.Get("/api/news", [](const httplib::Request& req,
                               httplib::Response& res) {
        try {
            json news;

            if (req.has_param("category")) {
                string category = req.get_param_value("category");
                news = filterNewsByCategory(category);
            }
            else if (req.has_param("search")) {
                string keyword = req.get_param_value("search");
                news = searchNews(keyword);
            }
            else {
                news = getAllNews();
            }

            json response = {
                {"status", "success"},
                {"count", news.size()},
                {"data", news}
            };

            res.set_content(response.dump(4), "application/json");
        }
        catch (const exception& e) {
            res.status = 500;

            json response = {
                {"status", "error"},
                {"message", e.what()}
            };

            res.set_content(response.dump(4), "application/json");
        }
    });

    // API lay chi tiet bai bao theo ID
    server.Get(R"(/api/news/(\d+))",
        [](const httplib::Request& req, httplib::Response& res) {
            try {
                int id = stoi(req.matches[1].str());

                json news = getNewsById(id);

                if (news.is_null()) {
                    res.status = 404;

                    json response = {
                        {"status", "error"},
                        {"message", "News not found"}
                    };

                    res.set_content(response.dump(4), "application/json");
                    return;
                }

                json response = {
                    {"status", "success"},
                    {"data", news}
                };

                res.set_content(response.dump(4), "application/json");
            }
            catch (const exception& e) {
                res.status = 500;

                json response = {
                    {"status", "error"},
                    {"message", e.what()}
                };

                res.set_content(response.dump(4), "application/json");
            }
        }
    );

    cout << "Starting NewsTok Backend...\n";

    if (!server.listen("127.0.0.1", 8080)) {
        cerr << "Cannot start server on port 8080!\n";
        return 1;
    }

    return 0;
}