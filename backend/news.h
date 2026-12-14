
#ifndef NEWS_H
#define NEWS_H

#include "include/nlohmann/json.hpp"
#include <string>

using json = nlohmann::json;

json loadNews();
json getAllNews();
json getNewsById(int id);
json filterNewsByCategory(const std::string& category);
json searchNews(const std::string& keyword);
json searchNews(const std::string& keyword, const std::string& category);

#endif
    
