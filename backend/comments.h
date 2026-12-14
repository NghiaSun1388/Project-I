
#ifndef COMMENTS_H
#define COMMENTS_H

#include "include/nlohmann/json.hpp"
#include <string>

using json = nlohmann::json;

json loadComments();

void saveComments(const json& comments);

json getCommentsByNewsId(int newsId);

json addComment(
    int newsId,
    const std::string& name,
    const std::string& text
);

#endif
