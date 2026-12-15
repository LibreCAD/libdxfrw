// Private DWG writer stream transaction helpers.
#ifndef DRW_DWG_OUTPUT_STREAMS_H
#define DRW_DWG_OUTPUT_STREAMS_H

#include "../intern/dwgbufferw.h"

namespace drw_detail {

// Stage aliased streams and publish only after the complete record validates.
class DwgOutputStreams {
public:
    DwgOutputStreams(DRW::Version version, dwgBufferW* body,
                     dwgBufferW* strings, dwgBufferW* handles)
        : bodyDest(body),
          stringDest(strings && version > DRW::AC1018 ? strings : body),
          handleDest(handles && version > DRW::AC1014 ? handles : body) {
        bodyStage = *bodyDest;
        if (stringDest != bodyDest)
            stringStage = *stringDest;
        if (handleDest != bodyDest && handleDest != stringDest)
            handleStage = *handleDest;
    }

    dwgBufferW* body() { return &bodyStage; }
    dwgBufferW* strings() {
        return stringDest == bodyDest ? &bodyStage : &stringStage;
    }
    dwgBufferW* handles() {
        if (handleDest == bodyDest)
            return &bodyStage;
        return handleDest == stringDest ? &stringStage : &handleStage;
    }
    void commit() {
        bodyDest->swap(bodyStage);
        if (stringDest != bodyDest)
            stringDest->swap(stringStage);
        if (handleDest != bodyDest && handleDest != stringDest)
            handleDest->swap(handleStage);
    }

private:
    dwgBufferW *bodyDest, *stringDest, *handleDest;
    dwgBufferW bodyStage, stringStage, handleStage;
};

} // namespace drw_detail

#endif
