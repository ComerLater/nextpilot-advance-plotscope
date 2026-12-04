#pragma once

#include <QString>

namespace nextpilot::plotscope::base {

// 对位 VSCode `fuzzyScorer.ts:25 scoreFuzzy`：签名与参数顺序 1:1。
//   scoreFuzzy(target, query, queryLower, allowNonContiguousMatches)
// - target：被搜索文本（命令标题 / id / 分类 / 关键字拼接串）
// - query：查询串（原样，用于 camelCase / 首字符等需要原始大小写的奖励）
// - queryLower：query 的小写形式，由调用方预计算传入（对位基准缓存参数，内部不再重复小写化）
// - allowNonContiguousMatches：true 允许子序列跳字匹配；false 要求 query 是 target 的连续子串
//   （对位基准 doScoreFuzzy 中 targetLower.startsWith(queryLower, targetIndex) 的约束）
//
// 返回分数；-1 表示不匹配。基准返回 FuzzyScore=[score, positions]，但本仓命令面板只用分数
// 排序、不消费匹配位置，按"空壳清零"不搬 positions，保留 int 分数哨兵（C++ 承载）。
int scoreFuzzy(const QString &target, const QString &query, const QString &queryLower, bool allowNonContiguousMatches);

} // namespace nextpilot::plotscope::base
