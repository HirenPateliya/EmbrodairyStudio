
#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>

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

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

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
    QDoubleSpinBox *fillStitchLengthInput = nullptr;
    QDoubleSpinBox *fillRowSpacingInput = nullptr;
    QPushButton *threadColorButton = nullptr;

    // Object manager and history
    QListWidget *objectsList = nullptr;
    QUndoStack *undoStack = nullptr;

    // Prevent unwanted signal loops
    bool updatingProperties = false;
    bool updatingObjectsList = false;

    // Interface creation
    void createPanels();
    void createPropertiesPanel();
    void createStitchSettingsPanel();
    void createObjectActions();

    // Object synchronization
    void updatePropertiesPanel();
    void updateStitchSettingsPanel();
    void applyProperties();
    void applyStitchSettings();
    void chooseThreadColor();
    void refreshObjectsList();

    // Object operations
    void deleteSelectedObject();
    void duplicateSelectedObject();
    void generateRunningStitches();
    void generateFillStitches();
};

#endif // MAINWINDOW_H
