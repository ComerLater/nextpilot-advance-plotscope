#pragma once

// Ribbon 贡献：本包的 Ribbon 页与其下所有组、菜单项，一个类一处登记。
//   ribbon.page.data            「数据」页
//   ribbon.group.data.common    「常用」组：新建/列表/清空数据集
//   ribbon.group.data.sources   「数据源」组：每个已注册解析器一个条目
// 只铺菜单骨架并绑定命令 id，不注册命令、不碰状态栏。命令呈现由 CommandsContribution 注册。

#include "base/common/lifecycle.h"
#include "workbench/common/contributions.h"

#include <QVector>
#include <memory>

namespace nextpilot::plotscope::contrib::data {

class RibbonContribution final : public nextpilot::plotscope::workbench::IWorkbenchContribution,
                                 public nextpilot::plotscope::base::IDisposable
{
public:
    using ServicesAccessor = nextpilot::plotscope::instantiation::ServicesAccessor;
    explicit RibbonContribution(const ServicesAccessor &accessor);
    ~RibbonContribution() override;

    RibbonContribution(const RibbonContribution &) = delete;
    RibbonContribution &operator=(const RibbonContribution &) = delete;

    void dispose() override;

private:
    void registerDatasetGroup();
    void registerSourceGallery();
    void unregister();

    QVector<std::shared_ptr<nextpilot::plotscope::base::IDisposable>> m_disposables;
    bool m_registered = false;
};

} // namespace nextpilot::plotscope::contrib::data
