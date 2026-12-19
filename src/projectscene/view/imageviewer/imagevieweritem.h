/*
* Audacity: A Digital Audio Editor
*/
#pragma once

#include <QQuickPaintedItem>

#include "imageviewermodel.h"

namespace au::projectscene {
class ImageViewerCanvas : public QQuickPaintedItem
{
    Q_OBJECT
    Q_PROPERTY(ImageViewerModel * model READ model WRITE setModel NOTIFY modelChanged)
    Q_PROPERTY(bool fitToView READ fitToView WRITE setFitToView NOTIFY fitToViewChanged)
    Q_PROPERTY(qreal zoom READ zoom WRITE setZoom NOTIFY zoomChanged)
    Q_PROPERTY(qreal panX READ panX WRITE setPanX NOTIFY panChanged)
    Q_PROPERTY(qreal panY READ panY WRITE setPanY NOTIFY panChanged)

public:
    explicit ImageViewerCanvas(QQuickItem* parent = nullptr);

    ImageViewerModel* model() const;
    void setModel(ImageViewerModel* model);

    bool fitToView() const;
    void setFitToView(bool fit);

    qreal zoom() const;
    void setZoom(qreal zoom);

    qreal panX() const;
    void setPanX(qreal panX);

    qreal panY() const;
    void setPanY(qreal panY);

    Q_INVOKABLE void resetView();

    void paint(QPainter* painter) override;

signals:
    void modelChanged();
    void fitToViewChanged();
    void zoomChanged();
    void panChanged();

private:
    ImageViewerModel* m_model = nullptr;
    bool m_fitToView = true;
    qreal m_zoom = 1.0;
    qreal m_panX = 0.0;
    qreal m_panY = 0.0;
};
}
