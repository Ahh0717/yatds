#ifndef YATDS_SEARCH_PROJECT_DATA_STORE_H_
#define YATDS_SEARCH_PROJECT_DATA_STORE_H_

#include <cstddef>
#include <string>
#include <vector>

#include "record.h"

namespace yatds::search::project {

// 资料数据仓库：负责记录的加载、保存与增删改，是全部检索结构的唯一数据源。
//
// 数据文件以竖线 "|" 分隔字段，第一行为表头：
//   id|title|category|keywords|heat
// 之后每行一条记录，keywords 内部用分号 ";" 分隔：
//   1001|数据结构实验指导|课程资料|数据结构;实验;C++|95
//
// 选用竖线是为了避免中文标题 / 关键词里出现半角或全角逗号时的歧义；
// 字段两端的空白会被去掉，空行会被跳过，兼容 CRLF 与 UTF-8 BOM。
//
// 约定：增删改成功时返回 true；失败返回 false，不修改原有数据，
// 具体原因用 LastError() 取。所有写操作都会先做 ValidateRecord 校验。
class DataStore {
 public:
    // 从 path 加载全部记录。成功返回 true 并整体替换现有数据；
    // 失败返回 false，原有数据保持不变，原因可通过 LastError() 查看。
    bool Load(const std::string& path);

    // 把所有记录写回 path（覆盖写）。成功返回 true，失败原因见 LastError()。
    bool Save(const std::string& path) const;

    // 只读访问全部记录，顺序与文件中一致。
    const std::vector<Record>& All() const;

    // 记录条数。
    size_t Count() const;

    // 最近一次 Load / Save / 增删改失败的原因；成功时为空串。
    const std::string& LastError() const;

    // ---- 增删改 ----

    // 按 ID 查找记录（线性，供界面取原始记录用；索引命中路径见 Retrieval）。
    // 找到返回指针，找不到返回 nullptr。
    const Record* FindById(int id) const;

    // 是否已存在该 ID。
    bool ContainsId(int id) const;

    // 新增记录：ID 不能与已有记录重复，字段需通过 ValidateRecord。
    bool Add(const Record& record);

    // 按 ID 删除记录。
    bool Remove(int id);

    // 按 old_id 找到旧记录并整体替换为 record（record.id 可以与 old_id 不同，
    // 但不能与其他已有记录重复）。replaced 输出被替换前的旧记录（可选）。
    bool Update(int old_id, const Record& record, Record* replaced = nullptr);

 private:
    std::vector<Record> records_;
    // Save 是 const 成员，但仍要记录失败原因，因此用 mutable。
    mutable std::string last_error_;
};

}  // namespace yatds::search::project

#endif  // YATDS_SEARCH_PROJECT_DATA_STORE_H_
