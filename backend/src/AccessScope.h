#pragma once
/**
 * Область действия права найма (HIRE_WORKERS): начальник цеха принимает, переводит
 * и увольняет сотрудников ТОЛЬКО своего цеха. Право EDIT_NSI (администратор/технолог)
 * области не имеет. Чистая функция — проверяется юнит-тестами (test_access.cpp).
 */
#include <string>

namespace maos::access {

enum class Op { Create, Update, Delete };

/**
 * Пустая строка — операция разрешена; иначе — понятная причина отказа (для 403).
 * scope      — цех пользователя (users.org_unit_id);
 * rowUnit    — цех записи до изменения (для Update/Delete);
 * bodyUnit   — цех в теле запроса (для Create/Update), bodyHasUnit — поле передано.
 */
inline std::string scope_error(const std::string& scope, Op op, const std::string& rowUnit,
                               bool bodyHasUnit, const std::string& bodyUnit) {
  if (scope.empty()) return "Пользователь не привязан к цеху — найм недоступен";
  if (op != Op::Create && rowUnit != scope) return "Сотрудник числится в другом цехе";
  // Пустой цех при найме сервер заменяет цехом начальника; при правке пустой цех означал бы
  // вывод рабочего из своего цеха — это тоже перевод, он запрещён.
  const bool emptyHire = op == Op::Create && bodyUnit.empty();
  if (op != Op::Delete && bodyHasUnit && bodyUnit != scope && !emptyHire)
    return "Нанимать и переводить можно только в свой цех";
  return "";
}

/**
 * Право роли, требуемое запросом к /api/… (после проверки входа). Пустая строка — достаточно входа.
 * Чтение открыто всем ролям, кроме учётных записей, ролей и журнала действий (MANAGE_USERS).
 * Прогноз цен и пути генератора внешних условий — просмотр (READ): данные не меняются.
 * Расчёты, включая оценку инвестиционных проектов, — RUN_OPTIMIZE; данные плана и настройки
 * планирования (явный перечень ключей) — WRITE_PLAN; прочие настройки, полномочия агента,
 * справочники и остальные изменения — EDIT_NSI. HEAD проверяется как GET.
 */
inline std::string required_permission(const std::string& method, const std::string& path) {
  auto starts = [&](const char* p) { return path.rfind(p, 0) == 0; };
  const bool accounts = starts("/api/users") || starts("/api/roles");
  if (method == "GET" || method == "HEAD") return (accounts || starts("/api/actions")) ? "MANAGE_USERS" : "";
  if (accounts) return "MANAGE_USERS";
  if (path == "/api/forecast" || path == "/api/macro/sample" || path == "/api/mentat/ask") return "READ";
  if (starts("/api/optimize") || starts("/api/schedule") || starts("/api/forecast") || starts("/api/mrp") ||
      starts("/api/macro") || path == "/api/analytics/investment")
    return "RUN_OPTIMIZE";
  if (starts("/api/demand_orders") || starts("/api/production_plans") || starts("/api/scenarios") ||
      starts("/api/calendar") || path == "/api/prefs/heuristic_presets" || path == "/api/prefs/analytics.dashboard")
    return "WRITE_PLAN";
  return "EDIT_NSI";
}

}  // namespace maos::access
