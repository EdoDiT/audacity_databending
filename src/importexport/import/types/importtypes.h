/*
* Audacity: A Digital Audio Editor
*/
#pragma once

#include <QObject>

#include "io/path.h"

namespace au::importexport {
class TempoDetectionPref
{
    Q_GADGET
public:
    enum class TempoDetection {
        ALWAYS = 0,
        WORKSPACE_DEPENDENT,
        NEVER
    };
    Q_ENUM(TempoDetection)
};
struct FileInfo
{
    muse::io::path_t path;
    double duration = 0.0;
    int trackCount = 0;

    bool isEmpty() const noexcept
    {
        return path.empty();
    }
};

/// Persisted "remember my choice" action for tempo detection dialogs on import.
enum class LoopAction
{
    Ask,
    MatchProjectToLoop,
    MatchLoopToProject,
    DoNothing,
};

enum class RawSampleEncoding
{
    Unsigned8Bit = 0,
    Signed8Bit,
    Signed16Bit,
    Signed24Bit,
    Signed32Bit,
    Float32Bit,
    ULaw,
    ALaw
};

struct RawImportOptions
{
    RawSampleEncoding encoding = RawSampleEncoding::Unsigned8Bit;
    bool bigEndian = false;
    int channels = 2;
    int64_t byteOffset = 0;
    int sampleRate = 44100;
};
}
