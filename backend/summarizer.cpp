#include "summarizer.h"
#include "include/nlohmann/json.hpp"
#include "include/httplib.h"
#include <curl/curl.h>
#include <cstdlib>
#include <string>
#include <vector>

namespace {
using json = nlohmann::json;
size_t collectBody(char* data, size_t size, size_t count, void* output) {
    const size_t bytes = size * count;
    static_cast<std::string*>(output)->append(data, bytes);
    return bytes;
}
std::string env(const char* key, const char* fallback = "") {
    const char* value = std::getenv(key);
    return value && *value ? value : fallback;
}
}

SummaryResult summarizeArticle(const std::string& title, const std::string& sourceText) {
    const std::string apiKey = env("OPENAI_API_KEY");
    if (apiKey.empty()) return {{}, "OPENAI_API_KEY is not configured", false};
    if (sourceText.empty()) return {{}, "RSS item has no description to summarize", false};
    static const int initialized = curl_global_init(CURL_GLOBAL_DEFAULT);
    if (initialized != CURLE_OK) return {{}, "libcurl initialization failed", false};
    CURL* curl = curl_easy_init();
    if (!curl) return {{}, "Could not initialize OpenAI request", false};
    const std::string model = env("OPENAI_MODEL", "gpt-4.1-mini");
    const std::string payload = json{
        {"model", model},
        {"max_output_tokens", 180},
        {"input", json::array({
            {{"role", "system"}, {"content", "Bạn là biên tập viên tin tức tiếng Việt. Viết tóm tắt trung lập trong 2-3 câu, tối đa 65 từ. Chỉ dùng thông tin có trong nguồn, không thêm suy đoán. Nếu nguồn thiếu chi tiết, hãy nói rõ."}},
            {{"role", "user"}, {"content", "Nguồn: " + title + "\n\nNội dung RSS: " + sourceText}}
        })}
    }.dump();
    std::string response;
    struct curl_slist* headers = nullptr;
    headers = curl_slist_append(headers, ("Authorization: Bearer " + apiKey).c_str());
    headers = curl_slist_append(headers, "Content-Type: application/json");
    curl_easy_setopt(curl, CURLOPT_URL, env("OPENAI_API_URL", "https://api.openai.com/v1/responses").c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, payload.c_str());
    curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(payload.size()));
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, collectBody);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 8L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 35L);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 0L);
    const CURLcode rc = curl_easy_perform(curl);
    long status = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);
    if (rc != CURLE_OK) return {{}, std::string("OpenAI request failed: ") + curl_easy_strerror(rc), false};
    if (status < 200 || status >= 300) return {{}, "OpenAI returned HTTP " + std::to_string(status), false};
    try {
        const json parsed = json::parse(response);
        std::string output;
        if (parsed.contains("output") && parsed["output"].is_array()) {
            for (const auto& item : parsed["output"]) {
                if (!item.contains("content") || !item["content"].is_array()) continue;
                for (const auto& content : item["content"])
                    if (content.value("type", "") == "output_text" && content.contains("text") && content["text"].is_string())
                        output += content["text"].get<std::string>();
            }
        }
        if (output.empty()) return {{}, "OpenAI response contained no output text", false};
        return {output, {}, true};
    } catch (const std::exception&) {
        return {{}, "Could not parse OpenAI response", false};
    }
}
