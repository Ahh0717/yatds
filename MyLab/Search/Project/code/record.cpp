#include "record.h"

namespace yatds::search::project {

namespace {

// 字段是否含有会破坏 "id|title|category|keywords|heat" 文本格式的字符。
bool HasFieldBreaker(const std::string& text)
{
    for (char ch : text) {
        if (ch == '|' || ch == '\n' || ch == '\r') {
            return true;
        }
    }
    return false;
}

}  // namespace

bool ValidateRecord(const Record& record, std::string& error)
{
    if (record.id <= 0) {
        error = "ID 必须是正整数";
        return false;
    }
    if (record.title.empty()) {
        error = "标题不能为空";
        return false;
    }
    if (HasFieldBreaker(record.title)) {
        error = "标题不能包含竖线 '|' 或换行符";
        return false;
    }
    if (record.category.empty()) {
        error = "分类不能为空";
        return false;
    }
    if (HasFieldBreaker(record.category)) {
        error = "分类不能包含竖线 '|' 或换行符";
        return false;
    }
    if (record.heat < 0) {
        error = "热度不能为负数";
        return false;
    }
    for (const std::string& keyword : record.keywords) {
        if (keyword.empty()) {
            error = "关键词不能为空";
            return false;
        }
        if (HasFieldBreaker(keyword) || keyword.find(';') != std::string::npos) {
            error = "关键词不能包含 '|'、';' 或换行符";
            return false;
        }
    }
    return true;
}

}  // namespace yatds::search::project
