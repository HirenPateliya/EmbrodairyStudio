
#ifndef DESIGNCANVAS_H
#define DESIGNCANVAS_H

#include <QGraphicsView>
#include <QList>
#include <QPoint>
#include <QPointF>

#include <functional>

class QMouseEvent;
class QKeyEvent;
class QWheelEvent;
class QGraphicsItem;
class QUndoStack;
class QRectF;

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
    void setSnapToGridEnabled(bool enabled);
    void setGridVisible(bool visible);
    void setCoordinateChangedCallback(
        std::function<void(const QPointF &)> callback);
    void selectAllObjects();
    void deselectAllObjects();
    void alignSelectedHorizontally();
    void alignSelectedVertically();
    void alignSelectedLeft();
    void alignSelectedRight();
    void alignSelectedTop();
    void alignSelectedBottom();
    void distributeSelectedHorizontally();
    void distributeSelectedVertically();
    void zoomIn();
    void zoomOut();
    void resetZoom();
    void fitDesign();
    void fitSelection();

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
    void keyPressEvent(QKeyEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;

private:
    enum class Alignment
    {
        HorizontalCenter,
        VerticalCenter,
        Left,
        Right,
        Top,
        Bottom
    };

    DrawingTool currentTool = DrawingTool::Select;

    QPointF startPoint;
    QPointF currentPoint;
    bool isDrawing = false;
    bool isPanning = false;
    bool snapToGridEnabled = false;
    bool gridVisible = true;
    QPoint lastPanPosition;
    std::function<void(const QPointF &)> coordinateChangedCallback;

    int nextObjectNumber = 1;
    QUndoStack *undoStack = nullptr;
    QList<QGraphicsItem *> movedItems;
    QList<QPointF> moveStartPositions;
    qreal currentZoom = 1.0;

    void zoomBy(qreal factor, bool underMouse);
    void fitBounds(const QRectF &bounds);
    void alignSelected(Alignment alignment);
    void distributeSelected(bool vertical);
};

#endif // DESIGNCANVAS_H
