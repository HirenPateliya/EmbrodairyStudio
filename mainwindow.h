
#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QString>

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class DesignCanvas;
class QDoubleSpinBox;
class QListWidget;
class QGraphicsItem;
class QUndoStack;
class QUndoView;
class QPushButton;
class QComboBox;
class QLabel;
class QCloseEvent;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    Ui::MainWindow *ui = nullptr;
    DesignCanvas *canvas = nullptr;

    // Object properties
    QDoubleSpinBox *xInput = nullptr;
    QDoubleSpinBox *yInput = nullptr;
    QDoubleSpinBox *widthInput = nullptr;
    QDoubleSpinBox *heightInput = nullptr;
    QDoubleSpinBox *rotationInput = nullptr;
    QDoubleSpinBox *runningStitchLengthInput = nullptr;
    QDoubleSpinBox *satinWidthInput = nullptr;
    QDoubleSpinBox *fillStitchLengthInput = nullptr;
    QDoubleSpinBox *fillRowSpacingInput = nullptr;
    QDoubleSpinBox *fillAngleInput = nullptr;
    QPushButton *threadColorButton = nullptr;
    QComboBox *stitchTypeInput = nullptr;
    QLabel *stitchSummaryLabel = nullptr;

    // Object manager and history
    QListWidget *objectsList = nullptr;
    QUndoStack *undoStack = nullptr;
    QString currentFilePath;

    // Prevent unwanted signal loops
    bool updatingProperties = false;
    bool updatingObjectsList = false;

    // Interface creation
    void createPanels();
    void createPropertiesPanel();
    void createStitchSettingsPanel();
    void createObjectActions();
    void createFileActions();
    void createEditActions();
    bool saveDesignToPath(const QString &path);
    bool confirmDiscardChanges();
    void updateWindowTitle();

    // Object synchronization
    void updatePropertiesPanel();
    void updateStitchSettingsPanel();
    void applyProperties();
    void applyStitchSettings();
    void chooseThreadColor();
    void applyStitchType(int index);
    void refreshObjectsList();

    // Object operations
    void deleteSelectedObject();
    void renameSelectedObject();
    void duplicateSelectedObject();
    void generateRunningStitches();
    void generateFillStitches();
    void saveDesign();
    void saveDesignAs();
    void newDesign();
    void openDesign();
    void exportDst();
};

#endif // MAINWINDOW_H
