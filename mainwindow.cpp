
#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "designcanvas.h"
#include "embroideryobject.h"
#include "stitchengine.h"

#include <QDockWidget>
#include <QListWidget>
#include <QLabel>
#include <QStatusBar>
#include <QToolBar>
#include <QAction>
#include <QActionGroup>
#include <QDoubleSpinBox>
#include <QColorDialog>
#include <QFormLayout>
#include <QVBoxLayout>
#include <QWidget>
#include <QPushButton>
#include <QGraphicsScene>
#include <QGraphicsItem>
#include <QGraphicsRectItem>
#include <QGraphicsEllipseItem>
#include <QSignalBlocker>
#include <QList>
#include <QGraphicsItem>
#include <QGraphicsRectItem>
#include <QGraphicsEllipseItem>
#include <QKeySequence>
#include <QUndoStack>
#include <QUndoCommand>
#include <QUndoStack>
#include <QGraphicsScene>
#include <QGraphicsItem>
#include <QGraphicsRectItem>
#include <QGraphicsEllipseItem>








// Adds an existing graphics item to the scene.
class AddGraphicsItemCommand : public QUndoCommand
{
public:
    AddGraphicsItemCommand(
        QGraphicsScene *scene,
        QGraphicsItem *item,
        const QString &description
        )
        : scene(scene), item(item)
    {
        setText(description);
    }

    ~AddGraphicsItemCommand() override
    {
        if (item && !item->scene())
            delete item;
    }

    void redo() override
    {
        if (item && !item->scene())
        {
            scene->addItem(item);
            EmbroideryObject::syncFromItem(item);
            scene->clearSelection();
            item->setSelected(true);
        }
    }

    void undo() override
    {
        if (item && item->scene())
        {
            scene->clearSelection();
            scene->removeItem(item);
        }
    }

private:
    QGraphicsScene *scene;
    QGraphicsItem *item;
};


// Removes an existing graphics item from the scene.
class RemoveGraphicsItemCommand : public QUndoCommand
{
public:
    RemoveGraphicsItemCommand(
        QGraphicsScene *scene,
        QGraphicsItem *item,
        const QString &description
        )
        : scene(scene), item(item)
    {
        setText(description);
    }

    ~RemoveGraphicsItemCommand() override
    {
        if (item && !item->scene())
            delete item;
    }

    void redo() override
    {
        if (item && item->scene())
        {
            scene->clearSelection();
            scene->removeItem(item);
        }
    }

    void undo() override
    {
        if (item && !item->scene())
        {
            scene->addItem(item);
            scene->clearSelection();
            item->setSelected(true);
        }
    }

private:
    QGraphicsScene *scene;
    QGraphicsItem *item;
};

class ObjectPropertiesCommand : public QUndoCommand
{
public:
    ObjectPropertiesCommand(
        QGraphicsItem *item,
        const QPointF &oldPosition,
        const QPointF &newPosition,
        const QRectF &oldRect,
        const QRectF &newRect,
        qreal oldRotation,
        qreal newRotation
        )
        : item(item),
        oldPosition(oldPosition),
        newPosition(newPosition),
        oldRect(oldRect),
        newRect(newRect),
        oldRotation(oldRotation),
        newRotation(newRotation)
    {
        setText("Change object properties");
    }

    void undo() override
    {
        applyState(oldPosition, oldRect, oldRotation);
    }

    void redo() override
    {
        applyState(newPosition, newRect, newRotation);
    }

private:
    QGraphicsItem *item;

    QPointF oldPosition;
    QPointF newPosition;

    QRectF oldRect;
    QRectF newRect;

    qreal oldRotation;
    qreal newRotation;

    void applyState(
        const QPointF &position,
        const QRectF &rect,
        qreal rotation
        )
    {
        if (!item)
            return;

        item->setPos(position);
        item->setRotation(rotation);

        if (auto *rectItem =
            dynamic_cast<QGraphicsRectItem *>(item))
        {
            rectItem->setRect(rect);
        }
        else if (auto *ellipseItem =
                 dynamic_cast<QGraphicsEllipseItem *>(item))
        {
            ellipseItem->setRect(rect);
        }

        EmbroideryObject::syncFromItem(item);
    }
};

class GenerateStitchesCommand : public QUndoCommand
{
public:
    GenerateStitchesCommand(
        QGraphicsItem *item,
        const EmbroideryObject &before,
        const EmbroideryObject &after,
        const QString &description
        )
        : item(item), before(before), after(after)
    {
        setText(description);
    }

    void undo() override
    {
        apply(before);
    }

    void redo() override
    {
        apply(after);
    }

private:
    QGraphicsItem *item;
    EmbroideryObject before;
    EmbroideryObject after;

    void apply(const EmbroideryObject &object)
    {
        if (!item)
            return;
        object.storeOn(item);
        StitchEngine::updatePreview(item, object);
    }
};



MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , canvas(nullptr)
    , xInput(nullptr)
    , yInput(nullptr)
    , widthInput(nullptr)
    , heightInput(nullptr)
    , rotationInput(nullptr)
{
    ui->setupUi(this);

    setWindowTitle("Embroidery Studio");
    resize(1400, 850);

    canvas = new DesignCanvas(this);
    setCentralWidget(canvas);

    createPanels();
    createPropertiesPanel();
    createStitchSettingsPanel();

    undoStack = new QUndoStack(this);
    canvas->setUndoStack(undoStack);

    connect(
        undoStack,
        &QUndoStack::indexChanged,
        this,
        [this]()
        {
            updatePropertiesPanel();
            updateStitchSettingsPanel();
            refreshObjectsList();
        }
        );

    createObjectActions();

    connect(canvas->scene(),
            &QGraphicsScene::selectionChanged,
            this, [this]()
            {
                updatePropertiesPanel();
                updateStitchSettingsPanel();
                refreshObjectsList();
            });

    refreshObjectsList();

    QToolBar *drawingToolbar = addToolBar("Drawing Tools");

    QActionGroup *toolGroup = new QActionGroup(this);
    toolGroup->setExclusive(true);

    QAction *selectAction = drawingToolbar->addAction("Select");
    QAction *rectangleAction = drawingToolbar->addAction("Rectangle");
    QAction *ellipseAction = drawingToolbar->addAction("Ellipse");
    drawingToolbar->addSeparator();
    QAction *zoomInAction = drawingToolbar->addAction("Zoom In");
    QAction *zoomOutAction = drawingToolbar->addAction("Zoom Out");
    QAction *resetZoomAction = drawingToolbar->addAction("Reset Zoom");

    selectAction->setCheckable(true);
    rectangleAction->setCheckable(true);
    ellipseAction->setCheckable(true);

    toolGroup->addAction(selectAction);
    toolGroup->addAction(rectangleAction);
    toolGroup->addAction(ellipseAction);

    selectAction->setChecked(true);

    connect(selectAction, &QAction::triggered, this, [this]()
            {
                canvas->setDrawingTool(DesignCanvas::DrawingTool::Select);
            });

    connect(rectangleAction, &QAction::triggered, this, [this]()
            {
                canvas->setDrawingTool(DesignCanvas::DrawingTool::Rectangle);
            });

    connect(ellipseAction, &QAction::triggered, this, [this]()
            {
                canvas->setDrawingTool(DesignCanvas::DrawingTool::Ellipse);
            });

    connect(zoomInAction, &QAction::triggered,
            canvas, &DesignCanvas::zoomIn);

    connect(zoomOutAction, &QAction::triggered,
            canvas, &DesignCanvas::zoomOut);

    connect(resetZoomAction, &QAction::triggered,
            canvas, &DesignCanvas::resetZoom);

    // // Update properties when selection or geometry changes
    // connect(canvas->scene(),
    //         &QGraphicsScene::selectionChanged,
    //         this,
    //         &MainWindow::updatePropertiesPanel);

    // connect(canvas->scene(),
    //         &QGraphicsScene::changed,
    //         this,
    //         [this](const QList<QRectF> &)
    //         {
    //             updatePropertiesPanel();
    //         });

    statusBar()->showMessage("Ready | Embroidery Studio");
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::createPanels()
{
    // Objects panel
    auto *objectsDock = new QDockWidget("Objects", this);

    objectsList = new QListWidget();

    objectsDock->setWidget(objectsList);

    addDockWidget(Qt::RightDockWidgetArea, objectsDock);

    connect(objectsList, &QListWidget::currentRowChanged,
            this, [this](int row)
            {
                if (updatingObjectsList)
                    return;

                QList<QGraphicsItem *> items;

                for (QGraphicsItem *item : canvas->scene()->items())
                {
                    if (item->data(0).isValid())
                        items.append(item);
                }

                if (row >= 0 && row < items.size())
                {
                    canvas->scene()->clearSelection();
                    items[row]->setSelected(true);
                }
            });
}

void MainWindow::createPropertiesPanel()
{
    auto *propertiesDock = new QDockWidget("Properties", this);

    auto *container = new QWidget();
    auto *layout = new QFormLayout(container);

    xInput = new QDoubleSpinBox();
    yInput = new QDoubleSpinBox();
    widthInput = new QDoubleSpinBox();
    heightInput = new QDoubleSpinBox();
    rotationInput = new QDoubleSpinBox();

    xInput->setRange(-100000, 100000);
    yInput->setRange(-100000, 100000);

    widthInput->setRange(1, 100000);
    heightInput->setRange(1, 100000);

    rotationInput->setRange(-3600, 3600);
    rotationInput->setSuffix("°");

    xInput->setSuffix(" px");
    yInput->setSuffix(" px");
    widthInput->setSuffix(" px");
    heightInput->setSuffix(" px");

    layout->addRow("X Position:", xInput);
    layout->addRow("Y Position:", yInput);
    layout->addRow("Width:", widthInput);
    layout->addRow("Height:", heightInput);
    layout->addRow("Rotation:", rotationInput);

    propertiesDock->setWidget(container);

    addDockWidget(Qt::RightDockWidgetArea, propertiesDock);

    connect(xInput, &QDoubleSpinBox::editingFinished,
            this, &MainWindow::applyProperties);

    connect(yInput, &QDoubleSpinBox::editingFinished,
            this, &MainWindow::applyProperties);

    connect(widthInput, &QDoubleSpinBox::editingFinished,
            this, &MainWindow::applyProperties);

    connect(heightInput, &QDoubleSpinBox::editingFinished,
            this, &MainWindow::applyProperties);

    connect(rotationInput, &QDoubleSpinBox::editingFinished,
            this, &MainWindow::applyProperties);

    updatePropertiesPanel();
}

void MainWindow::createStitchSettingsPanel()
{
    auto *settingsDock = new QDockWidget("Stitch Settings", this);
    auto *container = new QWidget();
    auto *layout = new QFormLayout(container);

    runningStitchLengthInput = new QDoubleSpinBox();
    fillStitchLengthInput = new QDoubleSpinBox();
    fillRowSpacingInput = new QDoubleSpinBox();
    threadColorButton = new QPushButton("Choose Thread Color...");

    const auto configureSetting = [](QDoubleSpinBox *input, qreal maximum)
    {
        input->setRange(0.5, maximum);
        input->setDecimals(1);
        input->setSingleStep(0.5);
        input->setValue(4.0);
        input->setSuffix(" units");
    };

    configureSetting(runningStitchLengthInput, 20.0);
    configureSetting(fillStitchLengthInput, 20.0);
    configureSetting(fillRowSpacingInput, 100000.0);

    layout->addRow("Running stitch length:", runningStitchLengthInput);
    layout->addRow("Fill stitch length:", fillStitchLengthInput);
    layout->addRow("Fill row spacing:", fillRowSpacingInput);
    layout->addRow("Thread color:", threadColorButton);
    layout->addRow(new QLabel(
        "Edit a setting to update the selected object's stitches."));

    connect(runningStitchLengthInput,
            &QDoubleSpinBox::editingFinished,
            this, &MainWindow::applyStitchSettings);
    connect(fillStitchLengthInput,
            &QDoubleSpinBox::editingFinished,
            this, &MainWindow::applyStitchSettings);
    connect(fillRowSpacingInput,
            &QDoubleSpinBox::editingFinished,
            this, &MainWindow::applyStitchSettings);
    connect(threadColorButton, &QPushButton::clicked,
            this, &MainWindow::chooseThreadColor);

    settingsDock->setWidget(container);
    addDockWidget(Qt::RightDockWidgetArea, settingsDock);
}

void MainWindow::updateStitchSettingsPanel()
{
    if (!canvas || !runningStitchLengthInput)
        return;

    const QList<QGraphicsItem *> selected =
        canvas->scene()->selectedItems();
    const bool hasSingleSelection = selected.size() == 1;
    threadColorButton->setEnabled(hasSingleSelection);
    if (!hasSingleSelection)
        return;

    const EmbroideryObject object =
        EmbroideryObject::capture(selected.first());
    threadColorButton->setText(object.threadColor.name().toUpper());
    threadColorButton->setStyleSheet(
        QString("QPushButton { background-color: %1; color: %2; }")
            .arg(object.threadColor.name(),
                 object.threadColor.lightness() < 128 ? "white" : "black"));
    if (object.runningStitches.isEmpty() && object.fillStitches.isEmpty())
        return;

    QSignalBlocker blockRunning(runningStitchLengthInput);
    QSignalBlocker blockFillLength(fillStitchLengthInput);
    QSignalBlocker blockFillSpacing(fillRowSpacingInput);
    runningStitchLengthInput->setValue(object.runningStitchLength);
    fillStitchLengthInput->setValue(object.fillStitchLength);
    fillRowSpacingInput->setValue(object.fillRowSpacing);
}

void MainWindow::chooseThreadColor()
{
    const QList<QGraphicsItem *> selected =
        canvas->scene()->selectedItems();
    if (selected.size() != 1)
        return;

    QGraphicsItem *item = selected.first();
    const EmbroideryObject before = EmbroideryObject::capture(item);
    const QColor color = QColorDialog::getColor(
        before.threadColor, this, "Choose Thread Color");
    if (!color.isValid() || color == before.threadColor)
        return;

    EmbroideryObject after = before;
    after.threadColor = color;
    undoStack->push(new GenerateStitchesCommand(
        item, before, after, "Change thread color"));
}

void MainWindow::applyStitchSettings()
{
    const QList<QGraphicsItem *> selected =
        canvas->scene()->selectedItems();
    if (selected.size() != 1)
        return;

    QGraphicsItem *item = selected.first();
    const EmbroideryObject before = EmbroideryObject::capture(item);
    EmbroideryObject after = before;
    after.runningStitchLength = runningStitchLengthInput->value();
    after.fillStitchLength = fillStitchLengthInput->value();
    after.fillRowSpacing = fillRowSpacingInput->value();

    if (qFuzzyCompare(before.runningStitchLength + 1.0,
                      after.runningStitchLength + 1.0) &&
        qFuzzyCompare(before.fillStitchLength + 1.0,
                      after.fillStitchLength + 1.0) &&
        qFuzzyCompare(before.fillRowSpacing + 1.0,
                      after.fillRowSpacing + 1.0))
    {
        return;
    }

    if (after.runningStitches.isEmpty() && after.fillStitches.isEmpty())
        return;

    if (!after.runningStitches.isEmpty())
    {
        after.runningStitches = StitchEngine::generateRunningOutline(
            after, after.runningStitchLength);
    }
    if (!after.fillStitches.isEmpty())
    {
        after.fillStitches = StitchEngine::generateFill(
            after, after.fillRowSpacing, after.fillStitchLength);
    }

    undoStack->push(new GenerateStitchesCommand(
        item, before, after, "Change stitch settings"));
}

void MainWindow::updatePropertiesPanel()
{
    if (!canvas || !xInput)
        return;

    const QList<QGraphicsItem *> selected =
        canvas->scene()->selectedItems();

    const bool hasSelection = (selected.size() == 1);

    xInput->setEnabled(hasSelection);
    yInput->setEnabled(hasSelection);
    widthInput->setEnabled(hasSelection);
    heightInput->setEnabled(hasSelection);
    rotationInput->setEnabled(hasSelection);

    if (!hasSelection)
        return;

    QGraphicsItem *item = selected.first();

    QSignalBlocker blockX(xInput);
    QSignalBlocker blockY(yInput);
    QSignalBlocker blockWidth(widthInput);
    QSignalBlocker blockHeight(heightInput);
    QSignalBlocker blockRotation(rotationInput);

    updatingProperties = true;

    xInput->setValue(item->pos().x());
    yInput->setValue(item->pos().y());
    rotationInput->setValue(item->rotation());

    if (auto *rectItem = qgraphicsitem_cast<QGraphicsRectItem *>(item))
    {
        widthInput->setValue(rectItem->rect().width());
        heightInput->setValue(rectItem->rect().height());
    }
    else if (auto *ellipseItem =
             qgraphicsitem_cast<QGraphicsEllipseItem *>(item))
    {
        widthInput->setValue(ellipseItem->rect().width());
        heightInput->setValue(ellipseItem->rect().height());
    }

    updatingProperties = false;
}

void MainWindow::applyProperties()
{
    if (updatingProperties)
        return;

    QList<QGraphicsItem *> selectedItems =
        canvas->scene()->selectedItems();

    if (selectedItems.size() != 1)
        return;

    QGraphicsItem *item = selectedItems.first();

    QPointF oldPosition = item->pos();
    qreal oldRotation = item->rotation();

    QRectF oldRect;

    if (auto *rectItem =
        dynamic_cast<QGraphicsRectItem *>(item))
    {
        oldRect = rectItem->rect();
    }
    else if (auto *ellipseItem =
             dynamic_cast<QGraphicsEllipseItem *>(item))
    {
        oldRect = ellipseItem->rect();
    }
    else
    {
        return;
    }

    QPointF newPosition(
        xInput->value(),
        yInput->value()
        );

    QRectF newRect(
        0,
        0,
        widthInput->value(),
        heightInput->value()
        );

    qreal newRotation = rotationInput->value();

    // Avoid creating an unnecessary Undo command.
    if (oldPosition == newPosition &&
        oldRect == newRect &&
        qFuzzyCompare(oldRotation + 1.0,
                      newRotation + 1.0))
    {
        return;
    }

    undoStack->push(
        new ObjectPropertiesCommand(
            item,
            oldPosition,
            newPosition,
            oldRect,
            newRect,
            oldRotation,
            newRotation
            )
        );
}


void MainWindow::deleteSelectedObject()
{
    QList<QGraphicsItem *> selectedItems =
        canvas->scene()->selectedItems();

    if (selectedItems.isEmpty())
        return;

    for (QGraphicsItem *item : selectedItems)
    {
        QString objectName = item->data(0).toString();

        undoStack->push(
            new RemoveGraphicsItemCommand(
                canvas->scene(),
                item,
                "Delete " + objectName
                )
            );
    }

    refreshObjectsList();
    updatePropertiesPanel();
}

void MainWindow::duplicateSelectedObject()
{
    QList<QGraphicsItem *> selectedItems =
        canvas->scene()->selectedItems();

    if (selectedItems.isEmpty())
        return;

    for (QGraphicsItem *original : selectedItems)
    {
        QGraphicsItem *copy = nullptr;

        if (auto *rectItem =
            dynamic_cast<QGraphicsRectItem *>(original))
        {
            auto *newRect =
                new QGraphicsRectItem(rectItem->rect());

            newRect->setPen(rectItem->pen());
            newRect->setBrush(Qt::NoBrush);

            copy = newRect;
        }
        else if (auto *ellipseItem =
                 dynamic_cast<QGraphicsEllipseItem *>(original))
        {
            auto *newEllipse =
                new QGraphicsEllipseItem(ellipseItem->rect());

            newEllipse->setPen(ellipseItem->pen());
            newEllipse->setBrush(Qt::NoBrush);

            copy = newEllipse;
        }

        if (!copy)
            continue;

        QString objectName =
            QString("Object %1").arg(canvas->scene()->items().size() + 1);

        copy->setData(0, objectName);
        copy->setPos(original->pos() + QPointF(20, 20));
        copy->setRotation(original->rotation());
        EmbroideryObject copiedObject =
            EmbroideryObject::capture(original);
        copiedObject.id = QUuid::createUuid().toString(
            QUuid::WithoutBraces);
        copiedObject.name = objectName;
        copiedObject.position = copy->pos();
        copiedObject.rotation = copy->rotation();
        copiedObject.storeOn(copy);
        copy->setTransformOriginPoint(
            copy->boundingRect().center()
            );

        copy->setFlag(QGraphicsItem::ItemIsSelectable);
        copy->setFlag(QGraphicsItem::ItemIsMovable);

        undoStack->push(
            new AddGraphicsItemCommand(
                canvas->scene(),
                copy,
                "Duplicate " + objectName
                )
            );
    }

    refreshObjectsList();
    updatePropertiesPanel();
}


void MainWindow::refreshObjectsList()
{
    if (!objectsList)
        return;

    updatingObjectsList = true;

    objectsList->clear();

    QList<QGraphicsItem *> items;

    for (QGraphicsItem *item : canvas->scene()->items())
    {
        if (item->data(0).isValid())
            items.append(item);
    }

    for (QGraphicsItem *item : items)
    {
        objectsList->addItem(item->data(0).toString());
    }

    updatingObjectsList = false;
}


void MainWindow::createObjectActions()
{
    QToolBar *objectToolbar =
        addToolBar("Object Management");

    QAction *deleteAction =
        objectToolbar->addAction("Delete");

    QAction *duplicateAction =
        objectToolbar->addAction("Duplicate");

    QAction *stitchAction =
        objectToolbar->addAction("Generate Running Stitches");

    QAction *fillAction =
        objectToolbar->addAction("Generate Fill Stitches");

    QAction *undoAction =
        objectToolbar->addAction("Undo");

    QAction *redoAction =
        objectToolbar->addAction("Redo");

    deleteAction->setShortcut(QKeySequence::Delete);

    duplicateAction->setShortcut(
        QKeySequence(Qt::CTRL | Qt::Key_D)
        );

    undoAction->setShortcut(QKeySequence::Undo);
    redoAction->setShortcut(QKeySequence::Redo);

    connect(deleteAction, &QAction::triggered,
            this, &MainWindow::deleteSelectedObject);

    connect(duplicateAction, &QAction::triggered,
            this, &MainWindow::duplicateSelectedObject);

    connect(stitchAction, &QAction::triggered,
            this, &MainWindow::generateRunningStitches);

    connect(fillAction, &QAction::triggered,
            this, &MainWindow::generateFillStitches);

    connect(undoAction, &QAction::triggered,
            this, [this]()
            {
                undoStack->undo();
            });

    connect(redoAction, &QAction::triggered,
            this, [this]()
            {
                undoStack->redo();
            });
}

void MainWindow::generateRunningStitches()
{
    const QList<QGraphicsItem *> selectedItems =
        canvas->scene()->selectedItems();

    if (selectedItems.size() != 1)
    {
        statusBar()->showMessage(
            "Select one rectangle or ellipse first.", 4000);
        return;
    }

    QGraphicsItem *item = selectedItems.first();
    const EmbroideryObject before = EmbroideryObject::capture(item);
    EmbroideryObject after = before;
    after.stitchType = EmbroideryObject::StitchType::Running;
    after.runningStitchLength = runningStitchLengthInput->value();
    after.runningStitches = StitchEngine::generateRunningOutline(
        after, after.runningStitchLength);

    if (after.runningStitches.isEmpty())
    {
        statusBar()->showMessage(
            "Could not generate stitches for this object.", 4000);
        return;
    }

    const int stitchCount = after.runningStitches.size();
    undoStack->push(new GenerateStitchesCommand(
        item, before, after, "Generate running stitches"));
    statusBar()->showMessage(
        QString("Generated %1 running stitches.").arg(stitchCount), 4000);
}

void MainWindow::generateFillStitches()
{
    const QList<QGraphicsItem *> selectedItems =
        canvas->scene()->selectedItems();

    if (selectedItems.size() != 1)
    {
        statusBar()->showMessage(
            "Select one rectangle or ellipse first.", 4000);
        return;
    }

    QGraphicsItem *item = selectedItems.first();
    const EmbroideryObject before = EmbroideryObject::capture(item);
    EmbroideryObject after = before;
    after.stitchType = EmbroideryObject::StitchType::Fill;
    after.fillStitchLength = fillStitchLengthInput->value();
    after.fillRowSpacing = fillRowSpacingInput->value();
    after.fillStitches = StitchEngine::generateFill(
        after, after.fillRowSpacing, after.fillStitchLength);

    if (after.fillStitches.isEmpty())
    {
        statusBar()->showMessage(
            "Could not generate fill stitches for this object.", 4000);
        return;
    }

    const int stitchCount = after.fillStitches.size();
    undoStack->push(new GenerateStitchesCommand(
        item, before, after, "Generate fill stitches"));
    statusBar()->showMessage(
        QString("Generated %1 fill stitches.").arg(stitchCount), 4000);
}

