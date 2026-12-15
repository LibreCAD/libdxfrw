namespace {
bool runHatchDwgBoundaryReferences(const std::filesystem::path& parent) {
  if (!runHatchDwgBoundaryReferenceMalformedControls()) {
    std::cerr << "HATCH/MPOLYGON malformed boundary-handle controls failed\n";
    return false;
  }
  const auto scratch = parent / ("hatch-dwg-boundary-references-"
      + std::to_string(
          std::chrono::steady_clock::now().time_since_epoch().count()));
  std::error_code ec;
  if (!std::filesystem::create_directories(scratch, ec) || ec)
    return false;
  struct Cleanup {
    std::filesystem::path path;
    ~Cleanup() {
      std::error_code ignored;
      std::filesystem::remove_all(path, ignored);
    }
  } cleanup{scratch};

  const std::array<std::pair<DRW_Coord, DRW_Coord>, 3> targetGeometry{{
      {DRW_Coord(0.0, 0.0, 0.0), DRW_Coord(1.0, 0.0, 0.0)},
      {DRW_Coord(1.0, 0.0, 0.0), DRW_Coord(1.0, 1.0, 0.0)},
      {DRW_Coord(1.0, 1.0, 0.0), DRW_Coord(0.0, 1.0, 0.0)}}};
  const std::array<DRW::Version, 4> versions{{
      DRW::AC1018, DRW::AC1021, DRW::AC1024, DRW::AC1027}};

  for (bool asMpolygon : {false, true}) {
    const char* entityName = asMpolygon ? "MPOLYGON" : "HATCH";
    for (DRW::Version version : versions) {
      auto directSource = makeHatchBoundaryReferenceSource(asMpolygon);
      if (directSource == nullptr
          || !encodedHatchBoundaryReferencesMatch(*directSource, version)) {
        std::cerr << entityName << " independent DWG boundary/count encoding "
                  << "failed for version " << static_cast<int>(version)
                  << '\n';
        return false;
      }

      auto invalidSource = makeHatchBoundaryReferenceSource(asMpolygon);
      invalidSource->looplist[0]->m_boundaryHandles.resize(100001u, 1u);
      dwgBufferW invalidBody;
      dwgBufferW invalidStrings;
      dwgBufferW invalidHandles;
      const bool invalidAccepted = asMpolygon
          ? [&]() {
              MPolygonBoundaryReferenceEncodeProbe probe;
              return probe.encodeForTest(
                  *static_cast<const DRW_MPolygon*>(invalidSource.get()),
                  version, invalidBody,
                  version > DRW::AC1018 ? &invalidStrings : nullptr,
                  version >= DRW::AC1024 ? &invalidHandles : nullptr);
            }()
          : [&]() {
              HatchBoundaryReferenceEncodeProbe probe;
              return probe.encodeForTest(
                  *invalidSource, version, invalidBody,
                  version > DRW::AC1018 ? &invalidStrings : nullptr,
                  version >= DRW::AC1024 ? &invalidHandles : nullptr);
            }();
      if (invalidAccepted || invalidBody.bitCount() != 0u
          || invalidHandles.bitCount() != 0u) {
        std::cerr << entityName
                  << " oversized per-path reference list was not rejected "
                  << "before output\n";
        return false;
      }

      const std::string versionName = version == DRW::AC1018 ? "ac1018"
          : version == DRW::AC1021 ? "ac1021"
          : version == DRW::AC1024 ? "ac1024" : "ac1027";
      const auto dwgPath = scratch / (versionName + "-" + entityName + ".dwg");
      dwgRW dwgWriter(dwgPath.string().c_str());
      HatchBoundaryReferenceDwgControl source(
          &dwgWriter, makeHatchBoundaryReferenceSource(asMpolygon));
      const bool fileWritten = dwgWriter.write(&source, version, true)
          && source.wroteBoundary() && source.wroteFollowing();
      if (!fileWritten) {
        std::cerr << entityName << " generated DWG write failed for "
                  << versionName << '\n';
        return false;
      }

      const auto& writtenTargets = source.targetLines();
      const std::array<std::vector<std::uint32_t>, 3> expectedDwgReferences{{
          {writtenTargets[0].handle, writtenTargets[1].handle}, {},
          {writtenTargets[2].handle}}};
      if (!hatchBoundaryReferenceModelMatches(
              *source.sourceHatch(), expectedDwgReferences)) {
        std::cerr << entityName << " source handles were not assigned to "
                  << "their intended paths\n";
        return false;
      }

      dwgRW dwgReader(dwgPath.string().c_str());
      HatchBoundaryReferenceDwgControl readback(nullptr, nullptr);
      const bool fileRead = dwgReader.read(&readback, false);
      const DRW_Hatch* parsed = asMpolygon
          ? static_cast<const DRW_Hatch*>(readback.capturedMPolygon.get())
          : readback.capturedHatch.get();
      const bool callbackMatches = asMpolygon
          ? readback.mpolygonCount == 1u && readback.hatchCount == 0u
                && readback.capturedMPolygon != nullptr
          : readback.hatchCount == 1u && readback.mpolygonCount == 0u
                && readback.capturedHatch != nullptr;
      bool referencesResolve = false;
      if (readback.lineHandles.size() == 4u && parsed != nullptr) {
        std::unordered_set<std::uint32_t> lineHandles(
            readback.lineHandles.begin(), readback.lineHandles.end());
        referencesResolve = true;
        for (const auto& loop : parsed->looplist) {
          if (!loop)
            referencesResolve = false;
          else {
            for (std::uint32_t handle : loop->m_boundaryHandles)
              referencesResolve = referencesResolve
                  && lineHandles.find(handle) != lineHandles.end();
          }
        }
      }
      const auto& sentinel = readback.lineGeometry.empty()
          ? std::pair<DRW_Coord, DRW_Coord>{}
          : readback.lineGeometry.back();
      const bool parsedMatches = fileRead && callbackMatches
          && parsed != nullptr && readback.lineHandles.size() == 4u
          && readback.lineGeometry.size() == 4u
          && hatchBoundaryReferenceModelMatches(*parsed,
                                                expectedDwgReferences)
          && referencesResolve
          && sentinel.first.x == 101.0 && sentinel.first.y == 102.0
          && sentinel.first.z == 103.0 && sentinel.second.x == 104.0
          && sentinel.second.y == 105.0 && sentinel.second.z == 106.0;
      if (!parsedMatches) {
        std::cerr << entityName << " DWG handle-stream readback failed for "
                  << versionName << " (read=" << fileRead
                  << ", resolved=" << referencesResolve
                  << ", error=" << static_cast<int>(dwgReader.getError())
                  << ")\n";
        return false;
      }

      for (bool binary : {false, true}) {
        const auto dxfPath = scratch / (versionName + "-" + entityName
            + (binary ? "-binary.dxf" : "-ascii.dxf"));
        dwgRW exportSourceReader(dwgPath.string().c_str());
        HatchBoundaryReferenceDwgControl exportSource(nullptr, nullptr);
        const bool sourceReloaded =
            exportSourceReader.read(&exportSource, false);
        dx_iface dxfWriter;
        const bool dxfWritten = sourceReloaded && dxfWriter.fileExport(
            dxfPath.string(), DRW::AC1027, binary,
            &exportSource.mutableData(), true);
        dx_data dxfReadback;
        dx_iface dxfReader;
        const bool dxfRead = dxfWritten
            && dxfReader.fileImport(dxfPath.string(), &dxfReadback, false);
        const DRW_Hatch* dxfHatch = dxfRead
            ? findDxfHatch(dxfReadback, asMpolygon) : nullptr;
        std::array<std::uint32_t, 3> outputTargetHandles{};
        for (std::size_t target = 0; target != targetGeometry.size(); ++target) {
          outputTargetHandles[target] = findDxfLineHandleByGeometry(
              dxfReadback, targetGeometry[target].first,
              targetGeometry[target].second);
        }
        const std::array<std::vector<std::uint32_t>, 3> expectedDxfReferences{{
            {outputTargetHandles[0], outputTargetHandles[1]}, {},
            {outputTargetHandles[2]}}};
        const bool allTargetsFound = std::all_of(
            outputTargetHandles.cbegin(), outputTargetHandles.cend(),
            [](std::uint32_t handle) { return handle != DRW::NoHandle; });
        const bool dxfMatches = dxfRead && dxfHatch != nullptr
            && allTargetsFound
            && hatchBoundaryReferenceModelMatches(
                *dxfHatch, expectedDxfReferences, !asMpolygon);
        if (!dxfMatches) {
          std::cerr << entityName << " DWG-to-"
                    << (binary ? "Binary" : "ASCII")
                    << " DXF boundary-handle roundtrip failed for "
                    << versionName << " (write=" << dxfWritten
                    << ", read=" << dxfRead << ", hatch="
                    << (dxfHatch != nullptr) << ", targets="
                    << allTargetsFound << ", graphFailure="
                    << static_cast<int>(dxfWriter.hatchGraphFailure());
          if (asMpolygon && dxfHatch != nullptr) {
            const auto* polygon = dynamic_cast<const DRW_MPolygon*>(dxfHatch);
            if (polygon != nullptr)
              std::cerr << ", mpolygonVersion=" << polygon->dxfVersion;
          }
          if (dxfHatch != nullptr) {
            std::cerr << ", associative=" << dxfHatch->associative
                      << ", paths=" << dxfHatch->looplist.size();
            for (std::size_t path = 0;
                 path != dxfHatch->looplist.size(); ++path) {
              const auto& loop = dxfHatch->looplist[path];
              if (loop == nullptr)
                std::cerr << ", null-path";
              else {
                std::cerr << ", flags=" << loop->type << ":refs=";
                for (std::uint32_t ref : loop->m_boundaryHandles)
                  std::cerr << std::hex << ref << ',' << std::dec;
                std::cerr << ":edges=" << loop->objlist.size() << ":expect=";
                for (std::uint32_t ref : expectedDxfReferences[path])
                  std::cerr << std::hex << ref << ',' << std::dec;
              }
            }
          }
          std::cerr << ")\n";
          return false;
        }

        const std::uint32_t sourceDxfHatchHandle = dxfHatch->handle;
        const auto dxfToDwgPath = scratch / (versionName + "-" + entityName
            + (binary ? "-from-binary-dxf.dwg" : "-from-ascii-dxf.dwg"));
        dwgRW dxfToDwgWriter(dxfToDwgPath.string().c_str());
        HatchBoundaryReferenceDxfToDwgControl dxfToDwg(
            dxfToDwgWriter, dxfReadback);
        const bool dxfToDwgWritten = dxfToDwgWriter.write(
            &dxfToDwg, version, true) && dxfToDwg.succeeded();
        dwgRW dxfToDwgReader(dxfToDwgPath.string().c_str());
        HatchBoundaryReferenceDwgControl dxfToDwgReadback(nullptr, nullptr);
        const bool dxfToDwgRead = dxfToDwgWritten
            && dxfToDwgReader.read(&dxfToDwgReadback, false);
        const DRW_Hatch* dxfToDwgHatch = asMpolygon
            ? static_cast<const DRW_Hatch*>(
                  dxfToDwgReadback.capturedMPolygon.get())
            : dxfToDwgReadback.capturedHatch.get();
        std::array<std::uint32_t, 3> dxfToDwgTargetHandles{};
        for (std::size_t target = 0;
             target != targetGeometry.size(); ++target) {
          dxfToDwgTargetHandles[target] = findDxfLineHandleByGeometry(
              dxfToDwgReadback.data(), targetGeometry[target].first,
              targetGeometry[target].second);
        }
        const std::array<std::vector<std::uint32_t>, 3>
            expectedDxfToDwgReferences{{
                {dxfToDwgTargetHandles[0], dxfToDwgTargetHandles[1]}, {},
                {dxfToDwgTargetHandles[2]}}};
        const bool dxfToDwgTargetsFound = std::all_of(
            dxfToDwgTargetHandles.cbegin(), dxfToDwgTargetHandles.cend(),
            [](std::uint32_t handle) { return handle != DRW::NoHandle; });
        bool sourceGraphRestored = dxfHatch->handle == sourceDxfHatchHandle
            && hatchBoundaryReferenceModelMatches(
                *dxfHatch, expectedDxfReferences, !asMpolygon);
        for (std::size_t target = 0;
             target != targetGeometry.size(); ++target) {
          sourceGraphRestored = sourceGraphRestored
              && findDxfLineHandleByGeometry(
                     dxfReadback, targetGeometry[target].first,
                     targetGeometry[target].second)
                  == outputTargetHandles[target];
        }
        const auto& dxfToDwgSentinel =
            dxfToDwgReadback.lineGeometry.empty()
                ? std::pair<DRW_Coord, DRW_Coord>{}
                : dxfToDwgReadback.lineGeometry.back();
        const bool dxfToDwgMatches = dxfToDwgRead
            && dxfToDwgReadback.lineHandles.size() == 4u
            && dxfToDwgReadback.lineGeometry.size() == 4u
            && dxfToDwgReadback.mpolygonCount == (asMpolygon ? 1u : 0u)
            && dxfToDwgReadback.hatchCount == (asMpolygon ? 0u : 1u)
            && dxfToDwgHatch != nullptr && dxfToDwgTargetsFound
            && sourceGraphRestored
            && hatchBoundaryReferenceModelMatches(
                *dxfToDwgHatch, expectedDxfToDwgReferences, !asMpolygon)
            && dxfToDwgSentinel.first.x == 101.0
            && dxfToDwgSentinel.first.y == 102.0
            && dxfToDwgSentinel.first.z == 103.0
            && dxfToDwgSentinel.second.x == 104.0
            && dxfToDwgSentinel.second.y == 105.0
            && dxfToDwgSentinel.second.z == 106.0;
        if (!dxfToDwgMatches) {
          std::cerr << entityName << " DXF-to-DWG boundary-handle roundtrip "
                    << "failed for " << versionName << " (write="
                    << dxfToDwgWritten << ", adapter="
                    << dxfToDwg.succeeded() << ", sourceEntities="
                    << dxfReadback.mBlock->ent.size() << ", failure="
                    << dxfToDwg.failureReason() << ", read=" << dxfToDwgRead
                    << ", targets=" << dxfToDwgTargetsFound << ", error="
                    << static_cast<int>(dxfToDwgReader.getError()) << ")\n";
          return false;
        }
      }
    }
  }
  return true;
}

bool readWireBit(const std::vector<std::uint8_t> &bytes,
                 std::uint64_t bitOffset, std::uint8_t &value) {
  if (bitOffset >= static_cast<std::uint64_t>(bytes.size()) * 8u)
    return false;
  value = static_cast<std::uint8_t>(
      (bytes[static_cast<std::size_t>(bitOffset >> 3)] >>
       (7u - static_cast<unsigned>(bitOffset & 7u))) &
      1u);
  return true;
}

bool writeWireBit(std::vector<std::uint8_t> &bytes, std::uint64_t bitOffset,
                  std::uint8_t value) {
  if (bitOffset / 8u >= std::numeric_limits<std::size_t>::max())
    return false;
  const std::size_t byteOffset = static_cast<std::size_t>(bitOffset >> 3);
  if (byteOffset >= bytes.size())
    return false;
  const std::uint8_t mask = static_cast<std::uint8_t>(
      1u << (7u - static_cast<unsigned>(bitOffset & 7u)));
  if (value != 0)
    bytes[byteOffset] |= mask;
  else
    bytes[byteOffset] &= static_cast<std::uint8_t>(~mask);
  return true;
}

bool patchWireRawLong32(std::vector<std::uint8_t>& bytes,
                        std::uint64_t bitOffset, std::uint32_t value) {
    for (unsigned byteIndex = 0; byteIndex != 4u; ++byteIndex) {
        const std::uint8_t byte = static_cast<std::uint8_t>(
            value >> (byteIndex * 8u));
        for (unsigned bitIndex = 0; bitIndex != 8u; ++bitIndex) {
            const std::uint8_t bit = static_cast<std::uint8_t>(
                (byte >> (7u - bitIndex)) & 1u);
            if (!writeWireBit(bytes, bitOffset + byteIndex * 8u + bitIndex,
                              bit))
                return false;
        }
    }
    return true;
}

bool appendWireBits(std::vector<std::uint8_t>& destination,
                    std::uint64_t& destinationBitCount,
                    const std::vector<std::uint8_t>& source,
                    std::uint64_t sourceBitCount) {
    if (destinationBitCount > std::numeric_limits<std::uint64_t>::max()
                                  - sourceBitCount)
        return false;
    const std::uint64_t finalBitCount = destinationBitCount + sourceBitCount;
    const std::uint64_t finalByteCount = finalBitCount / 8u
        + (finalBitCount % 8u != 0u ? 1u : 0u);
    if (finalByteCount > std::numeric_limits<std::size_t>::max())
        return false;
    try {
        destination.resize(static_cast<std::size_t>(finalByteCount), 0u);
    } catch (...) {
        return false;
    }
    for (std::uint64_t bit = 0; bit < sourceBitCount; ++bit) {
        std::uint8_t value = 0;
        if (!readWireBit(source, bit, value)
            || !writeWireBit(destination, destinationBitCount + bit, value))
            return false;
    }
    destinationBitCount = finalBitCount;
    return true;
}

struct DetachedHatchGradientVector {
    std::vector<std::uint8_t> bytes;
    std::uint32_t handleBitCount {0};
    std::uint64_t objectEndBit {0};
    std::uint64_t firstReservedShortBit {0};
    std::uint64_t firstColorFlagsBit {0};
    std::uint64_t stringStartBit {0};
    std::uint64_t stringEndBit {0};
    std::uint64_t handleEndBit {0};
    std::uint64_t sentinelBit {0};
};

bool makeDetachedHatchGradientVector(DetachedHatchGradientVector& vector,
                                    bool truncateAfterGradientName) {
    HatchGradientEncoderProbe source;
    dwgBufferW body;
    dwgBufferW strings;
    dwgBufferW handles;
    if (!source.encodeEntity(DRW::AC1024, body, handles, &strings)) {
        std::cerr << "AC1024 HATCH encoder probe failed\n";
        return false;
    }
    body.alignToByte();
    strings.alignToByte();
    handles.alignToByte();

    dwgBufferW malformedStrings;
    const std::vector<std::uint8_t>* detachedStringBytes = &strings.data();
    std::size_t stringByteCount = strings.size();
    if (truncateAfterGradientName) {
        malformedStrings.putVariableText(DRW::AC1024, "C2 color");
        malformedStrings.putVariableText(DRW::AC1024, "C3 book");
        malformedStrings.putVariableText(DRW::AC1024, "LINEAR");
        malformedStrings.putBitShort(1u);
        malformedStrings.alignToByte();
        if (!malformedStrings.isGood()
            || malformedStrings.size() >= stringByteCount) {
            std::cerr << "AC1024 HATCH truncated string construction failed\n";
            return false;
        }
        detachedStringBytes = &malformedStrings.data();
        stringByteCount = malformedStrings.size();
    }

    body.putBytes(detachedStringBytes->data(), stringByteCount);
    for (unsigned bit = 0; bit != 7u; ++bit)
        body.putBit(0);
    const std::uint64_t stringBitSize =
        static_cast<std::uint64_t>(stringByteCount) * 8u + 7u;
    if (stringBitSize > 0x7FFFu)
        return false;
    body.putRawShort16(static_cast<std::uint16_t>(stringBitSize));
    body.putBit(1);
    if (!body.isGood()) {
        std::cerr << "AC1024 HATCH detached stream footer write failed\n";
        return false;
    }

    vector.objectEndBit = body.bitCount();
    vector.handleBitCount = static_cast<std::uint32_t>(handles.bitCount());
    vector.bytes = body.data();
    std::uint64_t assembledBits = vector.objectEndBit;
    if (!appendWireBits(vector.bytes, assembledBits, handles.data(),
                        vector.handleBitCount)) {
        std::cerr << "AC1024 HATCH handle append failed\n";
        return false;
    }
    vector.handleEndBit = assembledBits;
    vector.sentinelBit = assembledBits;
    const std::vector<std::uint8_t> sentinel {0xA5u};
    if (!appendWireBits(vector.bytes, assembledBits, sentinel, 8u)) {
        std::cerr << "AC1024 HATCH sentinel append failed\n";
        return false;
    }

    dwgBuffer bounds(vector.bytes.data(), vector.bytes.size());
    const bool hasBounds = bounds.getR2007StringStreamBounds(
        vector.objectEndBit, vector.stringStartBit, vector.stringEndBit);
    if (!hasBounds)
        std::cerr << "AC1024 HATCH detached string bounds failed; objectEnd="
                  << vector.objectEndBit << " bytes=" << vector.bytes.size()
                  << '\n';
    if (!hasBounds || vector.stringStartBit >= vector.stringEndBit
        || vector.stringEndBit > vector.objectEndBit)
        return false;

    DRW_TextCodec codec;
    codec.setVersion(DRW::AC1024, false);
    dwgBuffer bodyProbe(vector.bytes.data(), vector.bytes.size(), &codec);
    dwgBuffer stringProbe(vector.bytes.data(), vector.bytes.size(), &codec);
    HatchGradientEncoderProbe commonProbe;
    const std::uint64_t parserHandleBits =
        static_cast<std::uint64_t>(vector.handleBitCount) + 8u;
    if (parserHandleBits > std::numeric_limits<std::uint32_t>::max()
        || !commonProbe.parseCommonForTest(
            DRW::AC1024, bodyProbe, &stringProbe,
            static_cast<std::uint32_t>(parserHandleBits)))
        return false;

    IndependentBitReader gradientReader(
        vector.bytes, static_cast<std::uint64_t>(bodyProbe.getPosition()) * 8u
            + bodyProbe.getBitPos());
    std::uint32_t bitLong = 0;
    std::uint16_t bitShort = 0;
    double bitDouble = 0.0;
    if (!gradientReader.readBitLong(bitLong) || bitLong != 1u
        || !gradientReader.readBitLong(bitLong) || bitLong != 0u
        || !gradientReader.readBitDouble(bitDouble)
        || !gradientReader.readBitDouble(bitDouble)
        || !gradientReader.readBitLong(bitLong) || bitLong != 0u
        || !gradientReader.readBitDouble(bitDouble)
        || !gradientReader.readBitLong(bitLong) || bitLong != 2u)
        return false;
    vector.firstReservedShortBit = gradientReader.position();
    std::uint8_t flags = 0;
    for (unsigned color = 0; color != 2u; ++color) {
        if (!gradientReader.readBitDouble(bitDouble)
            || !gradientReader.readBitShort(bitShort) || bitShort != 0
            || !gradientReader.readBitLong(bitLong))
            return false;
        if (color == 0u)
            vector.firstColorFlagsBit = gradientReader.position();
        const std::uint8_t expectedFlags = color == 0u ? 0x01u : 0x02u;
        if (!gradientReader.readRawByte(flags) || flags != expectedFlags)
            return false;
    }
    return vector.firstReservedShortBit < vector.firstColorFlagsBit
        && vector.firstColorFlagsBit < vector.stringStartBit;
}

bool exerciseDetachedHatchGradientReader() {
    const auto cursorBit = [](const dwgBuffer& buffer) {
        return static_cast<std::uint64_t>(buffer.getPosition()) * 8u
            + buffer.getBitPos();
    };
    const auto parseVector = [&cursorBit](
        const DetachedHatchGradientVector& vector, bool truncated) {
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1024, false);
        dwgBuffer input(vector.bytes.data(), vector.bytes.size(), &codec);
        HatchGradientEncoderProbe hatch;
        const std::uint64_t parserHandleBits =
            static_cast<std::uint64_t>(vector.handleBitCount) + 8u;
        if (parserHandleBits > std::numeric_limits<std::uint32_t>::max())
            return false;
        const bool parsed = hatch.parseEntityForTest(
            DRW::AC1024, input, static_cast<std::uint32_t>(parserHandleBits));
        if (truncated) {
            IndependentBitReader sentinelReader(vector.bytes,
                                                vector.sentinelBit);
            std::uint8_t sentinel = 0;
            return !parsed && !input.isGood() && cursorBit(input) == 0u
                && hatch.gradName.empty() && hatch.gradColors.empty()
                && hatch.name.empty()
                && sentinelReader.readRawByte(sentinel) && sentinel == 0xA5u;
        }
        return parsed && input.isGood() && hatch.isGradient == 1
            && hatch.gradName == "LINEAR" && hatch.name == "SOLID"
            && hatch.gradColors.size() == 2u
            && hatch.gradColors[0].colorName == "C2 color"
            && hatch.gradColors[0].colorBookName.empty()
            && hatch.gradColors[1].colorName.empty()
            && hatch.gradColors[1].colorBookName == "C3 book"
            && cursorBit(input) == vector.handleEndBit
            && input.getRawChar8() == 0xA5u && input.isGood();
    };

    DetachedHatchGradientVector valid;
    if (!makeDetachedHatchGradientVector(valid, false)) {
        std::cerr << "AC1024 HATCH detached-string valid vector build failed\n";
        return false;
    }
    DetachedHatchGradientVector truncated;
    if (!makeDetachedHatchGradientVector(truncated, true)) {
        std::cerr << "AC1024 HATCH detached-string truncated vector build failed\n";
        return false;
    }
    if (valid.stringEndBit - valid.stringStartBit
        <= truncated.stringEndBit - truncated.stringStartBit) {
        std::cerr << "AC1024 HATCH detached-string cut did not shorten the stream\n";
        return false;
    }
    if (!parseVector(valid, false)) {
        std::cerr << "AC1024 HATCH detached-string valid parse failed\n";
        return false;
    }
    if (!parseVector(truncated, true)) {
        std::cerr << "AC1024 HATCH detached-string truncation was not rejected transactionally\n";
        return false;
    }

    const auto malformedCmcIsRejectedAtStart = [&cursorBit, &valid](
            std::uint64_t bitOffset, bool setBothBitShortPrefixBits) {
        std::vector<std::uint8_t> malformedBytes = valid.bytes;
        if (!writeWireBit(malformedBytes, bitOffset, 1u)
            || (setBothBitShortPrefixBits
                && !writeWireBit(malformedBytes, bitOffset + 1u, 1u)))
            return false;
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1024, false);
        dwgBuffer input(malformedBytes.data(), malformedBytes.size(), &codec);
        HatchGradientEncoderProbe hatch;
        const std::uint64_t parserHandleBits =
            static_cast<std::uint64_t>(valid.handleBitCount) + 8u;
        const bool rejected = !hatch.parseEntityForTest(
            DRW::AC1024, input,
            static_cast<std::uint32_t>(parserHandleBits));
        IndependentBitReader sentinelReader(malformedBytes, valid.sentinelBit);
        std::uint8_t sentinel = 0;
        return rejected && !input.isGood() && cursorBit(input) == 0u
            && hatch.isGradient == 0 && hatch.gradName.empty()
            && hatch.gradColors.empty() && hatch.name.empty()
            && sentinelReader.readRawByte(sentinel) && sentinel == 0xA5u;
    };
    if (!malformedCmcIsRejectedAtStart(valid.firstReservedShortBit, true)
        || !malformedCmcIsRejectedAtStart(valid.firstColorFlagsBit + 2u,
                                          false)) {
        std::cerr << "AC1024 HATCH detached-string CMC reserved/flag rejection failed\n";
        return false;
    }
    return true;
}

struct DirectHatchGradientVector {
    std::vector<std::uint8_t> bytes;
    std::uint32_t dataBitCount {0};
    std::uint32_t handleBitCount {0};
    std::uint64_t gradientStartBit {0};
    std::uint64_t firstReservedShortBit {0};
    std::uint64_t firstColorFlagsBit {0};
    std::uint64_t sentinelBit {0};
};

bool makeDirectHatchGradientVector(
        DirectHatchGradientVector& vector,
        const std::vector<DRW_Hatch::GradientStop>& stops) {
    if (stops.size() != 2u)
        return false;
    HatchGradientEncoderProbe source;
    dwgBufferW body;
    dwgBufferW handles;
    if (!source.encodeEntityWithStops(DRW::AC1018, body, handles, stops)
        || handles.bitPos() != 0) {
        std::cerr << "direct HATCH vector setup: encode=" << body.isGood()
                  << " handles-bit-pos=" << handles.bitPos() << '\n';
        return false;
    }
    vector.dataBitCount = body.bitCount();
    vector.handleBitCount = handles.bitCount();
    vector.bytes = body.data();
    // AC1018 stores RL objSize at bit 10 after the two-bit/byte object type.
    if (!patchWireRawLong32(vector.bytes, 10u, vector.dataBitCount)) {
        std::cerr << "direct HATCH vector setup: object-size patch failed\n";
        return false;
    }
    std::uint64_t assembledBits = vector.dataBitCount;
    if (!appendWireBits(vector.bytes, assembledBits, handles.data(),
                        vector.handleBitCount)) {
        std::cerr << "direct HATCH vector setup: handle append failed\n";
        return false;
    }
    vector.sentinelBit = assembledBits;
    const std::vector<std::uint8_t> sentinel {0xA5u};
    if (!appendWireBits(vector.bytes, assembledBits, sentinel, 8u)) {
        std::cerr << "direct HATCH vector setup: sentinel append failed\n";
        return false;
    }

    dwgBuffer common(vector.bytes.data(), vector.bytes.size());
    HatchGradientEncoderProbe commonProbe;
    if (!commonProbe.parseCommonForTest(DRW::AC1018, common)) {
        std::cerr << "direct HATCH vector setup: common parse failed, error="
                  << common.isGood() << '\n';
        return false;
    }
    vector.gradientStartBit = static_cast<std::uint64_t>(common.getPosition())
        * 8u + common.getBitPos();

    IndependentBitReader gradientReader(vector.bytes,
                                        vector.gradientStartBit);
    std::uint32_t bitLong = 0;
    std::uint16_t bitShort = 0;
    double bitDouble = 0.0;
    if (!gradientReader.readBitLong(bitLong) || bitLong != 1u
        || !gradientReader.readBitLong(bitLong) || bitLong != 0u
        || !gradientReader.readBitDouble(bitDouble)
        || !gradientReader.readBitDouble(bitDouble)
        || !gradientReader.readBitLong(bitLong)
        || !gradientReader.readBitDouble(bitDouble)
        || !gradientReader.readBitLong(bitLong)
        || bitLong != stops.size()) {
        std::cerr << "direct HATCH vector setup: gradient header read failed\n";
        return false;
    }
    const auto readExpectedCp8Text = [&gradientReader](
            const std::string& expected) {
        std::uint16_t length = 0;
        if (!gradientReader.readBitShort(length)
            || length != expected.size() + 1u)
            return false;
        for (std::size_t index = 0; index <= expected.size(); ++index) {
            std::uint8_t byte = 0;
            const std::uint8_t expectedByte = index == expected.size() ? 0u
                : static_cast<std::uint8_t>(expected[index]);
            if (!gradientReader.readRawByte(byte) || byte != expectedByte)
                return false;
        }
        return true;
    };
    std::uint8_t flags = 0;
    for (std::size_t index = 0; index < stops.size(); ++index) {
        if (!gradientReader.readBitDouble(bitDouble)) {
            std::cerr << "direct HATCH vector setup: stop position read failed\n";
            return false;
        }
        if (index == 0u)
            vector.firstReservedShortBit = gradientReader.position();
        const bool shortRead = gradientReader.readBitShort(bitShort);
        const bool longRead = shortRead && gradientReader.readBitLong(bitLong);
        if (!shortRead || bitShort != 0 || !longRead) {
            std::cerr << "direct HATCH vector setup: stop CMC read failed"
                      << " short-ok=" << shortRead
                      << " short=" << bitShort
                      << " long-ok=" << longRead
                      << " long=0x" << std::hex
                      << static_cast<std::uint32_t>(bitLong) << std::dec
                      << " position=" << bitDouble
                      << " bit=" << gradientReader.position() << '\n';
            return false;
        }
        if (index == 0u)
            vector.firstColorFlagsBit = gradientReader.position();
        const std::uint8_t expectedFlags = static_cast<std::uint8_t>(
            (stops[index].colorName.empty() ? 0u : 1u)
            | (stops[index].colorBookName.empty() ? 0u : 2u));
        if (!gradientReader.readRawByte(flags) || flags != expectedFlags) {
            std::cerr << "direct HATCH vector setup: flags="
                      << static_cast<unsigned>(flags) << " expected="
                      << static_cast<unsigned>(expectedFlags) << '\n';
            return false;
        }
        if ((!stops[index].colorName.empty()
                && !readExpectedCp8Text(stops[index].colorName))
            || (!stops[index].colorBookName.empty()
                && !readExpectedCp8Text(stops[index].colorBookName))) {
            std::cerr << "direct HATCH vector setup: optional CMC text failed\n";
            return false;
        }
    }
    return readExpectedCp8Text("LINEAR");
}

bool makeDirectHatchGradientVector(DirectHatchGradientVector& vector) {
    return makeDirectHatchGradientVector(
        vector, makeHatchGradientCmcStops());
}

bool inspectHatchGradientCmcWriter() {
    HatchGradientEncoderProbe hatch;
    hatch.isGradient = 1;
    hatch.gradName = "LINEAR";
    hatch.gradColors = makeHatchGradientCmcStops();
    dwgBufferW body;
    dwgBufferW strings;
    if (!hatch.encodeGradientAndSentinel(DRW::AC1024, body, strings))
        return false;

    IndependentBitReader reader(body.data(), 0);
    std::uint32_t bitLong = 0;
    std::uint16_t bitShort = 0;
    double bitDouble = 0.0;
    if (!reader.readBitLong(bitLong) || bitLong != 1u
        || !reader.readBitLong(bitLong) || bitLong != 0u
        || !reader.readBitDouble(bitDouble) || bitDouble != 0.0
        || !reader.readBitDouble(bitDouble) || bitDouble != 0.0
        || !reader.readBitLong(bitLong) || bitLong != 0u
        || !reader.readBitDouble(bitDouble) || bitDouble != 0.0
        || !reader.readBitLong(bitLong) || bitLong != 2u)
        return false;

    const std::array<std::uint32_t, 2> packedColors {{
        0xC200A600u, 0xC30000FFu}};
    const std::array<double, 2> positions {{0.0, 1.0}};
    for (std::size_t index = 0; index != packedColors.size(); ++index) {
        std::uint8_t flags = 0;
        if (!reader.readBitDouble(bitDouble)
            || bitDouble != positions[index]
            || !reader.readBitShort(bitShort) || bitShort != 0
            || !reader.readBitLong(bitLong)
            || bitLong != packedColors[index]
            || !reader.readRawByte(flags)
            || flags != (index == 0u ? 0x01u : 0x02u))
            return false;
    }
    if (!reader.readBitLong(bitLong) || bitLong != 0x5Au
        || reader.position() != body.bitCount())
        return false;

    IndependentBitReader stringReader(strings.data(), 0);
    const auto readExpectedUcsText = [&stringReader](
            const std::string& expected) {
        std::uint16_t units = 0;
        if (!stringReader.readBitShort(units)
            || units != expected.size() + 1u)
            return false;
        for (std::size_t index = 0; index <= expected.size(); ++index) {
            std::uint8_t low = 0;
            std::uint8_t high = 0;
            const std::uint8_t value = index == expected.size() ? 0u
                : static_cast<std::uint8_t>(expected[index]);
            if (!stringReader.readRawByte(low)
                || !stringReader.readRawByte(high)
                || low != value || high != 0u)
                return false;
        }
        return true;
    };
    return readExpectedUcsText("C2 color")
        && readExpectedUcsText("C3 book")
        && readExpectedUcsText("LINEAR")
        && stringReader.position() == strings.bitCount();
}

bool inspectHatchGradientByLayerByBlockWriter() {
    HatchGradientEncoderProbe hatch;
    hatch.isGradient = 1;
    hatch.gradName = "LINEAR";
    hatch.gradColors = makeHatchGradientByLayerByBlockStops();
    dwgBufferW body;
    dwgBufferW strings;
    if (!hatch.encodeGradientAndSentinel(DRW::AC1024, body, strings))
        return false;

    IndependentBitReader reader(body.data(), 0);
    std::uint32_t bitLong = 0;
    std::uint16_t bitShort = 0;
    double bitDouble = 0.0;
    if (!reader.readBitLong(bitLong) || bitLong != 1u
        || !reader.readBitLong(bitLong) || bitLong != 0u
        || !reader.readBitDouble(bitDouble) || bitDouble != 0.0
        || !reader.readBitDouble(bitDouble) || bitDouble != 0.0
        || !reader.readBitLong(bitLong) || bitLong != 0u
        || !reader.readBitDouble(bitDouble) || bitDouble != 0.0
        || !reader.readBitLong(bitLong) || bitLong != 2u)
        return false;

    const std::array<std::uint32_t, 2> packedColors {{
        0xC0000000u, 0xC1000000u}};
    const std::array<double, 2> positions {{0.0, 1.0}};
    for (std::size_t index = 0; index != packedColors.size(); ++index) {
        std::uint8_t flags = 0xFFu;
        if (!reader.readBitDouble(bitDouble)
            || bitDouble != positions[index]
            || !reader.readBitShort(bitShort) || bitShort != 0
            || !reader.readBitLong(bitLong)
            || bitLong != packedColors[index]
            || !reader.readRawByte(flags) || flags != 0u)
            return false;
    }
    if (!reader.readBitLong(bitLong) || bitLong != 0x5Au
        || reader.position() != body.bitCount())
        return false;

    IndependentBitReader stringReader(strings.data(), 0);
    std::uint16_t units = 0;
    if (!stringReader.readBitShort(units) || units != 7u)
        return false;
    for (std::size_t index = 0; index < 7u; ++index) {
        std::uint8_t low = 0;
        std::uint8_t high = 0;
        const std::uint8_t expected = index == 6u ? 0u
            : static_cast<std::uint8_t>("LINEAR"[index]);
        if (!stringReader.readRawByte(low)
            || !stringReader.readRawByte(high)
            || low != expected || high != 0u)
            return false;
    }
    return stringReader.position() == strings.bitCount();
}

bool exerciseHatchGradientByLayerByBlock(
        const std::filesystem::path& directory) {
    const auto stops = makeHatchGradientByLayerByBlockStops();
    DirectHatchGradientVector vector;
    if (!makeDirectHatchGradientVector(vector, stops))
        return false;

    dwgBuffer directInput(vector.bytes.data(), vector.bytes.size());
    HatchGradientEncoderProbe directHatch;
    const bool directRead = directHatch.parseEntityForTest(
        DRW::AC1018, directInput);
    const std::vector<std::tuple<double, int, int, std::uint8_t,
                                 std::string, std::string>> expected {
        {0.0, -1, 256, 0xC0u, "", ""},
        {1.0, -1, 0, 0xC1u, "", ""}};
    std::vector<std::tuple<double, int, int, std::uint8_t,
                           std::string, std::string>> actual;
    for (const auto& stop : directHatch.gradColors)
        actual.emplace_back(stop.value, stop.rgb, stop.aciColor,
                            stop.colorMethod, stop.colorName,
                            stop.colorBookName);
    const auto cursorBit = [](const dwgBuffer& buffer) {
        return static_cast<std::uint64_t>(buffer.getPosition()) * 8u
            + buffer.getBitPos();
    };
    const bool directRoundtrip = directRead && actual == expected
        && cursorBit(directInput) == vector.sentinelBit
        && directInput.isGood()
        && directInput.getRawChar8() == 0xA5u && directInput.isGood();
    if (!directRoundtrip)
        return false;

    const auto output = directory / ("libdxfrw-hatch-gradient-cmc-basic-"
        + std::to_string(std::chrono::steady_clock::now()
                             .time_since_epoch().count()) + ".dwg");
    dwgRW writer(output.string().c_str());
    HatchGradientDwgControl source(&writer, stops);
    const bool wrote = writer.write(&source, DRW::AC1024, true)
        && source.wroteHatch && source.wroteFollowingLine;
    dwgRW reader(output.string().c_str());
    HatchGradientDwgControl sink(nullptr, {});
    const bool read = wrote && reader.read(&sink, false);
    const bool fileRoundtrip = read && sink.readHatchCount == 1u
        && sink.readLineCount == 1u && sink.readStops == expected
        && sink.readLineStart.x == 101.0 && sink.readLineEnd.z == 106.0;
    std::error_code ignored;
    std::filesystem::remove(output, ignored);
    return fileRoundtrip;
}

bool exerciseMPolygonGradientByLayerByBlock(
        const std::filesystem::path& directory, bool opaque = false) {
    const std::vector<DRW_Hatch::GradientStop> stops = opaque
        ? makeHatchGradientOpaqueCmcStops(DRW::AC1024)
        : makeHatchGradientByLayerByBlockStops();
    const auto output = directory / (std::string(opaque
        ? "libdxfrw-mpolygon-gradient-opaque-cmc-"
        : "libdxfrw-mpolygon-gradient-cmc-")
        + std::to_string(std::chrono::steady_clock::now()
                             .time_since_epoch().count()) + ".dwg");
    dwgRW writer(output.string().c_str());
    auto polygon = makeHatchSplineDwgSource(
        {1.0, 0.7071067811865476, 1.0}, false,
        HatchSplineWeightSourceMode::CanonicalOnly, true);
    polygon->isGradient = 1;
    polygon->gradName = "LINEAR";
    polygon->gradColors = stops;
    auto& mpolygon = static_cast<DRW_MPolygon&>(*polygon);
    mpolygon.fillColorAci = 4;
    HatchSplineDwgControl source(&writer, std::move(polygon));
    const bool wrote = writer.write(&source, DRW::AC1024, true)
        && source.wroteMPolygon && source.wroteFollowing;
    if (!wrote)
        std::cerr << "MPOLYGON gradient CMC write failed: writer-error="
                  << writer.getError() << " mpolygon=" << source.wroteMPolygon
                  << " following=" << source.wroteFollowing << '\n';

    dwgRW reader(output.string().c_str());
    HatchSplineDwgControl sink(nullptr, {});
    const bool read = wrote && reader.read(&sink, false);
    if (wrote && !read)
        std::cerr << "MPOLYGON gradient CMC read failed: reader-error="
                  << reader.getError() << '\n';
    const std::vector<std::tuple<double, int, int, std::uint8_t,
                                 std::string, std::string>> expected = opaque
        ? std::vector<std::tuple<double, int, int, std::uint8_t,
                                 std::string, std::string>> {
              {0.0, -1, 0, 0xC5u, "opaque-name", "opaque-book"},
              {1.0, -1, 0, 0xC8u, "", ""}}
        : std::vector<std::tuple<double, int, int, std::uint8_t,
                                 std::string, std::string>> {
              {0.0, -1, 256, 0xC0u, "", ""},
              {1.0, -1, 0, 0xC1u, "", ""}};
    const DRW_MPolygon* decoded = sink.capturedMPolygon.get();
    const DRW_Spline* decodedBoundarySpline = nullptr;
    const DRW_Line* decodedBoundaryClosingLine = nullptr;
    if (decoded != nullptr && decoded->looplist.size() == 1u
        && decoded->looplist.front() != nullptr
        && decoded->looplist.front()->objlist.size() == 2u) {
        decodedBoundarySpline = dynamic_cast<const DRW_Spline*>(
            decoded->looplist.front()->objlist[0].get());
        decodedBoundaryClosingLine = dynamic_cast<const DRW_Line*>(
            decoded->looplist.front()->objlist[1].get());
    }
    const bool fileRoundtrip = read && sink.mpolygonCount == 1u
        && sink.hatchCount == 0u && sink.lineCount == 1u
        && decoded != nullptr && decoded->fillColorAci == 4
        && decoded->gradColors.size() == expected.size()
        && decodedBoundarySpline != nullptr
        && decodedBoundarySpline->fitlist.empty()
        && decodedBoundarySpline->tgStart.x == 0.0
        && decodedBoundarySpline->tgStart.y == 0.0
        && decodedBoundarySpline->tgEnd.x == 0.0
        && decodedBoundarySpline->tgEnd.y == 0.0
        && decodedBoundaryClosingLine != nullptr
        && decodedBoundaryClosingLine->basePoint.x == 0.0
        && decodedBoundaryClosingLine->basePoint.y == 1.0
        && decodedBoundaryClosingLine->secPoint.x == 1.0
        && decodedBoundaryClosingLine->secPoint.y == 0.0
        && sink.followingStart.x == 101.0 && sink.followingEnd.z == 106.0;
    bool colorsMatch = decoded != nullptr
        && decoded->gradColors.size() == expected.size();
    if (colorsMatch) {
        for (std::size_t i = 0; i != expected.size(); ++i) {
            const auto& stop = decoded->gradColors[i];
            colorsMatch = colorsMatch
                && std::tie(stop.value, stop.rgb, stop.aciColor,
                            stop.colorMethod, stop.colorName,
                            stop.colorBookName) == expected[i];
            if (opaque) {
                const std::uint32_t expectedPacked = i == 0u
                    ? 0xC5000007u : 0xC8ABCDEFu;
                colorsMatch = colorsMatch
                    && stop.hasOpaqueDwgCmcRaw()
                    && stop.opaqueDwgCmcSourceVersion() == DRW::AC1024
                    && stop.opaqueDwgCmcIndex() == 0u
                    && static_cast<std::uint32_t>(
                           stop.opaqueDwgCmcPackedColor()) == expectedPacked
                    && stop.opaqueDwgCmcFlags() == (i == 0u ? 0x03u : 0u);
            }
        }
    }
    if (read && (!fileRoundtrip || !colorsMatch))
        std::cerr << "MPOLYGON gradient CMC projection mismatch: polygons="
                  << sink.mpolygonCount << " hatches=" << sink.hatchCount
                  << " lines=" << sink.lineCount << " fill="
                  << (decoded != nullptr ? decoded->fillColorAci : -1)
                  << " stops="
                  << (decoded != nullptr ? decoded->gradColors.size() : 0u)
                  << " colors-match=" << colorsMatch
                  << " output=" << output << '\n';
    if (fileRoundtrip && colorsMatch) {
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
    }
    bool dxfRefusedWithoutOutput = !opaque;
    if (opaque) {
        dxfRefusedWithoutOutput = true;
        const auto readDxfBytes = [](const std::filesystem::path& path) {
            std::ifstream input(path, std::ios::binary);
            return std::string(std::istreambuf_iterator<char>{input},
                               std::istreambuf_iterator<char>{});
        };
        for (const bool binary : {false, true}) {
            const auto dxfOutput = directory / (std::string(
                "libdxfrw-mpolygon-gradient-opaque-")
                + (binary ? "binary-" : "ascii-")
                + std::to_string(std::chrono::steady_clock::now()
                                     .time_since_epoch().count()) + ".dxf");
            const std::string previous =
                "preserve opaque MPOLYGON gradient destination\n";
            {
                std::ofstream saved(dxfOutput,
                                    std::ios::binary | std::ios::trunc);
                saved << previous;
                if (!saved)
                    return false;
            }
            auto base = makeHatchSplineDwgSource(
                {1.0, 0.7071067811865476, 1.0}, false,
                HatchSplineWeightSourceMode::CanonicalOnly, true);
            auto polygon = std::unique_ptr<DRW_MPolygon>(
                static_cast<DRW_MPolygon*>(base.release()));
            polygon->isGradient = 1;
            polygon->gradName = "LINEAR";
            polygon->gradColors = stops;
            polygon->fillColorAci = 4;
            dxfRW dxfWriter(dxfOutput.string().c_str());
            MPolygonDxfWriteControl dxfSource(
                &dxfWriter, std::move(polygon));
            const bool refused = !dxfWriter.write(
                &dxfSource, DRW::AC1027, binary)
                && !dxfSource.wrotePolygon
                && readDxfBytes(dxfOutput) == previous;
            std::error_code ignored;
            std::filesystem::remove(dxfOutput, ignored);
            dxfRefusedWithoutOutput = dxfRefusedWithoutOutput && refused;
        }
    }
    if (!dxfRefusedWithoutOutput)
        std::cerr << "opaque MPOLYGON DXF projection was not refused safely\n";
    return fileRoundtrip && colorsMatch && dxfRefusedWithoutOutput;
}

bool exerciseMPolygonFillCmc(const std::filesystem::path& directory) {
    struct FillColorCase {
        int aci;
        int rgb;
        const char *name;
        const char *book;
        std::uint8_t method;
        std::uint8_t flags;
    };
    const std::array<FillColorCase, 5> colors{{
        {256, -1, "Layer fill", "Named palette", 0xC0u, 0x03u},
        {0, -1, "Block fill", "Named palette", 0xC1u, 0x03u},
        {256, 0, "Black fill", "Named palette", 0xC2u, 0x03u},
        {42, -1, "ACI fill", "Named palette", 0xC3u, 0x03u},
        {42, -1, "", "", 0xC3u, 0x01u}}};
    const std::array<DRW::Version, 3> versions{{
        DRW::AC1018, DRW::AC1024, DRW::AC1032}};
    bool valid = true;
    const auto makePath = [&directory](const char *label) {
        return directory / (std::string("libdxfrw-mpolygon-fill-cmc-")
            + label + "-"
            + std::to_string(std::chrono::steady_clock::now()
                                 .time_since_epoch().count())
            + ".dwg");
    };

    for (DRW::Version version : versions) {
        for (std::size_t i = 0; i != colors.size(); ++i) {
            const FillColorCase& color = colors[i];
            const auto output = makePath("roundtrip");
            dwgRW writer(output.string().c_str());
            auto polygon = makeHatchSplineDwgSource(
                {1.0, 0.7071067811865476, 1.0}, false,
                HatchSplineWeightSourceMode::CanonicalOnly, true);
            auto& sourcePolygon = static_cast<DRW_MPolygon&>(*polygon);
            sourcePolygon.fillColorAci = color.aci;
            sourcePolygon.fillColorRgb = color.rgb;
            sourcePolygon.fillColorName = color.name;
            sourcePolygon.fillColorBookName = color.book;
            sourcePolygon.fillColorDwgMethod = color.method;
            sourcePolygon.fillColorDwgFlags = color.flags;
            sourcePolygon.fillColorDwgIndex = 0u;
            sourcePolygon.fillColorDwgMetadataPresent = true;
            HatchSplineDwgControl source(&writer, std::move(polygon));
            const bool wrote = writer.write(&source, version, true)
                && source.wroteMPolygon && source.wroteFollowing;

            dwgRW reader(output.string().c_str());
            HatchSplineDwgControl sink(nullptr, {});
            const bool read = wrote && reader.read(&sink, false);
            const DRW_MPolygon *decoded = sink.capturedMPolygon.get();
            bool metadataLifecycle = false;
            if (decoded != nullptr) {
                const DRW_MPolygon copied(*decoded);
                DRW_MPolygon assigned;
                assigned = *decoded;
                MPolygonBoundaryReferenceEncodeProbe reset;
                reset.fillColorDwgMetadataPresent = true;
                reset.fillColorDwgMethod = 0xC5u;
                reset.resetForTest();
                metadataLifecycle = copied.fillColorDwgMetadataPresent
                    && copied.fillColorDwgMethod == color.method
                    && copied.fillColorDwgFlags == color.flags
                    && copied.fillColorDwgIndex == 0u
                    && assigned.fillColorDwgMetadataPresent
                    && assigned.fillColorDwgMethod == color.method
                    && assigned.fillColorDwgFlags == color.flags
                    && assigned.fillColorDwgIndex == 0u
                    && !reset.fillColorDwgMetadataPresent
                    && reset.fillColorDwgMethod == 0xFFu
                    && reset.fillColorDwgFlags == 0u
                    && reset.fillColorDwgIndex == 0u;
            }
            const bool matches = read && sink.mpolygonCount == 1u
                && sink.hatchCount == 0u && sink.lineCount == 1u
                && decoded != nullptr && decoded->fillColorAci == color.aci
                && decoded->fillColorRgb == color.rgb
                && decoded->fillColorName == color.name
                && decoded->fillColorBookName == color.book
                && decoded->fillColorDwgMethod == color.method
                && decoded->fillColorDwgFlags == color.flags
                && decoded->fillColorDwgIndex == 0u
                && decoded->fillColorDwgMetadataPresent
                && metadataLifecycle
                && sink.followingStart.x == 101.0
                && sink.followingEnd.z == 106.0;
            if (!matches) {
                std::cerr << "MPOLYGON fill CMC roundtrip failed: version="
                          << version << " case=" << i << " write=" << wrote
                          << " read=" << read << " writer-error="
                          << writer.getError() << " reader-error="
                          << reader.getError() << '\n';
            }
            std::error_code ignored;
            std::filesystem::remove(output, ignored);
            valid = matches && valid;
        }
    }

    const auto directRefusal = [](std::uint8_t method, std::uint8_t flags,
                                  std::uint16_t index, int aci) {
        auto source = makeHatchSplineDwgSource(
            {1.0, 0.7071067811865476, 1.0}, false,
            HatchSplineWeightSourceMode::CanonicalOnly, true);
        auto& polygon = static_cast<DRW_MPolygon&>(*source);
        polygon.fillColorAci = aci;
        polygon.fillColorDwgMethod = method;
        polygon.fillColorDwgFlags = flags;
        polygon.fillColorDwgIndex = index;
        polygon.fillColorDwgMetadataPresent = true;
        MPolygonBoundaryReferenceEncodeProbe probe;
        dwgBufferW body;
        dwgBufferW strings;
        dwgBufferW handles;
        const bool rejected = !probe.encodeForTest(
            polygon, DRW::AC1024, body, &strings, &handles);
        return rejected && body.bitCount() == 0u
            && strings.bitCount() == 0u && handles.bitCount() == 0u;
    };
    const bool unsupportedMethodRefused = directRefusal(0xC5u, 0u, 0u, 7);
    const bool unknownFlagsRefused = directRefusal(0xC3u, 0x80u, 0u, 42);
    const bool reservedIndexRefused = directRefusal(0xC3u, 0u, 1u, 42);
    if (!unsupportedMethodRefused || !unknownFlagsRefused
        || !reservedIndexRefused)
        std::cerr << "MPOLYGON fill CMC metadata refusal failed: method="
                  << unsupportedMethodRefused << " flags="
                  << unknownFlagsRefused << " index="
                  << reservedIndexRefused << '\n';

    const auto retryOutput = makePath("retry");
    const std::string sentinel = "preserve invalid MPOLYGON fill CMC\n";
    {
        std::ofstream seed(retryOutput, std::ios::binary | std::ios::trunc);
        if (!seed || !(seed << sentinel))
            return false;
    }
    const auto fileContents = [](const std::filesystem::path& path) {
        std::ifstream input(path, std::ios::binary);
        return input ? std::string(std::istreambuf_iterator<char>(input),
                                   std::istreambuf_iterator<char>())
                     : std::string();
    };
    dwgRW retryWriter(retryOutput.string().c_str());
    auto invalidPolygon = makeHatchSplineDwgSource(
        {1.0, 0.7071067811865476, 1.0}, false,
        HatchSplineWeightSourceMode::CanonicalOnly, true);
    auto& invalidFill = static_cast<DRW_MPolygon&>(*invalidPolygon);
    invalidFill.fillColorAci = 42;
    invalidFill.fillColorRgb = 0x123456;
    HatchSplineDwgControl invalidSource(&retryWriter,
                                        std::move(invalidPolygon));
    const bool rejected = !retryWriter.write(&invalidSource, DRW::AC1024, true)
        && fileContents(retryOutput) == sentinel;

    auto correctedPolygon = makeHatchSplineDwgSource(
        {1.0, 0.7071067811865476, 1.0}, false,
        HatchSplineWeightSourceMode::CanonicalOnly, true);
    auto& correctedFill = static_cast<DRW_MPolygon&>(*correctedPolygon);
    correctedFill.fillColorAci = 256;
    correctedFill.fillColorName = "Corrected layer color";
    correctedFill.fillColorBookName = "Retry palette";
    HatchSplineDwgControl correctedSource(&retryWriter,
                                          std::move(correctedPolygon));
    const bool retried = retryWriter.write(&correctedSource, DRW::AC1024, true)
        && correctedSource.wroteMPolygon && correctedSource.wroteFollowing;
    dwgRW retryReader(retryOutput.string().c_str());
    HatchSplineDwgControl retrySink(nullptr, {});
    const bool retryRead = retried && retryReader.read(&retrySink, false);
    const DRW_MPolygon *retryDecoded = retrySink.capturedMPolygon.get();
    const bool retryMatches = retryRead && retryDecoded != nullptr
        && retryDecoded->fillColorAci == 256
        && retryDecoded->fillColorRgb == -1
        && retryDecoded->fillColorName == "Corrected layer color"
        && retryDecoded->fillColorBookName == "Retry palette"
        && retrySink.lineCount == 1u
        && retrySink.followingStart.x == 101.0;
    if (!rejected || !retryMatches)
        std::cerr << "MPOLYGON fill CMC preflight/retry failed: rejected="
                  << rejected << " retried=" << retryMatches << '\n';
    std::error_code ignored;
    std::filesystem::remove(retryOutput, ignored);

    const auto dxfOutput = makePath("dxf-book-refusal");
    const std::string dxfSentinel = "preserve unsupported MPOLYGON DXF book\n";
    {
        std::ofstream seed(dxfOutput, std::ios::binary | std::ios::trunc);
        if (!seed || !(seed << dxfSentinel))
            return false;
    }
    const auto makeMPolygon = []() {
        auto base = makeHatchSplineDwgSource(
            {1.0, 0.7071067811865476, 1.0}, false,
            HatchSplineWeightSourceMode::CanonicalOnly, true);
        return std::unique_ptr<DRW_MPolygon>(
            static_cast<DRW_MPolygon*>(base.release()));
    };
    dxfRW dxfWriter(dxfOutput.string().c_str());
    auto bookPolygon = makeMPolygon();
    bookPolygon->fillColorAci = 4;
    bookPolygon->fillColorName = "Named fill";
    bookPolygon->fillColorBookName = "Palette";
    MPolygonDxfWriteControl bookSource(&dxfWriter, std::move(bookPolygon));
    const bool dxfRefused = !dxfWriter.write(&bookSource, DRW::AC1027, false)
        && !bookSource.wrotePolygon
        && fileContents(dxfOutput) == dxfSentinel;

    auto correctedDxfPolygon = makeMPolygon();
    correctedDxfPolygon->fillColorAci = 4;
    correctedDxfPolygon->fillColorName = "Named fill";
    MPolygonDxfWriteControl correctedDxfSource(
        &dxfWriter, std::move(correctedDxfPolygon));
    const bool dxfRetry = dxfWriter.write(
        &correctedDxfSource, DRW::AC1027, false)
        && correctedDxfSource.wrotePolygon;
    const std::string dxfBytes = fileContents(dxfOutput);
    const bool dxfRetryMatches = dxfRetry
        && dxfBytes.find("MPOLYGON") != std::string::npos
        && dxfBytes.find(dxfSentinel) == std::string::npos;
    if (!dxfRefused || !dxfRetryMatches)
    {
        const auto diagnostic = dxfWriter.getLastDiagnostic();
        std::cerr << "MPOLYGON DXF book-name refusal/retry failed: refused="
                  << dxfRefused << " retried=" << dxfRetryMatches
                  << " wrote=" << correctedDxfSource.wrotePolygon
                  << " diagnostic=" << diagnostic.code << ':'
                  << diagnostic.message << '\n';
    }
    std::filesystem::remove(dxfOutput, ignored);

    const auto methodDxfOutput = makePath("dxf-method-refusal");
    const std::string methodDxfSentinel =
        "preserve unsupported MPOLYGON DXF method\n";
    {
        std::ofstream seed(methodDxfOutput,
                           std::ios::binary | std::ios::trunc);
        if (!seed || !(seed << methodDxfSentinel))
            return false;
    }
    dxfRW methodDxfWriter(methodDxfOutput.string().c_str());
    auto foregroundPolygon = makeMPolygon();
    foregroundPolygon->fillColorAci = 7;
    foregroundPolygon->fillColorDwgMethod = 0xC5u;
    foregroundPolygon->fillColorDwgMetadataPresent = true;
    MPolygonDxfWriteControl foregroundSource(
        &methodDxfWriter, std::move(foregroundPolygon));
    const bool methodDxfRefused = !methodDxfWriter.write(
            &foregroundSource, DRW::AC1027, false)
        && !foregroundSource.wrotePolygon
        && fileContents(methodDxfOutput) == methodDxfSentinel;

    auto correctedMethodPolygon = makeMPolygon();
    correctedMethodPolygon->fillColorAci = 7;
    correctedMethodPolygon->fillColorDwgMethod = 0xC3u;
    correctedMethodPolygon->fillColorDwgMetadataPresent = true;
    MPolygonDxfWriteControl correctedMethodSource(
        &methodDxfWriter, std::move(correctedMethodPolygon));
    const bool methodDxfRetry = methodDxfWriter.write(
            &correctedMethodSource, DRW::AC1027, false)
        && correctedMethodSource.wrotePolygon;
    const std::string methodDxfBytes = fileContents(methodDxfOutput);
    const bool methodDxfRetryMatches = methodDxfRetry
        && methodDxfBytes.find("MPOLYGON") != std::string::npos
        && methodDxfBytes.find(methodDxfSentinel) == std::string::npos;
    if (!methodDxfRefused || !methodDxfRetryMatches)
    {
        const auto diagnostic = methodDxfWriter.getLastDiagnostic();
        std::cerr << "MPOLYGON DXF unsupported-method refusal/retry failed: "
                  << "refused=" << methodDxfRefused
                  << " retried=" << methodDxfRetryMatches
                  << " wrote=" << correctedMethodSource.wrotePolygon
                  << " diagnostic=" << diagnostic.code << ':'
                  << diagnostic.message << '\n';
    }
    std::filesystem::remove(methodDxfOutput, ignored);
    return valid && unsupportedMethodRefused && unknownFlagsRefused
        && reservedIndexRefused && rejected && retryMatches && dxfRefused
        && dxfRetryMatches && methodDxfRefused && methodDxfRetryMatches;
}

bool exerciseDirectHatchGradientReader(
        const std::filesystem::path& directory) {
    DirectHatchGradientVector vector;
    if (!makeDirectHatchGradientVector(vector))
        return false;

    const auto cursorBit = [](const dwgBuffer& buffer) {
        return static_cast<std::uint64_t>(buffer.getPosition()) * 8u
            + buffer.getBitPos();
    };
    const std::vector<std::tuple<double, int, int, std::uint8_t,
                                 std::string, std::string>> expected {
        {0.0, 0x00A600, 0, 0xC2u, "C2 color", ""},
        {1.0, -1, 255, 0xC3u, "", "C3 book"}};
    dwgBuffer validBuffer(vector.bytes.data(), vector.bytes.size());
    HatchGradientEncoderProbe validHatch;
    const bool validRead = validHatch.parseEntityForTest(
        DRW::AC1018, validBuffer);
    std::vector<std::tuple<double, int, int, std::uint8_t,
                           std::string, std::string>> actual;
    for (const auto& stop : validHatch.gradColors)
        actual.emplace_back(stop.value, stop.rgb, stop.aciColor,
                            stop.colorMethod, stop.colorName,
                            stop.colorBookName);
    const bool validSentinel = validRead && actual == expected
        && cursorBit(validBuffer) == vector.sentinelBit
        && validBuffer.getRawChar8() == 0xA5u && validBuffer.isGood();
    if (!validSentinel) {
        std::cerr << "direct C2/C3 read: parsed=" << validRead
                  << " stops=" << actual.size()
                  << " cursor=" << cursorBit(validBuffer)
                  << " expected-cursor=" << vector.sentinelBit
                  << " buffer-good=" << validBuffer.isGood() << '\n';
        return false;
    }

    const auto malformedIsRejectedAtStart = [&](std::uint64_t bitOffset,
                                                bool twoBitShort) {
        std::vector<std::uint8_t> malformedBytes = vector.bytes;
        if (!writeWireBit(malformedBytes, bitOffset, 1u)
            || (twoBitShort
                && !writeWireBit(malformedBytes, bitOffset + 1u, 1u)))
            return false;
        dwgBuffer malformedBuffer(malformedBytes.data(), malformedBytes.size());
        HatchGradientEncoderProbe malformedHatch;
        const bool rejected = !malformedHatch.parseEntityForTest(
            DRW::AC1018, malformedBuffer);
        IndependentBitReader sentinelReader(malformedBytes, vector.sentinelBit);
        std::uint8_t sentinel = 0;
        return rejected && !malformedBuffer.isGood()
            && cursorBit(malformedBuffer) == 0u
            && malformedHatch.isGradient == 0
            && malformedHatch.gradColors.empty()
            && sentinelReader.readRawByte(sentinel) && sentinel == 0xA5u;
    };
    const bool reservedRejected = malformedIsRejectedAtStart(
        vector.firstReservedShortBit, true);
    const bool flagsRejected = malformedIsRejectedAtStart(
        vector.firstColorFlagsBit + 2u, false);
    if (!reservedRejected || !flagsRejected)
        std::cerr << "direct malformed CMC refusal: reserved="
                  << reservedRejected << " flags=" << flagsRejected << '\n';

    const auto opaqueStops = makeHatchGradientOpaqueCmcStops();
    DirectHatchGradientVector opaqueVector;
    if (!makeDirectHatchGradientVector(opaqueVector, opaqueStops))
        return false;
    dwgBuffer opaqueBuffer(opaqueVector.bytes.data(),
                           opaqueVector.bytes.size());
    HatchGradientEncoderProbe opaqueHatch;
    const bool opaqueRead = opaqueHatch.parseEntityForTest(
        DRW::AC1018, opaqueBuffer);
    if (!opaqueRead || opaqueHatch.gradColors.size() != 2u)
        return false;
    const auto& firstOpaque = opaqueHatch.gradColors[0];
    const auto& secondOpaque = opaqueHatch.gradColors[1];
    const bool opaqueProjection = opaqueRead
        && opaqueHatch.gradColors.size() == 2u
        && firstOpaque.colorMethod == 0xC5u
        && firstOpaque.rgb == -1 && firstOpaque.aciColor == 0
        && firstOpaque.colorName == "opaque-name"
        && firstOpaque.colorBookName == "opaque-book"
        && firstOpaque.hasOpaqueDwgCmcRaw()
        && firstOpaque.opaqueDwgCmcSourceVersion() == DRW::AC1018
        && firstOpaque.opaqueDwgCmcIndex() == 0u
        && static_cast<std::uint32_t>(
               firstOpaque.opaqueDwgCmcPackedColor()) == 0xC5000007u
        && firstOpaque.opaqueDwgCmcFlags() == 0x03u
        && secondOpaque.colorMethod == 0xC8u
        && secondOpaque.rgb == -1 && secondOpaque.aciColor == 0
        && secondOpaque.hasOpaqueDwgCmcRaw()
        && secondOpaque.opaqueDwgCmcSourceVersion() == DRW::AC1018
        && secondOpaque.opaqueDwgCmcIndex() == 0u
        && static_cast<std::uint32_t>(
               secondOpaque.opaqueDwgCmcPackedColor()) == 0xC8ABCDEFu
        && secondOpaque.opaqueDwgCmcFlags() == 0u
        && cursorBit(opaqueBuffer) == opaqueVector.sentinelBit
        && opaqueBuffer.isGood()
        && opaqueBuffer.getRawChar8() == 0xA5u && opaqueBuffer.isGood();

    HatchGradientEncoderProbe opaqueReencoder;
    opaqueReencoder.isGradient = opaqueHatch.isGradient;
    opaqueReencoder.gradReserved = opaqueHatch.gradReserved;
    opaqueReencoder.gradAngle = opaqueHatch.gradAngle;
    opaqueReencoder.gradShift = opaqueHatch.gradShift;
    opaqueReencoder.singleColor = opaqueHatch.singleColor;
    opaqueReencoder.gradTint = opaqueHatch.gradTint;
    opaqueReencoder.gradName = opaqueHatch.gradName;
    opaqueReencoder.gradColors = opaqueHatch.gradColors;
    dwgBufferW opaqueWire;
    const bool opaqueReencoded = opaqueProjection
        && opaqueReencoder.encodeGradientAndSentinel(
            DRW::AC1018, opaqueWire, opaqueWire);
    const auto inspectOpaqueWire = [&opaqueWire]() {
        IndependentBitReader wire(opaqueWire.data(), 0u);
        std::uint32_t value = 0;
        double doubleValue = 0.0;
        if (!wire.readBitLong(value) || value != 1u
            || !wire.readBitLong(value) || value != 0u
            || !wire.readBitDouble(doubleValue) || doubleValue != 0.0
            || !wire.readBitDouble(doubleValue) || doubleValue != 0.0
            || !wire.readBitLong(value) || value != 0u
            || !wire.readBitDouble(doubleValue) || doubleValue != 0.0
            || !wire.readBitLong(value) || value != 2u)
            return false;
        const auto readCp8Text = [&wire](const std::string& expectedText) {
            std::uint16_t length = 0;
            if (!wire.readBitShort(length)
                || length != expectedText.size() + 1u)
                return false;
            for (std::size_t index = 0; index <= expectedText.size();
                 ++index) {
                std::uint8_t byte = 0;
                const std::uint8_t expectedByte =
                    index == expectedText.size() ? 0u
                    : static_cast<std::uint8_t>(expectedText[index]);
                if (!wire.readRawByte(byte) || byte != expectedByte)
                    return false;
            }
            return true;
        };
        const std::uint32_t expectedPacked[] {0xC5000007u, 0xC8ABCDEFu};
        const std::uint8_t expectedFlags[] {0x03u, 0x00u};
        for (std::size_t index = 0; index < 2u; ++index) {
            std::uint16_t indexWord = 0;
            std::uint8_t flags = 0;
            const double expectedPosition = index == 0u ? 0.0 : 1.0;
            if (!wire.readBitDouble(doubleValue)
                || doubleValue != expectedPosition
                || !wire.readBitShort(indexWord) || indexWord != 0u
                || !wire.readBitLong(value)
                || value != expectedPacked[index]
                || !wire.readRawByte(flags)
                || flags != expectedFlags[index])
                return false;
            if (index == 0u
                && (!readCp8Text("opaque-name")
                    || !readCp8Text("opaque-book")))
                return false;
        }
        return readCp8Text("LINEAR")
            && wire.readBitLong(value) && value == 0x5Au
            && wire.position() == opaqueWire.bitCount();
    };
    const bool exactReplay = opaqueReencoded && inspectOpaqueWire();

    const auto makeOpaqueMethodStop = [](double value, std::uint8_t method,
                                         std::uint8_t flags) {
        const std::string colorName = (flags & 0x01u) != 0
            ? "opaque-name-" + std::to_string(method) : "";
        const std::string colorBookName = (flags & 0x02u) != 0
            ? "opaque-book-" + std::to_string(method) : "";
        DRW_Hatch::GradientStop stop {
            value, -1, 0, method, colorName, colorBookName};
        const std::uint32_t packed =
            (static_cast<std::uint32_t>(method) << 24) | 0x00123400u
            | static_cast<std::uint32_t>(method);
        stop.setOpaqueDwgCmcRaw(
            DRW::AC1018, 0u, static_cast<std::int32_t>(packed), flags);
        return stop;
    };
    const std::array<std::uint8_t, 5> opaqueMethods {{
        0xC4u, 0xC5u, 0xC6u, 0xC7u, 0xC8u}};
    bool opaqueMethodMatrix = true;
    for (const std::uint8_t method : opaqueMethods) {
        for (std::uint8_t firstFlags = 0u; firstFlags <= 0x02u;
             firstFlags = static_cast<std::uint8_t>(firstFlags + 2u)) {
            const std::vector<DRW_Hatch::GradientStop> methodStops {
                makeOpaqueMethodStop(0.0, method, firstFlags),
                makeOpaqueMethodStop(
                    1.0, method,
                    static_cast<std::uint8_t>(firstFlags + 1u))};
            DirectHatchGradientVector methodVector;
            if (!makeDirectHatchGradientVector(methodVector, methodStops)) {
                opaqueMethodMatrix = false;
                continue;
            }
            dwgBuffer methodInput(methodVector.bytes.data(),
                                  methodVector.bytes.size());
            HatchGradientEncoderProbe methodHatch;
            const bool methodRead = methodHatch.parseEntityForTest(
                DRW::AC1018, methodInput);
            bool methodProjection = methodRead && methodInput.isGood()
                && methodHatch.gradColors.size() == methodStops.size();
            for (std::size_t index = 0u;
                 methodProjection && index < methodStops.size(); ++index) {
                const DRW_Hatch::GradientStop& expected = methodStops[index];
                const DRW_Hatch::GradientStop& actualStop =
                    methodHatch.gradColors[index];
                methodProjection = actualStop.value == expected.value
                    && actualStop.rgb == -1 && actualStop.aciColor == 0
                    && actualStop.colorMethod == expected.colorMethod
                    && actualStop.colorName == expected.colorName
                    && actualStop.colorBookName == expected.colorBookName
                    && actualStop.hasOpaqueDwgCmcRaw()
                    && actualStop.opaqueDwgCmcSourceVersion()
                        == DRW::AC1018
                    && actualStop.opaqueDwgCmcIndex() == 0u
                    && actualStop.opaqueDwgCmcPackedColor()
                        == expected.opaqueDwgCmcPackedColor()
                    && actualStop.opaqueDwgCmcFlags()
                        == expected.opaqueDwgCmcFlags();
            }
            methodProjection = methodProjection
                && cursorBit(methodInput) == methodVector.sentinelBit
                && methodInput.getRawChar8() == 0xA5u
                && methodInput.isGood();
            DirectHatchGradientVector replayedMethodVector;
            const bool methodReplay = methodProjection
                && makeDirectHatchGradientVector(
                    replayedMethodVector, methodHatch.gradColors)
                && replayedMethodVector.bytes == methodVector.bytes;
            opaqueMethodMatrix = opaqueMethodMatrix && methodProjection
                && methodReplay;
        }
    }

    std::vector<DRW_Hatch::GradientStop> ac1024MatrixStops;
    std::vector<std::tuple<double, int, int, std::uint8_t,
                           std::string, std::string>> ac1024MatrixExpected;
    std::vector<std::tuple<bool, DRW::Version, std::uint16_t, std::int32_t,
                           std::uint8_t>> ac1024MatrixRawExpected;
    for (const std::uint8_t method : opaqueMethods) {
        for (std::uint8_t flags = 0u; flags <= 0x03u; ++flags) {
            const double value = static_cast<double>(
                ac1024MatrixStops.size()) / 32.0;
            DRW_Hatch::GradientStop stop = makeOpaqueMethodStop(
                value, method, flags);
            const std::uint32_t packed =
                (static_cast<std::uint32_t>(method) << 24u)
                | 0x00123400u | method;
            stop.setOpaqueDwgCmcRaw(
                DRW::AC1024, 0u, static_cast<std::int32_t>(packed), flags);
            ac1024MatrixExpected.emplace_back(
                value, -1, 0, method, stop.colorName, stop.colorBookName);
            ac1024MatrixRawExpected.emplace_back(
                true, DRW::AC1024, 0u, static_cast<std::int32_t>(packed),
                flags);
            ac1024MatrixStops.push_back(std::move(stop));
        }
    }
    const auto ac1024MatrixOutput = directory / (
        "libdxfrw-hatch-gradient-cmc-ac1024-matrix-"
        + std::to_string(std::chrono::steady_clock::now()
                             .time_since_epoch().count()) + ".dwg");
    dwgRW ac1024MatrixWriter(ac1024MatrixOutput.string().c_str());
    HatchGradientDwgControl ac1024MatrixSource(
        &ac1024MatrixWriter, ac1024MatrixStops);
    const bool ac1024MatrixWrote = ac1024MatrixWriter.write(
        &ac1024MatrixSource, DRW::AC1024, true)
        && ac1024MatrixSource.wroteHatch
        && ac1024MatrixSource.wroteFollowingLine;
    dwgRW ac1024MatrixReader(ac1024MatrixOutput.string().c_str());
    HatchGradientDwgControl ac1024MatrixSink(nullptr, {});
    const bool ac1024MatrixRead = ac1024MatrixWrote
        && ac1024MatrixReader.read(&ac1024MatrixSink, false);
    const bool ac1024DetachedStringMatrix = ac1024MatrixRead
        && ac1024MatrixSink.readHatchCount == 1u
        && ac1024MatrixSink.readLineCount == 1u
        && ac1024MatrixSink.readStops == ac1024MatrixExpected
        && ac1024MatrixSink.readOpaqueStops == ac1024MatrixRawExpected
        && ac1024MatrixSink.readLineStart.x == 101.0
        && ac1024MatrixSink.readLineEnd.z == 106.0;
    std::error_code ac1024MatrixCleanupError;
    std::filesystem::remove(ac1024MatrixOutput, ac1024MatrixCleanupError);
    if (!ac1024DetachedStringMatrix)
        std::cerr << "AC1024 detached opaque CMC matrix: write="
                  << ac1024MatrixWrote << " read=" << ac1024MatrixRead
                  << " reader-error=" << ac1024MatrixReader.getError()
                  << " hatches=" << ac1024MatrixSink.readHatchCount
                  << " lines=" << ac1024MatrixSink.readLineCount
                  << " stops=" << ac1024MatrixSink.readStops.size()
                  << '\n';

    auto inconsistentStops = makeHatchGradientOpaqueCmcStops();
    inconsistentStops[0].colorMethod = 0xC4u;
    HatchGradientEncoderProbe inconsistentEncoder;
    dwgBufferW inconsistentBody;
    dwgBufferW inconsistentHandles;
    const bool inconsistentRefused =
        !inconsistentEncoder.encodeEntityWithStops(
            DRW::AC1018, inconsistentBody, inconsistentHandles,
            inconsistentStops)
        && inconsistentBody.bitCount() == 0u
        && inconsistentHandles.bitCount() == 0u;
    HatchGradientEncoderProbe crossVersionEncoder;
    dwgBufferW crossVersionBody;
    dwgBufferW crossVersionHandles;
    const bool crossVersionRefused =
        !crossVersionEncoder.encodeEntityWithStops(
            DRW::AC1027, crossVersionBody, crossVersionHandles,
            makeHatchGradientOpaqueCmcStops(DRW::AC1024))
        && crossVersionBody.bitCount() == 0u
        && crossVersionHandles.bitCount() == 0u;

    bool dxfRefusedWithoutOutput = true;
    for (const bool binary : {false, true}) {
        const auto output = directory / (std::string("opaque-hatch-")
            + (binary ? "binary" : "ascii") + "-"
            + std::to_string(std::chrono::steady_clock::now()
                                 .time_since_epoch().count()) + ".dxf");
        const std::string previous = "preserve opaque HATCH destination\n";
        {
            std::ofstream saved(output, std::ios::binary | std::ios::trunc);
            saved << previous;
            if (!saved)
                return false;
        }
        dxfRW dxfWriter(output.string().c_str());
        HatchGradientDwgControl dxfSource(&dxfWriter, opaqueStops, 0);
        const bool refused = !dxfWriter.write(&dxfSource,
                                               DRW::AC1027, binary)
            && !dxfSource.wroteHatch;
        std::string after;
        {
            std::ifstream saved(output, std::ios::binary);
            after.assign(std::istreambuf_iterator<char>{saved},
                         std::istreambuf_iterator<char>{});
        }
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        dxfRefusedWithoutOutput = dxfRefusedWithoutOutput
            && refused && after == previous;
    }
    if (!opaqueProjection || !exactReplay || !opaqueMethodMatrix
        || !ac1024DetachedStringMatrix
        || !dxfRefusedWithoutOutput)
        std::cerr << "opaque CMC replay: parse=" << opaqueProjection
                  << " exact-replay=" << exactReplay
                  << " method-matrix=" << opaqueMethodMatrix
                  << " AC1024-detached-matrix="
                  << ac1024DetachedStringMatrix
                  << " inconsistent-refusal=" << inconsistentRefused
                  << " cross-version-refusal=" << crossVersionRefused
                  << " DXF-no-output-refusal=" << dxfRefusedWithoutOutput
                  << '\n';
    return reservedRejected && flagsRejected && opaqueProjection
        && exactReplay && opaqueMethodMatrix && ac1024DetachedStringMatrix
        && inconsistentRefused
        && crossVersionRefused
        && dxfRefusedWithoutOutput;
}

bool runDwgHatchGradientCmc(const std::filesystem::path& directory) {
    const auto check = [](bool passed, const char* name) {
        if (!passed)
            std::cerr << "HATCH gradient CMC control failed: " << name << '\n';
        return passed;
    };
    if (!check(inspectHatchGradientCmcWriter(), "C2/C3 writer wire")
        || !check(inspectHatchGradientByLayerByBlockWriter(),
                  "ByLayer/ByBlock writer wire")
        || !check(exerciseHatchGradientByLayerByBlock(directory),
                  "HATCH ByLayer/ByBlock reader/file roundtrip")
        || !check(exerciseMPolygonGradientByLayerByBlock(directory),
                  "MPOLYGON ByLayer/ByBlock reader/file roundtrip")
        || !check(exerciseMPolygonGradientByLayerByBlock(directory, true),
                  "MPOLYGON opaque gradient raw-CMC replay")
        || !check(exerciseDirectHatchGradientReader(directory),
                  "direct CMC reader")
        || !check(exerciseDetachedHatchGradientReader(),
                  "detached CMC reader")) {
        return false;
    }

    const auto output = directory / ("libdxfrw-hatch-gradient-cmc-"
        + std::to_string(std::chrono::steady_clock::now()
                             .time_since_epoch().count()) + ".dwg");
    dwgRW writer(output.string().c_str());
    HatchGradientDwgControl source(&writer, makeHatchGradientCmcStops());
    const bool wrote = writer.write(&source, DRW::AC1024, true)
        && source.wroteHatch && source.wroteFollowingLine;

    dwgRW reader(output.string().c_str());
    HatchGradientDwgControl sink(nullptr, {});
    const bool read = wrote && reader.read(&sink, false);
    const std::vector<std::tuple<double, int, int, std::uint8_t,
                                 std::string, std::string>> expected {
        {0.0, 0x00A600, 0, 0xC2u, "C2 color", ""},
        {1.0, -1, 255, 0xC3u, "", "C3 book"}};
    const bool projected = read && sink.readHatchCount == 1u
        && sink.readLineCount == 1u && sink.readIsGradient
        && sink.readGradientName == "LINEAR" && sink.readStops == expected
        && sink.readLineStart.x == 101.0 && sink.readLineStart.y == 102.0
        && sink.readLineStart.z == 103.0 && sink.readLineEnd.x == 104.0
        && sink.readLineEnd.y == 105.0 && sink.readLineEnd.z == 106.0;
    if (!projected)
        std::cerr << "HATCH gradient CMC DWG projection failed: write=" << wrote
                  << " read=" << read << " reader-error=" << reader.getError()
                  << " hatches=" << sink.readHatchCount
                  << " lines=" << sink.readLineCount << '\n';

    const auto opaqueOutput = directory / ("libdxfrw-hatch-gradient-opaque-"
        + std::to_string(std::chrono::steady_clock::now()
                             .time_since_epoch().count()) + ".dwg");
    dwgRW opaqueWriter(opaqueOutput.string().c_str());
    HatchGradientDwgControl opaqueSource(
        &opaqueWriter, makeHatchGradientOpaqueCmcStops(DRW::AC1024));
    const bool opaqueWrote = opaqueWriter.write(
        &opaqueSource, DRW::AC1024, true)
        && opaqueSource.wroteHatch && opaqueSource.wroteFollowingLine;
    dwgRW opaqueReader(opaqueOutput.string().c_str());
    HatchGradientDwgControl opaqueSink(nullptr, {});
    const bool opaqueRead = opaqueWrote
        && opaqueReader.read(&opaqueSink, false);
    const std::vector<std::tuple<double, int, int, std::uint8_t,
                                 std::string, std::string>> opaqueExpected {
        {0.0, -1, 0, 0xC5u, "opaque-name", "opaque-book"},
        {1.0, -1, 0, 0xC8u, "", ""}};
    const std::vector<std::tuple<bool, DRW::Version, std::uint16_t,
                                 std::int32_t, std::uint8_t>>
        opaqueRawExpected {
        {true, DRW::AC1024, 0u, static_cast<std::int32_t>(0xC5000007u),
         0x03u},
        {true, DRW::AC1024, 0u, static_cast<std::int32_t>(0xC8ABCDEFu),
         0x00u}};
    const bool opaqueProjected = opaqueRead
        && opaqueSink.readHatchCount == 1u && opaqueSink.readLineCount == 1u
        && opaqueSink.readStops == opaqueExpected
        && opaqueSink.readOpaqueStops == opaqueRawExpected
        && opaqueSink.readLineStart.x == 101.0
        && opaqueSink.readLineEnd.z == 106.0;
    if (!opaqueProjected)
        std::cerr << "opaque AC1024 HATCH replay: write=" << opaqueWrote
                  << " read=" << opaqueRead
                  << " reader-error=" << opaqueReader.getError()
                  << " hatches=" << opaqueSink.readHatchCount
                  << " lines=" << opaqueSink.readLineCount << '\n';

    const std::string sentinel = "preserve rejected HATCH gradient destination\n";
    const auto rejectAndRetry = [&](
            const std::vector<DRW_Hatch::GradientStop>& invalidStops) {
        {
            std::ofstream previous(output, std::ios::binary | std::ios::trunc);
            previous << sentinel;
            if (!previous)
                return false;
        }
        dwgRW retryWriter(output.string().c_str());
        HatchGradientDwgControl retrySource(&retryWriter, invalidStops);
        const bool refused = !retryWriter.write(
            &retrySource, DRW::AC1024, true) && !retrySource.wroteHatch;
        std::string afterRefusal;
        {
            std::ifstream saved(output, std::ios::binary);
            afterRefusal.assign(std::istreambuf_iterator<char>{saved},
                                std::istreambuf_iterator<char>{});
        }
        const bool destinationPreserved = afterRefusal == sentinel;
        retrySource.setStops(makeHatchGradientCmcStops());
        const bool retried = retryWriter.write(&retrySource, DRW::AC1024, true)
            && retrySource.wroteHatch && retrySource.wroteFollowingLine;
        dwgRW retryReader(output.string().c_str());
        HatchGradientDwgControl retrySink(nullptr, {});
        const bool retryRead = retried && retryReader.read(&retrySink, false)
            && retrySink.readHatchCount == 1u && retrySink.readLineCount == 1u
            && retrySink.readStops == expected;
        return refused && destinationPreserved && retryRead;
    };
    const bool refusalAndRetry =
        rejectAndRetry({{0.0, 0x00A600, 0, 7u}, {1.0, -1, 255, 0xC3u}})
        && rejectAndRetry({{0.0, -1, 0, 0xC3u},
                           {1.0, -1, 255, 0xC3u}})
        && rejectAndRetry({{0.0, 0x00A600, 255, 0xC2u},
                           {1.0, -1, 255, 0xC3u}})
        && rejectAndRetry({{0.0, -1, 255, 0xC0u},
                           {1.0, -1, 255, 0xC3u}})
        && rejectAndRetry({{0.0, -1, 1, 0xC1u},
                           {1.0, -1, 255, 0xC3u}})
        && rejectAndRetry({{0.0, -1, 256, 0xC3u},
                           {1.0, -1, 255, 0xC3u}});
    if (!refusalAndRetry)
        std::cerr << "HATCH gradient refusal/destination preservation/corrected retry failed\n";
    std::error_code ignored;
    std::filesystem::remove(output, ignored);
    std::filesystem::remove(opaqueOutput, ignored);
    return projected && refusalAndRetry && opaqueProjected;
}

bool writeIssue1410DxfInput(const std::filesystem::path& path,
                            DRW::Version version) {
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    if (!stream)
        return false;
    dxfWriterAscii tags(&stream);
    const char* versionString = version == DRW::AC1024 ? "AC1024" : "AC1032";
    tags.setVersion(versionString, true);
    const auto string = [&tags](int code, const std::string& value) {
        tags.writeUtf8String(code, value);
    };
    const auto real = [&tags](int code, double value) {
        tags.writeDouble(code, value);
    };
    const auto shortInt = [&tags](int code, int value) {
        tags.writeInt16(code, value);
    };
    const auto longInt = [&tags](int code, int value) {
        tags.writeInt32(code, value);
    };
    const auto point = [&real](int code, double x, double y, double z) {
        real(code, x);
        real(code + 10, y);
        real(code + 20, z);
    };

    string(0, "SECTION"); string(2, "HEADER");
    string(9, "$ACADVER"); string(1, versionString);
    string(0, "ENDSEC");
    string(0, "SECTION"); string(2, "BLOCKS");
    string(0, "BLOCK"); string(5, "3000");
    string(100, "AcDbEntity"); string(8, "0");
    string(100, "AcDbBlockBegin"); string(2, "ISSUE1410_BLOCK");
    shortInt(70, 0); point(10, 0.0, 0.0, 0.0);
    string(3, "ISSUE1410_BLOCK"); string(1, "");
    string(0, "ATTDEF"); string(5, "3001");
    string(100, "AcDbEntity"); string(8, "0");
    string(100, "AcDbText"); point(10, 1.0, 2.0, 0.0);
    real(40, 2.0); string(1, "DEFINITION_FALLBACK");
    if (version == DRW::AC1032) {
        string(101, "Embedded Object");
        point(10, 3.0, 4.0, 0.0); real(40, 2.0); real(41, 10.0);
        real(46, 247.0); shortInt(71, 1); shortInt(72, 1);
        string(1, "DEFINITION_FIRST\\PDEFINITION_SECOND");
        real(45, 1.5); shortInt(63, 3); longInt(90, 1);
        longInt(421, 0x123456); string(431, "named-swatch");
        longInt(441, 1234);
    }
    string(100, "AcDbAttributeDefinition"); string(2, "#ODD_TAG");
    string(3, "#PROMPT"); shortInt(70, 0);
    string(0, "ENDBLK"); string(5, "3002");
    string(100, "AcDbEntity"); string(8, "0");
    string(100, "AcDbBlockEnd");
    string(0, "ENDSEC");

    string(0, "SECTION"); string(2, "ENTITIES");
    if (version == DRW::AC1024) {
        string(0, "HATCH"); string(5, "4000");
        string(100, "AcDbEntity"); string(8, "0");
        string(100, "AcDbHatch");
        point(10, 0.0, 0.0, 0.0); point(210, 0.0, 0.0, 1.0);
        string(2, "SOLID"); shortInt(70, 1); shortInt(71, 0);
        longInt(91, 1); longInt(92, 0); longInt(93, 1); shortInt(72, 1);
        real(10, 1.0); real(20, 2.0); real(11, 4.0); real(21, 0.0);
        longInt(97, 0); shortInt(75, 0); shortInt(76, 1);
        shortInt(78, 0); longInt(98, 0);
    }
    string(0, "INSERT"); string(5, "5000");
    string(100, "AcDbEntity"); string(8, "0");
    string(100, "AcDbBlockReference"); shortInt(66, 1);
    string(2, "ISSUE1410_BLOCK"); point(10, 10.0, 20.0, 0.0);
    string(0, "ATTRIB"); string(5, "5001");
    string(100, "AcDbEntity"); string(8, "0");
    string(100, "AcDbText"); point(10, 11.0, 22.0, 0.0);
    real(40, 2.0); string(1, "ATTRIBUTE_FALLBACK");
    if (version == DRW::AC1032) {
        string(101, "Embedded Object");
        point(10, 13.0, 24.0, 0.0); real(40, 2.0); real(41, 10.0);
        real(46, 248.0); shortInt(71, 1); shortInt(72, 1);
        string(1, "ATTRIBUTE_FIRST\\PATTRIBUTE_SECOND");
        real(45, 1.75); shortInt(63, 4); longInt(90, 1);
        longInt(421, 0x654321); string(431, "attribute-swatch");
        longInt(441, 2345);
    }
    string(100, "AcDbAttribute"); string(2, "#ODD_TAG"); shortInt(70, 0);
    string(0, "SEQEND"); string(5, "5002");
    string(100, "AcDbEntity"); string(8, "0");
    string(0, "LINE"); string(5, "6000");
    string(100, "AcDbEntity"); string(8, "0");
    string(100, "AcDbLine"); point(10, 71.0, 72.0, 73.0);
    point(11, 74.0, 75.0, 76.0);
    string(0, "ENDSEC"); string(0, "EOF");
    return !tags.hasWriteError() && stream.good();
}

class Issue1410DwgWriter final : public dx_iface {
public:
    Issue1410DwgWriter(dwgRW& writer, dx_data& data)
        : writer_(writer), data_(data) {
        cData = &data_;
        currentBlock = data_.mBlock;
    }

    bool succeeded() const noexcept { return succeeded_; }

    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeBlockRecords() override {}
    void writeLTypes() override {}
    void writeLayers() override {}
    void writeTextstyles() override {}
    void writeVports() override {}
    void writeDimstyles() override {}
    void writeObjects() override {}
    void writeAppId() override {}

    void writeBlocks() override {
        for (dx_ifaceBlock* block : data_.blocks) {
            if (block == nullptr || block->name != "ISSUE1410_BLOCK")
                continue;
            const std::uint32_t handle = writer_.defineBlock(
                block->name, block->basePoint);
            if (handle == 0 || !writer_.beginBlockContent(handle)) {
                fail();
                return;
            }
            for (const DRW_Entity* entity : block->ent) {
                const auto* definition =
                    dynamic_cast<const DRW_Attdef*>(entity);
                if (definition == nullptr) {
                    fail();
                    break;
                }
                DRW_Attdef copy(*definition);
                if (!writer_.writeAttdef(&copy)) {
                    fail();
                    break;
                }
            }
            if (!writer_.endBlockContent())
                fail();
        }
    }

    void writeEntities() override {
        if (data_.mBlock == nullptr) {
            fail();
            return;
        }
        for (const DRW_Entity* entity : data_.mBlock->ent) {
            bool written = false;
            if (const auto* hatch = dynamic_cast<const DRW_Hatch*>(entity)) {
                DRW_Hatch copy(*hatch);
                written = writer_.writeHatch(&copy);
            } else if (const auto* insert =
                           dynamic_cast<const DRW_Insert*>(entity)) {
                DRW_Insert copy(*insert);
                written = writer_.writeInsert(&copy);
            } else if (const auto* line =
                           dynamic_cast<const DRW_Line*>(entity)) {
                DRW_Line copy(*line);
                written = writer_.writeLine(&copy);
            }
            if (!written) {
                fail();
                return;
            }
        }
    }

private:
    void fail() {
        succeeded_ = false;
        writer_.markDwgWriteFailure();
    }

    dwgRW& writer_;
    dx_data& data_;
    bool succeeded_ {true};
};

bool issue1410ModelMatches(const dx_data& data, DRW::Version version,
                           bool requireDwgOwnership) {
    if (data.mBlock == nullptr)
        return false;
    const bool withHatch = version == DRW::AC1024;
    const DRW_Insert* insert = nullptr;
    const DRW_Line* line = nullptr;
    const DRW_Hatch* hatch = nullptr;
    std::size_t insertCount = 0;
    std::size_t lineCount = 0;
    std::size_t hatchCount = 0;
    std::size_t entityIndex = 0;
    bool lineIsLast = false;
    for (const DRW_Entity* entity : data.mBlock->ent) {
        if (const auto* current = dynamic_cast<const DRW_Insert*>(entity)) {
            insert = current;
            ++insertCount;
        } else if (const auto* current = dynamic_cast<const DRW_Line*>(entity)) {
            line = current;
            ++lineCount;
            lineIsLast = entityIndex + 1u == data.mBlock->ent.size();
        } else if (const auto* current = dynamic_cast<const DRW_Hatch*>(entity)) {
            hatch = current;
            ++hatchCount;
        }
        ++entityIndex;
    }
    if (insertCount != 1u || lineCount != 1u
        || hatchCount != (withHatch ? 1u : 0u) || !lineIsLast
        || insert == nullptr || insert->attlist.size() != 1u
        || !insert->attlist.front() || line == nullptr
        || line->basePoint.x != 71.0 || line->basePoint.y != 72.0
        || line->basePoint.z != 73.0 || line->secPoint.x != 74.0
        || line->secPoint.y != 75.0 || line->secPoint.z != 76.0
        || insert->name != "ISSUE1410_BLOCK"
        || insert->attlist.front()->tag != "#ODD_TAG"
        || insert->attlist.front()->text != "ATTRIBUTE_FALLBACK")
        return false;
    if (requireDwgOwnership
        && (insert->handle == 0
            || insert->seqendH.ref == DRW::NoHandle
            || insert->attlist.front()->parentHandle != insert->handle))
        return false;
    if (withHatch) {
        if (hatch == nullptr || hatch->looplist.size() != 1u
            || hatch->looplist.front()->objlist.size() != 1u)
            return false;
        const auto* edge = dynamic_cast<const DRW_Line*>(
            hatch->looplist.front()->objlist.front().get());
        if (edge == nullptr || edge->basePoint.x != 1.0
            || edge->basePoint.y != 2.0 || edge->secPoint.x != 4.0
            || edge->secPoint.y != 0.0)
            return false;
    }

    const dx_ifaceBlock* issueBlock = nullptr;
    for (const dx_ifaceBlock* block : data.blocks) {
        if (block != nullptr && block->name == "ISSUE1410_BLOCK") {
            issueBlock = block;
            break;
        }
    }
    if (issueBlock == nullptr)
        return false;
    const DRW_Attdef* definition = nullptr;
    std::size_t definitionCount = 0;
    for (const DRW_Entity* entity : issueBlock->ent) {
        if (const auto* current = dynamic_cast<const DRW_Attdef*>(entity)) {
            definition = current;
            ++definitionCount;
        }
    }
    if (definitionCount != 1u || definition == nullptr
        || definition->tag != "#ODD_TAG" || definition->prompt != "#PROMPT"
        || definition->text != "DEFINITION_FALLBACK")
        return false;

    if (version == DRW::AC1032) {
        const auto mtextMatches = [requireDwgOwnership](
                                     const DRW_MText* text,
                                     double height, double scale,
                                     int color, int trueColor,
                                     const char* colorName,
                                     int transparency,
                                     const char* expectedText) {
            return text != nullptr && text->m_definedHeightPresent
                && text->m_definedHeight == height
                && text->m_backgroundFlags == 1
                && text->m_backgroundScale == scale
                // DWG CMC carries either an ACI color or a true color; when
                // the DXF input contains both, true color is authoritative
                // and the reader reports the CMC's default ACI index.
                && text->m_backgroundColor
                    == (requireDwgOwnership ? 256 : color)
                && text->m_backgroundColorTrue == trueColor
                && text->m_backgroundColorName == colorName
                && text->m_backgroundTransparency == transparency
                && text->text == expectedText;
        };
        if (insert->attlist.front()->m_attributeType != 2
            || definition->m_attributeType != 4
            || !mtextMatches(insert->attlist.front()->mtext.get(), 248.0,
                          1.75, 4, 0x654321, "attribute-swatch", 2345,
                          "ATTRIBUTE_FIRST\\PATTRIBUTE_SECOND")
            || !mtextMatches(definition->mtext.get(), 247.0, 1.5, 3,
                             0x123456, "named-swatch", 1234,
                             "DEFINITION_FIRST\\PDEFINITION_SECOND"))
            return false;
    }
    return true;
}
}
