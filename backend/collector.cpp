#include "collector.h"
#include "database.h"
#include "summarizer.h"
#include <curl/curl.h>
#include <tinyxml2.h>
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <regex>
#include <string>
#include <tuple>
#include <vector>

namespace {
size_t writeBody(char* data, size_t size, size_t count, void* output) {
    const size_t bytes = size * count;
    auto* body = static_cast<std::string*>(output);
    if (body->size() + bytes > 8 * 1024 * 1024) return 0;
    body->append(data, bytes); return bytes;
}
std::string elementText(const tinyxml2::XMLElement* item, const char* name) {
    const auto* child = item->FirstChildElement(name);
    if (!child) return {};
    const char* value = child->GetText();
    return value ? value : "";
}
std::string categoryFor(const std::string& raw, const std::string& fallback) {
    std::string value = raw;
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (value.find("tech") != std::string::npos || value.find("công nghệ") != std::string::npos || value.find("khoa học") != std::string::npos) return "Công nghệ";
    if (value.find("sport") != std::string::npos || value.find("thể thao") != std::string::npos || value.find("bóng đá") != std::string::npos) return "Thể thao";
    if (value.find("world") != std::string::npos || value.find("thế giới") != std::string::npos) return "Thế giới";
    if (value.find("business") != std::string::npos || value.find("kinh doanh") != std::string::npos || value.find("kinh tế") != std::string::npos) return "Kinh tế";
    if (value.find("health") != std::string::npos || value.find("sức khỏe") != std::string::npos) return "Sức khỏe";
    if (value.find("education") != std::string::npos || value.find("giáo dục") != std::string::npos) return "Giáo dục";
    if (value.find("news") != std::string::npos || value.find("thời sự") != std::string::npos || value.find("politic") != std::string::npos) return "Thời sự";
    return fallback;
}
std::string stripMarkup(std::string value) {
    value = std::regex_replace(value, std::regex("<[^>]*>"), " ");
    value = std::regex_replace(value, std::regex("&nbsp;|&#160;", std::regex::icase), " ");
    value = std::regex_replace(value, std::regex("&amp;", std::regex::icase), "&");
    value = std::regex_replace(value, std::regex("&quot;", std::regex::icase), "\"");
    value = std::regex_replace(value, std::regex("&#39;|&apos;", std::regex::icase), "'");
    value = std::regex_replace(value, std::regex("\\s+"), " ");
    const auto first = value.find_first_not_of(" \r\n\t");
    return first == std::string::npos ? "" : value.substr(first, value.find_last_not_of(" \r\n\t") - first + 1);
}
std::string imageFrom(const tinyxml2::XMLElement* item, const std::string& description) {
    if (const auto* enclosure = item->FirstChildElement("enclosure")) {
        const char* url = enclosure->Attribute("url"); if (url) return url;
    }
    for (const char* name : {"media:content", "media:thumbnail"}) {
        if (const auto* media = item->FirstChildElement(name)) {
            const char* url = media->Attribute("url"); if (url) return url;
        }
    }
    std::smatch match;
    if (std::regex_search(description, match, std::regex("<img[^>]+src=[\\\"']([^\\\"']+)", std::regex::icase))) return match[1].str();
    return "";
}
void saveRun(const std::string& source, const std::string& status, int count, const std::string& error) {
    sqlite3* db = databaseHandle(); sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db, "INSERT INTO collector_runs(source,status,inserted_count,error) VALUES(?,?,?,?)", -1, &stmt, nullptr) != SQLITE_OK) return;
    sqlite3_bind_text(stmt, 1, source.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, status.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 3, count);
    sqlite3_bind_text(stmt, 4, error.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_step(stmt); sqlite3_finalize(stmt);
}
}

json collectFeed(const std::string& source, const std::string& url, const std::string& fallbackCategory) {
    static const int initialized = curl_global_init(CURL_GLOBAL_DEFAULT);
    if (initialized != CURLE_OK) throw std::runtime_error("libcurl initialization failed");
    CURL* curl = curl_easy_init(); if (!curl) throw std::runtime_error("Could not initialize RSS request");
    std::string xml;
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "NewsTok/1.0 (RSS reader)");
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 4L);
    curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, "https");
    curl_easy_setopt(curl, CURLOPT_REDIR_PROTOCOLS_STR, "https");
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 8L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 20L);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeBody);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &xml);
    const CURLcode rc = curl_easy_perform(curl); long httpStatus = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &httpStatus);
    curl_easy_cleanup(curl);
    if (rc != CURLE_OK) throw std::runtime_error(std::string("RSS download failed: ") + curl_easy_strerror(rc));
    if (httpStatus < 200 || httpStatus >= 300) throw std::runtime_error("RSS server returned HTTP " + std::to_string(httpStatus));

    return ingestRssXml(source, url, fallbackCategory, xml);
}

json ingestRssXml(const std::string& source, const std::string& feedUrl,
                  const std::string& fallbackCategory, const std::string& xml) {
    tinyxml2::XMLDocument document;
    if (document.Parse(xml.c_str(), xml.size()) != tinyxml2::XML_SUCCESS)
        throw std::runtime_error(std::string("Invalid RSS XML: ") + document.ErrorStr());
    const tinyxml2::XMLElement* channel = document.RootElement();
    if (channel && std::string(channel->Name()) == "rss") channel = channel->FirstChildElement("channel");
    else if (channel && std::string(channel->Name()).find("feed") != std::string::npos) {
        // Atom is accepted as a compatibility fallback.
    }
    const tinyxml2::XMLElement* item = channel ? channel->FirstChildElement("item") : nullptr;
    bool atom = channel && std::string(channel->Name()).find("feed") != std::string::npos;
    if (!item && atom) item = channel->FirstChildElement("entry");
    int inserted = 0, duplicates = 0, processed = 0;
    for (; item; item = item->NextSiblingElement(atom ? "entry" : "item")) {
        std::string title = stripMarkup(elementText(item, "title"));
        std::string link = elementText(item, atom ? "id" : "link");
        if (atom) { if (const auto* linkNode = item->FirstChildElement("link")) { const char* href = linkNode->Attribute("href"); if (href) link = href; } }
        std::string descriptionRaw = elementText(item, "description");
        if (descriptionRaw.empty()) descriptionRaw = elementText(item, "content:encoded");
        if (descriptionRaw.empty()) descriptionRaw = elementText(item, "summary");
        std::string description = stripMarkup(descriptionRaw);
        if (title.empty() || link.empty()) continue;
        std::string rawCategory = elementText(item, "category");
        std::string pubDate = elementText(item, "pubDate");
        if (pubDate.empty()) pubDate = elementText(item, "published");
        const std::string image = imageFrom(item, descriptionRaw);
        json tags = json::array();
        if (!rawCategory.empty()) tags.push_back(rawCategory);
        std::string summary = description;
        std::string summaryStatus = description.empty() ? "pending" : "source";
        std::string summaryError;
        const std::string canonical = canonicalizeUrl(link);
        if (!newsArticleExists(canonical) && std::getenv("OPENAI_API_KEY") && *std::getenv("OPENAI_API_KEY")) {
            const auto ai = summarizeArticle(title, description);
            if (ai.ok) { summary = ai.text; summaryStatus = "ready"; }
            else { summaryStatus = "pending"; summaryError = ai.error; }
        }
        json article = {{"title", title}, {"category", categoryFor(rawCategory, fallbackCategory)},
            {"summary", summary}, {"content", description}, {"source", source},
            {"publishedAt", pubDate}, {"time", pubDate}, {"image", image}, {"url", link},
            {"canonicalUrl", canonical}, {"tags", tags}, {"summaryStatus", summaryStatus}};
        if (!summaryError.empty()) article["summaryError"] = summaryError;
        bool isNew = false;
        upsertNewsArticle(article, &isNew);
        ++processed;
        if (isNew) ++inserted; else ++duplicates;
    }
    saveRun(source, "success", inserted, "");
    return {{"source", source}, {"url", feedUrl}, {"status", "success"}, {"processed", processed},
        {"inserted", inserted}, {"duplicates", duplicates}};
}

json collectAllFeeds() {
    const std::vector<std::tuple<std::string,std::string,std::string>> feeds = {
        {"VnExpress", "https://vnexpress.net/rss/tin-moi-nhat.rss", "Tin tức"},
        {"Tuổi Trẻ", "https://tuoitre.vn/home.rss", "Tin tức"},
        {"Thanh Niên", "https://thanhnien.vn/rss/home.rss", "Tin tức"}
    };
    json sources = json::array(); int inserted = 0, processed = 0, failures = 0;
    for (const auto& [source,url,category] : feeds) {
        try {
            json result = collectFeed(source, url, category);
            inserted += result.value("inserted", 0); processed += result.value("processed", 0);
            sources.push_back(result);
        } catch (const std::exception& e) {
            ++failures;
            saveRun(source, "error", 0, e.what());
            sources.push_back({{"source",source},{"url",url},{"status","error"},{"error",e.what()}});
        }
    }
    const std::string status = failures == 0 ? "success" : (failures == static_cast<int>(feeds.size()) ? "error" : "partial");
    return {{"status", status}, {"processed", processed}, {"inserted", inserted}, {"failedSources", failures}, {"sources", sources}};
}
