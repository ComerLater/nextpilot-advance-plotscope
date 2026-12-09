#pragma once
// 旧自检式测试迁移到 doctest 的断言兼容层。
//
// 历史测试用 CHECK(cond) / OK(cond, msg) / check(cond) 三种断言宏，其中大量
// 条件是复合表达式（a && b / a || b）。doctest 的 CHECK 会把表达式分解以做
// 逐项诊断，遇到 && / || 会触发 "Expression Too Complex" 静态断言。
// 这里先求值为 bool 再交给 doctest，保留断言语义与失败定位，同时兼容旧写法。
#include "doctest/doctest.h"

// 覆盖 doctest 自带的 CHECK（它对复合表达式会静态断言失败）。
#undef CHECK
#undef check
#undef OK
#define CHECK(cond) DOCTEST_CHECK(static_cast<bool>(cond))
// check/OK 兼容单参数与双参数（msg）两种旧写法；msg 仅作诊断，doctest 会显示 cond 表达式。
#define check(cond, ...) DOCTEST_CHECK(static_cast<bool>(cond))
#define OK(cond, ...) DOCTEST_CHECK(static_cast<bool>(cond))
