#pragma once

#include <QWidget>

class QLabel;
class QPlainTextEdit;
class QPushButton;
class QStackedWidget;
class QTextBrowser;

namespace caf
{
class PdmObject;
class PdmObjectHandle;

//==================================================================================================
/// Panel that shows the notes of a PdmObject rendered as Markdown. The raw Markdown can be edited by
/// toggling edit mode. Edits are committed to the object when leaving edit mode, when the panel loses
/// focus, or when another object is shown. If the notes change from outside while editing, the editor
/// follows the change as long as the user has not typed; typed text is kept and wins on commit.
//==================================================================================================
class PdmUiNotesPanel : public QWidget
{
    Q_OBJECT

public:
    explicit PdmUiNotesPanel( QWidget* parent = nullptr );
    ~PdmUiNotesPanel() override;

    // Shows the notes of the object. Passing nullptr, or an object that is not a PdmObject, clears the panel.
    void showNotesFor( PdmObjectHandle* object );

    PdmObject* currentObject() const;

    bool isEditing() const;
    void setEditing( bool enable );

    // Writes the text in the editor to the object if it has changed
    void commitEdits();

    QString renderedHtml() const;

    QSize sizeHint() const override;

protected:
    bool eventFilter( QObject* watched, QEvent* event ) override;

private slots:
    void onToggleEditClicked();

private:
    class NotesEditor;

    void refreshFromObject();
    void updateModeUi();

private:
    NotesEditor* m_notesEditor;

    QLabel*         m_headerLabel;
    QPushButton*    m_toggleButton;
    QStackedWidget* m_stack;
    QTextBrowser*   m_browser;
    QPlainTextEdit* m_plainTextEdit;

    bool    m_isEditing;
    QString m_syncedText; // Text last known to be equal in the editor and in the object
};

} // namespace caf
