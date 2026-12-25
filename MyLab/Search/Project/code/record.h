#ifndef YATDS_SEARCH_PROJECT_RECORD_H_
#define YATDS_SEARCH_PROJECT_RECORD_H_

#include <string>
#include <vector>

namespace yatds::search::project {

// 校园资料记录：一条记录对应一份资料。
//   id       资料编号（各查找结构里的关键字，唯一）
//   title    标题（Trie 前缀检索的对象）
//   category 分类（如 课程资料 / 校园公告）
//   keywords 关键词列表（倒排索引与关键词检索的对象）
//   heat     热度（热门资料排序与范围查找的依据）
struct Record {
    int id = 0;
    std::string title;
    std::string category;
    std::vector<std::string> keywords;
    int heat = 0;
};

// 校验一条记录是否合法，供 DataStore / Retrieval / 菜单新增修改共用：
//   - id 为正整数；title、category 非空；heat 非负；关键词不能是空串；
//   - 字段里不能出现会破坏数据文件格式的字符：
//     标题 / 分类 / 关键词不能含 '|' 或换行，关键词不能含 ';'。
// 不合法时把原因写入 error 并返回 false。
bool ValidateRecord(const Record& record, std::string& error);

}  // namespace yatds::search::project

#endif  // YATDS_SEARCH_PROJECT_RECORD_H_
