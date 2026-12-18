
#include "designcanvas.h"
#include "embroideryobject.h"

#include <QGraphicsScene>
#include <QGraphicsRectItem>
#include <QGraphicsEllipseItem>
#include <QMouseEvent>
#include <QKeyEvent>
#include <QWheelEvent>
#include <QPainter>
#include <QPen>
#include <QBrush>
#include <QGraphicsItem>
#include <QScrollBar>
#include <QList>
#include <QUndoStack>
#include <QUndoCommand>
#include <QString>
#include <algorithm>
#include <cmath>
#include <utility>

namespace
{
constexpr qreal CanvasGridSize = 20.0;

QPointF snappedPoint(const QPointF &point)
{
    return QPointF(std::round(point.x() / CanvasGridSize) * CanvasGridSize,
                   std::round(point.y() / CanvasGridSize) * CanvasGridSize);
}
}

class MoveItemsCommand : public QUndoCommand
{
public:
    MoveItemsCommand(const QList<QGraphicsItem *> &items,
                     const QList<QPointF> &oldPositions,
                     const QList<QPointF> &newPositions)
        : items(items), oldPositions(oldPositions), newPositions(newPositions)
    {
        setText(items.size() == 1 ? "Move object" : "Move objects");
    }

    void undo() override
    {
        applyPositions(oldPositions);
    }

    void redo() override
    {
        applyPositions(newPositions);
    }

private:
    QList<QGraphicsItem *> items;
    QList<QPointF> oldPositions;
    QList<QPointF> newPositions;

    void applyPositions(const QList<QPointF> &positions)
    {
        for (int i = 0; i < items.size() && i < positions.size(); ++i)
        {
            if (items[i] && items[i]->scene())
            {
                items[i]->setPos(positions[i]);
                EmbroideryObject::syncFromItem(items[i]);
            }
        }
    }
};

// Command for adding a new embroidery design object
class AddObjectCommand : public QUndoCommand
{
public:
    AddObjectCommand(
        QGraphicsScene *scene,
        QGraphicsItem *item,
        const QPointF &position,
        const QString &name
        )
        : scene(scene),
        item(item),
        position(position)
    {
        setText("Draw " + name);
        item->setData(0, name);
        item->setPos(position);
        item->setFlag(QGraphicsItem::ItemIsSelectable);
        item->setFlag(QGraphicsItem::ItemIsMovable);
        item->setTransformOriginPoint(
            item->boundingRect().center()
            );
        EmbroideryObject::capture(item).storeOn(item);
    }

    ~AddObjectCommand() override
    {
        // Delete the item only if it is not owned by a scene.
        if (item && !item->scene())
            delete item;
    }

    void undo() override
    {
        if (item && item->scene())
        {
            item->scene()->clearSelection();
            scene->removeItem(item);
        }
    }

    void redo() override
    {
        if (!item->scene())
        {
            scene->addItem(item);
            item->setPos(position);
            EmbroideryObject::syncFromItem(item);
            scene->clearSelection();
            item->setSelected(true);
        }
    }

private:
    QGraphicsScene *scene;
    QGraphicsItem *item;
    QPointF position;
};


DesignCanvas::DesignCanvas(QWidget *parent)
    : QGraphicsView(parent)
{
    auto *graphicsScene = new QGraphicsScene(this);

    graphicsScene->setSceneRect(-500, -350, 1000, 700);

    setScene(graphicsScene);

    setRenderHint(QPainter::Antialiasing);
    setBackgroundBrush(Qt::white);
    setFocusPolicy(Qt::StrongFocus);
    viewport()->setMouseTracking(true);

    setDragMode(QGraphicsView::RubberBandDrag);

    setTransformationAnchor(
        QGraphicsView::AnchorUnderMouse
        );
}


void DesignCanvas::setUndoStack(QUndoStack *stack)
{
    undoStack = stack;
}

void DesignCanvas::setSnapToGridEnabled(bool enabled)
{
    snapToGridEnabled = enabled;
}

void DesignCanvas::setGridVisible(bool visible)
{
    gridVisible = visible;
    viewport()->update();
}

void DesignCanvas::setCoordinateChangedCallback(
    std::function<void(const QPointF &)> callback)
{
    coordinateChangedCallback = std::move(callback);
}

void DesignCanvas::selectAllObjects()
{
    if (!scene())
        return;
    scene()->clearSelection();
    for (QGraphicsItem *item : scene()->items())
    {
        if (!item->parentItem() &&
            item->flags().testFlag(QGraphicsItem::ItemIsSelectable))
        {
            item->setSelected(true);
        }
    }
}

void DesignCanvas::deselectAllObjects()
{
    if (scene())
        scene()->clearSelection();
}

void DesignCanvas::alignSelectedHorizontally()
{
    alignSelected(Alignment::HorizontalCenter);
}

void DesignCanvas::alignSelectedVertically()
{
    alignSelected(Alignment::VerticalCenter);
}

void DesignCanvas::alignSelectedLeft()
{
    alignSelected(Alignment::Left);
}

void DesignCanvas::alignSelectedRight()
{
    alignSelected(Alignment::Right);
}

void DesignCanvas::alignSelectedTop()
{
    alignSelected(Alignment::Top);
}

void DesignCanvas::alignSelectedBottom()
{
    alignSelected(Alignment::Bottom);
}

void DesignCanvas::distributeSelectedHorizontally()
{
    distributeSelected(false);
}

void DesignCanvas::distributeSelectedVertically()
{
    distributeSelected(true);
}

void DesignCanvas::distributeSelected(bool vertical)
{
    if (!scene() || !undoStack)
        return;

    QList<QGraphicsItem *> items;
    for (QGraphicsItem *item : scene()->selectedItems())
    {
        if (!item->parentItem() &&
            item->flags().testFlag(QGraphicsItem::ItemIsMovable))
        {
            items.append(item);
        }
    }
    if (items.size() < 3)
        return;

    const auto start = [vertical](QGraphicsItem *item)
    {
        const QRectF bounds = item->sceneBoundingRect();
        return vertical ? bounds.top() : bounds.left();
    };
    const auto extent = [vertical](QGraphicsItem *item)
    {
        const QRectF bounds = item->sceneBoundingRect();
        return vertical ? bounds.height() : bounds.width();
    };
    std::sort(items.begin(), items.end(),
              [&start](QGraphicsItem *left, QGraphicsItem *right)
              {
                  return start(left) < start(right);
              });

    const qreal firstStart = start(items.first());
    const qreal lastEnd = start(items.last()) + extent(items.last());
    qreal totalSize = 0.0;
    for (QGraphicsItem *item : items)
        totalSize += extent(item);
    const qreal gap = (lastEnd - firstStart - totalSize) /
                      static_cast<qreal>(items.size() - 1);

    QList<QPointF> oldPositions;
    QList<QPointF> newPositions;
    oldPositions.reserve(items.size());
    newPositions.reserve(items.size());
    qreal nextStart = firstStart + extent(items.first()) + gap;
    bool changed = false;
    for (qsizetype i = 0; i < items.size(); ++i)
    {
        QGraphicsItem *item = items.at(i);
        QPointF newPosition = item->pos();
        if (i > 0 && i + 1 < items.size())
        {
            const qreal adjustment = nextStart - start(item);
            if (vertical)
                newPosition.ry() += adjustment;
            else
                newPosition.rx() += adjustment;
            nextStart += extent(item) + gap;
        }
        oldPositions.append(item->pos());
        newPositions.append(newPosition);
        changed = changed || newPosition != item->pos();
    }
    if (changed)
        undoStack->push(new MoveItemsCommand(items, oldPositions, newPositions));
}

void DesignCanvas::alignSelected(Alignment alignment)
{
    if (!scene() || !undoStack)
        return;

    QList<QGraphicsItem *> items;
    QRectF combinedBounds;
    bool hasBounds = false;
    for (QGraphicsItem *item : scene()->selectedItems())
    {
        if (item->parentItem() ||
            !item->flags().testFlag(QGraphicsItem::ItemIsMovable))
        {
            continue;
        }
        items.append(item);
        const QRectF bounds = item->sceneBoundingRect();
        combinedBounds = hasBounds ? combinedBounds.united(bounds) : bounds;
        hasBounds = true;
    }
    if (items.size() < 2 || !hasBounds)
        return;

    qreal target = 0.0;
    switch (alignment)
    {
    case Alignment::HorizontalCenter: target = combinedBounds.center().x(); break;
    case Alignment::VerticalCenter: target = combinedBounds.center().y(); break;
    case Alignment::Left: target = combinedBounds.left(); break;
    case Alignment::Right: target = combinedBounds.right(); break;
    case Alignment::Top: target = combinedBounds.top(); break;
    case Alignment::Bottom: target = combinedBounds.bottom(); break;
    }
    QList<QPointF> oldPositions;
    QList<QPointF> newPositions;
    bool changed = false;
    for (QGraphicsItem *item : items)
    {
        const QRectF bounds = item->sceneBoundingRect();
        bool horizontal = true;
        qreal current = 0.0;
        switch (alignment)
        {
        case Alignment::HorizontalCenter: current = bounds.center().x(); break;
        case Alignment::VerticalCenter:
            horizontal = false;
            current = bounds.center().y();
            break;
        case Alignment::Left: current = bounds.left(); break;
        case Alignment::Right: current = bounds.right(); break;
        case Alignment::Top:
            horizontal = false;
            current = bounds.top();
            break;
        case Alignment::Bottom:
            horizontal = false;
            current = bounds.bottom();
            break;
        }
        QPointF newPosition = item->pos();
        if (horizontal)
            newPosition.rx() += target - current;
        else
            newPosition.ry() += target - current;
        oldPositions.append(item->pos());
        newPositions.append(newPosition);
        changed = changed || newPosition != item->pos();
    }
    if (changed)
    {
        undoStack->push(new MoveItemsCommand(items, oldPositions, newPositions));
    }
}

void DesignCanvas::zoomIn()
{
    zoomBy(1.25, false);
}

void DesignCanvas::zoomOut()
{
    zoomBy(0.8, false);
}

void DesignCanvas::resetZoom()
{
    resetTransform();
    currentZoom = 1.0;
}

void DesignCanvas::fitDesign()
{
    if (!scene() || scene()->items().isEmpty())
    {
        resetZoom();
        if (scene())
            centerOn(scene()->sceneRect().center());
        return;
    }

    fitBounds(scene()->itemsBoundingRect());
}

void DesignCanvas::fitSelection()
{
    if (!scene())
        return;
    const QList<QGraphicsItem *> selectedItems = scene()->selectedItems();
    if (selectedItems.isEmpty())
        return;

    QRectF bounds = selectedItems.first()->sceneBoundingRect();
    for (qsizetype i = 1; i < selectedItems.size(); ++i)
        bounds |= selectedItems.at(i)->sceneBoundingRect();
    fitBounds(bounds);
}

void DesignCanvas::fitBounds(const QRectF &sourceBounds)
{
    if (!scene() || sourceBounds.isNull())
        return;
    QRectF bounds = sourceBounds;
    const qreal marginX = qMax<qreal>(10.0, bounds.width() * 0.08);
    const qreal marginY = qMax<qreal>(10.0, bounds.height() * 0.08);
    bounds.adjust(-marginX, -marginY, marginX, marginY);
    scene()->setSceneRect(scene()->sceneRect().united(bounds));

    fitInView(bounds, Qt::KeepAspectRatio);
    qreal fittedZoom = transform().m11();
    if (fittedZoom < 0.1 || fittedZoom > 8.0)
    {
        fittedZoom = qBound<qreal>(0.1, fittedZoom, 8.0);
        resetTransform();
        scale(fittedZoom, fittedZoom);
    }
    currentZoom = fittedZoom;
    centerOn(bounds.center());
}

void DesignCanvas::zoomBy(qreal factor, bool underMouse)
{
    const qreal targetZoom = currentZoom * factor;
    if (targetZoom < 0.1 || targetZoom > 8.0)
        return;

    const ViewportAnchor previousAnchor = transformationAnchor();
    setTransformationAnchor(
        underMouse ? AnchorUnderMouse : AnchorViewCenter);
    scale(factor, factor);
    setTransformationAnchor(previousAnchor);
    currentZoom = targetZoom;
}

void DesignCanvas::wheelEvent(QWheelEvent *event)
{
    if (event->modifiers().testFlag(Qt::ControlModifier) &&
        event->angleDelta().y() != 0)
    {
        const qreal steps = event->angleDelta().y() / 120.0;
        zoomBy(std::pow(1.2, steps), true);
        event->accept();
        return;
    }

    QGraphicsView::wheelEvent(event);
}

void DesignCanvas::keyPressEvent(QKeyEvent *event)
{
    if (currentTool != DrawingTool::Select || !undoStack || !scene() ||
        event->modifiers().testFlag(Qt::ControlModifier) ||
        event->modifiers().testFlag(Qt::AltModifier) ||
        event->modifiers().testFlag(Qt::MetaModifier))
    {
        QGraphicsView::keyPressEvent(event);
        return;
    }

    QPointF movement;
    switch (event->key())
    {
    case Qt::Key_Left: movement.setX(-1.0); break;
    case Qt::Key_Right: movement.setX(1.0); break;
    case Qt::Key_Up: movement.setY(-1.0); break;
    case Qt::Key_Down: movement.setY(1.0); break;
    default:
        QGraphicsView::keyPressEvent(event);
        return;
    }
    if (event->modifiers().testFlag(Qt::ShiftModifier))
        movement *= 10.0;

    QList<QGraphicsItem *> items;
    QList<QPointF> oldPositions;
    QList<QPointF> newPositions;
    for (QGraphicsItem *item : scene()->selectedItems())
    {
        if (!item->flags().testFlag(QGraphicsItem::ItemIsMovable))
            continue;
        items.append(item);
        oldPositions.append(item->pos());
        newPositions.append(item->pos() + movement);
    }
    if (items.isEmpty())
    {
        QGraphicsView::keyPressEvent(event);
        return;
    }

    undoStack->push(new MoveItemsCommand(items, oldPositions, newPositions));
    event->accept();
}


void DesignCanvas::setDrawingTool(DrawingTool tool)
{
    currentTool = tool;

    if (currentTool == DrawingTool::Select)
    {
        setDragMode(QGraphicsView::RubberBandDrag);
    }
    else
    {
        setDragMode(QGraphicsView::NoDrag);
    }
}


void DesignCanvas::drawBackground(
    QPainter *painter,
    const QRectF &rect
    )
{
    QGraphicsView::drawBackground(painter, rect);
    if (!gridVisible)
        return;

    const int gridSize = static_cast<int>(CanvasGridSize);

    painter->save();

    painter->setPen(QPen(QColor(225, 225, 225), 0));

    int left =
        static_cast<int>(rect.left() / gridSize) * gridSize;

    int top =
        static_cast<int>(rect.top() / gridSize) * gridSize;

    for (int x = left; x < rect.right(); x += gridSize)
    {
        painter->drawLine(
            x, rect.top(), x, rect.bottom()
            );
    }

    for (int y = top; y < rect.bottom(); y += gridSize)
    {
        painter->drawLine(
            rect.left(), y, rect.right(), y
            );
    }

    painter->restore();
}

void DesignCanvas::drawForeground(
    QPainter *painter,
    const QRectF &rect
    )
{
    QGraphicsView::drawForeground(painter, rect);
    if (!isDrawing)
        return;

    const QRectF previewRect(startPoint, currentPoint);
    painter->save();
    painter->setPen(QPen(QColor(35, 85, 175), 0, Qt::DashLine));
    painter->setBrush(Qt::NoBrush);

    if (currentTool == DrawingTool::Rectangle)
        painter->drawRect(previewRect.normalized());
    else if (currentTool == DrawingTool::Ellipse)
        painter->drawEllipse(previewRect.normalized());

    painter->restore();
}


void DesignCanvas::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::MiddleButton)
    {
        isPanning = true;
        lastPanPosition = event->position().toPoint();
        viewport()->setCursor(Qt::ClosedHandCursor);
        event->accept();
        return;
    }

    if (currentTool == DrawingTool::Select)
    {
        movedItems.clear();
        moveStartPositions.clear();

        if (event->button() == Qt::LeftButton && undoStack)
        {
            QGraphicsItem *clickedItem =
                itemAt(event->position().toPoint());

            if (clickedItem &&
                clickedItem->flags().testFlag(QGraphicsItem::ItemIsMovable))
            {
                if (clickedItem->isSelected())
                {
                    for (QGraphicsItem *item : scene()->selectedItems())
                    {
                        if (item->flags().testFlag(QGraphicsItem::ItemIsMovable))
                            movedItems.append(item);
                    }
                }
                else
                {
                    movedItems.append(clickedItem);
                }

                for (QGraphicsItem *item : movedItems)
                    moveStartPositions.append(item->pos());
            }
        }

        QGraphicsView::mousePressEvent(event);
        return;
    }

    if (event->button() == Qt::LeftButton)
    {
        startPoint =
            mapToScene(event->position().toPoint());
        if (snapToGridEnabled)
            startPoint = snappedPoint(startPoint);
        currentPoint = startPoint;

        isDrawing = true;
        viewport()->update();
    }
}


void DesignCanvas::mouseMoveEvent(QMouseEvent *event)
{
    if (isPanning)
    {
        const QPoint currentPosition = event->position().toPoint();
        const QPoint delta = currentPosition - lastPanPosition;
        horizontalScrollBar()->setValue(
            horizontalScrollBar()->value() - delta.x());
        verticalScrollBar()->setValue(
            verticalScrollBar()->value() - delta.y());
        lastPanPosition = currentPosition;
        if (coordinateChangedCallback)
            coordinateChangedCallback(mapToScene(currentPosition));
        event->accept();
        return;
    }

    if (coordinateChangedCallback)
        coordinateChangedCallback(mapToScene(event->position().toPoint()));

    if (currentTool == DrawingTool::Select)
    {
        QGraphicsView::mouseMoveEvent(event);
        return;
    }

    if (isDrawing)
    {
        currentPoint = mapToScene(event->position().toPoint());
        if (snapToGridEnabled)
            currentPoint = snappedPoint(currentPoint);
        viewport()->update();
    }
}


void DesignCanvas::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::MiddleButton && isPanning)
    {
        isPanning = false;
        viewport()->unsetCursor();
        event->accept();
        return;
    }

    if (currentTool == DrawingTool::Select)
    {
        QGraphicsView::mouseReleaseEvent(event);

        if (event->button() == Qt::LeftButton && undoStack &&
            !movedItems.isEmpty())
        {
            if (snapToGridEnabled)
            {
                QGraphicsItem *anchor = movedItems.first();
                if (anchor && anchor->scene() &&
                    anchor->pos() != moveStartPositions.first())
                {
                    const QPointF adjustment =
                        snappedPoint(anchor->pos()) - anchor->pos();
                    for (QGraphicsItem *item : movedItems)
                    {
                        if (item && item->scene())
                            item->setPos(item->pos() + adjustment);
                    }
                }
            }

            QList<QGraphicsItem *> changedItems;
            QList<QPointF> oldPositions;
            QList<QPointF> newPositions;

            for (int i = 0; i < movedItems.size(); ++i)
            {
                QGraphicsItem *item = movedItems[i];
                if (!item || !item->scene())
                    continue;

                const QPointF newPosition = item->pos();
                if (newPosition == moveStartPositions[i])
                    continue;

                changedItems.append(item);
                oldPositions.append(moveStartPositions[i]);
                newPositions.append(newPosition);
                EmbroideryObject::syncFromItem(item);
            }

            if (!changedItems.isEmpty())
            {
                undoStack->push(new MoveItemsCommand(
                    changedItems, oldPositions, newPositions));
            }
        }

        movedItems.clear();
        moveStartPositions.clear();
        return;
    }

    if (event->button() == Qt::LeftButton && isDrawing)
    {
        QPointF endPoint =
            mapToScene(event->position().toPoint());
        if (snapToGridEnabled)
            endPoint = snappedPoint(endPoint);
        currentPoint = endPoint;

        QRectF shapeRect(startPoint, endPoint);
        shapeRect = shapeRect.normalized();

        if (shapeRect.width() >= 3 &&
            shapeRect.height() >= 3)
        {
            QPen pen(Qt::black, 2);
            QBrush brush(Qt::NoBrush);

            QRectF localRect(
                0,
                0,
                shapeRect.width(),
                shapeRect.height()
                );

            QGraphicsItem *item = nullptr;

            if (currentTool == DrawingTool::Rectangle)
            {
                auto *rectItem = new QGraphicsRectItem(localRect);

                rectItem->setPen(pen);
                rectItem->setBrush(brush);

                item = rectItem;
            }
            else if (currentTool == DrawingTool::Ellipse)
            {
                auto *ellipseItem = new QGraphicsEllipseItem(localRect);

                ellipseItem->setPen(pen);
                ellipseItem->setBrush(brush);

                item = ellipseItem;
            }

            if (item && undoStack)
            {
                QString objectName =
                    QString("Object %1").arg(nextObjectNumber++);

                undoStack->push(
                    new AddObjectCommand(
                        scene(),
                        item,
                        shapeRect.topLeft(),
                        objectName
                        )
                    );
            }
            else
            {
                delete item;
            }
        }

        isDrawing = false;
        viewport()->update();
    }
}
