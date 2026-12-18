
#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "designcanvas.h"
#include "embroideryobject.h"
#include "stitchengine.h"
#include "dstexporter.h"
#include "dstreader.h"
#include "expreader.h"
#include "jefreader.h"
#include "pesreader.h"
#include "vp3reader.h"
#include "husreader.h"
#include "wilcomembreader.h"

#include <QDockWidget>
#include <QListWidget>
#include <QLabel>
#include <QStatusBar>
#include <QToolBar>
#include <QAction>
#include <QActionGroup>
#include <QDoubleSpinBox>
#include <QComboBox>
#include <QColorDialog>
#include <QInputDialog>
#include <QLineEdit>
#include <QFileDialog>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QCloseEvent>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QFormLayout>
#include <QVBoxLayout>
#include <QWidget>
#include <QPushButton>
#include <QGraphicsScene>
#include <QGraphicsItem>
#include <QGraphicsRectItem>
#include <QGraphicsEllipseItem>
#include <QGraphicsPathItem>
#include <QGraphicsItemGroup>
#include <QGraphicsView>
#include <QPainterPath>
#include <QMap>
#include <QPen>
#include <cmath>
#include <QSignalBlocker>
#include <QList>
#include <QDialog>
#include <QDialogButtonBox>
#include <QPixmap>
#include <QSet>
#include <QPainterPath>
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








QVector<QColor> dstPreviewPalette()
{
    return {
        QColor(30, 90, 180), QColor(220, 65, 65), QColor(35, 145, 90),
        QColor(150, 75, 180), QColor(225, 145, 25), QColor(30, 155, 165),
        QColor(100, 100, 100), QColor(205, 85, 145)
    };
}

QGraphicsItem *createStitchOnlyItem(const EmbroideryObject &object)
{
    auto *group = new QGraphicsItemGroup();
    group->setHandlesChildEvents(true);
    const QVector<QColor> palette = dstPreviewPalette();
    for (qsizetype layerIndex = 0;
         layerIndex < object.importedStitchLayers.size(); ++layerIndex)
    {
        QPainterPath path;
        for (const QLineF &stitch : object.importedStitchLayers.at(layerIndex))
        {
            path.moveTo(stitch.p1());
            path.lineTo(stitch.p2());
        }
        auto *pathItem = new QGraphicsPathItem(path);
        QPen pen(palette.at(layerIndex % palette.size()));
        pen.setWidthF(1.0);
        pen.setCosmetic(true);
        pathItem->setPen(pen);
        pathItem->setAcceptedMouseButtons(Qt::NoButton);
        group->addToGroup(pathItem);
    }
    group->setFlag(QGraphicsItem::ItemIsSelectable);
    group->setFlag(QGraphicsItem::ItemIsMovable);
    group->setPos(object.position);
    group->setRotation(object.rotation);
    group->setTransformOriginPoint(group->boundingRect().center());
    object.storeOn(group);
    return group;
}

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
    createFileActions();
    createEditActions();
    connect(undoStack, &QUndoStack::cleanChanged,
            this, &MainWindow::updateWindowTitle);
    updateWindowTitle();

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
    QAction *fitDesignAction = drawingToolbar->addAction("Fit Design");
    fitDesignAction->setToolTip("Fit all design objects in the canvas");
    QAction *fitSelectionAction = drawingToolbar->addAction("Fit Selection");
    fitSelectionAction->setToolTip("Fit the selected objects in the canvas");
    drawingToolbar->addSeparator();
    QAction *snapToGridAction = drawingToolbar->addAction("Snap to Grid");
    snapToGridAction->setCheckable(true);
    snapToGridAction->setToolTip(
        "Align new shapes and mouse-dragged objects to the 20-unit grid");
    QAction *showGridAction = drawingToolbar->addAction("Show Grid");
    showGridAction->setCheckable(true);
    showGridAction->setChecked(true);
    showGridAction->setToolTip(
        "Show or hide the canvas grid; snapping works independently");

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

    connect(fitDesignAction, &QAction::triggered,
            canvas, &DesignCanvas::fitDesign);

    connect(fitSelectionAction, &QAction::triggered,
            canvas, &DesignCanvas::fitSelection);

    connect(snapToGridAction, &QAction::toggled,
            canvas, &DesignCanvas::setSnapToGridEnabled);

    connect(showGridAction, &QAction::toggled,
            canvas, &DesignCanvas::setGridVisible);

    auto *coordinateLabel = new QLabel(
        "Canvas X: 0.0   Y: 0.0", this);
    coordinateLabel->setMinimumWidth(190);
    statusBar()->addPermanentWidget(coordinateLabel);
    canvas->setCoordinateChangedCallback(
        [coordinateLabel](const QPointF &position)
        {
            coordinateLabel->setText(
                QString("Canvas X: %1   Y: %2")
                    .arg(position.x(), 0, 'f', 1)
                    .arg(position.y(), 0, 'f', 1));
        });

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

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (confirmDiscardChanges())
        event->accept();
    else
        event->ignore();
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
    satinWidthInput = new QDoubleSpinBox();
    fillStitchLengthInput = new QDoubleSpinBox();
    fillRowSpacingInput = new QDoubleSpinBox();
    fillAngleInput = new QDoubleSpinBox();
    threadColorButton = new QPushButton("Choose Thread Color...");
    stitchTypeInput = new QComboBox();
    stitchSummaryLabel = new QLabel();
    stitchSummaryLabel->setWordWrap(true);
    stitchTypeInput->addItem(
        "Unassigned", static_cast<int>(EmbroideryObject::StitchType::Unassigned));
    stitchTypeInput->addItem(
        "Running", static_cast<int>(EmbroideryObject::StitchType::Running));
    stitchTypeInput->addItem(
        "Fill", static_cast<int>(EmbroideryObject::StitchType::Fill));
    stitchTypeInput->addItem(
        "Satin", static_cast<int>(EmbroideryObject::StitchType::Satin));

    const auto configureSetting = [](QDoubleSpinBox *input, qreal maximum)
    {
        input->setRange(0.5, maximum);
        input->setDecimals(1);
        input->setSingleStep(0.5);
        input->setValue(4.0);
        input->setSuffix(" units");
    };

    configureSetting(runningStitchLengthInput, 20.0);
    configureSetting(satinWidthInput, 20.0);
    configureSetting(fillStitchLengthInput, 20.0);
    configureSetting(fillRowSpacingInput, 100000.0);
    fillAngleInput->setRange(0.0, 180.0);
    fillAngleInput->setDecimals(1);
    fillAngleInput->setSingleStep(5.0);
    fillAngleInput->setSuffix("°");

    layout->addRow("Running/Satin spacing:", runningStitchLengthInput);
    layout->addRow("Satin width:", satinWidthInput);
    layout->addRow("Fill stitch length:", fillStitchLengthInput);
    layout->addRow("Fill row spacing:", fillRowSpacingInput);
    layout->addRow("Fill angle:", fillAngleInput);
    layout->addRow("Stitch type:", stitchTypeInput);
    layout->addRow("Thread color:", threadColorButton);
    layout->addRow(new QLabel(
        "Changing type updates its stitch preview. Stitch previews "
        "can coexist."));
    layout->addRow("Stitch count:", stitchSummaryLabel);

    connect(runningStitchLengthInput,
            &QDoubleSpinBox::editingFinished,
            this, &MainWindow::applyStitchSettings);
    connect(satinWidthInput, &QDoubleSpinBox::editingFinished,
            this, &MainWindow::applyStitchSettings);
    connect(fillStitchLengthInput,
            &QDoubleSpinBox::editingFinished,
            this, &MainWindow::applyStitchSettings);
    connect(fillRowSpacingInput,
            &QDoubleSpinBox::editingFinished,
            this, &MainWindow::applyStitchSettings);
    connect(fillAngleInput, &QDoubleSpinBox::editingFinished,
            this, &MainWindow::applyStitchSettings);
    connect(threadColorButton, &QPushButton::clicked,
            this, &MainWindow::chooseThreadColor);
    connect(stitchTypeInput,
            QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::applyStitchType);

    settingsDock->setWidget(container);
    addDockWidget(Qt::RightDockWidgetArea, settingsDock);
    updateStitchSettingsPanel();
}

void MainWindow::updateStitchSettingsPanel()
{
    if (!canvas || !runningStitchLengthInput)
        return;

    const QList<QGraphicsItem *> selected =
        canvas->scene()->selectedItems();
    qint64 designTotal = 0;
    int objectCount = 0;
    EmbroideryObject selectedObject;
    bool hasSingleSelection = selected.size() == 1;
    if (hasSingleSelection)
        selectedObject = EmbroideryObject::capture(selected.first());

    for (QGraphicsItem *item : canvas->scene()->items())
    {
        if (!item->data(0).isValid())
            continue;

        const EmbroideryObject object = EmbroideryObject::capture(item);
        designTotal += object.runningStitches.size();
        designTotal += object.satinStitches.size();
        designTotal += object.fillStitches.size();
        for (const QVector<QLineF> &layer : object.importedStitchLayers)
            designTotal += layer.size();
        ++objectCount;
    }

    if (hasSingleSelection)
    {
        qint64 importedCount = 0;
        for (const QVector<QLineF> &layer : selectedObject.importedStitchLayers)
            importedCount += layer.size();
        const qint64 objectTotal =
            qint64(selectedObject.runningStitches.size()) +
            selectedObject.satinStitches.size() +
            selectedObject.fillStitches.size() + importedCount;
        if (selectedObject.shapeType ==
            EmbroideryObject::ShapeType::StitchOnly)
        {
            stitchSummaryLabel->setText(
                QString("Imported stitch-only object: %1 stitches\n"
                        "Design total: %2 stitches across %3 objects")
                    .arg(importedCount).arg(designTotal).arg(objectCount));
        }
        else
        {
            stitchSummaryLabel->setText(
                QString("Selected: Running %1, Satin %2, Fill %3, Total %4\n"
                        "Design total: %5 stitches across %6 objects")
                    .arg(selectedObject.runningStitches.size())
                    .arg(selectedObject.satinStitches.size())
                    .arg(selectedObject.fillStitches.size())
                    .arg(objectTotal)
                    .arg(designTotal)
                    .arg(objectCount));
        }
    }
    else
    {
        stitchSummaryLabel->setText(
            QString("Design total: %1 stitches across %2 objects\n"
                    "Select one object to see its stitch counts.")
                .arg(designTotal)
                .arg(objectCount));
    }

    const bool canRedigitize = hasSingleSelection &&
        selectedObject.shapeType != EmbroideryObject::ShapeType::StitchOnly;
    threadColorButton->setEnabled(canRedigitize);
    stitchTypeInput->setEnabled(canRedigitize);
    runningStitchLengthInput->setEnabled(canRedigitize);
    satinWidthInput->setEnabled(canRedigitize);
    fillStitchLengthInput->setEnabled(canRedigitize);
    fillRowSpacingInput->setEnabled(canRedigitize);
    fillAngleInput->setEnabled(canRedigitize);
    if (!hasSingleSelection)
        return;

    const EmbroideryObject &object = selectedObject;
    const QSignalBlocker blockStitchType(stitchTypeInput);
    const int stitchTypeIndex = stitchTypeInput->findData(
        static_cast<int>(object.stitchType));
    stitchTypeInput->setCurrentIndex(stitchTypeIndex);
    threadColorButton->setText(object.threadColor.name().toUpper());
    threadColorButton->setStyleSheet(
        QString("QPushButton { background-color: %1; color: %2; }")
            .arg(object.threadColor.name(),
                 object.threadColor.lightness() < 128 ? "white" : "black"));
    QSignalBlocker blockRunning(runningStitchLengthInput);
    QSignalBlocker blockSatinWidth(satinWidthInput);
    QSignalBlocker blockFillLength(fillStitchLengthInput);
    QSignalBlocker blockFillSpacing(fillRowSpacingInput);
    QSignalBlocker blockFillAngle(fillAngleInput);
    runningStitchLengthInput->setValue(object.runningStitchLength);
    satinWidthInput->setValue(object.satinWidth);
    fillStitchLengthInput->setValue(object.fillStitchLength);
    fillRowSpacingInput->setValue(object.fillRowSpacing);
    fillAngleInput->setValue(object.fillAngleDegrees);
}

void MainWindow::chooseThreadColor()
{
    const QList<QGraphicsItem *> selected =
        canvas->scene()->selectedItems();
    if (selected.size() != 1)
        return;

    QGraphicsItem *item = selected.first();
    const EmbroideryObject before = EmbroideryObject::capture(item);
    if (before.shapeType == EmbroideryObject::ShapeType::StitchOnly)
        return;
    const QColor color = QColorDialog::getColor(
        before.threadColor, this, "Choose Thread Color");
    if (!color.isValid() || color == before.threadColor)
        return;

    EmbroideryObject after = before;
    after.threadColor = color;
    undoStack->push(new GenerateStitchesCommand(
        item, before, after, "Change thread color"));
}

void MainWindow::applyStitchType(int index)
{
    if (index < 0)
        return;

    const QList<QGraphicsItem *> selected =
        canvas->scene()->selectedItems();
    if (selected.size() != 1)
        return;

    QGraphicsItem *item = selected.first();
    const EmbroideryObject before = EmbroideryObject::capture(item);
    if (before.shapeType == EmbroideryObject::ShapeType::StitchOnly)
        return;
    const auto stitchType = static_cast<EmbroideryObject::StitchType>(
        stitchTypeInput->itemData(index).toInt());
    if (before.stitchType == stitchType)
        return;

    EmbroideryObject after = before;
    after.stitchType = stitchType;

    switch (stitchType)
    {
    case EmbroideryObject::StitchType::Running:
        after.runningStitches = StitchEngine::generateRunningOutline(
            after, after.runningStitchLength);
        break;
    case EmbroideryObject::StitchType::Fill:
        after.fillStitches = StitchEngine::generateFill(
            after, after.fillRowSpacing, after.fillStitchLength,
            after.fillAngleDegrees);
        break;
    case EmbroideryObject::StitchType::Satin:
        after.satinWidth = satinWidthInput->value();
        after.satinStitches = StitchEngine::generateSatinOutline(
            after, after.runningStitchLength, after.satinWidth);
        break;
    case EmbroideryObject::StitchType::Unassigned:
        after.runningStitches.clear();
        after.satinStitches.clear();
        after.fillStitches.clear();
        break;
    }

    undoStack->push(new GenerateStitchesCommand(
        item, before, after, "Change stitch type"));
}

void MainWindow::applyStitchSettings()
{
    const QList<QGraphicsItem *> selected =
        canvas->scene()->selectedItems();
    if (selected.size() != 1)
        return;

    QGraphicsItem *item = selected.first();
    const EmbroideryObject before = EmbroideryObject::capture(item);
    if (before.shapeType == EmbroideryObject::ShapeType::StitchOnly)
        return;
    EmbroideryObject after = before;
    after.runningStitchLength = runningStitchLengthInput->value();
    after.satinWidth = satinWidthInput->value();
    after.fillStitchLength = fillStitchLengthInput->value();
    after.fillRowSpacing = fillRowSpacingInput->value();
    after.fillAngleDegrees = fillAngleInput->value();

    if (qFuzzyCompare(before.runningStitchLength + 1.0,
                      after.runningStitchLength + 1.0) &&
        qFuzzyCompare(before.satinWidth + 1.0,
                      after.satinWidth + 1.0) &&
        qFuzzyCompare(before.fillStitchLength + 1.0,
                      after.fillStitchLength + 1.0) &&
        qFuzzyCompare(before.fillRowSpacing + 1.0,
                      after.fillRowSpacing + 1.0) &&
        qFuzzyCompare(before.fillAngleDegrees + 1.0,
                      after.fillAngleDegrees + 1.0))
    {
        return;
    }

    if (after.runningStitches.isEmpty() && after.satinStitches.isEmpty() &&
        after.fillStitches.isEmpty())
        return;

    if (!after.runningStitches.isEmpty())
    {
        after.runningStitches = StitchEngine::generateRunningOutline(
            after, after.runningStitchLength);
    }
    if (!after.satinStitches.isEmpty())
    {
        after.satinStitches = StitchEngine::generateSatinOutline(
            after, after.runningStitchLength, after.satinWidth);
    }
    if (!after.fillStitches.isEmpty())
    {
        after.fillStitches = StitchEngine::generateFill(
            after, after.fillRowSpacing, after.fillStitchLength,
            after.fillAngleDegrees);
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
    const EmbroideryObject selectedObject = EmbroideryObject::capture(item);
    const bool isStitchOnly = selectedObject.shapeType ==
        EmbroideryObject::ShapeType::StitchOnly;
    xInput->setEnabled(!isStitchOnly);
    yInput->setEnabled(!isStitchOnly);
    widthInput->setEnabled(!isStitchOnly);
    heightInput->setEnabled(!isStitchOnly);
    rotationInput->setEnabled(!isStitchOnly);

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
    else if (isStitchOnly)
    {
        widthInput->setValue(selectedObject.size.width());
        heightInput->setValue(selectedObject.size.height());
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
        EmbroideryObject copiedObject =
            EmbroideryObject::capture(original);
        QString objectName = QString("Object %1")
            .arg(canvas->scene()->items().size() + 1);
        copiedObject.id = QUuid::createUuid().toString(
            QUuid::WithoutBraces);
        copiedObject.name = objectName;
        copiedObject.position = original->pos() + QPointF(20, 20);
        copiedObject.rotation = original->rotation();

        QGraphicsItem *copy = nullptr;
        if (copiedObject.shapeType ==
            EmbroideryObject::ShapeType::StitchOnly)
        {
            copy = createStitchOnlyItem(copiedObject);
        }
        else if (auto *rectItem =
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

        copy->setData(0, objectName);
        copy->setPos(copiedObject.position);
        copy->setRotation(copiedObject.rotation);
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

void MainWindow::renameSelectedObject()
{
    const QList<QGraphicsItem *> selectedItems =
        canvas->scene()->selectedItems();
    if (selectedItems.size() != 1)
    {
        statusBar()->showMessage("Select one object to rename.", 3000);
        return;
    }

    QGraphicsItem *item = selectedItems.first();
    const EmbroideryObject before = EmbroideryObject::capture(item);
    bool accepted = false;
    const QString newName = QInputDialog::getText(
        this, "Rename Object", "Object name:", QLineEdit::Normal,
        before.name, &accepted).trimmed();
    if (!accepted || newName.isEmpty() || newName == before.name)
        return;

    EmbroideryObject after = before;
    after.name = newName;
    undoStack->push(new GenerateStitchesCommand(
        item, before, after, "Rename object"));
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

    QAction *renameAction =
        objectToolbar->addAction("Rename");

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
    renameAction->setShortcut(QKeySequence(Qt::Key_F2));

    undoAction->setShortcut(QKeySequence::Undo);
    redoAction->setShortcut(QKeySequence::Redo);

    connect(deleteAction, &QAction::triggered,
            this, &MainWindow::deleteSelectedObject);

    connect(duplicateAction, &QAction::triggered,
            this, &MainWindow::duplicateSelectedObject);

    connect(renameAction, &QAction::triggered,
            this, &MainWindow::renameSelectedObject);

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

void MainWindow::createFileActions()
{
    QMenu *fileMenu = menuBar()->addMenu("File");
    QAction *newAction = fileMenu->addAction("New Design");
    QAction *openAction = fileMenu->addAction("Open Design...");
    QAction *saveAction = fileMenu->addAction("Save Design");
    QAction *saveAsAction = fileMenu->addAction("Save Design As...");
    fileMenu->addSeparator();
    QAction *exportDstAction = fileMenu->addAction("Export Tajima DST...");

    newAction->setShortcut(QKeySequence::New);
    openAction->setShortcut(QKeySequence::Open);
    saveAction->setShortcut(QKeySequence::Save);
    saveAsAction->setShortcut(QKeySequence::SaveAs);

    connect(newAction, &QAction::triggered,
            this, &MainWindow::newDesign);
    connect(openAction, &QAction::triggered,
            this, &MainWindow::openDesign);
    connect(saveAction, &QAction::triggered,
            this, &MainWindow::saveDesign);
    connect(saveAsAction, &QAction::triggered,
            this, &MainWindow::saveDesignAs);
    connect(exportDstAction, &QAction::triggered,
            this, &MainWindow::exportDst);
}

void MainWindow::createEditActions()
{
    QMenu *editMenu = menuBar()->addMenu("Edit");
    auto *selectAllAction = new QAction("Select All", canvas);
    selectAllAction->setShortcut(QKeySequence::SelectAll);
    selectAllAction->setShortcutContext(Qt::WidgetShortcut);
    canvas->addAction(selectAllAction);
    editMenu->addAction(selectAllAction);
    connect(selectAllAction, &QAction::triggered,
            canvas, &DesignCanvas::selectAllObjects);

    editMenu->addSeparator();
    auto *deselectAllAction = new QAction("Deselect All", canvas);
    deselectAllAction->setShortcut(QKeySequence(Qt::Key_Escape));
    deselectAllAction->setShortcutContext(Qt::WidgetShortcut);
    canvas->addAction(deselectAllAction);
    editMenu->addAction(deselectAllAction);
    connect(deselectAllAction, &QAction::triggered,
            canvas, &DesignCanvas::deselectAllObjects);

    editMenu->addSeparator();
    QAction *alignHorizontalAction =
        editMenu->addAction("Align Horizontal Centers");
    QAction *alignVerticalAction =
        editMenu->addAction("Align Vertical Centers");
    QAction *alignLeftAction = editMenu->addAction("Align Left");
    QAction *alignRightAction = editMenu->addAction("Align Right");
    QAction *alignTopAction = editMenu->addAction("Align Top");
    QAction *alignBottomAction = editMenu->addAction("Align Bottom");
    editMenu->addSeparator();
    QAction *distributeHorizontalAction =
        editMenu->addAction("Distribute Horizontally");
    QAction *distributeVerticalAction =
        editMenu->addAction("Distribute Vertically");
    connect(alignHorizontalAction, &QAction::triggered,
            canvas, &DesignCanvas::alignSelectedHorizontally);
    connect(alignVerticalAction, &QAction::triggered,
            canvas, &DesignCanvas::alignSelectedVertically);
    connect(alignLeftAction, &QAction::triggered,
            canvas, &DesignCanvas::alignSelectedLeft);
    connect(alignRightAction, &QAction::triggered,
            canvas, &DesignCanvas::alignSelectedRight);
    connect(alignTopAction, &QAction::triggered,
            canvas, &DesignCanvas::alignSelectedTop);
    connect(alignBottomAction, &QAction::triggered,
            canvas, &DesignCanvas::alignSelectedBottom);
    connect(distributeHorizontalAction, &QAction::triggered,
            canvas, &DesignCanvas::distributeSelectedHorizontally);
    connect(distributeVerticalAction, &QAction::triggered,
            canvas, &DesignCanvas::distributeSelectedVertically);
}

void MainWindow::updateWindowTitle()
{
    QString title = "Embroidery Studio";
    if (!currentFilePath.isEmpty())
        title += " - " + QFileInfo(currentFilePath).fileName();
    if (undoStack && !undoStack->isClean())
        title += " *";
    setWindowTitle(title);
}

bool MainWindow::saveDesignToPath(const QString &path)
{
    QJsonArray objects;
    for (QGraphicsItem *item : canvas->scene()->items())
    {
        if (item->data(0).isValid())
            objects.append(EmbroideryObject::capture(item).toJson());
    }

    const QJsonObject documentObject{
        {"format", "EmbroideryStudioDesign"},
        {"version", 1},
        {"objects", objects}
    };
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly))
    {
        QMessageBox::warning(this, "Save Design", file.errorString());
        return false;
    }

    const QByteArray data =
        QJsonDocument(documentObject).toJson(QJsonDocument::Indented);
    if (file.write(data) != data.size() || !file.commit())
    {
        QMessageBox::warning(this, "Save Design", file.errorString());
        return false;
    }

    currentFilePath = path;
    undoStack->setClean();
    updateWindowTitle();
    statusBar()->showMessage("Design saved.", 3000);
    return true;
}

void MainWindow::saveDesign()
{
    if (!currentFilePath.isEmpty() &&
        QFileInfo(currentFilePath).suffix().compare(
            "EMB", Qt::CaseInsensitive) == 0)
    {
        saveDesignToPath(currentFilePath);
        return;
    }
    saveDesignAs();
}

void MainWindow::saveDesignAs()
{
    QString path = QFileDialog::getSaveFileName(
        this, "Save Design", currentFilePath,
        "Embroidery Studio Project (*.EMB)");
    if (path.isEmpty())
        return;
    const QFileInfo selectedFile(path);
    const QString baseName = selectedFile.completeBaseName();
    path = selectedFile.dir().filePath(baseName + ".EMB");
    saveDesignToPath(path);
}

void MainWindow::newDesign()
{
    if (!confirmDiscardChanges())
        return;

    undoStack->clear();
    canvas->scene()->clear();
    currentFilePath.clear();
    undoStack->setClean();
    updateWindowTitle();
    updatePropertiesPanel();
    updateStitchSettingsPanel();
    refreshObjectsList();
    statusBar()->showMessage("New design started.", 3000);
}

bool MainWindow::confirmDiscardChanges()
{
    if (!undoStack || undoStack->isClean())
        return true;

    const QMessageBox::StandardButton choice = QMessageBox::warning(
        this, "Unsaved Design",
        "This design has unsaved changes. Save before continuing?",
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel,
        QMessageBox::Save);
    if (choice == QMessageBox::Save)
    {
        saveDesign();
        return undoStack->isClean();
    }
    return choice == QMessageBox::Discard;
}

void MainWindow::openDesign()
{
    const QString path = QFileDialog::getOpenFileName(
        this, "Open Design", currentFilePath,
        "Embroidery Studio Project (*.EMB);;"
        "Legacy EmbroideryStudio Projects (*.embdesign);;"
        "Tajima DST Stitch File (*.dst);;"
        "Melco EXP Stitch File (*.exp);;"
        "Janome JEF Stitch File (*.jef);;"
        "Brother PES Stitch File (*.pes);;"
        "Brother PEC Stitch File (*.pec);;"
        "Husqvarna/Viking VP3 Stitch File (*.vp3);;"
        "Husqvarna HUS Stitch File (*.hus)");
    if (path.isEmpty())
        return;

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
    {
        QMessageBox::warning(this, "Open Design", file.errorString());
        return;
    }

    const QByteArray fileData = file.readAll();
    const QString extension = QFileInfo(path).suffix();
    if (extension.compare("dst", Qt::CaseInsensitive) == 0 ||
        extension.compare("exp", Qt::CaseInsensitive) == 0 ||
        extension.compare("jef", Qt::CaseInsensitive) == 0 ||
        extension.compare("pes", Qt::CaseInsensitive) == 0 ||
        extension.compare("pec", Qt::CaseInsensitive) == 0 ||
        extension.compare("vp3", Qt::CaseInsensitive) == 0 ||
        extension.compare("hus", Qt::CaseInsensitive) == 0)
    {
        file.close();
        DstDocument dst;
        QString errorMessage;
        bool opened = false;
        if (extension.compare("dst", Qt::CaseInsensitive) == 0)
            opened = DstReader::read(path, &dst, &errorMessage);
        else if (extension.compare("exp", Qt::CaseInsensitive) == 0)
            opened = ExpReader::read(path, &dst, &errorMessage);
        else if (extension.compare("jef", Qt::CaseInsensitive) == 0)
            opened = JefReader::read(path, &dst, &errorMessage);
        else if (extension.compare("vp3", Qt::CaseInsensitive) == 0)
            opened = Vp3Reader::read(path, &dst, &errorMessage);
        else if (extension.compare("hus", Qt::CaseInsensitive) == 0)
            opened = HusReader::read(path, &dst, &errorMessage);
        else
            opened = PesReader::read(path, &dst, &errorMessage);
        if (!opened)
        {
            QMessageBox::warning(this, "Open Stitch File", errorMessage);
            return;
        }
        if (dst.stitches.isEmpty())
        {
            QMessageBox::warning(this, "Open Stitch File",
                "This file contains no stitch movements.");
            return;
        }
        if (!confirmDiscardChanges())
            return;

        QRectF bounds(dst.stitches.first().p1(), dst.stitches.first().p2());
        for (const QLineF &stitch : dst.stitches)
        {
            bounds |= QRectF(stitch.p1(), stitch.p2()).normalized();
        }
        const QPointF center = bounds.center();
        EmbroideryObject imported;
        imported.name = QFileInfo(path).completeBaseName();
        imported.shapeType = EmbroideryObject::ShapeType::StitchOnly;
        imported.size = QSizeF(qMax<qreal>(1.0, bounds.width()),
                               qMax<qreal>(1.0, bounds.height()));
        imported.importedStitchLayers.resize(dst.colorChanges + 1);
        for (qsizetype i = 0; i < dst.stitches.size(); ++i)
        {
            const QLineF &stitch = dst.stitches.at(i);
            const QLineF localStitch(
                stitch.p1() - center, stitch.p2() - center);
            imported.importedStitchLayers[dst.stitchColors.at(i)]
                .append(localStitch);
        }

        undoStack->clear();
        canvas->scene()->clear();
        canvas->scene()->addItem(createStitchOnlyItem(imported));
        undoStack->setClean();
        currentFilePath = path;
        updateWindowTitle();
        updatePropertiesPanel();
        updateStitchSettingsPanel();
        refreshObjectsList();
        statusBar()->showMessage(
            QString("Opened %1 stitches with %2 color-change stops. "
                    "Imported as stitch-only data.")
                .arg(dst.stitchCount).arg(dst.colorChanges),
            8000);

        return;
    }

    static const QByteArray wilcomContainerSignature =
        QByteArray::fromHex("D0CF11E0A1B11AE1");
    if (fileData.startsWith(wilcomContainerSignature))
    {
        file.close();
        QString errorMessage;
        const QImage preview = WilcomEmbReader::loadPreview(path, &errorMessage);
        if (preview.isNull())
        {
            QMessageBox::warning(this, "Open Wilcom EMB Preview",
                "This is a native Wilcom EMB file, but its preview could not "
                "be read. The design has not been changed.\n\n" + errorMessage);
            return;
        }

        QDialog previewDialog(this);
        previewDialog.setWindowTitle("Wilcom EMB Preview — Read Only");
        auto *layout = new QVBoxLayout(&previewDialog);
        auto *notice = new QLabel(
            "Preview only. Editable objects and stitch data are not imported.",
            &previewDialog);
        auto *imageLabel = new QLabel(&previewDialog);
        imageLabel->setAlignment(Qt::AlignCenter);
        imageLabel->setMinimumSize(320, 240);
        imageLabel->setPixmap(QPixmap::fromImage(preview).scaled(
            640, 640, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close,
                                             &previewDialog);
        connect(buttons, &QDialogButtonBox::rejected,
                &previewDialog, &QDialog::reject);
        layout->addWidget(notice);
        layout->addWidget(imageLabel, 1);
        layout->addWidget(buttons);
        previewDialog.resize(700, 720);
        previewDialog.exec();
        return;
    }

    QJsonParseError parseError;
    const QJsonDocument document =
        QJsonDocument::fromJson(fileData, &parseError);
    if (parseError.error != QJsonParseError::NoError ||
        !document.isObject())
    {
        QMessageBox::warning(this, "Open Design",
            "This file is not a valid Embroidery Studio design.");
        return;
    }

    const QJsonObject root = document.object();
    const QJsonArray objectArray = root.value("objects").toArray();
    if (root.value("format").toString() != "EmbroideryStudioDesign" ||
        root.value("version").toInt() != 1 ||
        !root.value("objects").isArray())
    {
        QMessageBox::warning(this, "Open Design",
            "This design file uses an unsupported format or version.");
        return;
    }

    QVector<EmbroideryObject> objects;
    objects.reserve(objectArray.size());
    for (const QJsonValue &value : objectArray)
    {
        if (!value.isObject())
        {
            QMessageBox::warning(this, "Open Design",
                "The design contains an invalid object.");
            return;
        }

        const QJsonObject json = value.toObject();
        const QString shapeType = json.value("shapeType").toString();
        const qreal width = json.value("width").toDouble(-1.0);
        const qreal height = json.value("height").toDouble(-1.0);
        if ((shapeType != "rectangle" && shapeType != "ellipse" &&
             shapeType != "stitchOnly") ||
            !std::isfinite(width) || !std::isfinite(height) ||
            width <= 0.0 || height <= 0.0)
        {
            QMessageBox::warning(this, "Open Design",
                "The design contains a shape with invalid size or type.");
            return;
        }

        EmbroideryObject object = EmbroideryObject::fromJson(json);
        if (object.shapeType == EmbroideryObject::ShapeType::StitchOnly &&
            object.importedStitchLayers.isEmpty())
        {
            QMessageBox::warning(this, "Open Design",
                "The imported stitch-only object contains no stitch layers.");
            return;
        }
        if (object.name.isEmpty())
            object.name = QString("Object %1").arg(objects.size() + 1);
        objects.append(object);
    }

    if (!confirmDiscardChanges())
        return;

    undoStack->clear();
    canvas->scene()->clear();
    for (const EmbroideryObject &object : objects)
    {
        QGraphicsItem *item = nullptr;
        if (object.shapeType == EmbroideryObject::ShapeType::StitchOnly)
        {
            item = createStitchOnlyItem(object);
        }
        else
        {
            const QRectF bounds(0.0, 0.0,
                                object.size.width(), object.size.height());
            QPen outline(object.outlineColor);
            outline.setWidthF(object.outlineWidth);

            if (object.shapeType == EmbroideryObject::ShapeType::Rectangle)
            {
                auto *rectangle = new QGraphicsRectItem(bounds);
                rectangle->setPen(outline);
                rectangle->setBrush(Qt::NoBrush);
                item = rectangle;
            }
            else
            {
                auto *ellipse = new QGraphicsEllipseItem(bounds);
                ellipse->setPen(outline);
                ellipse->setBrush(Qt::NoBrush);
                item = ellipse;
            }

            item->setPos(object.position);
            item->setRotation(object.rotation);
            item->setTransformOriginPoint(item->boundingRect().center());
            item->setFlag(QGraphicsItem::ItemIsSelectable);
            item->setFlag(QGraphicsItem::ItemIsMovable);
            object.storeOn(item);
            StitchEngine::updatePreview(item, object);
        }
        canvas->scene()->addItem(item);
    }

    undoStack->setClean();
    currentFilePath = path;
    updateWindowTitle();
    updatePropertiesPanel();
    updateStitchSettingsPanel();
    refreshObjectsList();
    statusBar()->showMessage("Design opened.", 3000);
}

void MainWindow::exportDst()
{
    QString path = QFileDialog::getSaveFileName(
        this, "Export Tajima DST", currentFilePath,
        "Tajima Stitch File (*.dst)");
    if (path.isEmpty())
        return;
    if (QFileInfo(path).suffix().isEmpty())
        path += ".dst";

    QVector<EmbroideryObject> objects;
    for (QGraphicsItem *item : canvas->scene()->items(Qt::AscendingOrder))
    {
        if (item->data(0).isValid())
            objects.append(EmbroideryObject::capture(item));
    }

    qint64 stitchCount = 0;
    int colorChangeCount = 0;
    QString errorMessage;
    const QString designName = QFileInfo(path).completeBaseName();
    if (!DstExporter::write(path, designName, objects,
                            &stitchCount, &colorChangeCount, &errorMessage))
    {
        QMessageBox::warning(this, "DST Export", errorMessage);
        return;
    }

    statusBar()->showMessage(
        QString("Exported %1 stitches with %2 color changes. "
                "Review the DST preview; assign thread colors on the machine.")
            .arg(stitchCount)
            .arg(colorChangeCount),
        8000);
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
    if (before.shapeType == EmbroideryObject::ShapeType::StitchOnly)
    {
        statusBar()->showMessage(
            "Imported stitch-only data cannot be digitized as a shape.", 4000);
        return;
    }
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
    if (before.shapeType == EmbroideryObject::ShapeType::StitchOnly)
    {
        statusBar()->showMessage(
            "Imported stitch-only data cannot be digitized as a shape.", 4000);
        return;
    }
    EmbroideryObject after = before;
    after.stitchType = EmbroideryObject::StitchType::Fill;
    after.fillStitchLength = fillStitchLengthInput->value();
    after.fillRowSpacing = fillRowSpacingInput->value();
    after.fillAngleDegrees = fillAngleInput->value();
    after.fillStitches = StitchEngine::generateFill(
        after, after.fillRowSpacing, after.fillStitchLength,
        after.fillAngleDegrees);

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

