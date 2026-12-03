#include "product.h"

// 产品身份由组合根构造 IProductConfiguration 注入（可注入化，工作台零产品常量分支）。
// 各产品身份清单归各自装配层/registry（如完整产品 registry::plotScopeProductSpec），
// 本 libs 层只提供值语义结构 IProductConfiguration，不持有任何具体产品常量。
