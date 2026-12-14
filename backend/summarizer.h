#pragma once
#include <string>

struct SummaryResult {
    std::string text;
    std::string error;
    bool ok = false;
};

SummaryResult summarizeArticle(const std::string& title,
                              const std::string& sourceText);
