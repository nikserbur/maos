// Область права найма: начальник цеха работает только со своим цехом.
#include "AccessScope.h"
#include <gtest/gtest.h>

using maos::access::Op;
using maos::access::scope_error;

TEST(AccessScope, UnboundUserCannotHire) {
  EXPECT_FALSE(scope_error("", Op::Create, "", true, "shop-1").empty());
}

TEST(AccessScope, HireIntoOwnShopOrWithoutUnitIsAllowed) {
  EXPECT_TRUE(scope_error("shop-1", Op::Create, "", true, "shop-1").empty());
  EXPECT_TRUE(scope_error("shop-1", Op::Create, "", false, "").empty());   // цех подставит сервер
}

TEST(AccessScope, HireIntoForeignShopIsRejected) {
  EXPECT_FALSE(scope_error("shop-1", Op::Create, "", true, "shop-2").empty());
}

TEST(AccessScope, UpdateOnlyOwnWorkersAndNoTransferOut) {
  EXPECT_TRUE(scope_error("shop-1", Op::Update, "shop-1", false, "").empty());
  EXPECT_FALSE(scope_error("shop-1", Op::Update, "shop-2", false, "").empty());
  EXPECT_FALSE(scope_error("shop-1", Op::Update, "shop-1", true, "shop-2").empty());
  EXPECT_TRUE(scope_error("shop-1", Op::Update, "shop-1", true, "shop-1").empty());
}

TEST(AccessScope, UpdateCannotDetachWorkerFromOwnShop) {
  EXPECT_FALSE(scope_error("shop-1", Op::Update, "shop-1", true, "").empty());
}

TEST(AccessScope, DismissOnlyOwnWorkers) {
  EXPECT_TRUE(scope_error("shop-1", Op::Delete, "shop-1", false, "").empty());
  EXPECT_FALSE(scope_error("shop-1", Op::Delete, "shop-2", false, "").empty());
}

// Карта прав запроса: пусто — достаточно входа (READ); иначе — требуемое право роли.
using maos::access::required_permission;

TEST(RequiredPermission, ReadingIsOpenExceptAccountsAndAuditLog) {
  EXPECT_EQ(required_permission("GET", "/api/products"), "");
  EXPECT_EQ(required_permission("GET", "/api/passport"), "");
  EXPECT_EQ(required_permission("GET", "/api/users"), "MANAGE_USERS");
  EXPECT_EQ(required_permission("GET", "/api/roles"), "MANAGE_USERS");
  EXPECT_EQ(required_permission("GET", "/api/actions"), "MANAGE_USERS");
  EXPECT_EQ(required_permission("HEAD", "/api/actions"), "MANAGE_USERS");
  EXPECT_EQ(required_permission("HEAD", "/api/products"), "");
}

TEST(RequiredPermission, ForecastAndGeneratorPathsAreViewing) {
  EXPECT_EQ(required_permission("POST", "/api/forecast"), "READ");
  EXPECT_EQ(required_permission("POST", "/api/macro/sample"), "READ");
  EXPECT_EQ(required_permission("POST", "/api/mentat/ask"), "READ");
}

TEST(RequiredPermission, CalculationsNeedRunOptimize) {
  EXPECT_EQ(required_permission("POST", "/api/optimize"), "RUN_OPTIMIZE");
  EXPECT_EQ(required_permission("POST", "/api/optimize/cash"), "RUN_OPTIMIZE");
  EXPECT_EQ(required_permission("POST", "/api/schedule"), "RUN_OPTIMIZE");
  EXPECT_EQ(required_permission("POST", "/api/mrp"), "RUN_OPTIMIZE");
  EXPECT_EQ(required_permission("POST", "/api/analytics/investment"), "RUN_OPTIMIZE");
  EXPECT_EQ(required_permission("POST", "/api/macro/refit"), "RUN_OPTIMIZE");   // прочие /api/macro — расчёт
}

TEST(RequiredPermission, PlanDataAndPlanningPrefsNeedWritePlan) {
  EXPECT_EQ(required_permission("POST", "/api/demand_orders"), "WRITE_PLAN");
  EXPECT_EQ(required_permission("PUT", "/api/scenarios/s1"), "WRITE_PLAN");
  EXPECT_EQ(required_permission("PUT", "/api/calendar"), "WRITE_PLAN");
  EXPECT_EQ(required_permission("PUT", "/api/prefs/heuristic_presets"), "WRITE_PLAN");
  EXPECT_EQ(required_permission("PUT", "/api/prefs/analytics.dashboard"), "WRITE_PLAN");
}

TEST(RequiredPermission, AgentGuardrailsAndReferenceDataNeedEditNsi) {
  EXPECT_EQ(required_permission("PUT", "/api/prefs/agent_guardrails"), "EDIT_NSI");
  EXPECT_EQ(required_permission("PUT", "/api/prefs/any_other_key"), "EDIT_NSI");   // перечень, а не «всё, кроме»
  EXPECT_EQ(required_permission("POST", "/api/workers"), "EDIT_NSI");
  EXPECT_EQ(required_permission("PUT", "/api/passport/r1.01"), "EDIT_NSI");
  EXPECT_EQ(required_permission("POST", "/api/simulation/calibrate"), "EDIT_NSI");
}

TEST(RequiredPermission, AccountsNeedManageUsers) {
  EXPECT_EQ(required_permission("POST", "/api/users"), "MANAGE_USERS");
  EXPECT_EQ(required_permission("PUT", "/api/users/u1"), "MANAGE_USERS");
}
