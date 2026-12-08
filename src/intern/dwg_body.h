#ifndef DWG_BODY_H
#define DWG_BODY_H

#include <cstdint>
#include <new>
#include <optional>
#include <utility>

#include "dwgbuffer.h"
#include "dwgbufferw.h"

namespace drw_detail {

template <typename Reset>
class DwgBodyReader final {
public:
    DwgBodyReader(dwgBuffer* source, Reset reset)
        : source_(source), reset_(std::move(reset)) {
        reset_();
        if (source_ == nullptr)
            return;
        try {
            body_.emplace(source_->forkIndependent());
            good_ = body_->isGood();
        } catch (const std::bad_alloc&) {
            good_ = false;
        }
    }

    ~DwgBodyReader() {
        if (committed_)
            return;
        if (source_ != nullptr)
            source_->invalidate();
        reset_();
    }

    DwgBodyReader(const DwgBodyReader&) = delete;
    DwgBodyReader& operator=(const DwgBodyReader&) = delete;

    bool good() const noexcept { return good_; }
    dwgBuffer& body() noexcept { return *body_; }
    dwgBuffer* source() const noexcept { return source_; }

    bool commit(dwgBuffer& cursor) noexcept {
        if (!good_ || source_ == nullptr || !cursor.isGood())
            return false;
        try {
            *source_ = cursor;
        } catch (const std::bad_alloc&) {
            return false;
        }
        committed_ = true;
        return true;
    }

private:
    dwgBuffer* source_{nullptr};
    Reset reset_;
    std::optional<dwgBuffer> body_;
    bool good_{false};
    bool committed_{false};
};

class DwgBodyWriter final {
public:
    DwgBodyWriter(dwgBufferW* body, dwgBufferW* strings,
                  dwgBufferW* handles, std::int16_t& objectType) noexcept
        : bodyTarget_(body), stringTarget_(strings != nullptr ? strings : body),
          handleTarget_(handles != nullptr ? handles : body),
          stringSource_(strings), handleSource_(handles),
          objectType_(&objectType), originalObjectType_(objectType) {
        if (bodyTarget_ == nullptr)
            return;
        try {
            bodyStage_.emplace(*bodyTarget_);
            bodyStageBuffer_ = &*bodyStage_;
            if (stringTarget_ == bodyTarget_) {
                stringStageBuffer_ = bodyStageBuffer_;
            } else {
                stringStage_.emplace(*stringTarget_);
                stringStageBuffer_ = &*stringStage_;
            }
            if (handleTarget_ == bodyTarget_) {
                handleStageBuffer_ = bodyStageBuffer_;
            } else if (handleTarget_ == stringTarget_) {
                handleStageBuffer_ = stringStageBuffer_;
            } else {
                handleStage_.emplace(*handleTarget_);
                handleStageBuffer_ = &*handleStage_;
            }
            stagedLinks_.emplace(bodyTarget_, handleTarget_, bodyStageBuffer_,
                                 handleStageBuffer_);
            good_ = stagedLinks_->valid();
        } catch (const std::bad_alloc&) {
            good_ = false;
        }
    }

    ~DwgBodyWriter() {
        if (!committed_ && objectType_ != nullptr)
            *objectType_ = originalObjectType_;
    }

    DwgBodyWriter(const DwgBodyWriter&) = delete;
    DwgBodyWriter& operator=(const DwgBodyWriter&) = delete;

    bool good() const noexcept { return good_; }
    dwgBufferW* body() const noexcept { return bodyStageBuffer_; }
    dwgBufferW* strings() const noexcept {
        return stringSource_ != nullptr ? stringStageBuffer_ : nullptr;
    }
    dwgBufferW* handles() const noexcept {
        return handleSource_ != nullptr ? handleStageBuffer_ : nullptr;
    }

    void setObjectType(std::int16_t value) noexcept {
        *objectType_ = value;
    }

    bool commit() noexcept {
        if (!good_ || bodyStageBuffer_ == nullptr
            || stringStageBuffer_ == nullptr || handleStageBuffer_ == nullptr
            || !bodyStageBuffer_->isGood() || !stringStageBuffer_->isGood()
            || !handleStageBuffer_->isGood())
            return false;
        bodyTarget_->swap(*bodyStageBuffer_);
        if (stringTarget_ != bodyTarget_)
            stringTarget_->swap(*stringStageBuffer_);
        if (handleTarget_ != bodyTarget_ && handleTarget_ != stringTarget_)
            handleTarget_->swap(*handleStageBuffer_);
        committed_ = true;
        return true;
    }

private:
    dwgBufferW* bodyTarget_{nullptr};
    dwgBufferW* stringTarget_{nullptr};
    dwgBufferW* handleTarget_{nullptr};
    dwgBufferW* stringSource_{nullptr};
    dwgBufferW* handleSource_{nullptr};
    std::int16_t* objectType_{nullptr};
    std::int16_t originalObjectType_{0};
    DwgBufferStage bodyStage_;
    DwgBufferStage stringStage_;
    DwgBufferStage handleStage_;
    dwgBufferW* bodyStageBuffer_{nullptr};
    dwgBufferW* stringStageBuffer_{nullptr};
    dwgBufferW* handleStageBuffer_{nullptr};
    std::optional<ScopedDwgStagedLegacyEntityLinks> stagedLinks_;
    bool good_{false};
    bool committed_{false};
};

} // namespace drw_detail

#endif // DWG_BODY_H
