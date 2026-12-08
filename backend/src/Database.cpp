#include "Database.h"
#include <fstream>
#include <sstream>
#include <filesystem>

static void check(int rc, const char* op) {
  if (rc != SQLITE_OK && rc != SQLITE_DONE && rc != SQLITE_ROW)
    throw std::runtime_error(std::string(op) + ": " + std::to_string(rc));
}

Database::Database(const std::string& path) : path_(path) {
  try {
    check(sqlite3_open(path.c_str(), &db_), "sqlite3_open");
    sqlite3_busy_timeout(db_, 5000);        // ждать снятия блокировки, а не падать SQLITE_BUSY
    exec("PRAGMA journal_mode = WAL");
    // В WAL synchronous=NORMAL сохраняет целостность БД (durability — до чекпойнта),
    // но убирает fsync на каждый автокоммит — мутационные хендлеры не ждут диск.
    exec("PRAGMA synchronous = NORMAL");
    exec("PRAGMA foreign_keys = ON");
  } catch (...) {
    // Деструктор не вызовется: закрываем соединение сами (например, файл — не база SQLite).
    if (db_) { sqlite3_close(db_); db_ = nullptr; }
    throw;
  }
}

void Database::reopen(const std::string& path) {
  std::lock_guard<std::recursive_mutex> lk(mtx_);
  sqlite3* fresh = nullptr;
  check(sqlite3_open(path.c_str(), &fresh), "sqlite3_open(reopen)");
  if (db_) sqlite3_close(db_);
  db_ = fresh;
  path_ = path;
  sqlite3_busy_timeout(db_, 5000);
  exec("PRAGMA journal_mode = WAL");
  exec("PRAGMA synchronous = NORMAL");
  exec("PRAGMA foreign_keys = ON");
}

Database::~Database() {
  if (db_) sqlite3_close(db_);
}

void Database::init_schema() {
  std::lock_guard<std::recursive_mutex> lk(mtx_);
  // Try to read schema.sql from the directory of the executable
  std::string sql_path = "schema.sql";
  std::ifstream f(sql_path);
  if (!f.is_open()) {
    // Fallback: same dir as the working directory
    throw std::runtime_error("schema.sql not found. Run the server from the build directory.");
  }
  std::ostringstream ss;
  ss << f.rdbuf();
  char* errmsg = nullptr;
  int rc = sqlite3_exec(db_, ss.str().c_str(), nullptr, nullptr, &errmsg);
  if (rc != SQLITE_OK) {
    std::string msg = errmsg ? errmsg : "unknown";
    sqlite3_free(errmsg);
    throw std::runtime_error("schema init failed: " + msg);
  }
}

int Database::user_version() const {
  int v = 0;
  query("PRAGMA user_version", {}, [&](const Row& row) {
    if (!row.empty()) v = std::stoi(row[0].second);
  });
  return v;
}

void Database::set_user_version(int v) {
  exec("PRAGMA user_version = " + std::to_string(v));
}

void Database::exec_safe(const std::string& sql) noexcept {
  std::lock_guard<std::recursive_mutex> lk(mtx_);
  char* errmsg = nullptr;
  sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &errmsg);
  if (errmsg) sqlite3_free(errmsg);
}

sqlite3_stmt* Database::prepare(const std::string& sql) const {
  sqlite3_stmt* stmt = nullptr;
  check(sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr), "prepare");
  return stmt;
}

void Database::bind(sqlite3_stmt* stmt, const std::vector<std::string>& params) const {
  for (int i = 0; i < (int)params.size(); ++i) {
    check(sqlite3_bind_text(stmt, i + 1, params[i].c_str(), -1, SQLITE_TRANSIENT), "bind");
  }
}

void Database::exec(const std::string& sql) {
  std::lock_guard<std::recursive_mutex> lk(mtx_);
  char* errmsg = nullptr;
  int rc = sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &errmsg);
  if (rc != SQLITE_OK) {
    std::string msg = errmsg ? errmsg : "unknown";
    sqlite3_free(errmsg);
    throw std::runtime_error("exec failed: " + msg);
  }
}

void Database::exec(const std::string& sql, const std::vector<std::string>& params) {
  std::lock_guard<std::recursive_mutex> lk(mtx_);
  auto* stmt = prepare(sql);
  bind(stmt, params);
  int rc = sqlite3_step(stmt);
  sqlite3_finalize(stmt);
  if (rc != SQLITE_DONE && rc != SQLITE_ROW)
    throw std::runtime_error("exec(params) step: " + std::to_string(rc));
}

void Database::query(const std::string& sql,
                     const std::vector<std::string>& params,
                     const std::function<void(const Row&)>& cb) const {
  std::lock_guard<std::recursive_mutex> lk(mtx_);
  auto* stmt = prepare(sql);
  bind(stmt, params);
  int cols = sqlite3_column_count(stmt);
  while (sqlite3_step(stmt) == SQLITE_ROW) {
    Row row;
    for (int i = 0; i < cols; ++i) {
      const char* name = sqlite3_column_name(stmt, i);
      const char* val  = reinterpret_cast<const char*>(sqlite3_column_text(stmt, i));
      row.emplace_back(name ? name : "", val ? val : "");
    }
    cb(row);
  }
  sqlite3_finalize(stmt);
}

json Database::query_json(const std::string& sql,
                          const std::vector<std::string>& params) const {
  json arr = json::array();
  query(sql, params, [&](const Row& row) {
    json obj = json::object();
    for (auto& [k, v] : row) obj[k] = v;
    arr.push_back(obj);
  });
  return arr;
}

json Database::query_one(const std::string& sql,
                         const std::vector<std::string>& params) const {
  json result;
  bool found = false;
  query(sql, params, [&](const Row& row) {
    if (found) return;
    result = json::object();
    for (auto& [k, v] : row) result[k] = v;
    found = true;
  });
  if (!found) throw std::runtime_error("not found");
  return result;
}
