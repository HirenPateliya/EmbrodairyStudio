
#include "designcanvas.h"
#include "embroideryobject.h"

#include <QGraphicsScene>
#include <QGraphicsRectItem>
#include <QGraphicsEllipseItem>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QPainter>
#include <QPen>
#include <QBrush>
#include <QGraphicsItem>
#include <QList>
#include <QUndoStack>
#include <QUndoCommand>
#include <QString>
#include <cmath>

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

    setDragMode(QGraphicsView::RubberBandDrag);

    setTransformationAnchor(
        QGraphicsView::AnchorUnderMouse
        );
}


void DesignCanvas::setUndoStack(QUndoStack *stack)
{
    undoStack = stack;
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

    const int gridSize = 20;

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
        currentPoint = startPoint;

        isDrawing = true;
        viewport()->update();
    }
}


void DesignCanvas::mouseMoveEvent(QMouseEvent *event)
{
    if (currentTool == DrawingTool::Select)
    {
        QGraphicsView::mouseMoveEvent(event);
        return;
    }

    if (isDrawing)
    {
        currentPoint = mapToScene(event->position().toPoint());
        viewport()->update();
    }
}


void DesignCanvas::mouseReleaseEvent(QMouseEvent *event)
{
    if (currentTool == DrawingTool::Select)
    {
        QGraphicsView::mouseReleaseEvent(event);

        if (event->button() == Qt::LeftButton && undoStack &&
            !movedItems.isEmpty())
        {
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
