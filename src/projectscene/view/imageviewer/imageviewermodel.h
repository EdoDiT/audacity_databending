/*
* Audacity: A Digital Audio Editor
*/
#pragma once

#include <QImage>
#include <QObject>
#include <QQmlParserStatus>
#include <QTimer>
#include <QVariantList>

#include "async/asyncable.h"
#include "modularity/ioc.h"
#include "context/iglobalcontext.h"
#include "importexport/import/iimporter.h"
#include "interactive/iinteractive.h"
#include "trackedit/iprojecthistory.h"
#include "trackedit/iselectioncontroller.h"

namespace au::projectscene {
class ImageViewerModel : public QObject, public QQmlParserStatus, public muse::Contextable, public muse::async::Asyncable
{
    Q_OBJECT
    Q_INTERFACES(QQmlParserStatus)

    Q_PROPERTY(int imageWidth READ imageWidth WRITE setImageWidth NOTIFY imageWidthChanged)
    Q_PROPERTY(int imageHeight READ imageHeight NOTIFY imageChanged)
    Q_PROPERTY(int heightOverride READ heightOverride WRITE setHeightOverride NOTIFY heightOverrideChanged)
    Q_PROPERTY(int byteOffset READ byteOffset WRITE setByteOffset NOTIFY byteOffsetChanged)
    Q_PROPERTY(int pixelFormat READ pixelFormat WRITE setPixelFormat NOTIFY pixelFormatChanged)
    Q_PROPERTY(int sampleFormat READ sampleFormat WRITE setSampleFormat NOTIFY sampleFormatChanged)
    Q_PROPERTY(bool bigEndian READ bigEndian WRITE setBigEndian NOTIFY bigEndianChanged)
    Q_PROPERTY(bool interleaveChannels READ interleaveChannels WRITE setInterleaveChannels NOTIFY interleaveChannelsChanged)
    Q_PROPERTY(int selectedTrackIndex READ selectedTrackIndex WRITE setSelectedTrackIndex NOTIFY selectedTrackIndexChanged)

    Q_PROPERTY(QVariantList trackList READ trackList NOTIFY trackListChanged)
    Q_PROPERTY(QVariantList pixelFormatList READ pixelFormatList CONSTANT)
    Q_PROPERTY(QVariantList sampleFormatList READ sampleFormatList CONSTANT)

    Q_PROPERTY(bool hasImage READ hasImage NOTIFY imageChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY imageChanged)
    Q_PROPERTY(int imageRevision READ imageRevision NOTIFY imageChanged)

    muse::ContextInject<context::IGlobalContext> globalContext = { this };
    muse::ContextInject<importexport::IImporter> importer = { this };
    muse::ContextInject<muse::IInteractive> interactive = { this };
    muse::ContextInject<trackedit::IProjectHistory> projectHistory = { this };
    muse::ContextInject<trackedit::ISelectionController> selectionController = { this };

public:
    enum PixelFormat {
        RGB888 = 0,
        RGBA8888,
        BGR888,
        BGRA8888,
        Grayscale8,
        PlanarRGB,
        PlanarRGBA
    };
    Q_ENUM(PixelFormat)

    enum SampleFormat {
        UInt8 = 0,
        SInt8,
        Int16,
        Int24,
        Int32,
        Float32,
        ULaw,
        ALaw
    };
    Q_ENUM(SampleFormat)

    explicit ImageViewerModel(QObject* parent = nullptr);

    int imageWidth() const;
    void setImageWidth(int width);

    int imageHeight() const;

    int heightOverride() const;
    void setHeightOverride(int height);

    int byteOffset() const;
    void setByteOffset(int offset);

    int pixelFormat() const;
    void setPixelFormat(int format);

    int sampleFormat() const;
    void setSampleFormat(int format);

    bool bigEndian() const;
    void setBigEndian(bool bigEndian);

    bool interleaveChannels() const;
    void setInterleaveChannels(bool interleave);

    int selectedTrackIndex() const;
    void setSelectedTrackIndex(int index);

    QVariantList trackList() const;
    QVariantList pixelFormatList() const;
    QVariantList sampleFormatList() const;

    bool hasImage() const;
    QString statusText() const;
    int imageRevision() const;

    const QImage& image() const;

    Q_INVOKABLE void autoSquareWidth();
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void saveImage();

signals:
    void imageWidthChanged();
    void heightOverrideChanged();
    void byteOffsetChanged();
    void pixelFormatChanged();
    void sampleFormatChanged();
    void bigEndianChanged();
    void interleaveChannelsChanged();
    void selectedTrackIndexChanged();
    void trackListChanged();
    void imageChanged();

private:
    void classBegin() override;
    void componentComplete() override {}

    void onCurrentProjectChanged();
    void applyRawOptionsIfKnown(trackedit::TrackId trackId);
    void scheduleRebuild();
    void rebuildImage();
    void updateTrackList();

    int bytesPerPixel() const;
    QImage buildImageFromBytes(const std::vector<uint8_t>& bytes, int width) const;

    int m_imageWidth = 512;
    int m_heightOverride = 0;
    int m_byteOffset = 0;
    PixelFormat m_pixelFormat = PixelFormat::RGB888;
    SampleFormat m_sampleFormat = SampleFormat::UInt8;
    bool m_bigEndian = false;
    bool m_interleaveChannels = true;
    int m_selectedTrackIndex = 0;

    std::vector<trackedit::TrackId> m_waveTrackIds;
    QVariantList m_trackList;

    QImage m_image;
    QString m_statusText;
    int m_imageRevision = 0;
    size_t m_lastByteCount = 0;

    QTimer m_rebuildTimer;
};
}
