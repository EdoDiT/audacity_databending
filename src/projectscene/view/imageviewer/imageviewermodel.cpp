/*
* Audacity: A Digital Audio Editor
*/
#include "imageviewermodel.h"

#include <QFile>
#include <algorithm>
#include <cmath>
#include <cstring>

#include "au3-wave-track/WaveTrack.h"
#include "au3wrap/au3types.h"
#include "au3wrap/internal/domaccessor.h"
#include "trackedit/dom/track.h"
#include "trackedit/itrackeditproject.h"

using namespace au::projectscene;
using namespace muse;

namespace {
constexpr size_t MAX_SAMPLES_PER_CHANNEL = 128 * 1024 * 1024;
constexpr size_t CHUNK_SAMPLES = 65536;
constexpr int MAX_IMAGE_HEIGHT = 16384;
}

ImageViewerModel::ImageViewerModel(QObject* parent)
    : QObject(parent), Contextable(iocCtxForQmlObject(this))
{
    m_rebuildTimer.setSingleShot(true);
    m_rebuildTimer.setInterval(40);
    connect(&m_rebuildTimer, &QTimer::timeout, this, &ImageViewerModel::rebuildImage);
}

void ImageViewerModel::classBegin()
{
    onCurrentProjectChanged();

    globalContext()->currentProjectChanged().onNotify(this, [this]() {
        onCurrentProjectChanged();
    });

    projectHistory()->historyChanged().onReceive(this, [this](auto) {
        updateTrackList();
        scheduleRebuild();
    });

    if (importer()) {
        importer()->rawImported().onReceive(this, [this](trackedit::TrackId trackId, const importexport::RawImportOptions& options) {
            updateTrackList();
            for (size_t i = 0; i < m_waveTrackIds.size(); ++i) {
                if (m_waveTrackIds[i] == trackId) {
                    if (m_selectedTrackIndex != static_cast<int>(i)) {
                        m_selectedTrackIndex = static_cast<int>(i);
                        emit selectedTrackIndexChanged();
                    }
                    break;
                }
            }
            setSampleFormat(static_cast<int>(options.encoding));
            setBigEndian(options.bigEndian);
            scheduleRebuild();
        });
    }

    selectionController()->tracksSelected().onReceive(this, [this](const trackedit::TrackIdList& selected) {
        if (selected.empty() || m_selectedTrackIndex == -1) {
            return;
        }
        for (size_t i = 0; i < m_waveTrackIds.size(); ++i) {
            if (m_waveTrackIds[i] == selected.front()) {
                if (m_selectedTrackIndex != static_cast<int>(i)) {
                    m_selectedTrackIndex = static_cast<int>(i);
                    emit selectedTrackIndexChanged();
                    applyRawOptionsIfKnown(selected.front());
                    scheduleRebuild();
                }
                break;
            }
        }
    });
}

void ImageViewerModel::applyRawOptionsIfKnown(trackedit::TrackId trackId)
{
    if (!importer()) {
        return;
    }
    if (const auto opts = importer()->rawImportOptions(trackId)) {
        setSampleFormat(static_cast<int>(opts->encoding));
        setBigEndian(opts->bigEndian);
    }
}

void ImageViewerModel::onCurrentProjectChanged()
{
    auto prj = globalContext()->currentTrackeditProject();
    if (prj) {
        prj->tracksChanged().onReceive(this, [this](const std::vector<trackedit::Track>&) {
            updateTrackList();
            scheduleRebuild();
        });
        prj->trackAdded().onReceive(this, [this](const trackedit::Track&) {
            updateTrackList();
            scheduleRebuild();
        });
        prj->trackChanged().onReceive(this, [this](const trackedit::Track&) {
            updateTrackList();
            scheduleRebuild();
        });
        prj->trackClipListChanged().onReceive(this, [this](const trackedit::Track&) {
            scheduleRebuild();
        });
        prj->trackRemoved().onReceive(this, [this](const trackedit::Track&) {
            updateTrackList();
            scheduleRebuild();
        });
        prj->trackInserted().onReceive(this, [this](const trackedit::Track&, int) {
            updateTrackList();
            scheduleRebuild();
        });
    }

    updateTrackList();
    rebuildImage();
}

void ImageViewerModel::updateTrackList()
{
    m_waveTrackIds.clear();
    QVariantList list;

    auto prj = globalContext()->currentTrackeditProject();
    if (prj) {
        const auto tracks = prj->trackList();
        int idx = 0;
        for (const auto& track : tracks) {
            if (track.type == trackedit::TrackType::Mono || track.type == trackedit::TrackType::Stereo) {
                m_waveTrackIds.push_back(track.id);
                QVariantMap item;
                item[QStringLiteral("text")] = track.title.toQString();
                item[QStringLiteral("value")] = idx;
                list.push_back(item);
                ++idx;
            }
        }
    }

    if (m_waveTrackIds.size() > 1) {
        QVariantMap mixItem;
        mixItem[QStringLiteral("text")] = QStringLiteral("All tracks (Mix)");
        mixItem[QStringLiteral("value")] = -1;
        list.push_back(mixItem);
    }

    if (list != m_trackList) {
        m_trackList = list;
        emit trackListChanged();
    }

    if (m_waveTrackIds.empty()) {
        if (m_selectedTrackIndex != 0) {
            m_selectedTrackIndex = 0;
            emit selectedTrackIndexChanged();
        }
    } else if (m_selectedTrackIndex == -1 && m_waveTrackIds.size() <= 1) {
        m_selectedTrackIndex = 0;
        emit selectedTrackIndexChanged();
    } else if (m_selectedTrackIndex >= static_cast<int>(m_waveTrackIds.size()) || m_selectedTrackIndex < -1) {
        m_selectedTrackIndex = 0;
        emit selectedTrackIndexChanged();
    }
}

void ImageViewerModel::scheduleRebuild()
{
    m_rebuildTimer.start();
}

void ImageViewerModel::refresh()
{
    updateTrackList();
    rebuildImage();
}

namespace {
bool writeUncompressedTiff(const QImage& sourceImage, const QString& filePath)
{
    QImage img = sourceImage;
    int spp = 3;
    uint16_t photometric = 2; // RGB

    if (img.format() == QImage::Format_Grayscale8) {
        spp = 1;
        photometric = 1; // BlackIsZero
    } else if (img.hasAlphaChannel()) {
        img = img.convertToFormat(QImage::Format_RGBA8888);
        spp = 4;
    } else {
        img = img.convertToFormat(QImage::Format_RGB888);
        spp = 3;
    }

    const uint32_t width = static_cast<uint32_t>(img.width());
    const uint32_t height = static_cast<uint32_t>(img.height());
    const uint32_t rowBytes = width * static_cast<uint32_t>(spp);
    const uint32_t totalPixelBytes = rowBytes * height;

    const uint16_t numEntries = (spp == 4) ? 11 : 10;
    const uint32_t ifdOffset = 8;
    const uint32_t ifdSize = 2 + static_cast<uint32_t>(numEntries) * 12 + 4;
    const uint32_t bpsBytes = (spp > 1) ? static_cast<uint32_t>(spp) * 2 : 0;
    const uint32_t bpsOffset = ifdOffset + ifdSize;
    const uint32_t pixelOffset = bpsOffset + bpsBytes;

    QByteArray out;
    out.reserve(static_cast<qsizetype>(pixelOffset + totalPixelBytes));

    auto appendU16 = [&](uint16_t v) {
        out.append(static_cast<char>(v & 0xFF));
        out.append(static_cast<char>((v >> 8) & 0xFF));
    };
    auto appendU32 = [&](uint32_t v) {
        out.append(static_cast<char>(v & 0xFF));
        out.append(static_cast<char>((v >> 8) & 0xFF));
        out.append(static_cast<char>((v >> 16) & 0xFF));
        out.append(static_cast<char>((v >> 24) & 0xFF));
    };
    auto appendEntry = [&](uint16_t tag, uint16_t type, uint32_t count, uint32_t valueOrOffset) {
        appendU16(tag);
        appendU16(type);
        appendU32(count);
        appendU32(valueOrOffset);
    };

    // TIFF little-endian header
    out.append("II", 2);
    appendU16(42);
    appendU32(ifdOffset);

    // IFD entries (sorted by tag ascending)
    appendU16(numEntries);
    appendEntry(256, 4, 1, width);                                      // ImageWidth
    appendEntry(257, 4, 1, height);                                     // ImageLength
    appendEntry(258, 3, static_cast<uint32_t>(spp), spp > 1 ? bpsOffset : 8); // BitsPerSample
    appendEntry(259, 3, 1, 1);                                          // Compression: None
    appendEntry(262, 3, 1, photometric);                                // PhotometricInterpretation
    appendEntry(273, 4, 1, pixelOffset);                                // StripOffsets
    appendEntry(277, 3, 1, static_cast<uint32_t>(spp));                 // SamplesPerPixel
    appendEntry(278, 4, 1, height);                                     // RowsPerStrip
    appendEntry(279, 4, 1, totalPixelBytes);                            // StripByteCounts
    appendEntry(284, 3, 1, 1);                                          // PlanarConfiguration: Chunky
    if (spp == 4) {
        appendEntry(338, 3, 1, 2);                                      // ExtraSamples: Unassociated alpha
    }
    appendU32(0);                                                       // Next IFD = 0

    if (spp > 1) {
        for (int i = 0; i < spp; ++i) {
            appendU16(8);
        }
    }

    for (uint32_t y = 0; y < height; ++y) {
        out.append(reinterpret_cast<const char*>(img.constScanLine(static_cast<int>(y))), static_cast<qsizetype>(rowBytes));
    }

    QFile f(filePath);
    if (!f.open(QIODevice::WriteOnly)) {
        return false;
    }
    return f.write(out) == out.size();
}
}

void ImageViewerModel::saveImage()
{
    if (m_image.isNull() || !interactive()) {
        return;
    }

    const std::vector<std::string> filter {
        "PNG (*.png)",
        "TIFF (*.tif *.tiff)",
        "BMP (*.bmp)"
    };

    const muse::io::path_t selectedPath = interactive()->selectSavingFileSync(
        muse::trc("projectscene", "Save Image"), muse::io::path_t(), filter);

    if (selectedPath.empty()) {
        return;
    }

    const QString pathStr = selectedPath.toQString();
    const bool isTiff = pathStr.endsWith(QStringLiteral(".tif"), Qt::CaseInsensitive)
                        || pathStr.endsWith(QStringLiteral(".tiff"), Qt::CaseInsensitive);

    const bool ok = isTiff ? writeUncompressedTiff(m_image, pathStr) : m_image.save(pathStr);
    if (!ok) {
        interactive()->error(
            muse::trc("projectscene", "Save Image"),
            muse::trc("projectscene", "Failed to save image file."));
    }
}

int ImageViewerModel::imageWidth() const
{
    return m_imageWidth;
}

void ImageViewerModel::setImageWidth(int width)
{
    const int clamped = std::clamp(width, 1, 16384);
    if (m_imageWidth == clamped) {
        return;
    }
    m_imageWidth = clamped;
    emit imageWidthChanged();
    scheduleRebuild();
}

int ImageViewerModel::imageHeight() const
{
    return m_image.isNull() ? 0 : m_image.height();
}

int ImageViewerModel::heightOverride() const
{
    return m_heightOverride;
}

void ImageViewerModel::setHeightOverride(int height)
{
    const int clamped = std::clamp(height, 0, MAX_IMAGE_HEIGHT);
    if (m_heightOverride == clamped) {
        return;
    }
    m_heightOverride = clamped;
    emit heightOverrideChanged();
    scheduleRebuild();
}

int ImageViewerModel::byteOffset() const
{
    return m_byteOffset;
}

void ImageViewerModel::setByteOffset(int offset)
{
    const int clamped = std::max(0, offset);
    if (m_byteOffset == clamped) {
        return;
    }
    m_byteOffset = clamped;
    emit byteOffsetChanged();
    scheduleRebuild();
}

int ImageViewerModel::pixelFormat() const
{
    return static_cast<int>(m_pixelFormat);
}

void ImageViewerModel::setPixelFormat(int format)
{
    const auto pf = static_cast<PixelFormat>(std::clamp(format, static_cast<int>(RGB888), static_cast<int>(PlanarRGBA)));
    if (m_pixelFormat == pf) {
        return;
    }
    m_pixelFormat = pf;
    emit pixelFormatChanged();
    scheduleRebuild();
}

int ImageViewerModel::sampleFormat() const
{
    return static_cast<int>(m_sampleFormat);
}

void ImageViewerModel::setSampleFormat(int format)
{
    const auto sf = static_cast<SampleFormat>(std::clamp(format, static_cast<int>(UInt8), static_cast<int>(ALaw)));
    if (m_sampleFormat == sf) {
        return;
    }
    m_sampleFormat = sf;
    emit sampleFormatChanged();
    scheduleRebuild();
}

bool ImageViewerModel::bigEndian() const
{
    return m_bigEndian;
}

void ImageViewerModel::setBigEndian(bool bigEndian)
{
    if (m_bigEndian == bigEndian) {
        return;
    }
    m_bigEndian = bigEndian;
    emit bigEndianChanged();
    scheduleRebuild();
}

bool ImageViewerModel::interleaveChannels() const
{
    return m_interleaveChannels;
}

void ImageViewerModel::setInterleaveChannels(bool interleave)
{
    if (m_interleaveChannels == interleave) {
        return;
    }
    m_interleaveChannels = interleave;
    emit interleaveChannelsChanged();
    scheduleRebuild();
}

int ImageViewerModel::selectedTrackIndex() const
{
    return m_selectedTrackIndex;
}

void ImageViewerModel::setSelectedTrackIndex(int index)
{
    if (m_selectedTrackIndex == index) {
        return;
    }
    m_selectedTrackIndex = index;
    emit selectedTrackIndexChanged();
    if (index >= 0 && index < static_cast<int>(m_waveTrackIds.size())) {
        applyRawOptionsIfKnown(m_waveTrackIds[static_cast<size_t>(index)]);
    }
    scheduleRebuild();
}

QVariantList ImageViewerModel::trackList() const
{
    return m_trackList;
}

QVariantList ImageViewerModel::pixelFormatList() const
{
    return {
        QVariantMap { { QStringLiteral("text"), QStringLiteral("RGB (24-bit)") }, { QStringLiteral("value"), RGB888 } },
        QVariantMap { { QStringLiteral("text"), QStringLiteral("RGBA (32-bit)") }, { QStringLiteral("value"), RGBA8888 } },
        QVariantMap { { QStringLiteral("text"), QStringLiteral("BGR (24-bit)") }, { QStringLiteral("value"), BGR888 } },
        QVariantMap { { QStringLiteral("text"), QStringLiteral("BGRA (32-bit)") }, { QStringLiteral("value"), BGRA8888 } },
        QVariantMap { { QStringLiteral("text"), QStringLiteral("Grayscale (8-bit)") }, { QStringLiteral("value"), Grayscale8 } },
        QVariantMap { { QStringLiteral("text"), QStringLiteral("Planar RGB") }, { QStringLiteral("value"), PlanarRGB } },
        QVariantMap { { QStringLiteral("text"), QStringLiteral("Planar RGBA") }, { QStringLiteral("value"), PlanarRGBA } }
    };
}

QVariantList ImageViewerModel::sampleFormatList() const
{
    return {
        QVariantMap { { QStringLiteral("text"), QStringLiteral("Unsigned 8-bit") }, { QStringLiteral("value"), UInt8 } },
        QVariantMap { { QStringLiteral("text"), QStringLiteral("Signed 8-bit") }, { QStringLiteral("value"), SInt8 } },
        QVariantMap { { QStringLiteral("text"), QStringLiteral("Signed 16-bit") }, { QStringLiteral("value"), Int16 } },
        QVariantMap { { QStringLiteral("text"), QStringLiteral("Signed 24-bit") }, { QStringLiteral("value"), Int24 } },
        QVariantMap { { QStringLiteral("text"), QStringLiteral("Signed 32-bit") }, { QStringLiteral("value"), Int32 } },
        QVariantMap { { QStringLiteral("text"), QStringLiteral("32-bit Float") }, { QStringLiteral("value"), Float32 } },
        QVariantMap { { QStringLiteral("text"), QStringLiteral("U-Law") }, { QStringLiteral("value"), ULaw } },
        QVariantMap { { QStringLiteral("text"), QStringLiteral("A-Law") }, { QStringLiteral("value"), ALaw } }
    };
}

bool ImageViewerModel::hasImage() const
{
    return !m_image.isNull();
}

QString ImageViewerModel::statusText() const
{
    return m_statusText;
}

int ImageViewerModel::imageRevision() const
{
    return m_imageRevision;
}

const QImage& ImageViewerModel::image() const
{
    return m_image;
}

void ImageViewerModel::autoSquareWidth()
{
    if (m_lastByteCount <= static_cast<size_t>(m_byteOffset)) {
        return;
    }
    const size_t availableBytes = m_lastByteCount - static_cast<size_t>(m_byteOffset);
    const size_t pixels = availableBytes / static_cast<size_t>(bytesPerPixel());
    if (pixels > 0) {
        const int side = std::max(1, static_cast<int>(std::round(std::sqrt(static_cast<double>(pixels)))));
        setImageWidth(side);
    }
}

int ImageViewerModel::bytesPerPixel() const
{
    switch (m_pixelFormat) {
    case RGB888:
    case BGR888:
    case PlanarRGB:
        return 3;
    case RGBA8888:
    case BGRA8888:
    case PlanarRGBA:
        return 4;
    case Grayscale8:
        return 1;
    }
    return 3;
}

void ImageViewerModel::rebuildImage()
{
    auto project = globalContext()->currentProject();
    if (!project || m_waveTrackIds.empty()) {
        m_image = QImage();
        m_lastByteCount = 0;
        m_statusText = QStringLiteral("No audio track");
        ++m_imageRevision;
        emit imageChanged();
        return;
    }

    auto* au3Project = reinterpret_cast<au3::Au3Project*>(project->au3ProjectPtr());
    if (!au3Project) {
        m_image = QImage();
        m_lastByteCount = 0;
        m_statusText = QStringLiteral("No project");
        ++m_imageRevision;
        emit imageChanged();
        return;
    }

    std::vector<const au3::Au3WaveTrack*> tracksToRender;
    if (m_selectedTrackIndex == -1) {
        bool anySolo = false;
        std::vector<const au3::Au3WaveTrack*> allTracks;
        for (const auto& id : m_waveTrackIds) {
            if (const auto* wt = au3::DomAccessor::findWaveTrack(*au3Project, au3::Au3TrackId(id))) {
                allTracks.push_back(wt);
                if (wt->GetSolo()) {
                    anySolo = true;
                }
            }
        }
        for (const auto* wt : allTracks) {
            if (anySolo ? wt->GetSolo() : !wt->GetMute()) {
                tracksToRender.push_back(wt);
            }
        }
    } else {
        const int trackIdx = std::clamp(m_selectedTrackIndex, 0, static_cast<int>(m_waveTrackIds.size()) - 1);
        const auto trackId = m_waveTrackIds[static_cast<size_t>(trackIdx)];
        if (const auto* wt = au3::DomAccessor::findWaveTrack(*au3Project, au3::Au3TrackId(trackId))) {
            tracksToRender.push_back(wt);
        }
    }

    if (tracksToRender.empty()) {
        m_image = QImage();
        m_lastByteCount = 0;
        m_statusText = QStringLiteral("No active track");
        ++m_imageRevision;
        emit imageChanged();
        return;
    }

    double minStartTime = tracksToRender.front()->GetStartTime();
    double maxEndTime = tracksToRender.front()->GetEndTime();
    size_t maxChannels = 1;
    for (const auto* wt : tracksToRender) {
        minStartTime = std::min(minStartTime, wt->GetStartTime());
        maxEndTime = std::max(maxEndTime, wt->GetEndTime());
        maxChannels = std::max<size_t>(maxChannels, wt->NChannels());
    }

    const auto* refTrack = tracksToRender.front();
    const sampleCount startSample = refTrack->TimeToLongSamples(minStartTime);
    const sampleCount endSample = refTrack->TimeToLongSamples(maxEndTime);

    if (endSample <= startSample) {
        m_image = QImage();
        m_lastByteCount = 0;
        m_statusText = QStringLiteral("Empty track");
        ++m_imageRevision;
        emit imageChanged();
        return;
    }

    const size_t totalSamples64 = static_cast<size_t>((endSample - startSample).as_long_long());
    const size_t numSamples = std::min(totalSamples64, MAX_SAMPLES_PER_CHANNEL);
    const size_t channelsToRead = (m_interleaveChannels && maxChannels > 1) ? maxChannels : 1;

    std::vector<std::vector<float>> channelBuffers(channelsToRead, std::vector<float>(numSamples, 0.0f));
    std::vector<float> tempBuf(CHUNK_SAMPLES, 0.0f);

    const bool mixMode = (m_selectedTrackIndex == -1);
    for (const auto* wt : tracksToRender) {
        const size_t wtChannels = std::max<size_t>(1, wt->NChannels());
        for (size_t outCh = 0; outCh < channelsToRead; ++outCh) {
            const size_t srcCh = std::min(outCh, wtChannels - 1);
            const float gain = mixMode ? wt->GetChannelVolume(static_cast<int>(srcCh)) : 1.0f;

            size_t offset = 0;
            while (offset < numSamples) {
                const size_t chunk = std::min(CHUNK_SAMPLES, numSamples - offset);
                float* ptr = tempBuf.data();
                samplePtr sptr = reinterpret_cast<samplePtr>(ptr);
                wt->DoGet(
                    srcCh, 1, &sptr,
                    floatSample, startSample + static_cast<sampleCount::type>(offset),
                    chunk, false, FillFormat::fillZero, false);

                float* dst = channelBuffers[outCh].data() + offset;
                for (size_t i = 0; i < chunk; ++i) {
                    dst[i] += tempBuf[i] * gain;
                }
                offset += chunk;
            }
        }
    }

    const size_t totalSamplesInterleaved = numSamples * channelsToRead;
    size_t bytesPerSample = 1;
    switch (m_sampleFormat) {
    case UInt8:
    case SInt8:
    case ULaw:
    case ALaw:
        bytesPerSample = 1;
        break;
    case Int16:
        bytesPerSample = 2;
        break;
    case Int24:
        bytesPerSample = 3;
        break;
    case Int32:
    case Float32:
        bytesPerSample = 4;
        break;
    }

    std::vector<uint8_t> rawBytes;
    rawBytes.reserve(totalSamplesInterleaved * bytesPerSample);

    auto appendSample = [&](float sample) {
        const float clamped = std::clamp(sample, -1.0f, 1.0f);
        switch (m_sampleFormat) {
        case UInt8: {
            const long val = std::lround(clamped * 128.0f + 128.0f);
            rawBytes.push_back(static_cast<uint8_t>(std::clamp(val, 0l, 255l)));
            break;
        }
        case SInt8: {
            const long val = std::lround(clamped * 128.0f);
            const int8_t s = static_cast<int8_t>(std::clamp(val, -128l, 127l));
            rawBytes.push_back(static_cast<uint8_t>(s));
            break;
        }
        case Int16: {
            const long val = std::lround(clamped * 32768.0f);
            const uint16_t u = static_cast<uint16_t>(static_cast<int16_t>(std::clamp(val, -32768l, 32767l)));
            if (m_bigEndian) {
                rawBytes.push_back(static_cast<uint8_t>((u >> 8) & 0xFF));
                rawBytes.push_back(static_cast<uint8_t>(u & 0xFF));
            } else {
                rawBytes.push_back(static_cast<uint8_t>(u & 0xFF));
                rawBytes.push_back(static_cast<uint8_t>((u >> 8) & 0xFF));
            }
            break;
        }
        case Int24: {
            const long val = std::lround(clamped * 8388608.0f);
            const uint32_t u = static_cast<uint32_t>(static_cast<int32_t>(std::clamp(val, -8388608l, 8388607l)));
            if (m_bigEndian) {
                rawBytes.push_back(static_cast<uint8_t>((u >> 16) & 0xFF));
                rawBytes.push_back(static_cast<uint8_t>((u >> 8) & 0xFF));
                rawBytes.push_back(static_cast<uint8_t>(u & 0xFF));
            } else {
                rawBytes.push_back(static_cast<uint8_t>(u & 0xFF));
                rawBytes.push_back(static_cast<uint8_t>((u >> 8) & 0xFF));
                rawBytes.push_back(static_cast<uint8_t>((u >> 16) & 0xFF));
            }
            break;
        }
        case Int32: {
            const double val = std::round(static_cast<double>(clamped) * 2147483648.0);
            const int64_t cval = std::clamp(static_cast<int64_t>(val), static_cast<int64_t>(-2147483648LL), static_cast<int64_t>(2147483647LL));
            const uint32_t u = static_cast<uint32_t>(static_cast<int32_t>(cval));
            if (m_bigEndian) {
                rawBytes.push_back(static_cast<uint8_t>((u >> 24) & 0xFF));
                rawBytes.push_back(static_cast<uint8_t>((u >> 16) & 0xFF));
                rawBytes.push_back(static_cast<uint8_t>((u >> 8) & 0xFF));
                rawBytes.push_back(static_cast<uint8_t>(u & 0xFF));
            } else {
                rawBytes.push_back(static_cast<uint8_t>(u & 0xFF));
                rawBytes.push_back(static_cast<uint8_t>((u >> 8) & 0xFF));
                rawBytes.push_back(static_cast<uint8_t>((u >> 16) & 0xFF));
                rawBytes.push_back(static_cast<uint8_t>((u >> 24) & 0xFF));
            }
            break;
        }
        case Float32: {
            uint8_t buf[4];
            std::memcpy(buf, &sample, sizeof(float));
            if (m_bigEndian) {
                rawBytes.push_back(buf[3]);
                rawBytes.push_back(buf[2]);
                rawBytes.push_back(buf[1]);
                rawBytes.push_back(buf[0]);
            } else {
                rawBytes.insert(rawBytes.end(), buf, buf + 4);
            }
            break;
        }
        case ULaw: {
            int pcm = static_cast<int>(std::lround(clamped * 32767.0f));
            int sign = 0;
            if (pcm < 0) {
                sign = 0x80;
                pcm = -pcm;
            }
            pcm = std::min(pcm + 0x84, 0x7FFF);
            int exponent = 7;
            for (int expMask = 0x4000; (pcm & expMask) == 0 && exponent > 0; --exponent, expMask >>= 1) {
            }
            const int mantissa = (pcm >> (exponent + 3)) & 0x0F;
            rawBytes.push_back(static_cast<uint8_t>(~(sign | (exponent << 4) | mantissa)));
            break;
        }
        case ALaw: {
            int pcm = static_cast<int>(std::lround(clamped * 32767.0f));
            int mask = 0xD5;
            if (pcm < 0) {
                pcm = -pcm;
                mask = 0x55;
            }
            pcm = std::min(pcm, 0x7FFF);
            int exponent = 7;
            for (int expMask = 0x4000; (pcm & expMask) == 0 && exponent > 0; --exponent, expMask >>= 1) {
            }
            const int mantissa = (exponent == 0) ? ((pcm >> 4) & 0x0F) : ((pcm >> (exponent + 3)) & 0x0F);
            rawBytes.push_back(static_cast<uint8_t>(((exponent << 4) | mantissa) ^ mask));
            break;
        }
        }
    };

    if (channelsToRead == 1) {
        for (size_t i = 0; i < numSamples; ++i) {
            appendSample(channelBuffers[0][i]);
        }
    } else {
        for (size_t i = 0; i < numSamples; ++i) {
            for (size_t ch = 0; ch < channelsToRead; ++ch) {
                appendSample(channelBuffers[ch][i]);
            }
        }
    }

    m_lastByteCount = rawBytes.size();
    m_image = buildImageFromBytes(rawBytes, m_imageWidth);

    if (m_image.isNull()) {
        m_statusText = QStringLiteral("Not enough data for image");
    } else {
        m_statusText = QStringLiteral("%1 x %2 px  |  %3 ch  |  %4 KB")
                           .arg(m_image.width())
                           .arg(m_image.height())
                           .arg(maxChannels)
                           .arg(rawBytes.size() / 1024);
    }

    ++m_imageRevision;
    emit imageChanged();
}

QImage ImageViewerModel::buildImageFromBytes(const std::vector<uint8_t>& bytes, int width) const
{
    const size_t offset = static_cast<size_t>(std::max(0, m_byteOffset));
    if (bytes.size() <= offset || width <= 0) {
        return {};
    }

    const int bpp = bytesPerPixel();
    const size_t availableBytes = bytes.size() - offset;
    const size_t totalPixels = availableBytes / static_cast<size_t>(bpp);
    if (totalPixels == 0) {
        return {};
    }

    const int height = m_heightOverride > 0
        ? std::min(MAX_IMAGE_HEIGHT, m_heightOverride)
        : std::min(
            MAX_IMAGE_HEIGHT,
            std::max(1, static_cast<int>((totalPixels + static_cast<size_t>(width) - 1) / static_cast<size_t>(width))));

    QImage::Format qFmt = QImage::Format_RGB888;
    if (m_pixelFormat == RGBA8888 || m_pixelFormat == BGRA8888 || m_pixelFormat == PlanarRGBA) {
        qFmt = QImage::Format_RGBA8888;
    } else if (m_pixelFormat == Grayscale8) {
        qFmt = QImage::Format_Grayscale8;
    }

    QImage img(width, height, qFmt);
    img.fill(Qt::black);

    const uint8_t* src = bytes.data() + offset;

    if (m_pixelFormat == PlanarRGB || m_pixelFormat == PlanarRGBA) {
        const size_t planePixels = static_cast<size_t>(width) * static_cast<size_t>(height);
        const bool hasAlpha = (m_pixelFormat == PlanarRGBA);
        const int dstBpp = hasAlpha ? 4 : 3;

        for (int y = 0; y < height; ++y) {
            uint8_t* dst = img.scanLine(y);
            const size_t rowStart = static_cast<size_t>(y) * static_cast<size_t>(width);
            for (int x = 0; x < width; ++x) {
                const size_t idx = rowStart + static_cast<size_t>(x);
                dst[x * dstBpp + 0] = (idx < availableBytes) ? src[idx] : 0;
                dst[x * dstBpp + 1] = (planePixels + idx < availableBytes) ? src[planePixels + idx] : 0;
                dst[x * dstBpp + 2] = (2 * planePixels + idx < availableBytes) ? src[2 * planePixels + idx] : 0;
                if (hasAlpha) {
                    dst[x * dstBpp + 3] = (3 * planePixels + idx < availableBytes) ? src[3 * planePixels + idx] : 255;
                }
            }
        }
        return img;
    }

    const size_t rowBytes = static_cast<size_t>(width) * static_cast<size_t>(bpp);

    for (int y = 0; y < height; ++y) {
        const size_t srcOffset = static_cast<size_t>(y) * rowBytes;
        if (srcOffset >= availableBytes) {
            break;
        }
        const size_t copyBytes = std::min(rowBytes, availableBytes - srcOffset);
        uint8_t* dst = img.scanLine(y);

        if (m_pixelFormat == BGR888) {
            const size_t pxCount = copyBytes / 3;
            for (size_t x = 0; x < pxCount; ++x) {
                dst[x * 3 + 0] = src[srcOffset + x * 3 + 2];
                dst[x * 3 + 1] = src[srcOffset + x * 3 + 1];
                dst[x * 3 + 2] = src[srcOffset + x * 3 + 0];
            }
        } else if (m_pixelFormat == BGRA8888) {
            const size_t pxCount = copyBytes / 4;
            for (size_t x = 0; x < pxCount; ++x) {
                dst[x * 4 + 0] = src[srcOffset + x * 4 + 2];
                dst[x * 4 + 1] = src[srcOffset + x * 4 + 1];
                dst[x * 4 + 2] = src[srcOffset + x * 4 + 0];
                dst[x * 4 + 3] = src[srcOffset + x * 4 + 3];
            }
        } else {
            std::memcpy(dst, src + srcOffset, copyBytes);
        }
    }

    return img;
}
