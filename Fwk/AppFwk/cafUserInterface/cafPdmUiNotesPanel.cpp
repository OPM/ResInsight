#include "cafPdmUiNotesPanel.h"

#include "cafPdmObject.h"
#include "cafPdmUiCommandSystemProxy.h"
#include "cafPdmUiFieldHandle.h"
#include "cafPdmUiObjectEditorHandle.h"
#include "cafPdmUiObjectHandle.h"

#include <QDesktopServices>
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStackedWidget>
#include <QTextBrowser>
#include <QUrl>
#include <QVBoxLayout>

namespace caf
{

//--------------------------------------------------------------------------------------------------
/// Notes can come from untrusted project files. Do not let the Markdown renderer load any resources
/// (local files or network images).
//--------------------------------------------------------------------------------------------------
class NotesBrowser : public QTextBrowser
{
public:
    explicit NotesBrowser( QWidget* parent )
        : QTextBrowser( parent )
    {
    }

protected:
    QVariant loadResource( int, const QUrl& ) override { return {}; }
};

//--------------------------------------------------------------------------------------------------
/// Connects the panel to the object, so that the panel is refreshed when the object is updated
//--------------------------------------------------------------------------------------------------
class PdmUiNotesPanel::NotesEditor : public PdmUiObjectEditorHandle
{
public:
    explicit NotesEditor( PdmUiNotesPanel* panel )
        : m_panel( panel )
    {
    }

protected:
    void configureAndUpdateUi( const QString& ) override { m_panel->refreshFromObject(); }
    void onPdmItemDeleted() override { m_panel->refreshFromObject(); }

private:
    PdmUiNotesPanel* m_panel;
};

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
PdmUiNotesPanel::PdmUiNotesPanel( QWidget* parent )
    : QWidget( parent )
    , m_isEditing( false )
{
    m_notesEditor = new NotesEditor( this );

    m_headerLabel = new QLabel( this );
    m_headerLabel->setTextInteractionFlags( Qt::TextSelectableByMouse );

    m_toggleButton = new QPushButton( this );
    connect( m_toggleButton, &QPushButton::clicked, this, &PdmUiNotesPanel::onToggleEditClicked );

    m_browser = new NotesBrowser( this );
    m_browser->setOpenLinks( false );
    m_browser->setReadOnly( true );
    connect( m_browser,
             &QTextBrowser::anchorClicked,
             []( const QUrl& url )
             {
                 if ( url.scheme() == "http" || url.scheme() == "https" ) QDesktopServices::openUrl( url );
             } );

    m_plainTextEdit = new QPlainTextEdit( this );
    m_plainTextEdit->setPlaceholderText( "Write notes using Markdown" );
    m_plainTextEdit->installEventFilter( this );

    m_stack = new QStackedWidget( this );
    m_stack->addWidget( m_browser );
    m_stack->addWidget( m_plainTextEdit );

    auto* headerLayout = new QHBoxLayout;
    headerLayout->addWidget( m_headerLabel, 1 );
    headerLayout->addWidget( m_toggleButton );

    auto* layout = new QVBoxLayout( this );
    layout->setContentsMargins( 4, 4, 4, 4 );
    layout->addLayout( headerLayout );
    layout->addWidget( m_stack, 1 );

    refreshFromObject();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
PdmUiNotesPanel::~PdmUiNotesPanel()
{
    delete m_notesEditor;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void PdmUiNotesPanel::showNotesFor( PdmObjectHandle* object )
{
    commitEdits();
    m_isEditing = false;

    m_notesEditor->setPdmObject( dynamic_cast<PdmObject*>( object ) );
    refreshFromObject();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
PdmObject* PdmUiNotesPanel::currentObject() const
{
    return dynamic_cast<PdmObject*>( const_cast<PdmObjectHandle*>( m_notesEditor->pdmObject() ) );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool PdmUiNotesPanel::isEditing() const
{
    return m_isEditing;
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void PdmUiNotesPanel::setEditing( bool enable )
{
    auto* object = currentObject();

    if ( enable )
    {
        if ( !object || m_isEditing ) return;

        m_plainTextEdit->setPlainText( object->notes() );
        m_syncedText = object->notes();
        m_isEditing  = true;
        updateModeUi();
        m_plainTextEdit->setFocus();
    }
    else if ( m_isEditing )
    {
        commitEdits();
        m_isEditing = false;
        refreshFromObject();
    }
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void PdmUiNotesPanel::commitEdits()
{
    auto* object = currentObject();
    if ( !m_isEditing || !object ) return;

    const QString text = m_plainTextEdit->toPlainText();

    // Nothing typed since the editor was last synchronized with the object. Writing it back would overwrite
    // changes made from outside the panel.
    if ( text == m_syncedText ) return;

    m_syncedText = text;
    if ( text == object->notes() ) return;

    // Goes through the command system to get undo/redo, change notification and updated editors
    PdmUiCommandSystemProxy::instance()->setUiValueToField( object->notesField()->uiCapability(), text );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QString PdmUiNotesPanel::renderedHtml() const
{
    return m_browser->toHtml();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
QSize PdmUiNotesPanel::sizeHint() const
{
    return { 300, 150 };
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
bool PdmUiNotesPanel::eventFilter( QObject* watched, QEvent* event )
{
    if ( watched == m_plainTextEdit && event->type() == QEvent::FocusOut )
    {
        commitEdits();
    }

    return QWidget::eventFilter( watched, event );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void PdmUiNotesPanel::onToggleEditClicked()
{
    setEditing( !m_isEditing );
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void PdmUiNotesPanel::refreshFromObject()
{
    auto* object = currentObject();
    if ( !object )
    {
        m_isEditing = false;
        m_headerLabel->setText( "No object selected" );
        m_browser->setHtml( QString() );
        m_plainTextEdit->clear();
        updateModeUi();
        return;
    }

    QString title;
    if ( auto* uiObject = object->uiCapability() )
    {
        if ( auto* descriptionField = uiObject->userDescriptionField() )
        {
            if ( auto* uiField = descriptionField->uiCapability() ) title = uiField->uiValue().toString();
        }
        if ( title.isEmpty() ) title = uiObject->uiName();
    }
    if ( title.isEmpty() ) title = object->classKeyword();
    m_headerLabel->setText( QString( "<b>%1</b>" ).arg( title.toHtmlEscaped() ) );

    // While editing, text the user has typed is kept. An unmodified editor follows changes made from outside
    // (scripting, undo). The typed text is committed when editing ends.
    if ( m_isEditing )
    {
        const QString notes = object->notes();
        if ( m_plainTextEdit->toPlainText() == m_syncedText && notes != m_syncedText )
        {
            m_plainTextEdit->setPlainText( notes );
            m_syncedText = notes;
        }
    }
    else
    {
        const QString notes = object->notes();
        if ( notes.isEmpty() )
        {
            m_browser->setHtml( "<p style=\"color:gray\"><i>No notes. Click Edit to add notes.</i></p>" );
        }
        else
        {
            m_browser->setMarkdown( notes );
        }
    }

    updateModeUi();
}

//--------------------------------------------------------------------------------------------------
///
//--------------------------------------------------------------------------------------------------
void PdmUiNotesPanel::updateModeUi()
{
    m_toggleButton->setEnabled( currentObject() != nullptr );
    m_toggleButton->setText( m_isEditing ? "View" : "Edit" );
    m_stack->setCurrentWidget( m_isEditing ? static_cast<QWidget*>( m_plainTextEdit ) : static_cast<QWidget*>( m_browser ) );
}

} // namespace caf
