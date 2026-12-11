// SPDX-License-Identifier: MIT
// Interactive preview of one diagram page: zoom, pan, search, highlight of links.
#pragma once

#include <QGraphicsView>
#include <QHash>
#include <QImage>
#include <QString>
#include <functional>
#include <vector>

#include "graph.hpp"

namespace gui {

class NodeItem;
class EdgeItem;

class DiagramView : public QGraphicsView {
public:
    explicit DiagramView(QWidget* parent = nullptr);

    // Shows a page. The graph is copied, so the caller may free it.
    void showGraph(const d2d::Graph& graph, bool leftToRight);
    void clearGraph();
    bool hasGraph() const { return !nodes_.isEmpty(); }

    void zoomIn();
    void zoomOut();
    void zoomToFit();
    // Fits the page, but never below a scale where the text is still readable;
    // a larger page then starts at its top left corner.
    void zoomToReadable();
    void zoomReset();

    // Highlights the nodes whose label or name contains `text`. Returns the number of matches.
    // `next` moves to the next match.
    int search(const QString& text, bool next = false);

    // Selects a node and scrolls to it. Returns false if there is no such node.
    bool selectNode(const QString& id);

    // Image of the whole page (limited to `maxSide` pixels on the longest side).
    QImage toImage(int maxSide = 8000);

    // Called with the id of the selected node, or an empty string when nothing is selected.
    std::function<void(const QString&)> onSelectionChanged;

    // Describes a node for the details panel (plain text, translated).
    QString describe(const QString& id) const;

protected:
    void wheelEvent(QWheelEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void drawBackground(QPainter* painter, const QRectF& rect) override;

private:
    void applyHighlight(const QString& selected);
    void scaleBy(double factor);
    void fitAll();

    d2d::Graph graph_;
    QHash<QString, NodeItem*> nodes_;
    std::vector<EdgeItem*> edges_;
    QList<NodeItem*> matches_;
    int matchIndex_ = -1;
    QString lastSearch_;
    bool autoFit_ = false;  // the view follows the window size until the user zooms or drags
};

}  // namespace gui
