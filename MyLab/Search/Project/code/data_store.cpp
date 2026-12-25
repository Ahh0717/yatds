#include "data_store.h"

#include <cctype>
#include <climits>
#include <fstream>

namespace yatds::search::project {

namespace {

const char* const kHeader = "id|title|category|keywords|heat";

// 去掉字符串两端的空白（含 ' '、'\t'、'\r'）。按 unsigned char 判断，
// 避免 UTF-8 多字节被当成负值传给 std::isspace。
std::string Trim(const std::string& text)
{
    size_t begin = 0;
    size_t end = text.size();
    while (begin < end && std::isspace(static_cast<unsigned char>(text[begin])) != 0) {
        ++begin;
    }
    while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1])) != 0) {
        --end;
    }
    return text.substr(begin, end - begin);
}

// 按分隔符切分，保留空段，由调用方决定是否忽略。
std::vector<std::string> Split(const std::string& text, char sep)
{
    std::vector<std::string> parts;
    size_t start = 0;
    for (;;) {
        const size_t pos = text.find(sep, start);
        if (pos == std::string::npos) {
            parts.push_back(text.substr(start));
            return parts;
        }
        parts.push_back(text.substr(start, pos - start));
        start = pos + 1;
    }
}

// 解析十进制整数：必须整段都是数字且不溢出 int。
bool ParseInt(const std::string& text, int& value)
{
    if (text.empty()) {
        return false;
    }
    long long acc = 0;
    for (char ch : text) {
        if (ch < '0' || ch > '9') {
            return false;
        }
        acc = acc * 10 + (ch - '0');
        if (acc > INT_MAX) {
            return false;
        }
    }
    value = static_cast<int>(acc);
    return true;
}

// 解析一行记录。失败时写入 error 并返回 false。
bool ParseRecord(const std::string& line, Record& record, std::string& error)
{
    const std::vector<std::string> fields = Split(line, '|');
    if (fields.size() != 5) {
        error = "字段数应为 5，实际为 " + std::to_string(fields.size());
        return false;
    }

    const std::string id_text = Trim(fields[0]);
    if (!ParseInt(id_text, record.id)) {
        error = "id 不是非负整数: \"" + id_text + "\"";
        return false;
    }

    record.title = Trim(fields[1]);
    record.category = Trim(fields[2]);

    record.keywords.clear();
    const std::vector<std::string> raw_keywords = Split(fields[3], ';');
    for (const std::string& raw : raw_keywords) {
        const std::string keyword = Trim(raw);
        if (!keyword.empty()) {
            record.keywords.push_back(keyword);
        }
    }

    const std::string heat_text = Trim(fields[4]);
    if (!ParseInt(heat_text, record.heat)) {
        error = "heat 不是非负整数: \"" + heat_text + "\"";
        return false;
    }

    return true;
}

// 把关键词列表用分号拼回一列文本。
std::string JoinKeywords(const std::vector<std::string>& keywords)
{
    std::string out;
    for (size_t i = 0; i < keywords.size(); ++i) {
        if (i > 0) {
            out += ';';
        }
        out += keywords[i];
    }
    return out;
}

}  // namespace

bool DataStore::Load(const std::string& path)
{
    // 用二进制方式打开，避免 Windows 下文本模式对换行符做二次转换。
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        last_error_ = "无法打开数据文件: " + path;
        return false;
    }

    std::vector<Record> loaded;
    std::string line;
    size_t line_no = 0;
    bool header_checked = false;

    while (std::getline(in, line)) {
        ++line_no;
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();  // 兼容 CRLF
        }

        if (!header_checked) {
            header_checked = true;
            // 兼容带 UTF-8 BOM 的文件。
            if (line.size() >= 3 && line.compare(0, 3, "\xEF\xBB\xBF") == 0) {
                line.erase(0, 3);
            }
            // 表头逐字段比较（忽略字段两侧空白）。
            const std::vector<std::string> header_fields = Split(line, '|');
            const std::vector<std::string> expect_fields = Split(kHeader, '|');
            bool header_ok = header_fields.size() == expect_fields.size();
            for (size_t i = 0; header_ok && i < header_fields.size(); ++i) {
                header_ok = Trim(header_fields[i]) == expect_fields[i];
            }
            if (!header_ok) {
                last_error_ = "第 " + std::to_string(line_no) + " 行表头不正确，应为 " + kHeader;
                return false;
            }
            continue;
        }

        if (Trim(line).empty()) {
            continue;  // 跳过空行
        }

        Record record;
        std::string parse_error;
        if (!ParseRecord(line, record, parse_error)) {
            last_error_ = "第 " + std::to_string(line_no) + " 行: " + parse_error;
            return false;
        }

        // ID 必须唯一，否则后面的 ID 检索无法确定命中哪条。
        for (const Record& existing : loaded) {
            if (existing.id == record.id) {
                last_error_ = "第 " + std::to_string(line_no) + " 行: 重复的 id " +
                              std::to_string(record.id);
                return false;
            }
        }

        loaded.push_back(record);
    }

    if (!header_checked) {
        last_error_ = "数据文件为空: " + path;
        return false;
    }

    records_.swap(loaded);
    last_error_.clear();
    return true;
}

bool DataStore::Save(const std::string& path) const
{
    std::ofstream out(path, std::ios::binary);
    if (!out) {
        last_error_ = "无法写入数据文件: " + path;
        return false;
    }

    // 统一写 '\n'，读回时 Load 兼容 CRLF，从而保证往返一致。
    out << kHeader << '\n';
    for (const Record& record : records_) {
        out << record.id << '|' << record.title << '|' << record.category << '|'
            << JoinKeywords(record.keywords) << '|' << record.heat << '\n';
    }

    if (!out.good()) {
        last_error_ = "写入数据文件失败: " + path;
        return false;
    }

    last_error_.clear();
    return true;
}

const std::vector<Record>& DataStore::All() const
{
    return records_;
}

size_t DataStore::Count() const
{
    return records_.size();
}

const std::string& DataStore::LastError() const
{
    return last_error_;
}

const Record* DataStore::FindById(int id) const
{
    for (const Record& record : records_) {
        if (record.id == id) {
            return &record;
        }
    }
    return nullptr;
}

bool DataStore::ContainsId(int id) const
{
    return FindById(id) != nullptr;
}

bool DataStore::Add(const Record& record)
{
    std::string error;
    if (!ValidateRecord(record, error)) {
        last_error_ = "新增失败: " + error;
        return false;
    }
    if (ContainsId(record.id)) {
        last_error_ = "新增失败: ID " + std::to_string(record.id) + " 已存在";
        return false;
    }
    records_.push_back(record);
    last_error_.clear();
    return true;
}

bool DataStore::Remove(int id)
{
    for (auto it = records_.begin(); it != records_.end(); ++it) {
        if (it->id == id) {
            records_.erase(it);
            last_error_.clear();
            return true;
        }
    }
    last_error_ = "删除失败: 不存在 ID 为 " + std::to_string(id) + " 的记录";
    return false;
}

bool DataStore::Update(int old_id, const Record& record, Record* replaced)
{
    std::string error;
    if (!ValidateRecord(record, error)) {
        last_error_ = "修改失败: " + error;
        return false;
    }
    bool found = false;
    for (const Record& existing : records_) {
        if (existing.id == old_id) {
            found = true;
            break;
        }
    }
    if (!found) {
        last_error_ = "修改失败: 不存在 ID 为 " + std::to_string(old_id) + " 的记录";
        return false;
    }
    if (record.id != old_id && ContainsId(record.id)) {
        last_error_ = "修改失败: ID " + std::to_string(record.id) + " 已存在";
        return false;
    }
    for (Record& existing : records_) {
        if (existing.id == old_id) {
            if (replaced != nullptr) {
                *replaced = existing;
            }
            existing = record;
            last_error_.clear();
            return true;
        }
    }
    return false;
}

}  // namespace yatds::search::project
