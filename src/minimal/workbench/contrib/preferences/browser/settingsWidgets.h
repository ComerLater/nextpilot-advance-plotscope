#pragma once

// 内置 Settings editor 的内容控件。
// 设置 = 一种编辑器（viewType workbench.editor.settings2，owner core.settings），
// 经 M3-a 的 registerEditorProvider 注册，工作台不特判；本控件只依赖 workbench 的
// IConfigurationService（声明目录 + 分层读写 + reset），不碰 registry、不读配置文件。
//
// UI 规格（对位 VSCode 1.148.0 settings editor 的呈现形态）：
//   - 顶部：搜索（自由文本 + @modified/@id:/@tag: 过滤语法，对位 VSCode parseQuery）、
//     搜索框一键清除（clearInputAction）、结果计数「N 项设置」、「Modified」过滤、
//     写入层级提示、UI/JSON 视图切换按钮；
//   - 左目录：分层树（对位 VSCode TOCTree / ITOCEntry{id,label,children}）——
//     顶层「全部」+ 每个 configuration 组（id/title）+ 组内按 property.category 细分；
//     选中任一节点即按该节点覆盖的 key 集合过滤，新增组/分类无需改控件即可分层；
//   - 右侧每个设置行：人类可读标题（● 已修改标记）+ key 副标题 + 描述句（对位 VSCode
//     setting-item 的 label / id / description 三段），控件按属性元数据生成
//     （bool→复选、enum→下拉、number→带 min/max、string→输入、multiline→多行）；
//     每行「复制 ID / 复制 JSON / 复制 URL」（对位 VSCode 三个 Copy Setting*）、
//     「重置」、层级提示（来源层）；
//   - 无结果提示「未找到设置」+「清除过滤器」（对位 VSCode noResultsMessage + Clear Filters）。
//
// 测试驱动面（GUI e2e 用公开 API，不做合成鼠标事件）：setSearch / setModifiedFilter /
// setJsonView / jsonText / visibleSettingCount / setSettingValue / layerHintOf /
// resultCountText / clearFilters / hasNoResults。

#include "platform/configuration/common/configuration.h"
#include "workbench/common/editor/editorInput.h"

#include <QHash>
#include <QJsonValue>
#include <QStringList>
#include <QWidget>

#include <memory>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QTreeWidget;
class QTreeWidgetItem;
class QPlainTextEdit;
class QPushButton;
class QScrollArea;

namespace nextpilot::plotscope::workbench::settings {

class SettingsEditorWidget : public QWidget
{
    Q_OBJECT
public:
    explicit SettingsEditorWidget(IConfigurationService &svc, QWidget *parent = nullptr);
    void setResource(const IResourceEditorInput &ref) { m_ref = ref; }

    // ---- 测试驱动面 ----
    void setSearch(const QString &text);
    void setModifiedFilter(bool on);
    void setJsonView(bool on);       // true = JSON 视图（只读文本），false = 属性表
    QString jsonText() const;        // 当前 JSON 视图内容（全部已声明键的 effective 值）
    int visibleSettingCount() const; // 当前属性表可见行数（过滤后）
    // 控件写入走服务（对位用户改控件）：写 user 层。
    void setSettingValue(const QString &key, const QJsonValue &value);
    // 显式刷新（服务在控件外被改后重建行与 JSON；行内 reset 按钮同样走它）。
    void refresh();
    // 按 IConfigurationNode.id 精确聚焦（对位 VSCode settingsEditor2.ts:1025 的 @id: 查询
    // 与 :1666 的 g.id === anchorId 分组定位）：
    // 命中 spec.id → 只显示该组属性（记录其 category 过滤），清搜索框避免叠加过滤；
    // 无命中 → 退回全屏并出诊断，不静默吞参数。返回值 = 是否命中（供调用方/测试断言）。
    bool focusSection(const QString &section);
    // 最近一次聚焦的状态（空 = 未聚焦；否则为诊断串，命中和未命中都有可读反馈）。
    QString focusDiagnostic() const { return m_focusDiagnostic; }
    // 本页签对应的资源（§3.0.12：中央区页签必须能回答"打开的是哪个 IResourceEditorInput"）。
    IResourceEditorInput resource() const { return m_ref; }
    // 层级提示：默认 / user / workspace / document。
    QString layerHintOf(const QString &key) const;
    // 结果计数文案（对位 VSCode「N Settings Found」），供测试断言过滤生效。
    QString resultCountText() const;
    // 清除全部过滤器（搜索框 / Modified / 目录 / 聚焦），对位 VSCode「Clear Filters」。
    void clearFilters();
    // 当前是否处于「无结果」态（可见行 0 且属性集非空），供测试断言空态提示。
    bool hasNoResults() const;

private:
    // 搜索查询解析结果，对位 VSCode settingsTreeModels.ts 的 IParsedQuery。
    struct ParsedQuery
    {
        bool modified = false; // @modified
        QString idFilter;      // @id:xxx（按 key 子串）
        QString tagFilter;     // @tag:xxx（按 category 子串）
        QString text;          // 去掉前缀后的自由文本
    };
    static ParsedQuery parseSearchQuery(const QString &raw);
    void buildToc();                   // 构建分层目录树（全部 → 配置组 → category）
    void rebuild();                    // 按目录选择 + 搜索 + Modified 过滤重建属性表
    void resetFiltersWithoutRebuild(); // 清搜索与目录且不触发中间态 rebuild
    void rebuildJson();                // 重建 JSON 视图文本
    bool matchesFilter(const IConfigurationPropertySchema &prop, const ParsedQuery &query) const;
    bool isModified(const QString &key) const;
    QString firstSetLayer(const QString &key) const;

    IConfigurationService *m_svc = nullptr;
    QHash<QString, QString> m_ownerTitleByKey;
    QHash<QString, bool> m_modifiedByKey;
    bool m_rebuilding = false;

    QLineEdit *m_search = nullptr;
    QLabel *m_countLabel = nullptr; // 结果计数（N 项设置）
    QCheckBox *m_modifiedOnly = nullptr;
    QTreeWidget *m_toc = nullptr; // 分层目录树（全部 → 配置组 → category）
    QScrollArea *m_scroll = nullptr;
    QPlainTextEdit *m_jsonView = nullptr;
    QLabel *m_layerBanner = nullptr;     // 顶部层级提示（写哪层）
    QPushButton *m_viewToggle = nullptr; // UI / JSON 切换按钮
    QWidget *m_noResults = nullptr;      // 无结果提示（label + 清除过滤器），过滤后无行时显示
    int m_totalSettingCount = 0;         // 属性总数（区分「无匹配」与「无声明」）
    struct Row
    {
        QString key;
        QString displayName;       // 人类可读名（就地刷新「●」标记时复用）
        QWidget *widget = nullptr; // 行容器（可见性即过滤）
        QLabel *sourceLabel = nullptr;
        QLabel *keyLabel = nullptr;
        bool modifiedMarked = false;
    };
    QList<Row> m_rows;
    bool m_jsonMode = false;
    IResourceEditorInput m_ref; // createEditor 传入的资源
    QString m_focusCategory;    // 非空 = 按 spec.id 聚焦命中后的 category（只显示该组）
    QStringList m_focusKeys;    // 聚焦命中组的属性 key；组内无 category 时也按 key 精确过滤
    QString m_focusDiagnostic;  // 最近一次 focusSection 的反馈
};

} // namespace nextpilot::plotscope::workbench::settings
