/*
* Audacity: A Digital Audio Editor
*/
#include "imagevieweritem.h"

#include <algorithm>
#include <QPainter>

using namespace au::projectscene;

ImageViewerCanvas::ImageViewerCanvas(QQuickItem* parent)
    : QQuickPaintedItem(parent)
{
    setClip(true);
    setAntialiasing(false);
}

ImageViewerModel* ImageViewerCanvas::model() const
{
    return m_model;
}

void ImageViewerCanvas::setModel(ImageViewerModel* model)
{
    if (m_model == model) {
        return;
    }

    if (m_model) {
        disconnect(m_model, nullptr, this, nullptr);
    }

    m_model = model;

    if (m_model) {
        connect(m_model, &ImageViewerModel::imageChanged, this, [this]() {
            update();
        });
    }

    emit modelChanged();
    update();
}

bool ImageViewerCanvas::fitToView() const
{
    return m_fitToView;
}

void ImageViewerCanvas::setFitToView(bool fit)
{
    if (m_fitToView == fit) {
        return;
    }
    m_fitToView = fit;
    emit fitToViewChanged();
    update();
}

qreal ImageViewerCanvas::zoom() const
{
    return m_zoom;
}

void ImageViewerCanvas::setZoom(qreal zoom)
{
    const qreal clamped = std::clamp(zoom, 0.05, 32.0);
    if (qFuzzyCompare(m_zoom, clamped)) {
        return;
    }
    m_zoom = clamped;
    emit zoomChanged();
    update();
}

qreal ImageViewerCanvas::panX() const
{
    return m_panX;
}

void ImageViewerCanvas::setPanX(qreal panX)
{
    if (qFuzzyCompare(m_panX, panX)) {
        return;
    }
    m_panX = panX;
    emit panChanged();
    update();
}

qreal ImageViewerCanvas::panY() const
{
    return m_panY;
}

void ImageViewerCanvas::setPanY(qreal panY)
{
    if (qFuzzyCompare(m_panY, panY)) {
        return;
    }
    m_panY = panY;
    emit panChanged();
    update();
}

void ImageViewerCanvas::resetView()
{
    m_zoom = 1.0;
    m_panX = 0.0;
    m_panY = 0.0;
    emit zoomChanged();
    emit panChanged();
    update();
}

void ImageViewerCanvas::paint(QPainter* painter)
{
    if (!m_model || !m_model->hasImage()) {
        return;
    }

    const QImage& img = m_model->image();
    if (img.isNull() || width() <= 0 || height() <= 0) {
        return;
    }

    const qreal viewW = width();
    const qreal viewH = height();
    const qreal imgW = img.width();
    const qreal imgH = img.height();

    qreal targetW = imgW;
    qreal targetH = imgH;

    if (m_fitToView) {
        const qreal scale = std::min(viewW / imgW, viewH / imgH);
        targetW = imgW * scale;
        targetH = imgH * scale;
    } else {
        targetW = imgW * m_zoom;
        targetH = imgH * m_zoom;
    }

    const qreal x = (viewW - targetW) * 0.5 + (m_fitToView ? 0.0 : m_panX);
    const qreal y = (viewH - targetH) * 0.5 + (m_fitToView ? 0.0 : m_panY);

    const bool downscaling = targetW < imgW || targetH < imgH;
    painter->setRenderHint(QPainter::SmoothPixmapTransform, downscaling);
    painter->drawImage(QRectF(x, y, targetW, targetH), img);
}
