#include "../backend/collector.h"
#include "../backend/database.h"
#include "../backend/news.h"
#include <cassert>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <iostream>

int main() {
    assert(canonicalizeUrl("https://EXAMPLE.org/Story/Case?utm_source=rss&id=42#comments") ==
           "https://example.org/Story/Case?id=42");
    const auto dbPath = (std::filesystem::temp_directory_path() /
        ("newstok-rss-test-" + std::to_string(std::time(nullptr)) + ".db")).string();
    _putenv_s("NEWSTOK_DB_PATH", dbPath.c_str());
    _putenv_s("OPENAI_API_KEY", "");
    initializeDatabase();
    const std::string xml = R"XML(<?xml version="1.0" encoding="UTF-8"?>
      <rss version="2.0"><channel><title>Fixture</title>
        <item><title>Tin thử nghiệm RSS</title><link>https://fixture.example/news/100?utm_source=rss</link>
          <description><![CDATA[<p>Mô tả <b>tiếng Việt</b> cho bài kiểm tra.</p>]]></description>
          <category>Technology</category><pubDate>Sat, 13 Dec 2026 10:00:00 GMT</pubDate>
        </item>
        <item><title>Bản trùng</title><link>https://fixture.example/news/100#comments</link>
          <description>Một bản trùng cùng URL chuẩn hóa.</description><category>Technology</category>
        </item>
      </channel></rss>)XML";

    const auto before = getAllNews().size();
    const auto first = ingestRssXml("Fixture", "https://fixture.example/feed.rss", "Tin tức", xml);
    assert(first.value("processed", 0) == 2);
    assert(first.value("inserted", 0) == 1);
    assert(first.value("duplicates", 0) == 1);
    assert(getAllNews().size() == before + 1);
    const auto second = ingestRssXml("Fixture", "https://fixture.example/feed.rss", "Tin tức", xml);
    assert(second.value("inserted", -1) == 0);
    assert(second.value("duplicates", 0) == 2);
    const auto rows = getAllNews();
    int foundFixture = 0;
    for (const auto& row : rows) {
        if (row.value("url", "").find("fixture.example/news/100") == std::string::npos) continue;
        ++foundFixture;
        assert(row.value("title", "") == "Tin thử nghiệm RSS");
        assert(row.value("category", "") == "Công nghệ");
        assert(row.value("summary", "").find("tiếng Việt") != std::string::npos);
    }
    assert(foundFixture == 1);

    bool rejectedMalformedXml = false;
    try { ingestRssXml("Fixture", "fixture", "Tin tức", "<rss><broken>"); }
    catch (const std::runtime_error&) { rejectedMalformedXml = true; }
    assert(rejectedMalformedXml);
    std::cout << "PASS: RSS XML parsing, normalization, duplicate suppression, malformed XML\n";
}
