namespace {

bool encodeMLeaderColorField(const DRW_MLeaderStyle& style, int code,
                             std::int32_t& raw) noexcept {
    dxfMLeaderColor::Value color{mleaderInt32Value(style, code), -1, 0u};
    const UTF8STRING* name = nullptr;
    const UTF8STRING* bookName = nullptr;
    std::uint8_t flags = 0u;
    std::uint16_t index = 0u;
    bool metadataPresent = false;
    switch (code) {
    case 91:
        color.rgb24 = style.leaderColorRgb;
        color.method = style.leaderColorDwgMethod;
        name = &style.leaderColorName;
        bookName = &style.leaderColorBookName;
        flags = style.leaderColorDwgFlags;
        index = style.leaderColorDwgIndex;
        metadataPresent = style.leaderColorDwgMetadataPresent;
        break;
    case 93:
        color.rgb24 = style.textColorRgb;
        color.method = style.textColorDwgMethod;
        name = &style.textColorName;
        bookName = &style.textColorBookName;
        flags = style.textColorDwgFlags;
        index = style.textColorDwgIndex;
        metadataPresent = style.textColorDwgMetadataPresent;
        break;
    case 94:
        color.rgb24 = style.blockColorRgb;
        color.method = style.blockColorDwgMethod;
        name = &style.blockColorName;
        bookName = &style.blockColorBookName;
        flags = style.blockColorDwgFlags;
        index = style.blockColorDwgIndex;
        metadataPresent = style.blockColorDwgMetadataPresent;
        break;
    default:
        return false;
    }
    return name != nullptr && bookName != nullptr && name->empty()
        && bookName->empty() && flags == 0u && index == 0u
        && (!metadataPresent || color.method != 0u)
        && dxfMLeaderColor::encodeDxf(color, raw);
}

double mleaderDoubleValue(const DRW_MLeaderStyle& style, int code) noexcept {
    switch (code) {
    case 40: return style.firstSegmentAngle;
    case 41: return style.secondSegmentAngle;
    case 42: return style.landingGap;
    case 43: return style.landingDistance;
    case 44: return style.arrowHeadSize;
    case 45: return style.textHeight;
    case 46: return style.alignSpace;
    case 47: return style.blockScale.x;
    case 49: return style.blockScale.y;
    case 140: return style.blockScale.z;
    case 141: return style.blockRotation;
    case 142: return style.scaleFactor;
    case 143: return style.breakSize;
    default: return std::numeric_limits<double>::quiet_NaN();
    }
}

void setMLeaderDoubleValue(DRW_MLeaderStyle& style, int code,
                           double value) noexcept;
void setMLeaderHandleValue(DRW_MLeaderStyle& style, int code,
                           std::uint32_t value) noexcept;
void setMLeaderInt32Value(DRW_MLeaderStyle& style, int code,
                          std::int32_t value) noexcept;
void setMLeaderStringValue(DRW_MLeaderStyle& style, int code,
                           const std::string& value);
bool mleaderColorValuesEqual(const DRW_MLeaderStyle& left,
                             const DRW_MLeaderStyle& right,
                             int code) noexcept;

std::vector<int> changedMLeaderFieldCodes(
        const DRW_MLeaderStyle& value,
        const DRW_MLeaderStyle& original) {
    std::vector<int> changedCodes;
    changedCodes.reserve(mleaderDoubleCodes.size()
        + mleaderInt32Codes.size() + mleaderStringCodes.size()
        + mleaderHandleCodes.size());
    for (int code : mleaderDoubleCodes) {
        if (mleaderDoubleValue(value, code)
            == mleaderDoubleValue(original, code))
            continue;
        changedCodes.push_back(code);
    }
    for (int code : mleaderInt32Codes) {
        const bool equal = isMLeaderColorCode(code)
            ? mleaderColorValuesEqual(value, original, code)
            : mleaderInt32Value(value, code)
                == mleaderInt32Value(original, code);
        if (equal)
            continue;
        changedCodes.push_back(code);
    }
    for (int code : mleaderStringCodes) {
        if (mleaderStringValue(value, code)
            == mleaderStringValue(original, code))
            continue;
        changedCodes.push_back(code);
    }
    for (int code : mleaderHandleCodes) {
        if (mleaderHandleValue(value, code)
            == mleaderHandleValue(original, code))
            continue;
        changedCodes.push_back(code);
    }
    return changedCodes;
}

bool supportedMLeaderEditSet(const std::vector<int>& codes) noexcept {
    if (codes.size() <= 1u)
        return true;
    if (std::all_of(codes.begin(), codes.end(), isMLeaderDoubleCode))
        return true;
    // The three packed CMC values are independent when each source field is a
    // unique INTEGER and its containing CMC has no unmodeled extensions.
    if (std::all_of(codes.begin(), codes.end(), isMLeaderColorCode))
        return true;
    // Description and default text are separately modeled UTF-8 strings.
    if (std::all_of(codes.begin(), codes.end(), isMLeaderStringCode))
        return true;

    // Selected AC1027 profiles admit either or both independent group-90 and
    // group-92 INT32 scalars alongside mapped DOUBLE fields. Other mixed
    // field families remain on their existing single-field routes.
    const std::size_t int32Count = static_cast<std::size_t>(std::count_if(
        codes.begin(), codes.end(), [](int code) {
            return !isMLeaderDoubleCode(code);
        }));
    const bool hasGroup90 = std::find(codes.begin(), codes.end(), 90)
        != codes.end();
    const bool hasGroup92 = std::find(codes.begin(), codes.end(), 92)
        != codes.end();
    const std::size_t expectedInt32Count =
        static_cast<std::size_t>(hasGroup90)
        + static_cast<std::size_t>(hasGroup92);
    return expectedInt32Count != 0u && int32Count == expectedInt32Count
        && std::all_of(codes.begin(), codes.end(), [](int code) {
            return code == 90 || code == 92 || isMLeaderDoubleCode(code);
        });
}

bool copyMLeaderField(DRW_MLeaderStyle& destination,
                      const DRW_MLeaderStyle& source, int code) {
    if (isMLeaderDoubleCode(code))
        setMLeaderDoubleValue(destination, code,
                              mleaderDoubleValue(source, code));
    else if (isMLeaderHandleCode(code))
        setMLeaderHandleValue(destination, code,
                              mleaderHandleValue(source, code));
    else if (isMLeaderColorCode(code))
        return copyMLeaderColorField(destination, source, code);
    else if (isMLeaderInt32Code(code))
        setMLeaderInt32Value(destination, code,
                             mleaderInt32Value(source, code));
    else if (isMLeaderStringCode(code))
        setMLeaderStringValue(destination, code,
                              mleaderStringValue(source, code));
    else
        return false;
    return true;
}

bool mleaderRawFieldMatches(const DRW_Variant& field,
                            const DRW_MLeaderStyle& original,
                            int code) noexcept {
    if (isMLeaderColorCode(code)) {
        if (field.type() != DRW_Variant::INTEGER)
            return false;
        dxfMLeaderColor::Value parsed;
        return dxfMLeaderColor::decodeDxf(field.i_val(), parsed)
            && mleaderColorFieldsEqual(original, code, parsed);
    }
    if (isMLeaderInt32Code(code))
        return field.i_val() == mleaderInt32Value(original, code);
    if (isMLeaderHandleCode(code)) {
        if (field.content.s == nullptr)
            return false;
        std::uint32_t parsed = 0u;
        return parseMLeaderHandleText(*field.content.s, parsed)
            && parsed == mleaderHandleValue(original, code);
    }
    if (isMLeaderStringCode(code))
        return field.content.s != nullptr
            && *field.content.s == mleaderStringValue(original, code);
    return isMLeaderDoubleCode(code)
        && field.d_val() == mleaderDoubleValue(original, code);
}

void setMLeaderDoubleValue(DRW_MLeaderStyle& style, int code,
                           double value) noexcept {
    switch (code) {
    case 40: style.firstSegmentAngle = value; break;
    case 41: style.secondSegmentAngle = value; break;
    case 42: style.landingGap = value; break;
    case 43: style.landingDistance = value; break;
    case 44: style.arrowHeadSize = value; break;
    case 45: style.textHeight = value; break;
    case 46: style.alignSpace = value; break;
    case 47: style.blockScale.x = value; break;
    case 49: style.blockScale.y = value; break;
    case 140: style.blockScale.z = value; break;
    case 141: style.blockRotation = value; break;
    case 142: style.scaleFactor = value; break;
    case 143: style.breakSize = value; break;
    default: break;
    }
}

bool mleaderFieldSlot(const DRW_RawDxfObject& raw, int code,
        std::size_t& slot) noexcept {
    if (!isMLeaderDoubleCode(code) && !isMLeaderInt32Code(code)
        && !isMLeaderStringCode(code) && !isMLeaderHandleCode(code))
        return false;
    slot = noMLeaderFieldSlot;
    const DRW_Variant::TYPE expectedType = isMLeaderDoubleCode(code)
        ? DRW_Variant::DOUBLE
        : (isMLeaderStringCode(code) || isMLeaderHandleCode(code))
            ? DRW_Variant::STRING : DRW_Variant::INTEGER;
    unsigned applicationDepth = 0u;
    unsigned styleMarkers = 0u;
    unsigned matchingFields = 0u;
    bool inStyleBody = false;
    for (std::size_t i = 0u; i < raw.groups.size(); ++i) {
        const auto& field = raw.groups[i];
        const int fieldCode = field.code();
        if (fieldCode == 102) {
            if (field.type() != DRW_Variant::STRING || !field.content.s)
                return false;
            const std::string& value = *field.content.s;
            if (value == "}") {
                if (applicationDepth == 0u)
                    return false;
                --applicationDepth;
            } else if (!value.empty() && value.front() == '{') {
                if (++applicationDepth > DRW::kMaxDxfApplicationGroupNesting)
                    return false;
            } else {
                return false;
            }
            continue;
        }
        if (applicationDepth != 0u)
            continue;
        if (fieldCode >= 1000) {
            inStyleBody = false;
            continue;
        }
        if (fieldCode == 100) {
            if (field.type() != DRW_Variant::STRING || !field.content.s)
                return false;
            inStyleBody = *field.content.s == "AcDbMLeaderStyle";
            if (inStyleBody && ++styleMarkers != 1u)
                return false;
            continue;
        }
        // Groups 91, 93 and 94 are CMC fields. This transaction supports only
        // their source-bound packed color groups; do not rewrite if a separate
        // truecolor, name/book, transparency or another CMC extension is also
        // present.
        if (isMLeaderColorCode(code) && inStyleBody
            && fieldCode >= 420 && fieldCode <= 449)
            return false;
        if (!inStyleBody || fieldCode != code)
            continue;
        if (field.type() != expectedType
            || (expectedType == DRW_Variant::DOUBLE
                && !std::isfinite(field.d_val()))
            || (expectedType == DRW_Variant::STRING && !field.content.s)
            || ++matchingFields != 1u)
            return false;
        slot = i;
    }
    return applicationDepth == 0u && styleMarkers == 1u
        && matchingFields <= 1u;
}

bool mleaderPayloadEqual(const DRW_MLeaderStyle& left,
        const DRW_MLeaderStyle& right, DRW::Version version) {
    dwgBufferW leftBody, leftStrings, leftHandles;
    dwgBufferW rightBody, rightStrings, rightHandles;
    return left.encodeDwg(version, &leftBody, &leftStrings, &leftHandles)
        && right.encodeDwg(version, &rightBody, &rightStrings, &rightHandles)
        && leftBody.data() == rightBody.data()
        && leftBody.bitPos() == rightBody.bitPos()
        && leftStrings.data() == rightStrings.data()
        && leftStrings.bitPos() == rightStrings.bitPos()
        && leftHandles.data() == rightHandles.data()
        && leftHandles.bitPos() == rightHandles.bitPos();
}

// Compare retained typed state directly. Encoding as DWG is a stronger and
// different question: a DXF CMC can retain an ACI-zero/method combination
// that this DWG encoder deliberately rejects as noncanonical. Source snapshot
// checks must still detect edits without turning that encoding limitation into
// a refusal to write the typed state to DXF.
bool mleaderTypedPayloadEqual(const DRW_MLeaderStyle& left,
        const DRW_MLeaderStyle& right) noexcept {
    if (left.styleVersion != right.styleVersion)
        return false;
    for (const int code : mleaderDoubleCodes)
        if (mleaderDoubleValue(left, code) != mleaderDoubleValue(right, code))
            return false;
    for (const int code : mleaderInt32Codes) {
        if (isMLeaderColorCode(code)) {
            if (!mleaderColorValuesEqual(left, right, code))
                return false;
        } else if (mleaderInt32Value(left, code)
                   != mleaderInt32Value(right, code)) {
            return false;
        }
    }
    for (const int code : mleaderStringCodes)
        if (mleaderStringValue(left, code) != mleaderStringValue(right, code))
            return false;
    for (const int code : mleaderHandleCodes)
        if (mleaderHandleValue(left, code) != mleaderHandleValue(right, code))
            return false;
    return true;
}

bool mleaderPayloadBodyAndStringsEqual(const DRW_MLeaderStyle& left,
        const DRW_MLeaderStyle& right, DRW::Version version) {
    dwgBufferW leftBody, leftStrings, leftHandles;
    dwgBufferW rightBody, rightStrings, rightHandles;
    return left.encodeDwg(version, &leftBody, &leftStrings, &leftHandles)
        && right.encodeDwg(version, &rightBody, &rightStrings, &rightHandles)
        && leftBody.data() == rightBody.data()
        && leftBody.bitPos() == rightBody.bitPos()
        && leftStrings.data() == rightStrings.data()
        && leftStrings.bitPos() == rightStrings.bitPos();
}

bool sameNamedResourceRaw(const DRW_RawDxfObject& left,
        const DRW_RawDxfObject& right) noexcept {
    if (left.name != right.name || left.handle != right.handle
        || left.parentHandle != right.parentHandle
        || left.m_version != right.m_version
        || left.hasRawValues != right.hasRawValues
        || left.rawValues != right.rawValues
        || left.groups.size() != right.groups.size())
        return false;
    for (std::size_t i = 0u; i < left.groups.size(); ++i)
        if (!retainedVariantEqual(left.groups[i], right.groups[i]))
            return false;
    return true;
}
} // namespace

void dx_iface::retainAerialDwgMLeaderPublication(const DRW_DwgFramePublication& event) noexcept {
    if (event.m_version != DRW::AC1024 || cData == nullptr || typeid(*this) != typeid(dx_iface)
        || m_classEvidenceReadData != cData || m_classEvidenceReadAttempt == 0u
        || cData->m_classEvidenceOwner != this
        || cData->m_classEvidenceAttempt != m_classEvidenceReadAttempt
        || cData->m_classEvidenceGeneration != cData->importGeneration)
        return;
    const auto style = std::find(ac1024AerialMLeaderHandles.begin(),
        ac1024AerialMLeaderHandles.end(), event.m_handle);
    if (style != ac1024AerialMLeaderHandles.end()
        && (event.m_recordName == "MLEADERSTYLE" || event.m_className == "AcDbMLeaderStyle")) {
        auto& receipt = m_dwgAerialMLeaderPublications[static_cast<std::size_t>(
            style - ac1024AerialMLeaderHandles.begin())];
        const bool first = receipt.generation == 0u;
        receipt = {};
        receipt.generation = cData->importGeneration;
        if (first && event.m_recordName == "MLEADERSTYLE" && event.m_className == "AcDbMLeaderStyle"
            && event.m_reactorHandles.size() == 1u && event.m_controlHandles.empty()) {
            try {
                receipt.publication = event;
                receipt.attempt = m_classEvidenceReadAttempt;
            } catch (...) { receipt.attempt = 0u; }
        }
        return;
    }
    if ((event.m_handle != 0x14u && event.m_handle != 0x11u)
        || m_dwgAerialMLeaderTableCaptureFailed)
        return;
    const auto record = event.m_handle == 0x14u ? 57 : 53;
    const char* name = event.m_handle == 0x14u ? "linetype" : "text style";
    if (event.m_recordName != name || event.m_encodedType != record || event.m_resolvedType != record
        || !event.m_hasSourceLocation || event.m_sourceOffsetSpace != DRW_DwgFrameOffsetSpace::DecodedBuffer
        || event.m_isEntity || event.m_isCustomClass
        || event.m_carrier != DRW_DwgFramePublication::Carrier::Typed) {
        m_dwgAerialMLeaderTableCaptureFailed = true;
        return;
    }
    // The typed callback occurs before publication. Copy only the bounded
    // simple symbol rows used by this physical resource graph.
    try {
        if (event.m_handle == 0x14u) {
            const auto* row = uniqueDwgSourceRecord(cData->lineTypes, event.m_handle);
            if (m_dwgAerialMLeaderLType || !row || row->name != "ByBlock" || row->parentHandle != 5u
                || !row->path.empty() || !row->segments.empty() || !row->shapeHandles.empty()
                || row->desc.size() > 256u || !row->appData.empty() || !row->extData.empty()
                || !row->reactorHandles.empty() || !row->pendingAppIdResolutions.empty()
                || !row->pendingLayerRefResolutions.empty() || row->xDictHandle != 0u)
                m_dwgAerialMLeaderTableCaptureFailed = true;
            else
                m_dwgAerialMLeaderLType = *row;
        } else {
            const auto* row = uniqueDwgSourceRecord(cData->textStyles, event.m_handle);
            if (m_dwgAc1024StandardTextStyle || !row || row->name != "Standard" || row->parentHandle != 3u
                || row->font != "txt" || !row->bigFont.empty() || !row->appData.empty() || !row->extData.empty()
                || !row->reactorHandles.empty() || !row->pendingAppIdResolutions.empty()
                || !row->pendingLayerRefResolutions.empty() || row->xDictHandle != 0u)
            {
                m_dwgAerialMLeaderTableCaptureFailed = true;
                m_dwgAc1024StandardTextStyle.reset();
            } else {
                m_dwgAc1024StandardTextStyle = *row;
            }
        }
    } catch (...) { m_dwgAerialMLeaderTableCaptureFailed = true; }
}

void dx_iface::finishAerialDwgMLeaderSource() noexcept {
    if (cData == nullptr || cData->sourceVersion != DRW::AC1024
        || typeid(*this) != typeid(dx_iface)
        || !cData->hasNamedObjectDictionary || cData->namedObjectDictionary.handle != 0xCu)
        return;
    try {
        const auto* dictionary = uniqueDwgSourceRecord(cData->dictionaries, 0x147u);
        if (!dictionary || dictionary->parentHandle != 0xCu || dictionary->m_entries.size() != 2u)
            return;
        const auto& root = cData->namedObjectDictionary.m_entries;
        if (std::none_of(root.begin(), root.end(), [](const auto& entry) {
                return entry.m_name == "ACAD_MLEADERSTYLE" && entry.m_handle == 0x147u;
            }) || std::none_of(dictionary->m_entries.begin(), dictionary->m_entries.end(), [](const auto& entry) {
                return entry.m_name == "Standard" && entry.m_handle == 0x148u;
            }) || std::none_of(dictionary->m_entries.begin(), dictionary->m_entries.end(), [](const auto& entry) {
                return entry.m_name == "Annotative" && entry.m_handle == 0x157u;
            }))
            return;
        // Recognize the candidate from its imported graph before checking its
        // physical evidence. A missing or damaged frame must fail the guard.
        m_dwgAerialMLeaderSourceRecognized = true;
        m_dwgAerialMLeaderReadOwner = cData;
        if (!hasAc1024DwgRootMember(*cData, "ACAD_MLEADERSTYLE", 0x147u))
            return;
        const auto* rawDictionary = boundAc1024DwgStandardObject(*cData, *dictionary, dwgObjType::DICTIONARY);
        if (!rawDictionary || !dx_ac1024_mleaderstyle_wire::observeDictionary(*rawDictionary, *dictionary))
            return;
        std::array<const DRW_UnsupportedObject*, 2> frames{};
        for (std::size_t index = 0; index < frames.size(); ++index) {
            const auto handle = ac1024AerialMLeaderHandles[index];
            const auto* model = uniqueDwgSourceRecord(cData->mLeaderStyles, handle);
            const auto raw = cData->m_opaqueDwgSourceFrames.find({cData->importGeneration, handle});
            if (!model || raw == cData->m_opaqueDwgSourceFrames.end()
                || !dx_ac1024_mleaderstyle_wire::observeStyle(raw->second, *model))
                return;
            frames[index] = &raw->second;
        }
        for (std::size_t index = 0; index < frames.size(); ++index)
            m_dwgAerialMLeaderBodies[index] = frames[index]->m_rawBytes;
    } catch (...) { m_dwgAerialMLeaderBodies = {}; }
}

bool dx_iface::hasQualifiedAc1024DwgAerialMLeaderStyles(DRW_Class* outputClass) const noexcept {
    if (cData == nullptr || m_dwgAerialMLeaderReadOwner != cData || !m_dwgAerialMLeaderSourceRecognized
        || !m_dwgAerialMLeaderLType || !m_dwgAc1024StandardTextStyle || m_dwgAerialMLeaderTableCaptureFailed
        || !hasAc1024DwgRootMember(*cData, "ACAD_MLEADERSTYLE", 0x147u)
        || !cData->hasCompleteDwgDictionaryEntry(0x147u, "Standard", 0x148u)
        || !cData->hasCompleteDwgDictionaryEntry(0x147u, "Annotative", 0x157u))
        return false;
    try {
        const auto* lineType = uniqueDwgSourceRecord(cData->lineTypes, 0x14u);
        const auto* textStyle = uniqueDwgSourceRecord(cData->textStyles, 0x11u);
        const auto* dictionary = uniqueDwgSourceRecord(cData->dictionaries, 0x147u);
        if (!lineType || !textStyle || !dictionary
            || !lineTypeSourceEqual(*m_dwgAerialMLeaderLType, *lineType, DRW::AC1024)
            || !verifiedStyleSourceModelMatches(*m_dwgAc1024StandardTextStyle, *textStyle, *cData))
            return false;
        const auto* owner = boundAc1024DwgStandardObject(*cData, *dictionary, dwgObjType::DICTIONARY);
        if (!owner || !dx_ac1024_mleaderstyle_wire::observeDictionary(*owner, *dictionary))
            return false;
        const auto& ownerEvent = cData->m_standardDwgObjectFrames.at({cData->importGeneration, 0x147u}).publication;
        const auto sameLocation = [](const auto& a, const auto& b) {
            return a.m_sourceMapOrdinal == b.m_sourceMapOrdinal
                || (a.m_sourceOffsetSpace == b.m_sourceOffsetSpace && a.m_sourceOffset == b.m_sourceOffset);
        };
        const auto& first = m_dwgAerialMLeaderPublications[0].publication;
        const auto& second = m_dwgAerialMLeaderPublications[1].publication;
        if (first.m_classStreamOrdinal != second.m_classStreamOrdinal || sameLocation(first, second)
            || sameLocation(first, ownerEvent) || sameLocation(second, ownerEvent))
            return false;
        DRW_Class sourceClass;
        for (std::size_t index = 0; index < ac1024AerialMLeaderHandles.size(); ++index) {
            const auto handle = ac1024AerialMLeaderHandles[index];
            const auto* model = uniqueDwgSourceRecord(cData->mLeaderStyles, handle);
            const auto* raw = boundAc1024DwgClassObject(*cData, handle, m_dwgAerialMLeaderPublications[index],
                index == 0u && outputClass ? &sourceClass : nullptr);
            if (!model || !raw || m_dwgAerialMLeaderBodies[index] != raw->m_rawBytes
                || !dx_ac1024_mleaderstyle_wire::observeStyle(*raw, *model))
                return false;
        }
        if (outputClass != nullptr) {
            sourceClass.instanceCount = 2;
            *outputClass = std::move(sourceClass);
        }
        return true;
    } catch (...) { return false; }
}

void dx_iface::retainAerialDwgTableStylePublication(const DRW_DwgFramePublication& event) noexcept {
    if (event.m_version != DRW::AC1024 || event.m_handle != 0x87u
        || (event.m_recordName != "TABLESTYLE" && event.m_className != "AcDbTableStyle")
        || typeid(*this) != typeid(dx_iface) || m_classEvidenceReadData != cData
        || m_classEvidenceReadAttempt == 0u || cData->m_classEvidenceOwner != this
        || cData->m_classEvidenceAttempt != m_classEvidenceReadAttempt
        || cData->m_classEvidenceGeneration != cData->importGeneration)
        return;
    auto& receipt = m_dwgAerialTableStylePublication;
    const bool first = receipt.generation == 0u;
    receipt.generation = cData->importGeneration;
    receipt.attempt = 0u;
    if (!first || event.m_recordName != "TABLESTYLE" || event.m_className != "AcDbTableStyle"
        || !event.m_controlHandles.empty())
        return;
    try {
        receipt.publication = event;
        receipt.attempt = m_classEvidenceReadAttempt;
    } catch (...) { receipt.attempt = 0u; }
}

bool dx_iface::requiresAc1024AerialDwgTableStyleProof(const dx_data& data) const noexcept {
    if (data.sourceFormat != dx_source_format::DWG || data.sourceVersion != DRW::AC1024)
        return false;
    if (m_dwgAerialTableStyleReadOwner == &data)
        return true;
    const auto& nod = data.namedObjectDictionary;
    return data.hasNamedObjectDictionary && nod.handle == 0xCu
        && std::any_of(nod.m_entries.begin(), nod.m_entries.end(), [](const auto& entry) {
            return entry.m_name == "ACAD_TABLESTYLE" && entry.m_handle == 0x86u;
        })
        && std::any_of(data.tableStyles.begin(), data.tableStyles.end(), [](const auto& style) {
            return style.handle == 0x87u && style.parentHandle == 0x86u
                && style.xDictHandle == 0x238u && style.m_name == "Standard";
        });
}

void dx_iface::finishAerialDwgTableStyleSource() noexcept {
    if (cData == nullptr || typeid(*this) != typeid(dx_iface)
        || !requiresAc1024AerialDwgTableStyleProof(*cData))
        return;
    // Keep the candidate bound to the importer even when physical proof fails.
    m_dwgAerialTableStyleReadOwner = cData;
    try {
        const auto* style = uniqueDwgSourceRecord(cData->tableStyles, 0x87u);
        const auto* raw = boundAc1024DwgClassObject(*cData, 0x87u, m_dwgAerialTableStylePublication, nullptr);
        if (style && raw && dx_ac1024_tablestyle_wire::observeStyle(*raw, *style))
            m_dwgAerialTableStyleBody = raw->m_rawBytes;
    } catch (...) { m_dwgAerialTableStyleBody.clear(); }
}

bool dx_iface::hasQualifiedAc1024AerialDwgTableStyle(const dx_data& data,
                                                     DRW_Class* outputClass) const noexcept {
    if (m_dwgAerialTableStyleReadOwner != &data || m_dwgAerialTableStyleBody.empty()
        || !m_dwgAc1024StandardTextStyle)
        return false;
    try {
        if (!hasAc1024DwgRootMember(data, "ACAD_TABLESTYLE", 0x86u)
            || !data.hasCompleteDwgDictionaryEntry(0x86u, "Standard", 0x87u))
            return false;
        const auto* style = uniqueDwgSourceRecord(data.tableStyles, 0x87u);
        const auto* dictionary = uniqueDwgSourceRecord(data.dictionaries, 0x86u);
        const auto* extension = uniqueDwgSourceRecord(data.dictionaries, 0x238u);
        const auto* textStyle = uniqueDwgSourceRecord(data.textStyles, 0x11u);
        if (!style || !dictionary || !extension || !textStyle
            || !verifiedStyleSourceModelMatches(*m_dwgAc1024StandardTextStyle, *textStyle, data))
            return false;
        DRW_Class row;
        const auto* rawStyle = boundAc1024DwgClassObject(data, 0x87u, m_dwgAerialTableStylePublication, &row);
        const auto* rawDictionary = boundAc1024DwgStandardObject(data, *dictionary, dwgObjType::DICTIONARY);
        const auto* rawExtension = boundAc1024DwgStandardObject(data, *extension, dwgObjType::DICTIONARY);
        if (!rawStyle || !rawDictionary || !rawExtension || row.proxyFlag != 4095
            || m_dwgAerialTableStyleBody != rawStyle->m_rawBytes
            || !dx_ac1024_tablestyle_wire::observeStyle(*rawStyle, *style)
            || !dx_ac1024_tablestyle_wire::observeDictionary(*rawDictionary, *dictionary)
            || !dx_ac1024_tablestyle_wire::observeDictionary(*rawExtension, *extension))
            return false;
        const auto& styleEvent = m_dwgAerialTableStylePublication.publication;
        for (const auto handle : {0x86u, 0x238u}) {
            const auto& event = data.m_standardDwgObjectFrames.at({data.importGeneration, handle}).publication;
            if (event.m_sourceMapOrdinal == styleEvent.m_sourceMapOrdinal
                || (event.m_sourceOffsetSpace == styleEvent.m_sourceOffsetSpace
                    && event.m_sourceOffset == styleEvent.m_sourceOffset))
                return false;
        }
        if (outputClass) {
            row.instanceCount = 1;
            *outputClass = std::move(row);
        }
        return true;
    } catch (...) { return false; }
}

bool dx_iface::inspectAerialDwgTableStyleTables(const dxfRW::DxfTablesWriteView& view) noexcept {
    if (m_dwgTableStyleOutputSources.count(0x87u) == 0u || cData == nullptr
        || !requiresAc1024AerialDwgTableStyleProof(*cData))
        return true;
    if (!dxfW || view.version != DRW::AC1024 || m_dwgAerialTableStyleTablesInspected
        || !hasQualifiedAc1024AerialDwgTableStyle(*cData))
        return false;
    try {
        const auto emitted = dxfW->dxfWriteEmittedSourceTableHandle(0x11u);
        if (emitted == 0u || emitted == DRW::NoHandle)
            return false;
        const auto& source = *m_dwgAc1024StandardTextStyle;
        std::size_t seen = 0u;
        bool nameMatches = true;
        const bool inspected = dx_standard_output::inspectSelected(view,
            [&](std::string_view name, std::uint32_t handle) {
                if (handle != emitted) return false;
                nameMatches = nameMatches && name == "STYLE";
                return true;
            },
            [&](const auto&, std::string_view body) {
                dx_standard_output::Decoder decoder(view);
                return ++seen == 1u && decoder.decodeRecord<DRW_Textstyle>(body,
                    [&](const DRW_Textstyle& actual) {
                        return actual.handle == emitted && actual.parentHandle == 3u
                            && asciiIdentifierEquals(actual.name, "STANDARD")
                            && actual.flags == source.flags && actual.height == source.height
                            && actual.width == source.width && actual.oblique == source.oblique
                            && actual.genFlag == source.genFlag && actual.lastHeight == source.lastHeight
                            && actual.font == source.font && actual.bigFont == source.bigFont
                            && actual.fontFamily == source.fontFamily;
                    });
            });
        m_dwgAerialTableStyleTablesInspected = inspected && nameMatches && seen == 1u;
        return m_dwgAerialTableStyleTablesInspected;
    } catch (...) { return false; }
}

bool dx_iface::finalizeAerialDwgTableStyleOutput() const noexcept {
    if (m_dwgTableStyleOutputSources.count(0x87u) == 0u || cData == nullptr
        || !requiresAc1024AerialDwgTableStyleProof(*cData))
        return true;
    if (!dxfW || !m_dwgAerialTableStyleTablesInspected || !m_dwgTableStylesInspected)
        return false;
    try {
        DRW_Class row;
        const auto text = dxfW->dxfWriteEmittedSourceTableHandle(0x11u);
        return hasQualifiedAc1024AerialDwgTableStyle(*cData, &row)
            && dxfW->dxfWriteClassMatches(row)
            && dxfW->dxfWriteSourceTableHasIdentity(0x11u, text, "STYLE", 3u);
    } catch (...) { return false; }
}

bool dx_iface::prepareDxfMLeaderStyles(DRW::Version version, bool binary,
        DRW::DxfTextWritePolicy policy) noexcept {
    (void)policy; // Selected scalar fields are codec-independent.
    m_dxfMLeaderStyles.clear();
    m_dwgMLeaderStyleOutputSources.clear();
    m_dwgMLeaderStyleOutputOwner = nullptr;
    m_dwgMLeaderStyleOutputGeneration = 0u;
    m_dwgMLeaderStylesInspected = false;
    m_dwgAerialMLeaderProofRequired = false;
    m_dwgAerialMLeaderTablesInspected = false;
    m_dxfMLeaderStyleState = {};
    m_dxfMLeaderStylesInspected = false;
    if (!cData)
        return false;
    if (cData->sourceFormat == dx_source_format::DWG
        && !m_extensionMLeaderStyleHandles.empty()) {
        try {
            m_dwgAerialMLeaderProofRequired = version == DRW::AC1024
                && m_dwgAerialMLeaderSourceRecognized && m_dwgAerialMLeaderReadOwner == cData;
            const std::unordered_set<std::uint32_t> handles(
                m_extensionMLeaderStyleHandles.begin(),
                m_extensionMLeaderStyleHandles.end());
            if (handles.size() != m_extensionMLeaderStyleHandles.size()
                || handles.size() != cData->mLeaderStyles.size())
                return false;
            for (const DRW_MLeaderStyle& style : cData->mLeaderStyles) {
                if (handles.count(style.handle) != 1u)
                    return false;
                DwgMLeaderStyleOutputSource source;
                source.model = style;
                source.eed.reserve(style.extData.size());
                for (const DRW_Variant* value : style.extData) {
                    if (value == nullptr)
                        return false;
                    source.eed.emplace_back(*value);
                }
                if (!m_dwgMLeaderStyleOutputSources.emplace(
                        style.handle, std::move(source)).second)
                    return false;
            }
            if (m_dwgMLeaderStyleOutputSources.size() != handles.size())
                return false;
            m_dwgMLeaderStyleOutputOwner = cData;
            m_dwgMLeaderStyleOutputGeneration = cData->importGeneration;
            if (!hasUnchangedDwgMLeaderStyleOutputSources())
                return false;
        } catch (...) {
            m_dwgMLeaderStyleOutputSources.clear();
            m_dwgMLeaderStyleOutputOwner = nullptr;
            m_dwgMLeaderStyleOutputGeneration = 0u;
            return false;
        }
    }
    if (cData->sourceFormat != dx_source_format::DXF
        || m_extensionMLeaderStyleHandles.empty())
        return true;
    // Keep every pre-existing raw-replay route unchanged. This packet admits
    // only source- and target-AC1027 typed field edits.
    if (cData->sourceVersion != DRW::AC1027 || version != DRW::AC1027)
        return true;
    try {
        const std::unordered_set<std::uint32_t> handles(
            m_extensionMLeaderStyleHandles.begin(),
            m_extensionMLeaderStyleHandles.end());
        if (handles.size() != m_extensionMLeaderStyleHandles.size())
            return false;
        std::vector<std::uint32_t> changedHandles;
        changedHandles.reserve(handles.size());
        for (const DRW_MLeaderStyle& value : cData->mLeaderStyles) {
            if (handles.count(value.handle) == 0u)
                continue;
            const auto baseline =
                cData->m_mleaderStyleBodyBaselines.find(value.handle);
            if (baseline == cData->m_mleaderStyleBodyBaselines.end()
                || !baseline->second)
                return false;
            DRW_MLeaderStyle original;
            const bool sourceBinary = !baseline->second->hasRawValues;
            if (!dx_material_body::decodeRecord(*baseline->second, original,
                    sourceBinary, baseline->second->codePage,
                    baseline->second->encoding, baseline->second->policy,
                    baseline->second->compatibility))
                return false;
            const std::vector<int> editedCodes =
                changedMLeaderFieldCodes(value, original);
            if (editedCodes.empty()) {
                if (!standardDwgCommonEqual(value, original, version, false)
                    || value.name != original.name
                    || !mleaderPayloadEqual(value, original, version))
                    return false;
                continue;
            }
            // Multiple fields compose only for mapped DOUBLE fields with the
            // selected group-90/group-92 scalar family, the bounded packed
            // color-only family, or the description/default-text pair. Other
            // mixed types can carry coupled semantics or references; keep
            // those on their existing one-field transaction until separately
            // qualified.
            if (!supportedMLeaderEditSet(editedCodes))
                return false;
            for (const int editedCode : editedCodes) {
                std::size_t baselineSlot = noMLeaderFieldSlot;
                const int enumMaximum = mleaderEnumMaximum(editedCode);
                const bool validValue = isMLeaderColorCode(editedCode)
                    ? [&]() {
                        DRW_MLeaderStyle normalized = value;
                        std::int32_t rawColor = 0;
                        return copyMLeaderColorField(normalized, value,
                                   editedCode)
                            && encodeMLeaderColorField(normalized, editedCode,
                                                       rawColor);
                    }()
                    : enumMaximum >= 0
                        ? mleaderInt32Value(value, editedCode)
                                >= mleaderEnumMinimum(editedCode)
                            && mleaderInt32Value(value, editedCode)
                                <= enumMaximum
                    : isMLeaderHandleCode(editedCode)
                        ? mleaderHandleValue(value, editedCode) != 0u
                            && mleaderHandleValue(value, editedCode)
                                != (std::numeric_limits<std::uint32_t>::max)()
                    : isMLeaderInt32Code(editedCode)
                        ? true
                    : isMLeaderStringCode(editedCode)
                        ? isMLeaderUtf8Text(
                            mleaderStringValue(value, editedCode))
                    : std::isfinite(mleaderDoubleValue(value, editedCode));
                if (!validValue
                    || !mleaderFieldSlot(*baseline->second, editedCode,
                                         baselineSlot)
                    || baselineSlot == noMLeaderFieldSlot)
                    return false;
            }
            changedHandles.push_back(value.handle);
        }
        if (changedHandles.empty())
            return true;

        std::size_t bytes = 0u;
        if (!prepareDxfNamedResourceState(m_dxfMLeaderStyleState,
                                          version, binary, bytes))
            return false;
        std::unordered_map<std::uint32_t, const DRW_RawDxfObject*> raws;
        for (const auto& raw : cData->rawNamedResourceObjects) {
            if (handles.count(raw.handle) != 0u
                && !raws.emplace(raw.handle, &raw).second)
                return false;
        }
        const auto charge = [&bytes](std::size_t amount) {
            return chargeNamedResourceBytes(bytes, amount);
        };
        for (const DRW_MLeaderStyle& value : cData->mLeaderStyles) {
            if (std::find(changedHandles.begin(), changedHandles.end(),
                          value.handle) == changedHandles.end())
                continue;
            const auto rawIt = raws.find(value.handle);
            const auto baselineIt =
                cData->m_mleaderStyleBodyBaselines.find(value.handle);
            if (rawIt == raws.end()
                || baselineIt == cData->m_mleaderStyleBodyBaselines.end()
                || !baselineIt->second)
                return false;
            const DRW_RawDxfObject& raw = *rawIt->second;
            const dx_data::NamedResourceBodyBaseline& baseline =
                *baselineIt->second;
            std::size_t rawBytes = 0u, typedBytes = 0u, baselineBytes = 0u;
            if (!estimateRawDxfObjectBytes(raw, rawBytes)
                || !estimateNamedResourceTypedBytes(value, typedBytes)
                || !estimateRawDxfObjectBytes(baseline, baselineBytes)
                || !charge(rawBytes) || !charge(typedBytes)
                || !charge(baselineBytes))
                return false;
            if (!asciiIdentifierEquals(raw.name, "MLEADERSTYLE")
                || raw.m_version != version || baseline.handle != raw.handle
                || baseline.m_version != raw.m_version
                || baseline.hasRawValues != raw.hasRawValues
                || (raw.hasRawValues
                    && raw.rawValues.size() != raw.groups.size())
                || !sameNamedResourceRaw(raw, baseline))
                return false;
            DRW_TextCodec sourceCodec;
            sourceCodec.setVersion(version, true);
            if (sourceCodec.getVersion()
                != static_cast<int>(baseline.codecVersion))
                return false;

            DRW_MLeaderStyle original, parsed;
            const bool sourceBinary = !baseline.hasRawValues;
            if (!dx_material_body::decodeRecord(baseline, original,
                    sourceBinary, baseline.codePage, baseline.encoding,
                    baseline.policy, baseline.compatibility)
                || !dx_material_body::decodeRecord(raw, parsed, sourceBinary,
                    baseline.codePage, baseline.encoding, baseline.policy,
                    baseline.compatibility)
                || !standardDwgCommonEqual(value, parsed, version, false)
                || value.name != original.name
                || parsed.name != original.name
                || !mleaderPayloadEqual(parsed, original, version))
                return false;

            DRW_MLeaderStyle projection = original;
            const std::vector<int> editedCodes =
                changedMLeaderFieldCodes(value, original);
            if (!editedCodes.empty()) {
                // Multiple-field composition is limited to mapped AC1027
                // DOUBLE groups with selected group-90/group-92 INT32 scalars,
                // the bounded packed-color-only family, or the description and
                // default-text string pair. Other edit sets keep their
                // single-field contract until separately qualified.
                if (version != DRW::AC1027
                    || !supportedMLeaderEditSet(editedCodes)
                    || !standardDwgCommonEqual(value, original, version,
                                               false)
                    || value.name != original.name)
                    return false;
                DRW_MLeaderStyle normalized = value;
                for (const int editedCode : editedCodes) {
                    if (isMLeaderDoubleCode(editedCode)
                        && !std::isfinite(
                            mleaderDoubleValue(value, editedCode)))
                        return false;
                    if (!copyMLeaderField(normalized, original, editedCode))
                        return false;
                    std::size_t slot = noMLeaderFieldSlot;
                    if (!mleaderFieldSlot(raw, editedCode, slot)
                        || slot == noMLeaderFieldSlot
                        || !mleaderRawFieldMatches(raw.groups[slot],
                                                   original, editedCode))
                        return false;
                    if (!copyMLeaderField(projection, value, editedCode))
                        return false;
                }
                if (!mleaderPayloadEqual(normalized, original, version))
                    return false;
            }

            DxfMLeaderStyleSource source;
            source.model = value;
            for (const int editedCode : editedCodes) {
                if (isMLeaderColorCode(editedCode)
                    && !copyMLeaderColorField(source.model, value,
                                              editedCode))
                    return false;
            }
            source.projection = projection;
            source.editedFieldCodes = editedCodes;
            source.raw = raw;
            source.output = raw;
            source.baseline = baselineIt->second;
            if (!charge(source.editedFieldCodes.size() * sizeof(int)))
                return false;
            for (const int editedCode : source.editedFieldCodes) {
                std::size_t slot = noMLeaderFieldSlot;
                if (!mleaderFieldSlot(raw, editedCode, slot)
                    || slot == noMLeaderFieldSlot)
                    return false;
                if (isMLeaderDoubleCode(editedCode)) {
                    dx_material_body::BodyWriter encoded(
                        binary, version, m_dxfMLeaderStyleState.codePage);
                    if (!encoded.writeDouble(editedCode,
                            mleaderDoubleValue(projection, editedCode))
                        || encoded.groups.size() != 1u
                        || encoded.groups.front().code() != editedCode
                        || encoded.groups.front().type()
                            != DRW_Variant::DOUBLE)
                        return false;
                    source.output.groups[slot] = encoded.groups.front();
                } else if (isMLeaderBoolCode(editedCode)) {
                    dx_material_body::BodyWriter encoded(
                        binary, version, m_dxfMLeaderStyleState.codePage);
                    if (!encoded.writeBool(editedCode,
                            mleaderInt32Value(projection, editedCode) != 0)
                        || encoded.groups.size() != 1u
                        || encoded.groups.front().code() != editedCode
                        || encoded.groups.front().type()
                            != DRW_Variant::INTEGER)
                        return false;
                    source.output.groups[slot] = encoded.groups.front();
                } else if (isMLeaderStringCode(editedCode)) {
                    dx_material_body::BodyWriter encoded(
                        binary, version, m_dxfMLeaderStyleState.codePage);
                    const std::string& editedString =
                        mleaderStringValue(projection, editedCode);
                    if (!encoded.writeString(editedCode, editedString)
                        || encoded.groups.size() != 1u
                        || encoded.groups.front().code() != editedCode
                        || encoded.groups.front().type()
                            != DRW_Variant::STRING
                        || encoded.groups.front().content.s == nullptr
                        || *encoded.groups.front().content.s != editedString)
                        return false;
                    source.output.groups[slot] = encoded.groups.front();
                } else if (isMLeaderHandleCode(editedCode)) {
                    source.output.groups[slot] = DRW_Variant(editedCode,
                        dxfW->toHexStrHandle(
                            mleaderHandleValue(projection, editedCode)));
                } else if (isMLeaderColorCode(editedCode)) {
                    std::int32_t rawColor = 0;
                    if (!encodeMLeaderColorField(projection, editedCode,
                                                 rawColor))
                        return false;
                    source.output.groups[slot] =
                        DRW_Variant(editedCode, rawColor);
                } else if (isMLeaderInt32Code(editedCode)) {
                    // BodyWriter stores generic 90-92 values as INTEGER64 for
                    // MATERIAL's unsigned color case. Other MLEADERSTYLE
                    // numeric fields are signed INT32 values.
                    source.output.groups[slot] = DRW_Variant(
                        editedCode, mleaderInt32Value(projection,
                                                      editedCode));
                } else {
                    return false;
                }
                if (source.output.hasRawValues && !binary) {
                    std::string spelling;
                    if (!dx_material_body::spelling(
                            source.output.groups[slot], spelling))
                        return false;
                    source.output.rawValues[slot] = std::move(spelling);
                }
            }
            if (binary && !source.editedFieldCodes.empty()) {
                source.output.hasRawValues = false;
                source.output.rawValues.clear();
            }
            DRW_MLeaderStyle emitted;
            if (!dx_material_body::decodeRecord(source.output, emitted,
                    binary, m_dxfMLeaderStyleState.codePage,
                    baseline.encoding, baseline.policy,
                    baseline.compatibility)
                || !standardDwgCommonEqual(projection, emitted, version,
                                           false)
                || value.name != emitted.name
                || !mleaderPayloadEqual(projection, emitted, version)
                || !m_dxfMLeaderStyles.emplace(
                    value.handle, std::move(source)).second)
                return false;
        }
        if (m_dxfMLeaderStyles.size() != changedHandles.size())
            return false;
        m_dxfMLeaderStyleState.owner = cData;
        m_dxfMLeaderStyleState.generation = cData->importGeneration;
        return hasUnchangedDxfMLeaderStyles();
    } catch (...) {
        return false;
    }
}

bool dx_iface::hasUnchangedDxfMLeaderStyles() const noexcept {
    if (m_dxfMLeaderStyles.empty())
        return true;
    if (!hasUnchangedDxfNamedResourceState(m_dxfMLeaderStyleState))
        return false;
    try {
        std::unordered_set<std::uint32_t> typed, raws;
        for (const DRW_MLeaderStyle& value : cData->mLeaderStyles) {
            const auto source = m_dxfMLeaderStyles.find(value.handle);
            if (source == m_dxfMLeaderStyles.end())
                continue;
            const auto baseline =
                cData->m_mleaderStyleBodyBaselines.find(value.handle);
            DRW_MLeaderStyle normalized = value;
            for (const int editedCode : source->second.editedFieldCodes) {
                if (isMLeaderColorCode(editedCode)
                    && !copyMLeaderColorField(normalized, value,
                                              editedCode))
                    return false;
            }
            if (baseline == cData->m_mleaderStyleBodyBaselines.end()
                || baseline->second != source->second.baseline
                || !typed.insert(value.handle).second
                || !standardDwgCommonEqual(normalized, source->second.model,
                                            cData->sourceVersion)
                || !mleaderPayloadEqual(normalized, source->second.model,
                                        cData->sourceVersion))
                return false;
        }
        for (const DRW_RawDxfObject& raw : cData->rawNamedResourceObjects) {
            const auto source = m_dxfMLeaderStyles.find(raw.handle);
            if (source == m_dxfMLeaderStyles.end())
                continue;
            if (!raws.insert(raw.handle).second
                || !sameNamedResourceRaw(raw, source->second.raw))
                return false;
        }
        return typed.size() == m_dxfMLeaderStyles.size()
            && raws.size() == typed.size();
    } catch (...) {
        return false;
    }
}

bool dx_iface::hasUnchangedDwgMLeaderStyleOutputSources() const noexcept {
    if (m_dwgMLeaderStyleOutputSources.empty())
        return m_dwgMLeaderStyleOutputOwner == nullptr
            && m_dwgMLeaderStyleOutputGeneration == 0u;
    if (cData == nullptr || m_dwgMLeaderStyleOutputOwner != cData
        || m_dwgMLeaderStyleOutputGeneration != cData->importGeneration
        || cData->sourceFormat != dx_source_format::DWG
        || !cData->hasSingleSuccessfulNamedResourceImport()
        || cData->mLeaderStyles.size()
            != m_dwgMLeaderStyleOutputSources.size()
        || m_extensionMLeaderStyleHandles.size()
            != m_dwgMLeaderStyleOutputSources.size())
        return false;
    try {
        std::unordered_set<std::uint32_t> selected;
        selected.reserve(m_extensionMLeaderStyleHandles.size());
        for (const std::uint32_t handle : m_extensionMLeaderStyleHandles)
            if (!selected.insert(handle).second
                || m_dwgMLeaderStyleOutputSources.count(handle) != 1u)
                return false;
        std::unordered_set<std::uint32_t> currentHandles;
        currentHandles.reserve(cData->mLeaderStyles.size());
        for (const DRW_MLeaderStyle& current : cData->mLeaderStyles) {
            const auto source =
                m_dwgMLeaderStyleOutputSources.find(current.handle);
            if (source == m_dwgMLeaderStyleOutputSources.end()
                || !currentHandles.insert(current.handle).second
                || !standardDwgCommonEqual(source->second.model, current,
                    cData->sourceVersion)
                || !mleaderTypedPayloadEqual(source->second.model, current)
                || source->second.eed.size() != current.extData.size())
                return false;
            for (std::size_t index = 0u;
                 index < source->second.eed.size(); ++index) {
                if (current.extData[index] == nullptr
                    || !retainedVariantEqual(source->second.eed[index],
                                             *current.extData[index]))
                    return false;
            }
        }
        return currentHandles.size() == m_dwgMLeaderStyleOutputSources.size()
            && (!m_dwgAerialMLeaderProofRequired || hasQualifiedAc1024DwgAerialMLeaderStyles());
    } catch (...) {
        return false;
    }
}

bool dx_iface::inspectDxfMLeaderStyles(
        const dxfRW::DxfObjectsWriteView& view) noexcept {
    if (m_dxfMLeaderStyles.empty())
        return true;
    if (!dxfW || m_dxfMLeaderStylesInspected
        || !hasUnchangedDxfMLeaderStyles())
        return false;
    try {
        m_dxfMLeaderStylesInspected = inspectNamedResourceOutput(
            *dxfW, view, m_dxfMLeaderStyleState, m_dxfMLeaderStyles,
            "MLEADERSTYLE", [this, &view](const auto& source,
                                   std::string_view body) {
                dx_standard_output::Decoder decoder(view);
                return decoder.decodeRecord<DRW_MLeaderStyle>(
                    body, [this, &source](const auto& value) {
                        // inspectNamedResourceOutput already proves every raw
                        // source group and mapped handle survived. Decode the
                        // selected typed role here without requiring source
                        // handles to equal their remapped output identities.
                        const auto matchesField =
                            [this, &source, &value](int code) {
                            if (isMLeaderInt32Code(code))
                                return mleaderInt32Value(value, code)
                                    == mleaderInt32Value(
                                        source.projection, code);
                            if (isMLeaderStringCode(code))
                                return mleaderStringValue(value, code)
                                    == mleaderStringValue(
                                        source.projection, code);
                            if (isMLeaderHandleCode(code)) {
                                if (dxfW == nullptr)
                                    return false;
                                const std::uint32_t sourceHandle =
                                    mleaderHandleValue(source.projection,
                                                       code);
                                std::uint32_t expected =
                                    dxfW->remapHandle(sourceHandle);
                                const auto* context =
                                    dxfW->getWritingContext();
                                if (context == nullptr
                                    || context->ambiguousSourceHandles.count(
                                        sourceHandle) != 0u)
                                        return false;
                                bool bound = expected != sourceHandle;
                                if (code == mleaderArrowHeadBlockHandleCode
                                    || code == mleaderBlockHandleCode) {
                                    if (cData == nullptr)
                                        return false;
                                    const DRW_Block_Record* sourceBlockRecord =
                                        nullptr;
                                    for (const DRW_Block_Record& record :
                                         cData->blockRecords) {
                                        if (record.handle != sourceHandle)
                                            continue;
                                        if (sourceBlockRecord != nullptr)
                                            return false;
                                        sourceBlockRecord = &record;
                                    }
                                    if (sourceBlockRecord == nullptr
                                        || sourceBlockRecord->name.empty())
                                        return false;
                                    const std::string blockNameKey =
                                        layoutSymbolKey(
                                            sourceBlockRecord->name);
                                    if (blockNameKey == "*MODEL_SPACE")
                                        expected =
                                            DRW::DxfModelSpaceBlockRecordHandle;
                                    else if (blockNameKey == "*PAPER_SPACE")
                                        expected =
                                            DRW::DxfPaperSpaceBlockRecordHandle;
                                    else
                                        expected =
                                            dxfW->getBlockRecordHandleToWrite(
                                                sourceBlockRecord->name);
                                    if (expected == 0u
                                        || expected == DRW::NoHandle)
                                        return false;
                                    bound = true;
                                }
                                for (const auto* aliases : {
                                        &context->sourceHandleToWrittenTableMap,
                                        &context->sourceHandleToWrittenObjectMap,
                                        &context->sourceHandleToMintedMap}) {
                                    const auto found = aliases->find(
                                        sourceHandle);
                                    if (found == aliases->end())
                                        continue;
                                    if (bound && expected != found->second)
                                        return false;
                                    expected = found->second;
                                    bound = true;
                                }
                                return bound && expected != 0u
                                    && expected != DRW::NoHandle
                                    && mleaderHandleValue(value, code)
                                        == expected;
                            }
                            return isMLeaderDoubleCode(code)
                                && std::isfinite(
                                    mleaderDoubleValue(value, code))
                                && mleaderDoubleValue(value, code)
                                    == mleaderDoubleValue(
                                        source.projection, code);
                        };
                        return !source.editedFieldCodes.empty()
                            && std::all_of(
                                source.editedFieldCodes.begin(),
                                source.editedFieldCodes.end(),
                                matchesField);
                    });
            });
        return m_dxfMLeaderStylesInspected;
    } catch (...) {
        return false;
    }
}

bool dx_iface::inspectAerialDwgMLeaderStyleTables(const dxfRW::DxfTablesWriteView& view) noexcept {
    if (!m_dwgAerialMLeaderProofRequired)
        return true;
    if (!dxfW || view.version != DRW::AC1024 || m_dwgAerialMLeaderTablesInspected
        || !hasQualifiedAc1024DwgAerialMLeaderStyles())
        return false;
    try {
        const auto line = dxfW->dxfWriteSourceLinetypeTargetHandle(0x14u);
        const auto text = dxfW->dxfWriteEmittedSourceTableHandle(0x11u);
        if (line != 0x14u || text == 0u || text == DRW::NoHandle || text == line)
            return false;
        const auto& sourceLine = *m_dwgAerialMLeaderLType;
        const auto& sourceText = *m_dwgAc1024StandardTextStyle;
        std::string_view currentName;
        std::size_t lines = 0u, texts = 0u;
        const bool tables = dx_standard_output::inspectSelected(view,
            [&](std::string_view name, std::uint32_t handle) {
                currentName = name;
                return handle == line || handle == text;
            },
            [&](const auto& shape, std::string_view body) {
                dx_standard_output::Decoder decoder(view);
                if (shape.handle == line)
                    return ++lines == 1u && currentName == "LTYPE"
                        && decoder.decodeRecord<DRW_LType>(body, [&](const DRW_LType& actual) {
                            return asciiIdentifierEquals(actual.name, "BYBLOCK")
                                && actual.parentHandle == 5u && actual.flags == sourceLine.flags
                                && actual.desc == sourceLine.desc && actual.alignment == 'A'
                                && actual.size == 0 && actual.length == 0.0
                                && actual.path.empty() && actual.segments.empty();
                        });
                return ++texts == 1u && currentName == "STYLE"
                    && decoder.decodeRecord<DRW_Textstyle>(body, [&](const DRW_Textstyle& actual) {
                        return asciiIdentifierEquals(actual.name, "STANDARD")
                            && actual.parentHandle == 3u && actual.flags == sourceText.flags
                            && actual.height == sourceText.height && actual.width == sourceText.width
                            && actual.oblique == sourceText.oblique && actual.genFlag == sourceText.genFlag
                            && actual.lastHeight == sourceText.lastHeight && actual.font == sourceText.font
                            && actual.bigFont == sourceText.bigFont && actual.fontFamily == sourceText.fontFamily;
                    });
            });
        m_dwgAerialMLeaderTablesInspected = tables && lines == 1u && texts == 1u;
        return m_dwgAerialMLeaderTablesInspected;
    } catch (...) { return false; }
}

bool dx_iface::finalizeAerialDwgMLeaderStyleOutput() noexcept {
    if (!m_dwgAerialMLeaderProofRequired)
        return true;
    if (!dxfW || !m_dwgAerialMLeaderTablesInspected || !m_dwgMLeaderStylesInspected)
        return false;
    try {
        DRW_Class row;
        if (!hasQualifiedAc1024DwgAerialMLeaderStyles(&row) || !dxfW->dxfWriteClassMatches(row))
            return false;
        const auto text = dxfW->dxfWriteEmittedSourceTableHandle(0x11u);
        return dxfW->dxfWriteSourceLinetypeTargetHandle(0x14u) == 0x14u
            && dxfW->dxfWriteRecordHasIdentity(0x14u, "LTYPE", "TABLES")
            && dxfW->dxfWriteRecordHasOwner(0x14u, 5u)
            && dxfW->dxfWriteSourceTableHasIdentity(0x11u, text, "STYLE", 3u);
    } catch (...) { return false; }
}
