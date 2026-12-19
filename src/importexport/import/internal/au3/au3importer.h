/*
* Audacity: A Digital Audio Editor
*/
#pragma once

#include "modularity/ioc.h"
#include "context/iglobalcontext.h"
#include "trackedit/itracksinteraction.h"
#include "trackedit/iselectioncontroller.h"

#include "au3-import-export/Import.h"

#include "../../iimporter.h"
#include "importexport/labels/ilabelsimporter.h"

#include <map>
#include <memory>

namespace au::importexport {
class TempoDetection;

class Au3Importer : public IImporter, public muse::Contextable
{
    muse::ContextInject<au::context::IGlobalContext> globalContext{ this };
    muse::ContextInject<trackedit::ITracksInteraction> tracksInteraction{ this };
    muse::ContextInject<trackedit::ISelectionController> selectionController{ this };
    muse::ContextInject<ILabelsImporter> labelsImporter{ this };

public:
    Au3Importer(const muse::modularity::ContextPtr& ctx);
    ~Au3Importer() override;

    FileInfo fileInfo(const muse::io::path_t& filePath) override;

    bool import(const muse::io::path_t& filePath) override;
    bool importRaw(const muse::io::path_t& filePath, const RawImportOptions& options) override;
    bool importIntoTrack(const muse::io::path_t& filePath, trackedit::TrackId dstTrackId, muse::secs_t startTime) override;
    bool importFromSystemClipboard(const std::vector<muse::io::path_t>& filePaths, muse::secs_t startTime) override;
    std::vector<std::string> supportedExtensions() const override;

    std::optional<RawImportOptions> rawImportOptions(trackedit::TrackId trackId) const override;
    muse::async::Channel<trackedit::TrackId, RawImportOptions> rawImported() const override;

private:
    bool isProjectEmpty() const;
    bool importLegacyAup(const muse::io::path_t& filePath);
    bool importIntoTrackInternal(const muse::io::path_t& filePath, trackedit::TrackId dstTrackId, muse::secs_t startTime,
                                 bool applyProjectTitle, bool runTempoDetection);
    void applyImportedProjectTitleIfNeeded(const muse::io::path_t& filePath);
    void addImportedTracks(const muse::io::path_t& fileName, TrackHolders&& newTracks, std::vector<WaveTrack*>* outWaveTracks = nullptr);

    const std::unique_ptr<TempoDetection> m_tempoDetection;
    std::map<trackedit::TrackId, RawImportOptions> m_rawImportOptions;
    muse::async::Channel<trackedit::TrackId, RawImportOptions> m_rawImported;
};
}
