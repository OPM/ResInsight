#pragma once

#include <QAbstractItemModel>
#include <QItemSelection>
#include <QMainWindow>

class DemoPdmObject;
class DemoPdmObjectGroup;
class QTreeView;
class QUndoView;
class QLabel;

namespace caf
{
class PdmObjectGroup;
class PdmObjectHandle;
class UiTreeModelPdm;
class PdmUiNotesPanel;
class PdmUiPropertyView;
class PdmUiTreeView;
class PdmUiTableView;
class CustomObjectEditor;
} // namespace caf

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow();
    ~MainWindow() override;

    static MainWindow* instance();
    void               setPdmRoot( caf::PdmObjectHandle* pdmRoot );

    void setTreeViewSelection( caf::PdmObjectHandle* obj );

    caf::PdmObjectHandle* root() const;

private:
    void createActions();
    void createDockPanels();

    void buildTestModel();
    void releaseTestData();

private slots:
    void slotInsert();
    void slotRemove();
    void slotRemoveAll();
    void slotSetNotesOnSelectedObject();

    void slotSimpleSelectionChanged();
    void slotShowTableView();

    void slotLoadProject();
    void slotSaveProject();

    void slotCustomMenuRequestedForProjectTree( const QPoint& );

private:
    static MainWindow* sm_mainWindowInstance;

private:
    QUndoView* undoView;

    caf::PdmUiTreeView*     m_pdmUiTreeView;
    caf::PdmUiTreeView*     m_pdmUiTreeView2;
    caf::PdmUiPropertyView* m_pdmUiPropertyView;
    caf::PdmUiNotesPanel*   m_notesPanel;
    caf::PdmUiTableView*    m_pdmUiTableView;
    DemoPdmObjectGroup*     m_testRoot;

    caf::CustomObjectEditor* m_customObjectEditor;

    QLabel* m_plotLabel;
    QLabel* m_smallPlotLabel;
};
