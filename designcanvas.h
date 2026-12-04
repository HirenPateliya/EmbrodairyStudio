
#ifndef DESIGNCANVAS_H
#define DESIGNCANVAS_H

#include <QGraphicsView>
#include <QList>
#include <QPointF>

class QMouseEvent;
class QWheelEvent;
class QGraphicsItem;
class QUndoStack;

class DesignCanvas : public QGraphicsView
{
public:
    enum class DrawingTool
    {
        Select,
        Rectangle,
        Ellipse
    };

    explicit DesignCanvas(QWidget *parent = nullptr);

    void setDrawingTool(DrawingTool tool);
    void setUndoStack(QUndoStack *stack);
    void zoomIn();
    void zoomOut();
    void resetZoom();

protected:
    void drawBackground(
        QPainter *painter,
        const QRectF &rect
        ) override;
    void drawForeground(
        QPainter *painter,
        const QRectF &rect
        ) override;

    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;

private:
    DrawingTool currentTool = DrawingTool::Select;

    QPointF startPoint;
    QPointF currentPoint;
    bool isDrawing = false;

    int nextObjectNumber = 1;
    QUndoStack *undoStack = nullptr;
    QList<QGraphicsItem *> movedItems;
    QList<QPointF> moveStartPositions;
    qreal currentZoom = 1.0;

    void zoomBy(qreal factor, bool underMouse);
};

#endif // DESIGNCANVAS_H
