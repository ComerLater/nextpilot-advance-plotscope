#include "base/common/fuzzyScorer.h"

namespace nextpilot::plotscope::base {

namespace {

constexpr int kMatchBase = 1;
constexpr int kConsecutiveBonus = 8;
constexpr int kWordBoundaryBonus = 6;
constexpr int kCamelCaseBonus = 5;
constexpr int kFirstCharBonus = 10;
constexpr int kGapPenaltyPerChar = 1;
constexpr int kGapPenaltyCap = 6;

bool isBoundary(const QString &text, int index)
{
    if (index <= 0)
        return true;
    const QChar prev = text.at(index - 1);
    return !prev.isLetterOrNumber();
}

bool isCamelStart(const QString &text, int index)
{
    if (index <= 0)
        return false;
    return text.at(index).isUpper() && text.at(index - 1).isLower();
}

} // namespace

int scoreFuzzy(const QString &target, const QString &query, const QString &queryLower, bool allowNonContiguousMatches,
               QList<int> *outPositions)
{
    // 对位基准 FuzzyScore 的 positions 分量：一维贪心扫描命中的 target 下标天然升序，
    // 与基准 positions.reverse() 还原后的正序一致。仅在完全匹配时写回。
    QList<int> positions;
    const QString q = query.trimmed();
    // queryLower 由调用方预计算传入（对位基准缓存参数），内部不再 toLower；
    // 若调用方传空则就地兜底，保证与 q 长度一致（防御性，正常路径不会触发）。
    const QString ql = queryLower.isEmpty() ? q.toLower() : queryLower.trimmed();
    if (q.isEmpty())
        return 0;
    if (target.isEmpty())
        return -1; // 空 target 无法匹配非空 query，保持 -1 唯一哨兵

    const int qLen = q.size();
    const int tLen = target.size();

    // 大小写不敏感比较：target 就地小写，与调用方传入的 ql 对齐（基准 target.toLowerCase()）。
    const QString targetLower = target.toLower();

    int score = 0;
    int qi = 0;
    int previousMatch = -2;
    for (int ti = 0; ti < tLen && qi < qLen; ++ti)
    {
        if (targetLower.at(ti) != ql.at(qi))
            continue;

        // 对位基准 doScoreFuzzy 的连续性约束：不允许非连续时，query 必须是 target 的连续子串。
        // 基准用 targetLower.startsWith(queryLower, targetIndex) 判定；本仓一维扫描等价判定为
        // 命中位置必须紧邻上一次命中（首字符除外）。
        if (!allowNonContiguousMatches && previousMatch >= 0 && ti != previousMatch + 1)
            return -1;

        int bonus = kMatchBase;
        if (ti == previousMatch + 1)
            bonus += kConsecutiveBonus;
        if (isBoundary(target, ti))
            bonus += kWordBoundaryBonus;
        if (isCamelStart(target, ti))
            bonus += kCamelCaseBonus;
        if (qi == 0 && ti == 0)
            bonus += kFirstCharBonus;
        if (previousMatch >= 0 && ti > previousMatch + 1)
            bonus -= qMin((ti - previousMatch - 1) * kGapPenaltyPerChar, kGapPenaltyCap);

        // 每个命中至少贡献 kMatchBase：gap 惩罚只压低质量，不把有效匹配变成负分，
        // 保证 -1 是唯一的不匹配哨兵（调用方以 score<0 过滤）。
        score += qMax(bonus, kMatchBase);
        positions.append(ti);
        previousMatch = ti;
        ++qi;
    }

    if (qi < qLen)
        return -1; // 子序列都没走完 → 不匹配
    if (outPositions)
        *outPositions = positions; // 与基准 FuzzyScore=[score, positions] 对齐
    return score;
}

} // namespace nextpilot::plotscope::base
