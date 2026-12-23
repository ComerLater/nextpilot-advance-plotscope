#pragma once

#include "workbench/common/editor/editorInput.h"

#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <QWidget>

#include <QMetaObject>

#include <functional>

class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QTableWidget;
class QTextEdit;

namespace nextpilot::plotscope::workbench {
class IThemeService;
}
namespace nextpilot::plotscope::dialogs {
class IFileDialogService;
class IDialogService;
}

namespace nextpilot::plotscope::protocol {

// 协议页控件：左侧协议模板 JSON 编辑，右侧校验结果与单帧试算。
// 纯视图 + 直接调 ps_protocol 库，不经过任何意图注册或命令表。
class ProtocolEditorWidget final : public QWidget
{
    Q_OBJECT
public:
    // fileDialogs / dialogService 由 contribution 经 DI 注入（可为 nullptr，headless 安全默认）：
    // 打开/保存模板与保存失败提示统一走 VSCode 对话框契约，不直连 QFileDialog/QMessageBox。
    ProtocolEditorWidget(nextpilot::plotscope::workbench::IThemeService *theme,
                         const nextpilot::plotscope::workbench::IResourceEditorInput &ref, QWidget *parent = nullptr,
                         nextpilot::plotscope::dialogs::IFileDialogService *fileDialogs = nullptr,
                         nextpilot::plotscope::dialogs::IDialogService *dialogService = nullptr);
    ~ProtocolEditorWidget() override;

    bool save();
    bool saveAs(const nextpilot::plotscope::workbench::IResourceEditorInput &ref);
    bool dirty() const;
    void setDirtyCallback(std::function<void(bool)> callback) { m_dirtyCallback = std::move(callback); }
    const nextpilot::plotscope::workbench::IResourceEditorInput &resource() const { return m_ref; }

private slots:
    void onNew();
    void onOpen();
    void onSave();
    void onValidate();
    void onPreview();
    void onTextChanged();

private slots:
    void applyTheme();

private:
    QJsonObject currentDocument(QString *err) const;
    void markDirty(bool dirty);
    bool writeTo(const QString &path);
    void loadFrom(const QString &path);

    nextpilot::plotscope::workbench::IThemeService *m_theme = nullptr;
    nextpilot::plotscope::dialogs::IFileDialogService *m_fileDialogs = nullptr;
    nextpilot::plotscope::dialogs::IDialogService *m_dialogService = nullptr;
    QMetaObject::Connection m_themeConnection;
    nextpilot::plotscope::workbench::IResourceEditorInput m_ref;
    QPlainTextEdit *m_editor = nullptr;
    QLineEdit *m_frame = nullptr;
    QTextEdit *m_validation = nullptr;
    QTableWidget *m_fields = nullptr;
    QPushButton *m_saveButton = nullptr;
    bool m_dirty = false;
    std::function<void(bool)> m_dirtyCallback;
};

} // namespace nextpilot::plotscope::protocol
