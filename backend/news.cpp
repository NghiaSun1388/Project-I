
#include <bits/stdc++.h>
#include "news.h"

using namespace std;

json loadNews() {
    ifstream file("data/news.json");

    if (!file.is_open()) {
        throw runtime_error("Cannot open news.json");
    }

    json news;

    try {
        file >> news;
    }
    catch (const json::parse_error& e) {
        throw runtime_error("Invalid JSON format in news.json");
    }

    if (!news.is_array()) {
        throw runtime_error("News data must be a JSON array");
    }

    return news;
}

json getAllNews() {
    return loadNews();
}

json getNewsById(int id) {
    json news = loadNews();

    for (const auto& item : news) {
        if (item.value("id", -1) == id) {
            return item;
        }
    }

    return nullptr;
}

json filterNewsByCategory(const string& category) {
    json news = loadNews();
    json result = json::array();

    for (const auto& item : news) {
        if (item.value("category", "") == category) {
            result.push_back(item);
        }
    }

    return result;
}

json searchNews(const string& keyword) {
    json news = loadNews();
    json result = json::array();

    for (const auto& item : news) {
        string title = item.value("title", "");
        string summary = item.value("summary", "");
        string source = item.value("source", "");
        string category = item.value("category", "");

        if (title.find(keyword) != string::npos ||
            summary.find(keyword) != string::npos ||
            source.find(keyword) != string::npos ||
            category.find(keyword) != string::npos) {

            result.push_back(item);
        }
    }

    return result;
}
