namespace {
void testBackgroundDwgEncodeAllocationRollback(TestContext& t) {
  const auto checkKind = [&](DRW_Background::Kind kind,
                             std::uint16_t encodedType,
                             const std::string& label) {
    BackgroundCodecProbe background;
    background.m_kind = kind;
    background.handle = 0xBA10u;
    background.parentHandle = 0xBA20u;
    background.reactorHandles = {0xBA30u};
    background.xDictHandle = 0xBA40u;
    background.setDwgCommonObjectState(1, 1, false);
    background.m_classVersion = 1;
    switch (kind) {
    case DRW_Background::Solid:
      background.m_solidColor = 17;
      break;
    case DRW_Background::Gradient:
      background.m_colorTop = 1;
      background.m_colorMiddle = 2;
      background.m_colorBottom = 3;
      background.m_horizon = 0.25;
      background.m_height = 0.5;
      background.m_rotation = 0.75;
      break;
    case DRW_Background::GroundPlane:
      background.m_colorSkyZenith = 1;
      background.m_colorSkyHorizon = 2;
      background.m_colorUndergroundHorizon = 3;
      background.m_colorUndergroundAzimuth = 4;
      background.m_colorNear = 5;
      background.m_colorFar = 6;
      break;
    case DRW_Background::Image:
      background.m_fileName = "BACKGROUND_IMAGE_ALLOCATION_RETRY";
      background.m_fitToScreen = true;
      background.m_maintainAspect = true;
      background.m_useTiling = false;
      background.m_offset = DRW_Coord(1.25, 2.5, 0.0);
      background.m_scale = DRW_Coord(3.0, 4.0, 0.0);
      break;
    case DRW_Background::Ibl:
      background.m_iblName = "BACKGROUND_IBL_ALLOCATION_RETRY";
      background.m_enabled = true;
      background.m_displayImage = false;
      background.m_rotation = 0.375;
      background.m_secondaryBackgroundHandle = 0xBA50u;
      break;
    case DRW_Background::Skylight:
      background.m_sunHandle = 0xBA60u;
      break;
    }
    checkEntityDwgEncodeAllocationRollback(
        t, background, DRW::AC1024, encodedType, label);
  };
  checkKind(DRW_Background::Solid, DRW_Background::kDwgClassNumSolid,
            "AC1024 SOLID_BACKGROUND");
  checkKind(DRW_Background::Gradient, DRW_Background::kDwgClassNumGradient,
            "AC1024 GRADIENT_BACKGROUND");
  checkKind(DRW_Background::GroundPlane,
            DRW_Background::kDwgClassNumGroundPlane,
            "AC1024 GROUND_PLANE_BACKGROUND");
  checkKind(DRW_Background::Image, DRW_Background::kDwgClassNumImage,
            "AC1024 IMAGE_BACKGROUND");
  checkKind(DRW_Background::Ibl, DRW_Background::kDwgClassNumIbl,
            "AC1024 IBL_BACKGROUND");
  checkKind(DRW_Background::Skylight,
            DRW_Background::kDwgClassNumSkylight,
            "AC1024 SKYLIGHT_BACKGROUND");
}

void testArcEllipseDwgEncodeAllocationRollback(TestContext &t) {
  for (const DRW::Version version : {DRW::AC1021, DRW::AC1024}) {
    const std::uint32_t baseHandle = version == DRW::AC1021 ? 0xAE10u : 0xAE20u;

    ArcCodecProbe arc;
    arc.handle = baseHandle;
    arc.parentHandle = 0xAE30u;
    arc.reactorHandles = {0xAE40u};
    arc.xDictHandle = 0xAE50u;
    arc.setDwgType(0x777u);
    arc.basePoint = DRW_Coord(1.25, 2.5, 3.75);
    arc.radious = 6.5;
    arc.extPoint = DRW_Coord(0.0, 0.0, 1.0);
    arc.thickness = 0.5;
    arc.staangle = 0.25;
    arc.endangle = 1.75;
    checkEntityDwgEncodeAllocationRollback(
        t, arc, version, 17u,
        version == DRW::AC1021 ? "AC1021 ARC" : "AC1024 ARC");

    EllipseCodecProbe ellipse;
    ellipse.handle = baseHandle + 1u;
    ellipse.parentHandle = 0xAE30u;
    ellipse.reactorHandles = {0xAE40u};
    ellipse.xDictHandle = 0xAE50u;
    ellipse.setDwgType(0x777u);
    ellipse.basePoint = DRW_Coord(1.25, 2.5, 3.75);
    ellipse.secPoint = DRW_Coord(4.0, 0.0, 0.0);
    ellipse.extPoint = DRW_Coord(0.0, 0.0, 1.0);
    ellipse.ratio = 0.5;
    ellipse.staparam = 0.25;
    ellipse.endparam = 1.75;
    checkEntityDwgEncodeAllocationRollback(
        t, ellipse, version, 35u,
        version == DRW::AC1021 ? "AC1021 ELLIPSE" : "AC1024 ELLIPSE");
  }
}

void testPointDwgEncodeAllocationRollback(TestContext &t) {
  for (const DRW::Version version : {DRW::AC1021, DRW::AC1024}) {
    PointCodecProbe point;
    point.handle = version == DRW::AC1021 ? 0xAE10u : 0xAE20u;
    point.parentHandle = 0xAE30u;
    point.reactorHandles = {0xAE40u};
    point.xDictHandle = 0xAE50u;
    point.setDwgType(0x777u);
    point.basePoint = DRW_Coord(1.25, 2.5, 3.75);
    point.thickness = 0.5;
    point.extPoint = DRW_Coord(0.0, 0.0, 1.0);
    point.xAxisAngle = 0.375;
    checkEntityDwgEncodeAllocationRollback(
        t, point, version, 27u,
        version == DRW::AC1021 ? "AC1021 POINT" : "AC1024 POINT");
  }
}

void testRayXlineDwgEncodeAllocationRollback(TestContext &t) {
  for (const DRW::Version version : {DRW::AC1021, DRW::AC1024}) {
    const std::uint32_t baseHandle = version == DRW::AC1021 ? 0xAE10u : 0xAE20u;

    RayCodecProbe ray;
    ray.handle = baseHandle;
    ray.parentHandle = 0xAE30u;
    ray.reactorHandles = {0xAE40u};
    ray.xDictHandle = 0xAE50u;
    ray.setDwgType(0x777u);
    ray.basePoint = DRW_Coord(1.25, 2.5, 3.75);
    ray.secPoint = DRW_Coord(0.0, 1.0, 0.0);
    checkEntityDwgEncodeAllocationRollback(
        t, ray, version, 40u,
        version == DRW::AC1021 ? "AC1021 RAY" : "AC1024 RAY");

    XlineCodecProbe xline;
    xline.handle = baseHandle + 1u;
    xline.parentHandle = 0xAE30u;
    xline.reactorHandles = {0xAE40u};
    xline.xDictHandle = 0xAE50u;
    xline.setDwgType(0x777u);
    xline.basePoint = DRW_Coord(1.25, 2.5, 3.75);
    xline.secPoint = DRW_Coord(0.0, 1.0, 0.0);
    checkEntityDwgEncodeAllocationRollback(
        t, xline, version, 41u,
        version == DRW::AC1021 ? "AC1021 XLINE" : "AC1024 XLINE");
  }
}

void testTraceDwgEncodeAllocationRollback(TestContext &t) {
  for (const DRW::Version version : {DRW::AC1021, DRW::AC1024}) {
    TraceCodecProbe trace;
    trace.handle = version == DRW::AC1021 ? 0xAE10u : 0xAE20u;
    trace.parentHandle = 0xAE30u;
    trace.reactorHandles = {0xAE40u};
    trace.xDictHandle = 0xAE50u;
    trace.setDwgType(0x777u);
    trace.basePoint = DRW_Coord(1.25, 2.5, 3.75);
    trace.secPoint = DRW_Coord(4.0, 2.5, 3.75);
    trace.thirdPoint = DRW_Coord(4.0, 5.0, 0.0);
    trace.fourPoint = DRW_Coord(1.25, 5.0, 3.75);
    trace.thickness = 0.5;
    trace.extPoint = DRW_Coord(0.0, 0.0, 1.0);
    checkEntityDwgEncodeAllocationRollback(
        t, trace, version, 32u,
        version == DRW::AC1021 ? "AC1021 TRACE" : "AC1024 TRACE");
  }
}

void testSolidDwgEncodeAllocationRollback(TestContext &t) {
  for (const DRW::Version version : {DRW::AC1021, DRW::AC1024}) {
    SolidCodecProbe solid;
    solid.handle = version == DRW::AC1021 ? 0xAE10u : 0xAE20u;
    solid.parentHandle = 0xAE30u;
    solid.reactorHandles = {0xAE40u};
    solid.xDictHandle = 0xAE50u;
    solid.setDwgType(0x777u);
    solid.basePoint = DRW_Coord(1.25, 2.5, 3.75);
    solid.secPoint = DRW_Coord(4.0, 2.5, 3.75);
    solid.thirdPoint = DRW_Coord(4.0, 5.0, 0.0);
    solid.fourPoint = DRW_Coord(1.25, 5.0, 3.75);
    solid.thickness = 0.5;
    solid.extPoint = DRW_Coord(0.0, 0.0, 1.0);
    checkEntityDwgEncodeAllocationRollback(
        t, solid, version, 31u,
        version == DRW::AC1021 ? "AC1021 SOLID" : "AC1024 SOLID");
  }
}

void test3dFaceDwgEncodeAllocationRollback(TestContext &t) {
  for (const DRW::Version version : {DRW::AC1021, DRW::AC1024}) {
    Face3dCodecProbe face;
    face.handle = version == DRW::AC1021 ? 0xAE10u : 0xAE20u;
    face.parentHandle = 0xAE30u;
    face.reactorHandles = {0xAE40u};
    face.xDictHandle = 0xAE50u;
    face.setDwgType(0x777u);
    face.basePoint = DRW_Coord(1.25, 2.5, 3.75);
    face.secPoint = DRW_Coord(4.0, 2.5, 4.5);
    face.thirdPoint = DRW_Coord(4.0, 5.0, 5.25);
    face.fourPoint = DRW_Coord(1.25, 5.0, 4.0);
    face.invisibleflag = DRW_3Dface::FirstEdge | DRW_3Dface::ThirdEdge;
    checkEntityDwgEncodeAllocationRollback(
        t, face, version, 28u,
        version == DRW::AC1021 ? "AC1021 3DFACE" : "AC1024 3DFACE");
  }
}

void test3dLineDwgEncodeAllocationRollback(TestContext &t) {
  for (const DRW::Version version : {DRW::AC1021, DRW::AC1024}) {
    Line3dCodecProbe line;
    line.handle = version == DRW::AC1021 ? 0xAE10u : 0xAE20u;
    line.parentHandle = 0xAE30u;
    line.reactorHandles = {0xAE40u};
    line.xDictHandle = 0xAE50u;
    line.setDwgType(0x777u);
    line.basePoint = DRW_Coord(1.25, 2.5, 3.75);
    line.secPoint = DRW_Coord(4.0, 5.0, 6.0);
    line.extPoint = DRW_Coord(0.0, 0.0, 1.0);
    line.thickness = 0.5;
    checkEntityDwgEncodeAllocationRollback(
        t, line, version, DRW_3DLine::kDwgClassNum,
        version == DRW::AC1021 ? "AC1021 3DLINE" : "AC1024 3DLINE");
  }
}

void testLWPolylineDwgEncodeAllocationRollback(TestContext &t) {
  for (const DRW::Version version : {DRW::AC1021, DRW::AC1024}) {
    LWPolylineCodecProbe polyline;
    polyline.handle = version == DRW::AC1021 ? 0xAE10u : 0xAE20u;
    polyline.parentHandle = 0xAE30u;
    polyline.reactorHandles = {0xAE40u};
    polyline.xDictHandle = 0xAE50u;
    polyline.setDwgType(0x777u);
    polyline.flags = 0x81;
    polyline.width = 0.75;
    polyline.elevation = 2.5;
    polyline.thickness = 0.25;
    polyline.extPoint = DRW_Coord(0.0, 0.0, 1.0);
    auto first = polyline.addVertex();
    first->x = 0.0;
    first->y = 0.0;
    first->bulge = 0.5;
    first->stawidth = 0.25;
    first->endwidth = 0.5;
    auto second = polyline.addVertex();
    second->x = 10.0;
    second->y = 0.0;
    second->identifier = 11;
    second->bulge = -0.25;
    second->stawidth = 0.5;
    second->endwidth = 0.75;
    auto third = polyline.addVertex();
    third->x = 10.0;
    third->y = 8.0;
    third->identifier = 12;
    third->stawidth = 0.75;
    third->endwidth = 1.0;
    checkEntityDwgEncodeAllocationRollback(
        t, polyline, version, 77u,
        version == DRW::AC1021 ? "AC1021 LWPOLYLINE" : "AC1024 LWPOLYLINE");
  }
}

void testSplineDwgEncodeAllocationRollback(TestContext &t) {
  for (const DRW::Version version : {DRW::AC1021, DRW::AC1024}) {
    SplineCodecProbe spline;
    spline.handle = version == DRW::AC1021 ? 0xAE10u : 0xAE20u;
    spline.parentHandle = 0xAE30u;
    spline.reactorHandles = {0xAE40u};
    spline.xDictHandle = 0xAE50u;
    spline.setDwgType(0x777u);
    spline.degree = 2;
    spline.flags = 0x4;
    spline.normalVec = DRW_Coord(0.0, 0.0, 1.0);
    spline.knotslist = {0.0, 0.0, 0.0, 1.0, 1.0, 1.0};
    spline.controllist = {std::make_shared<DRW_Coord>(0.0, 0.0, 0.0),
                          std::make_shared<DRW_Coord>(1.0, 2.0, 0.0),
                          std::make_shared<DRW_Coord>(2.0, 0.0, 0.0)};
    checkEntityDwgEncodeAllocationRollback(
        t, spline, version, 36u,
        version == DRW::AC1021 ? "AC1021 SPLINE" : "AC1024 SPLINE");
  }
}

void testHelixDwgEncodeAllocationRollback(TestContext &t) {
  for (const DRW::Version version : {DRW::AC1021, DRW::AC1024}) {
    HelixCodecProbe helix;
    helix.handle = version == DRW::AC1021 ? 0xAE10u : 0xAE20u;
    helix.parentHandle = 0xAE30u;
    helix.reactorHandles = {0xAE40u};
    helix.xDictHandle = 0xAE50u;
    helix.setDwgType(0x777u);
    helix.degree = 2;
    helix.flags = 0;
    helix.knotslist = {0.0, 0.0, 0.0, 1.0, 1.0, 1.0};
    helix.controllist = {std::make_shared<DRW_Coord>(2.0, 0.0, 0.0),
                         std::make_shared<DRW_Coord>(1.0, 1.0, 1.0),
                         std::make_shared<DRW_Coord>(0.0, 2.0, 2.0)};
    helix.m_majorVersion = 1;
    helix.m_maintVersion = 0;
    helix.axisBasePt = DRW_Coord(0.0, 0.0, 0.0);
    helix.startPt = DRW_Coord(2.0, 0.0, 0.0);
    helix.axisVector = DRW_Coord(0.0, 0.0, 1.0);
    helix.radius = 2.0;
    helix.turns = 1.0;
    helix.turnHeight = 1.0;
    helix.handedness = true;
    helix.constraintType = 1;
    checkEntityDwgEncodeAllocationRollback(
        t, helix, version, DRW_Helix::kDwgClassNum,
        version == DRW::AC1021 ? "AC1021 HELIX" : "AC1024 HELIX");
  }
}

void testBlockDwgEncodeAllocationRollback(TestContext &t) {
  for (const DRW::Version version : {DRW::AC1021, DRW::AC1024}) {
    const std::uint32_t baseHandle = version == DRW::AC1021 ? 0xAE10u : 0xAE20u;

    BlockCodecProbe block;
    block.handle = baseHandle;
    block.parentHandle = 0xAE30u;
    block.reactorHandles = {0xAE40u};
    block.xDictHandle = 0xAE50u;
    block.name = "TXN_BLOCK";
    block.setDwgType(0x777u);
    checkEntityDwgEncodeAllocationRollback(
        t, block, version, 4u,
        version == DRW::AC1021 ? "AC1021 BLOCK" : "AC1024 BLOCK");

    BlockCodecProbe endBlock;
    endBlock.handle = baseHandle + 1u;
    endBlock.parentHandle = 0xAE30u;
    endBlock.reactorHandles = {0xAE40u};
    endBlock.xDictHandle = 0xAE50u;
    endBlock.name = "TXN_ENDBLK_UNUSED";
    endBlock.setDwgType(0x777u);
    endBlock.setIsEnd(true);
    checkEntityDwgEncodeAllocationRollback(
        t, endBlock, version, 5u,
        version == DRW::AC1021 ? "AC1021 ENDBLK" : "AC1024 ENDBLK");
  }
}

void testInsertDwgEncodeAllocationRollback(TestContext &t) {
  for (const DRW::Version version : {DRW::AC1021, DRW::AC1024}) {
    const std::uint32_t baseHandle = version == DRW::AC1021 ? 0xAE10u : 0xAE20u;

    InsertCodecProbe insert;
    insert.handle = baseHandle;
    insert.parentHandle = 0xAE30u;
    insert.reactorHandles = {0xAE40u};
    insert.xDictHandle = 0xAE50u;
    insert.blockRecH.ref = 0xAE60u;
    insert.seqendH.ref = DRW::NoHandle;
    insert.setDwgType(0x777u);
    insert.name = "TXN_INSERT";
    insert.basePoint = DRW_Coord(1.25, 2.5, 3.75);
    insert.angle = 0.5;
    checkEntityDwgEncodeAllocationRollback(
        t, insert, version, 7u,
        version == DRW::AC1021 ? "AC1021 INSERT" : "AC1024 INSERT");

    InsertCodecProbe minsert = insert;
    minsert.handle = baseHandle + 1u;
    minsert.colcount = 2;
    minsert.rowcount = 3;
    minsert.colspace = 4.5;
    minsert.rowspace = 5.5;
    checkEntityDwgEncodeAllocationRollback(
        t, minsert, version, 8u,
        version == DRW::AC1021 ? "AC1021 MINSERT" : "AC1024 MINSERT");
  }

  // Counts must be representable before either the plain INSERT decision or
  // the BS write. Check both independent streams and the caller's type on
  // refusal, then retry on the same buffers and entity.
  for (const DRW::Version version : {DRW::AC1015, DRW::AC1018, DRW::AC1021,
                                      DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    for (const bool column : {false, true}) {
      for (const int otherCount : {1, 2}) {
        for (const int value : {-1, 0, 1, 2, 256, 32767, 32768, 65538}) {
          InsertCodecProbe insert;
          insert.handle = 0xAE10u;
          insert.parentHandle = 0xAE30u;
          insert.blockRecH.ref = 0xAE60u;
          insert.seqendH.ref = DRW::NoHandle;
          insert.setDwgType(0x777u);
          insert.name = "COUNT_INSERT";
          insert.colcount = column ? value : otherCount;
          insert.rowcount = column ? otherCount : value;
          insert.colspace = 4.5;
          insert.rowspace = 5.5;
          dwgBufferW body(&codec), strings(&codec), handles(&codec);
          body.putBitLong(0x5A17u);
          strings.putVariableText(version, "count-sentinel");
          dwgHandle sentinel;
          sentinel.code = DRW::DwgSoftPointer;
          sentinel.size = 1;
          sentinel.ref = sentinel.ref64 = 0xAAu;
          handles.putHandle(sentinel);
          const auto oldBody = body.data(), oldStrings = strings.data(),
                     oldHandles = handles.data();
          const auto oldBodyBits = body.bitCount(), oldStringBits = strings.bitCount(),
                     oldHandleBits = handles.bitCount();
          const bool encoded = insert.encodeDwg(version, &body, 0, &strings, &handles);
          const bool valid = value > 0 && value <= 32767;
          bool good = encoded == valid;
          if (valid) {
            good = good && insert.dwgType() == (insert.isMInsert() ? 8u : 7u);
            if (insert.isMInsert()) {
              // Locate the INSERT body from a separately emitted common
              // prefix, then walk the wire fields up to the BS counts.
              dwgBufferW prefix(&codec);
              prefix.putBitLong(0x5A17u);
              const bool prefixEncoded = insert.encodeDwgCommon(version, &prefix);
              dwgBuffer wire(body.data().data(), body.data().size(), &codec);
              const bool positioned = setBitPosition(wire, prefix.bitCount());
              const auto x = wire.getBitDouble();
              const auto y = wire.getBitDouble();
              const auto z = wire.getBitDouble();
              const auto scales = wire.get2Bits();
              const auto angle = wire.getBitDouble();
              const auto normal = wire.getExtrusion(false);
              const auto hasAttributes = wire.getBit();
              const auto columns = wire.getBitShort();
              const auto rows = wire.getBitShort();
              const auto columnSpacing = wire.getBitDouble();
              const auto rowSpacing = wire.getBitDouble();
              good = good && prefixEncoded && positioned && wire.isGood()
                  && x == 0.0 && y == 0.0 && z == 0.0 && scales == 3u
                  && angle == 0.0 && normal.x == 0.0 && normal.y == 0.0
                  && normal.z == 1.0 && !hasAttributes
                  && columns == insert.colcount && rows == insert.rowcount
                  && columnSpacing == insert.colspace && rowSpacing == insert.rowspace;
            }
          } else {
            good = good && insert.dwgType() == 0x777u
                && body.data() == oldBody && strings.data() == oldStrings
                && handles.data() == oldHandles && body.bitCount() == oldBodyBits
                && strings.bitCount() == oldStringBits
                && handles.bitCount() == oldHandleBits
                && handles.handleOccurrences().size() == 1u;
            if (column)
              insert.colcount = 2;
            else
              insert.rowcount = 2;
            good = good && insert.encodeDwg(version, &body, 0, &strings, &handles)
                && insert.dwgType() == 8u;
          }
          t.expect(good, "INSERT count range, rollback and retry: version "
                             + std::to_string(static_cast<int>(version))
                             + (column ? " column " : " row ")
                             + std::to_string(value));
        }
      }
    }
  }
}

void testAttribAttdefDwgEncodeAllocationRollback(TestContext &t) {
  for (const DRW::Version version : {DRW::AC1021, DRW::AC1024}) {
    const std::uint32_t baseHandle =
        version == DRW::AC1021 ? 0xAE10u : 0xAE20u;

    AttribCodecProbe attrib;
    attrib.handle = baseHandle;
    attrib.parentHandle = 0xAE30u;
    attrib.reactorHandles = {0xAE40u};
    attrib.xDictHandle = 0xAE50u;
    attrib.setDwgType(0x777u);
    attrib.basePoint = DRW_Coord(1.25, 2.5, 3.75);
    attrib.secPoint = DRW_Coord(4.0, 5.0, 3.75);
    attrib.extPoint = DRW_Coord(0.0, 0.0, 1.0);
    attrib.height = 2.5;
    attrib.text = "TXN_ATTRIB";
    attrib.tag = "TXN_TAG";
    attrib.m_fieldLength = 12;
    attrib.attribFlags = 1;
    attrib.lockPosition = true;
    attrib.styleH.ref = 0xAE60u;
    checkEntityDwgEncodeAllocationRollback(
        t, attrib, version, 2u,
        version == DRW::AC1021 ? "AC1021 ATTRIB" : "AC1024 ATTRIB");

    AttdefCodecProbe attdef;
    attdef.handle = baseHandle + 1u;
    attdef.parentHandle = 0xAE30u;
    attdef.reactorHandles = {0xAE40u};
    attdef.xDictHandle = 0xAE50u;
    attdef.setDwgType(0x777u);
    attdef.basePoint = DRW_Coord(1.25, 2.5, 3.75);
    attdef.secPoint = DRW_Coord(4.0, 5.0, 3.75);
    attdef.extPoint = DRW_Coord(0.0, 0.0, 1.0);
    attdef.height = 2.5;
    attdef.text = "TXN_ATTDEF";
    attdef.tag = "TXN_TAG";
    attdef.prompt = "Prompt";
    attdef.m_fieldLength = 12;
    attdef.attribFlags = 2;
    attdef.lockPosition = true;
    attdef.styleH.ref = 0xAE60u;
    checkEntityDwgEncodeAllocationRollback(
        t, attdef, version, 3u,
        version == DRW::AC1021 ? "AC1021 ATTDEF" : "AC1024 ATTDEF");
  }

  AttribCodecProbe multilineAttrib;
  multilineAttrib.handle = 0xAE30u;
  multilineAttrib.parentHandle = 0xAE31u;
  multilineAttrib.reactorHandles = {0xAE32u};
  multilineAttrib.xDictHandle = 0xAE33u;
  multilineAttrib.setDwgType(0x777u);
  multilineAttrib.text = "single-line-value";
  multilineAttrib.tag = "MULTILINE_TAG";
  multilineAttrib.m_attributeType = 2;
  multilineAttrib.mtext = std::make_unique<DRW_MText>();
  multilineAttrib.mtext->text = "embedded\\Pmessage";
  multilineAttrib.mtext->m_r2018IsNotAnnotative = true;
  multilineAttrib.mtext->m_r2018Version = 1;
  multilineAttrib.mtext->m_r2018DefaultFlag = true;
  multilineAttrib.mtext->m_r2018Attachment = 5;
  multilineAttrib.mtext->m_r2018XAxisDir = DRW_Coord(1.0, 0.0, 0.0);
  multilineAttrib.mtext->m_r2018InsertionPoint = DRW_Coord(10.0, 20.0, 0.0);
  multilineAttrib.mtext->m_r2018RectWidth = 30.0;
  multilineAttrib.mtext->m_r2018RectHeight = 8.0;
  multilineAttrib.m_r2018OuterAnnotativeData = {0xA5u, 0x5Au};
  multilineAttrib.m_r2018OuterAnnotativeAppHandle = 0xAE34u;
  checkEntityDwgEncodeAllocationRollback(t, multilineAttrib, DRW::AC1032, 2u,
                                         "AC1032 multiline ATTRIB");

  AttdefCodecProbe multilineAttdef;
  multilineAttdef.handle = 0xAE40u;
  multilineAttdef.parentHandle = 0xAE41u;
  multilineAttdef.reactorHandles = {0xAE42u};
  multilineAttdef.xDictHandle = 0xAE43u;
  multilineAttdef.setDwgType(0x777u);
  multilineAttdef.text = "default-value";
  multilineAttdef.tag = "MULTILINE_DEF";
  multilineAttdef.prompt = "Distinct prompt";
  multilineAttdef.m_attributeType = 4;
  multilineAttdef.mtext = std::make_unique<DRW_MText>();
  multilineAttdef.mtext->text = "definition\\Pcontents";
  multilineAttdef.m_r2018OuterAnnotativeData = {0xA5u, 0x5Au, 0x13u};
  multilineAttdef.m_r2018OuterAnnotativeAppHandle = 0xAE44u;
  checkEntityDwgEncodeAllocationRollback(t, multilineAttdef, DRW::AC1032, 3u,
                                         "AC1032 multiline ATTDEF");
}

void testVertexPolylineDwgEncodeAllocationRollback(TestContext &t) {
  struct VertexProfile {
    DRW_Vertex::DwgSubtype subtype;
    std::uint16_t encodedType;
    int flags;
    const char *label;
  };
  const VertexProfile vertexProfiles[] = {
      {DRW_Vertex::DwgSubtype::Vertex2D, 0x0Au, 0, "VERTEX_2D"},
      {DRW_Vertex::DwgSubtype::Vertex3D, 0x0Bu, 32, "VERTEX_3D"},
      {DRW_Vertex::DwgSubtype::Mesh, 0x0Cu, 64, "VERTEX_MESH"},
      {DRW_Vertex::DwgSubtype::Polyface, 0x0Du, 64 | 128, "VERTEX_PFACE"},
      {DRW_Vertex::DwgSubtype::PolyfaceFace, 0x0Eu, 128, "VERTEX_PFACE_FACE"},
  };
  for (const VertexProfile &profile : vertexProfiles) {
    VertexCodecProbe vertex;
    vertex.handle = 0xAF10u + profile.encodedType;
    vertex.parentHandle = 0xAF20u;
    vertex.reactorHandles = {0xAF30u};
    vertex.xDictHandle = 0xAF40u;
    vertex.setDwgType(0x777);
    vertex.setDwgSubtype(profile.subtype);
    vertex.flags = profile.flags;
    if (profile.subtype == DRW_Vertex::DwgSubtype::PolyfaceFace) {
      vertex.vindex1 = 1;
      vertex.vindex2 = 2;
      vertex.vindex3 = 3;
      vertex.vindex4 = 4;
    } else {
      vertex.basePoint = DRW_Coord(1.25, 2.5, 3.75);
    }
    if (profile.subtype == DRW_Vertex::DwgSubtype::Vertex2D) {
      vertex.stawidth = 0.25;
      vertex.endwidth = 0.5;
      vertex.bulge = 0.125;
      vertex.identifier = 7;
      vertex.tgdir = 15.0;
    }
    checkEntityDwgEncodeAllocationRollback(
        t, vertex, DRW::AC1024, profile.encodedType,
        std::string("AC1024 ") + profile.label);
  }

  for (const DRW::Version version : {DRW::AC1015, DRW::AC1021, DRW::AC1024}) {
    SeqEndCodecProbe seqEnd;
    seqEnd.handle = 0xAF50u;
    seqEnd.parentHandle = 0xAF51u;
    seqEnd.reactorHandles = {0xAF52u};
    seqEnd.xDictHandle = 0xAF53u;
    seqEnd.setDwgType(0x777);
    checkEntityDwgEncodeAllocationRollback(
        t, seqEnd, version, 0x06u,
        version == DRW::AC1015 ? "AC1015 SEQEND"
                               : version == DRW::AC1021 ? "AC1021 SEQEND"
                                                       : "AC1024 SEQEND");
  }

  for (const DRW::Version version : {DRW::AC1018, DRW::AC1021, DRW::AC1024}) {
    PolylineCodecProbe polyline;
    polyline.handle = 0xAF60u;
    polyline.parentHandle = 0xAF61u;
    polyline.reactorHandles = {0xAF62u};
    polyline.xDictHandle = 0xAF63u;
    polyline.setDwgType(0x777);
    polyline.setDwgSeqEndHandle(0xAF70u);
    auto first = std::make_shared<DRW_Vertex>(1.0, 2.0, 0.0, 0.0);
    first->handle = 0xAF71u;
    auto second = std::make_shared<DRW_Vertex>(3.0, 4.0, 0.0, 0.25);
    second->handle = 0xAF72u;
    polyline.appendVertex(first);
    polyline.appendVertex(second);
    checkEntityDwgEncodeAllocationRollback(
        t, polyline, version, 0x0Fu,
        version == DRW::AC1018 ? "AC1018 POLYLINE_2D"
                               : version == DRW::AC1021 ? "AC1021 POLYLINE_2D"
                                                       : "AC1024 POLYLINE_2D");
  }

  // The staged POLYLINE writer must preserve its legacy link scope across the
  // private stream buffers used for atomic encoding.
  DRW_TextCodec codec;
  codec.setVersion(DRW::AC1015, false);
  PolylineCodecProbe legacyPolyline;
  legacyPolyline.handle = 0xAF80u;
  legacyPolyline.parentHandle = 0xAF81u;
  legacyPolyline.setDwgType(0x777);
  legacyPolyline.setDwgSeqEndHandle(0xAF90u);
  auto legacyVertex = std::make_shared<DRW_Vertex>(5.0, 6.0, 0.0, 0.0);
  legacyVertex->handle = 0xAF91u;
  legacyPolyline.appendVertex(legacyVertex);
  dwgBufferW legacyBody(&codec), legacyHandles(&codec);
  legacyBody.putBitLong(0x31u);
  legacyHandles.putBitLong(0x42u);
  const auto legacyBodyBefore = legacyBody.data();
  const auto legacyHandlesBefore = legacyHandles.data();
  bool legacyEncoded = false;
  {
    ScopedDwgLegacyEntityLinks links(&legacyBody, &legacyHandles, 0xAF7Fu,
                                     0xAF82u);
    legacyEncoded = legacyPolyline.encodeDwg(DRW::AC1015, &legacyBody, 0u,
                                              nullptr, &legacyHandles);
  }
  const auto hasLegacyLink = [&legacyHandles](std::uint32_t reference) {
    return std::any_of(
        legacyHandles.handleOccurrences().cbegin(),
        legacyHandles.handleOccurrences().cend(),
        [reference](const DRW::DwgHandleWriteOccurrence &occurrence) {
          return occurrence.code == DRW::DwgSoftPointer &&
                 occurrence.reference == reference;
        });
  };
  t.expect(legacyEncoded && legacyPolyline.dwgType() == 0x0Fu &&
               legacyBody.data() != legacyBodyBefore &&
               legacyHandles.data() != legacyHandlesBefore &&
               hasLegacyLink(0xAF7Fu) && hasLegacyLink(0xAF82u) &&
               legacyBody.isGood() && legacyHandles.isGood(),
           "AC1015 POLYLINE preserves scoped legacy links while staging output");
}

void testLeaderDwgEncodeAllocationRollback(TestContext &t) {
  for (const DRW::Version version : {DRW::AC1015, DRW::AC1018, DRW::AC1021,
                                     DRW::AC1024}) {
    LeaderCodecProbe leader;
    leader.handle = 0xB010u + static_cast<std::uint32_t>(version);
    leader.parentHandle = 0xB020u;
    leader.reactorHandles = {0xB030u};
    leader.xDictHandle = 0xB040u;
    leader.setDwgType(0x777);
    leader.flag = 3;
    leader.leadertype = 1;
    leader.origin = DRW_Coord(1.0, 2.0, 3.0);
    leader.extrusionPoint = DRW_Coord(0.0, 0.0, 1.0);
    leader.horizdir = DRW_Coord(1.0, 0.0, 0.0);
    leader.offsetblock = DRW_Coord(0.25, 0.5, 0.75);
    leader.offsettext = DRW_Coord(0.1, 0.2, 0.3);
    leader.textheight = 2.0;
    leader.textwidth = 4.0;
    leader.vertexlist = {
        std::make_shared<DRW_Coord>(DRW_Coord(1.0, 2.0, 3.0)),
        std::make_shared<DRW_Coord>(DRW_Coord(4.0, 5.0, 6.0))};
    checkEntityDwgEncodeAllocationRollback(
        t, leader, version, 45u,
        version == DRW::AC1015 ? "AC1015 LEADER"
                               : version == DRW::AC1018 ? "AC1018 LEADER"
                               : version == DRW::AC1021 ? "AC1021 LEADER"
                                                        : "AC1024 LEADER");
  }
}

void testMLineDwgEncodeAllocationRollback(TestContext &t) {
  for (const DRW::Version version : {DRW::AC1015, DRW::AC1018, DRW::AC1021,
                                     DRW::AC1024}) {
    MLineCodecProbe mline;
    mline.handle = 0xB110u + static_cast<std::uint32_t>(version);
    mline.parentHandle = 0xB120u;
    mline.reactorHandles = {0xB130u};
    mline.xDictHandle = 0xB140u;
    mline.setDwgType(0x777);
    mline.scale = 1.5;
    mline.justification = 1;
    mline.basePoint = DRW_Coord(1.0, 2.0, 3.0);
    mline.extPoint = DRW_Coord(0.0, 0.0, 1.0);
    mline.openClosed = 1;
    mline.numLines = 1;
    mline.numVerts = 2;
    mline.styleHandle = 0xB150u;
    DRW_MLineVertex first;
    first.position = DRW_Coord(0.0, 0.0, 0.0);
    first.vertexDir = DRW_Coord(1.0, 0.0, 0.0);
    first.miterDir = DRW_Coord(1.0, 1.0, 0.0);
    first.segParms = {{0.25, 0.5}};
    first.areaFillParms = {{0.75}};
    DRW_MLineVertex second;
    second.position = DRW_Coord(10.0, 5.0, 0.0);
    second.vertexDir = DRW_Coord(0.0, 1.0, 0.0);
    second.miterDir = DRW_Coord(-1.0, 1.0, 0.0);
    second.segParms = {{1.0}};
    second.areaFillParms = {{0.5, 0.25}};
    mline.vertlist = {first, second};
    checkEntityDwgEncodeAllocationRollback(
        t, mline, version, 47u,
        version == DRW::AC1015 ? "AC1015 MLINE"
                               : version == DRW::AC1018 ? "AC1018 MLINE"
                               : version == DRW::AC1021 ? "AC1021 MLINE"
                                                        : "AC1024 MLINE");
  }
}

void testMLineDwgStyleReferenceDisposition(TestContext &t) {
  // ODA §§2.13, 20.1 and 20.4.50: the style edge is a hard pointer.
  const auto frame = [](DRW::Version version, std::uint8_t role,
                        std::uint8_t length, std::uint64_t reference) {
    dwgBufferW body, handles;
    MLineCodecProbe source;
    source.setDwgType(47); source.handle = 0x32u;
    source.setDwgLayerHandle(0x12u);
    if (!source.encodeDwgCommon(version, &body)
        || !source.encodeDwgEntHandle(version, &body, &handles))
      return std::vector<std::uint8_t>{};
    dwgBuffer prefix(body.data().data(), body.size());
    if (prefix.getObjType(version) != 47u) return std::vector<std::uint8_t>{};
    const auto sizeOffset = prefix.getPosition() * 8u + prefix.getBitPos();
    body.putBitDouble(1.0); body.putRawChar8(0u);
    body.put3BitDouble({0., 0., 0.}); body.putExtrusion({0., 0., 1.}, false);
    body.putBitShort(1u); body.putRawChar8(0u); body.putBitShort(0u);
    const auto end = static_cast<std::uint32_t>(body.bitCount());
    const std::uint8_t sizeBytes[] = {static_cast<std::uint8_t>(end),
        static_cast<std::uint8_t>(end >> 8u), static_cast<std::uint8_t>(end >> 16u),
        static_cast<std::uint8_t>(end >> 24u)};
    if (!body.patchRawBytesAtBit(sizeOffset, sizeBytes, sizeof sizeBytes))
      return std::vector<std::uint8_t>{};
    handles.putFixedHandle(role, length, reference);
    appendBits(body, handles);
    body.alignToByte();
    return body.data();
  };
  for (const auto version : {DRW::AC1015, DRW::AC1018}) {
    const auto valid = frame(version, DRW::DwgHardPointer, 2u, 0x1234u);
    const auto wrongRole = frame(version, DRW::DwgSoftPointer, 2u, 0x1234u);
    const auto wide = frame(version, DRW::DwgHardPointer, 5u, UINT64_C(0x100001234));
    const auto null = frame(version, 0u, 0u, 0u);
    MLineCodecProbe parser;
    const auto read = [&](const std::vector<std::uint8_t> &bytes, bool &raw) {
      dwgBuffer input(bytes.data(), bytes.size());
      return parser.parseDwgForReader(version, &input, 0u, raw) && input.isGood();
    };
    bool raw = false;
    t.expect(!valid.empty() && read(valid, raw) && !raw && parser.styleHandle == 0x1234u,
             "MLINE publishes a representable hard-pointer style");
    for (const auto *bad : {&wrongRole, &wide}) {
      raw = false;
      const bool retained = read(*bad, raw) && raw && parser.styleHandle == 0u;
      raw = true;
      const bool retry = read(valid, raw) && !raw && parser.styleHandle == 0x1234u;
      t.expect(retained && retry, "MLINE retains unqualified style frames for raw delivery and corrected retry");
      dwgBuffer direct(bad->data(), bad->size());
      t.expect(!parser.parseDwg(version, &direct, 0u) && parser.styleHandle == 0u,
               "direct MLINE parsing cannot publish a narrowed or wrong-role style");
    }
    raw = true;
    t.expect(read(null, raw) && !raw && parser.styleHandle == 0u,
             "MLINE retains the canonical null style encoding");
    auto truncated = valid;
    truncated.pop_back();
    raw = false;
    const bool failed = !read(truncated, raw) && parser.styleHandle == 0u;
    raw = true;
    t.expect(failed && read(valid, raw) && !raw && parser.styleHandle == 0x1234u,
             "truncated MLINE style fails and a complete frame retries");
  }
}

struct MLineDwgCountFrame {
  std::vector<std::uint8_t> bytes;
  std::uint32_t handleBits{0};
  std::uint32_t handlePayloadBits{0};
  std::uint64_t vertexCountBit{0};
  std::uint64_t vertexCountBits{0};
  std::uint64_t bodyEndBit{0};
  std::uint16_t vertexCount{0};
};

bool appendBitRangeChecked(dwgBufferW &destination,
                           const std::vector<std::uint8_t> &source,
                           std::uint64_t startBit, std::uint64_t bitCount) {
  const std::uint64_t sourceBits =
      static_cast<std::uint64_t>(source.size()) * 8u;
  if (startBit > sourceBits || bitCount > sourceBits - startBit)
    return false;
  for (std::uint64_t bit = startBit; bit < startBit + bitCount; ++bit) {
    const std::uint8_t value = static_cast<std::uint8_t>(
        (source[static_cast<std::size_t>(bit / 8u)]
         >> (7u - static_cast<unsigned>(bit & 7u))) & 1u);
    destination.putBit(value);
  }
  return destination.isGood();
}

bool makeMLineDwgCountFrame(std::uint16_t vertexCount,
                            MLineDwgCountFrame &frame) {
  constexpr DRW::Version version = DRW::AC1024;
  DRW_TextCodec codec;
  codec.setVersion(version, false);
  dwgBufferW body(&codec), handles(&codec);
  MLineCodecProbe source;
  source.setDwgType(47);
  source.handle = 0x32u;
  source.setDwgLayerHandle(0x12u);
  if (!source.encodeDwgCommon(version, &body))
    return false;

  dwgBuffer prefix(body.data().data(), body.size(), &codec);
  if (prefix.getObjType(version) != 47u)
    return false;

  body.putBitDouble(1.0);
  body.putRawChar8(0u); // justification
  body.put3BitDouble({0.0, 0.0, 0.0}); // base point
  body.putExtrusion({0.0, 0.0, 1.0}, false);
  body.putBitShort(1u); // open/closed
  body.putRawChar8(0u); // zero style lines keeps each vertex minimal
  frame.vertexCountBit = body.bitCount();
  body.putBitShort(vertexCount);
  frame.vertexCountBits = body.bitCount() - frame.vertexCountBit;
  frame.vertexCount = vertexCount;
  for (std::uint16_t i = 0; i < vertexCount; ++i) {
    body.put3BitDouble({0.0, 0.0, 0.0}); // position
    body.put3BitDouble({1.0, 0.0, 0.0}); // vertex direction
    body.put3BitDouble({0.0, 1.0, 0.0}); // miter direction
  }
  frame.bodyEndBit = body.bitCount();
  if (!body.isGood())
    return false;

  if (!source.encodeDwgEntHandle(version, &body, &handles))
    return false;
  handles.putFixedHandle(0u, 0u, 0u); // canonical null MLINESTYLE handle
  handles.alignToByte();
  if (!handles.isGood()
      || handles.bitCount() > std::numeric_limits<std::uint32_t>::max())
    return false;
  frame.handlePayloadBits = static_cast<std::uint32_t>(handles.bitCount());
  appendBits(body, handles);
  body.alignToByte();
  if (!body.isGood()
      || body.bitCount() - frame.bodyEndBit
          > std::numeric_limits<std::uint32_t>::max())
    return false;
  frame.handleBits = static_cast<std::uint32_t>(
      body.bitCount() - frame.bodyEndBit);
  frame.bytes = body.data();
  return body.isGood();
}

bool mutateMLineDwgCountAboveLimit(const MLineDwgCountFrame &valid,
                                   MLineDwgCountFrame &mutated) {
  constexpr std::uint16_t kMaxVertices = 5000u;
  constexpr std::uint16_t kOverLimitVertices = kMaxVertices + 1u;
  constexpr std::uint64_t kEncodedCountBits = 18u;
  dwgBufferW replacementCount;
  replacementCount.putBitShort(kOverLimitVertices);
  if (replacementCount.bitCount() != kEncodedCountBits
      || valid.vertexCount >= kOverLimitVertices
      || valid.vertexCountBit > valid.bodyEndBit
      || valid.vertexCountBits > valid.bodyEndBit - valid.vertexCountBit)
    return false;

  dwgBufferW body;
  if (!appendBitRangeChecked(body, valid.bytes, 0u, valid.vertexCountBit))
    return false;
  appendBits(body, replacementCount);
  const std::uint64_t suffixStart =
      valid.vertexCountBit + valid.vertexCountBits;
  if (!appendBitRangeChecked(body, valid.bytes, suffixStart,
                             valid.bodyEndBit - suffixStart))
    return false;
  // Append enough well-formed vertices to make the mutated body complete.
  for (std::uint16_t i = valid.vertexCount; i < kOverLimitVertices; ++i) {
    body.put3BitDouble({0.0, 0.0, 0.0});
    body.put3BitDouble({1.0, 0.0, 0.0});
    body.put3BitDouble({0.0, 1.0, 0.0});
  }
  mutated.bodyEndBit = body.bitCount();
  if (!body.isGood()
      || valid.handlePayloadBits > valid.handleBits
      || !appendBitRangeChecked(body, valid.bytes, valid.bodyEndBit,
                                valid.handlePayloadBits))
    return false;
  body.alignToByte();
  if (!body.isGood()
      || body.bitCount() - mutated.bodyEndBit
          > std::numeric_limits<std::uint32_t>::max())
    return false;
  mutated.bytes = body.data();
  mutated.handlePayloadBits = valid.handlePayloadBits;
  mutated.handleBits = static_cast<std::uint32_t>(
      body.bitCount() - mutated.bodyEndBit);
  mutated.vertexCountBit = valid.vertexCountBit;
  mutated.vertexCountBits = replacementCount.bitCount();
  mutated.vertexCount = kOverLimitVertices;
  return body.isGood();
}

void testMLineDwgVertexCountGuard(TestContext &t) {
  constexpr std::uint16_t kPositiveVertices = 3u;
  constexpr std::uint16_t kMaxVertices = 5000u;
  MLineDwgCountFrame validFrame;
  const bool validBuilt =
      makeMLineDwgCountFrame(kPositiveVertices, validFrame);
  t.expect(validBuilt, "AC1024 MLINE positive DWG body builds");
  if (!validBuilt)
    return;

  MLineDwgCountFrame overflowFrame;
  const bool overflowBuilt =
      mutateMLineDwgCountAboveLimit(validFrame, overflowFrame);
  t.expect(overflowBuilt,
           "AC1024 MLINE count mutation builds a full 5,001-vertex body");
  if (!overflowBuilt)
    return;
  const std::uint64_t overflowVertexStart =
      overflowFrame.vertexCountBit + overflowFrame.vertexCountBits;
  const std::uint64_t minimumOverflowVertexBits = 5001u * 18u;
  t.expect(overflowFrame.vertexCount == kMaxVertices + 1u
               && overflowFrame.bodyEndBit >= overflowVertexStart
               && overflowFrame.bodyEndBit - overflowVertexStart
                      >= minimumOverflowVertexBits,
           "AC1024 MLINE over-limit body contains the minimum bits for all claimed vertices");

  DRW_TextCodec codec;
  codec.setVersion(DRW::AC1024, false);
  MLineCodecProbe parser;
  bool rawOnly = false;
  dwgBuffer positive(validFrame.bytes.data(), validFrame.bytes.size(), &codec);
  const bool validRead = parser.parseDwgForReader(
      DRW::AC1024, &positive, validFrame.handleBits, rawOnly);
  t.expect(validRead && positive.isGood() && !rawOnly
               && parser.numVerts == kPositiveVertices
               && parser.vertlist.size() == kPositiveVertices
               && parser.numLines == 0u,
           "AC1024 MLINE accepts the positive vertex-count control");
  if (!validRead || !positive.isGood() || rawOnly
      || parser.vertlist.size() != kPositiveVertices)
    return;

  dwgBuffer overLimit(overflowFrame.bytes.data(), overflowFrame.bytes.size(),
                      &codec);
  rawOnly = false;
  const bool rejected = !parser.parseDwgForReader(
      DRW::AC1024, &overLimit, overflowFrame.handleBits, rawOnly);
  t.expect(rejected && !rawOnly && !overLimit.isGood()
               && parser.handle == DRW::NoHandle
               && parser.numVerts == 0u && parser.numLines == 0u
               && parser.styleHandle == 0u && parser.vertlist.empty()
               && parser.scale == 1.0,
           "AC1024 MLINE rejects 5,001 vertices at the count guard and clears staged state");

  dwgBuffer retry(validFrame.bytes.data(), validFrame.bytes.size(), &codec);
  rawOnly = false;
  const bool retried = parser.parseDwgForReader(
      DRW::AC1024, &retry, validFrame.handleBits, rawOnly);
  t.expect(retried && retry.isGood() && !rawOnly
               && parser.numVerts == kPositiveVertices
               && parser.vertlist.size() == kPositiveVertices,
           "AC1024 MLINE accepts corrected input on the same parser instance");
}

void testShapeDwgHandleRoles(TestContext &t) {
  // Independently authored SHAPE bodies (ODA 20.4.1, 20.4.37).
  const auto frame = [](DRW::Version version, std::uint8_t role,
                        std::uint8_t size, std::uint64_t target) {
    dwgBufferW body, handles;
    std::uint64_t sizeOffset = 0u;
    if (version < DRW::AC1015) {
      body.putObjType(version, 33u);
      body.putFixedHandle(0u, 1u, 0x32u);
      body.putBitShort(0u); // no EED
      body.putBit(0u); // no graphics
      sizeOffset = body.bitCount();
      body.putRawLong32(0u);
      body.put2Bits(2u); // model space
      body.putBitLong(0); body.putBit(1u); body.putBit(1u); // no reactors, BYLAYER, no links
      body.putBitShort(256u); body.putBitDouble(1.0); body.putBitShort(0u);
      handles.putFixedHandle(3u, 0u, 0u); // null extension dictionary
      handles.putFixedHandle(5u, 1u, 0x12u); // layer
    } else {
      ShapeCodecProbe source;
      source.setDwgType(33);
      source.handle = 0x32u;
      source.setDwgLayerHandle(0x12u);
      if (!source.encodeDwgCommon(version, &body)
          || !source.encodeDwgEntHandle(version, &body, &handles))
        return std::vector<std::uint8_t>{};
      dwgBuffer prefix(body.data().data(), body.size());
      if (prefix.getObjType(version) != 33u) return std::vector<std::uint8_t>{};
      sizeOffset = prefix.getPosition() * 8u + prefix.getBitPos();
    }
    body.put3BitDouble({1.0, 2.0, 3.0});
    body.putBitDouble(2.0); body.putBitDouble(0.0); body.putBitDouble(1.0);
    body.putBitDouble(0.0); body.putBitDouble(0.0); body.putBitShort(7u);
    body.put3BitDouble({0.0, 0.0, 1.0});
    const auto dataEnd = static_cast<std::uint32_t>(body.bitCount());
    const std::uint8_t sizeBytes[] = {
        static_cast<std::uint8_t>(dataEnd), static_cast<std::uint8_t>(dataEnd >> 8u),
        static_cast<std::uint8_t>(dataEnd >> 16u), static_cast<std::uint8_t>(dataEnd >> 24u)};
    if (!body.patchRawBytesAtBit(sizeOffset, sizeBytes, sizeof sizeBytes))
      return std::vector<std::uint8_t>{};
    handles.putFixedHandle(role, size, target); // SHAPEFILE
    appendBits(body, handles);
    body.alignToByte();
    return body.data();
  };
  for (const auto version : {DRW::AC1012, DRW::AC1014, DRW::AC1015, DRW::AC1018}) {
    const auto valid = frame(version, DRW::DwgHardPointer, 2u, 0x1234u);
    const auto parse = [&](ShapeCodecProbe& shape, const std::vector<std::uint8_t>& bytes) {
      dwgBuffer input(bytes.data(), bytes.size());
      return shape.parseDwg(version, &input, 0u) && input.isGood();
    };
    ShapeCodecProbe parser;
    t.expect(parse(parser, valid) && parser.m_shapeFileHandle == 0x1234u
                 && parser.m_shapeIndex == 7u && parser.m_insertionPoint.z == 3.0,
             "SHAPE accepts the non-null hard-pointer SHAPEFILE reference");
    for (const std::uint8_t role : {std::uint8_t{2}, std::uint8_t{3}, std::uint8_t{4},
                                    std::uint8_t{6}, std::uint8_t{8}, std::uint8_t{10},
                                    std::uint8_t{12}}) {
      const auto invalid = frame(version, role, 2u, 0x1234u);
      const bool refused = !parse(parser, invalid) && parser.m_shapeFileHandle == 0u
          && parser.m_shapeIndex == 0u;
      const bool retry = parse(parser, valid) && parser.m_shapeFileHandle == 0x1234u;
      t.expect(refused && retry, "SHAPE refuses the wrong role and retries on the same parser");
    }
    const auto wide = frame(version, DRW::DwgHardPointer, 5u, UINT64_C(0x100001234));
    const bool wideRefused = !parse(parser, wide) && parser.m_shapeFileHandle == 0u;
    const bool wideRetry = parse(parser, valid) && parser.m_shapeFileHandle == 0x1234u;
    t.expect(wideRefused && wideRetry, "SHAPE refuses a wide target and retries without truncation");
    const auto missing = frame(version, DRW::DwgHardPointer, 0u, 0u);
    const bool missingRefused = !parse(parser, missing) && parser.m_shapeFileHandle == 0u;
    const bool missingRetry = parse(parser, valid) && parser.m_shapeFileHandle == 0x1234u;
    t.expect(missingRefused && missingRetry, "SHAPE refuses a null SHAPEFILE and retries");
    auto truncated = valid;
    truncated.pop_back();
    const bool truncatedRefused = !parse(parser, truncated) && parser.m_shapeFileHandle == 0u;
    const bool truncatedRetry = parse(parser, valid) && parser.m_shapeFileHandle == 0x1234u;
    t.expect(truncatedRefused && truncatedRetry, "SHAPE refuses a truncated SHAPEFILE and retries");
  }
}

void testShapeDwgEncodeAllocationRollback(TestContext &t) {
  for (const DRW::Version version : {DRW::AC1015, DRW::AC1018, DRW::AC1021,
                                     DRW::AC1024}) {
    ShapeCodecProbe shape;
    shape.handle = 0xB210u + static_cast<std::uint32_t>(version);
    shape.parentHandle = 0xB220u;
    shape.reactorHandles = {0xB230u};
    shape.xDictHandle = 0xB240u;
    shape.setDwgType(0x777);
    shape.m_insertionPoint = DRW_Coord(1.0, 2.0, 3.0);
    shape.m_scale = 2.0;
    shape.m_rotation = 0.5;
    shape.m_widthFactor = 1.25;
    shape.m_oblique = 0.125;
    shape.m_thickness = 0.75;
    shape.m_shapeIndex = 9;
    shape.m_extrusion = DRW_Coord(0.0, 0.0, 1.0);
    shape.m_shapeFileHandle = 0xB250u;
    checkEntityDwgEncodeAllocationRollback(
        t, shape, version, 33u,
        version == DRW::AC1015 ? "AC1015 SHAPE"
                               : version == DRW::AC1018 ? "AC1018 SHAPE"
                               : version == DRW::AC1021 ? "AC1021 SHAPE"
                                                        : "AC1024 SHAPE");
  }
}

void testOle2FrameDwgEncodeAllocationRollback(TestContext &t) {
  for (const DRW::Version version : {DRW::AC1015, DRW::AC1018, DRW::AC1021,
                                     DRW::AC1024}) {
    Ole2FrameCodecProbe frame;
    frame.handle = 0xB310u + static_cast<std::uint32_t>(version);
    frame.parentHandle = 0xB320u;
    frame.reactorHandles = {0xB330u};
    frame.xDictHandle = 0xB340u;
    frame.setDwgType(0x777);
    frame.m_flags = 2;
    frame.m_mode = 1;
    frame.m_payloadBytes = {0x00u, 0x4Fu, 0x4Cu, 0x45u, 0xFFu};
    frame.m_declaredPayloadLength =
        static_cast<std::uint32_t>(frame.m_payloadBytes.size());
    frame.m_payloadPresent = true;
    frame.m_hasR2000TrailingByte = true;
    frame.m_r2000TrailingByte = 0x5Au;
    checkEntityDwgEncodeAllocationRollback(
        t, frame, version, 74u,
        version == DRW::AC1015 ? "AC1015 OLE2FRAME"
                               : version == DRW::AC1018 ? "AC1018 OLE2FRAME"
                               : version == DRW::AC1021 ? "AC1021 OLE2FRAME"
                                                        : "AC1024 OLE2FRAME");
  }
}

void testOleFrameDwgEncodeAllocationRollback(TestContext &t) {
  for (const DRW::Version version : {DRW::AC1015, DRW::AC1018, DRW::AC1021,
                                     DRW::AC1024}) {
    OleFrameCodecProbe frame;
    frame.handle = 0xB410u + static_cast<std::uint32_t>(version);
    frame.parentHandle = 0xB420u;
    frame.reactorHandles = {0xB430u};
    frame.xDictHandle = 0xB440u;
    frame.setDwgType(0x777);
    frame.m_flags = 2;
    frame.m_mode = 1;
    frame.m_payloadBytes = {0x00u, 0x4Fu, 0x4Cu, 0x45u, 0x31u};
    frame.m_declaredPayloadLength =
        static_cast<std::uint32_t>(frame.m_payloadBytes.size());
    frame.m_payloadPresent = true;
    checkEntityDwgEncodeAllocationRollback(
        t, frame, version, 43u,
        version == DRW::AC1015 ? "AC1015 OLEFRAME"
                               : version == DRW::AC1018 ? "AC1018 OLEFRAME"
                               : version == DRW::AC1021 ? "AC1021 OLEFRAME"
                                                        : "AC1024 OLEFRAME");
  }
}

void testMeshDwgEncodeAllocationRollback(TestContext &t) {
  for (const DRW::Version version : {DRW::AC1018, DRW::AC1021,
                                     DRW::AC1024, DRW::AC1032}) {
    MeshCodecProbe mesh;
    mesh.handle = 0xB510u + static_cast<std::uint32_t>(version);
    mesh.parentHandle = 0xB520u;
    mesh.reactorHandles = {0xB530u};
    mesh.xDictHandle = 0xB540u;
    mesh.setDwgType(0x777);
    mesh.version = 2u;
    mesh.blendCrease = true;
    mesh.subdivisionLevel = 2;
    mesh.vertices = {DRW_Coord(0.0, 0.0, 0.0),
                     DRW_Coord(1.0, 0.0, 0.0),
                     DRW_Coord(1.0, 1.0, 0.0),
                     DRW_Coord(0.0, 1.0, 0.25)};
    mesh.faces = {{0, 1, 2, 3}};
    mesh.edges = {{0, 1}, {1, 2}, {2, 3}, {3, 0}};
    mesh.creases = {0.25, 0.75};
    mesh.unknown = 1u;
    checkEntityDwgEncodeAllocationRollback(
        t, mesh, version, DRW_Mesh::kDwgClassNum,
        version == DRW::AC1018 ? "AC1018 MESH"
        : version == DRW::AC1021 ? "AC1021 MESH"
        : version == DRW::AC1024 ? "AC1024 MESH" : "AC1032 MESH");
  }
}

void testToleranceDwgEncodeAllocationRollback(TestContext &t) {
  for (const DRW::Version version : {DRW::AC1015, DRW::AC1018,
                                     DRW::AC1021, DRW::AC1024}) {
    ToleranceCodecProbe tolerance;
    tolerance.handle = 0xB610u + static_cast<std::uint32_t>(version);
    tolerance.parentHandle = 0xB620u;
    tolerance.reactorHandles = {0xB630u};
    tolerance.xDictHandle = 0xB640u;
    tolerance.setDwgType(0x777);
    tolerance.text = "POSITION_TOLERANCE_\xCE\xA9";
    tolerance.insertionPoint = DRW_Coord(1.25, 2.5, 3.75);
    tolerance.xAxisDirectionVector = DRW_Coord(1.0, 0.0, 0.0);
    tolerance.extPoint = DRW_Coord(0.0, 0.0, 1.0);
    tolerance.dimStyleH.code = DRW::DwgHardPointer;
    tolerance.dimStyleH.ref = 0xB650u;
    checkEntityDwgEncodeAllocationRollback(
        t, tolerance, version, 46u,
        version == DRW::AC1015 ? "AC1015 TOLERANCE"
        : version == DRW::AC1018 ? "AC1018 TOLERANCE"
        : version == DRW::AC1021 ? "AC1021 TOLERANCE" : "AC1024 TOLERANCE");
  }
}

void testRTextDwgEncodeAllocationRollback(TestContext &t) {
  for (const DRW::Version version : {DRW::AC1015, DRW::AC1018,
                                     DRW::AC1021, DRW::AC1024}) {
    RTextCodecProbe rtext;
    rtext.handle = 0xB710u + static_cast<std::uint32_t>(version);
    rtext.parentHandle = 0xB720u;
    rtext.reactorHandles = {0xB730u};
    rtext.xDictHandle = 0xB740u;
    rtext.setDwgType(0x777);
    rtext.basePoint = DRW_Coord(1.25, 2.5, 3.75);
    rtext.extPoint = DRW_Coord(0.0, 0.0, 1.0);
    rtext.angle = 30.0;
    rtext.height = 2.5;
    rtext.m_rTextFlags = 1;
    rtext.text = "RTEXT_RETRY_\xCE\xA9";
    rtext.styleH.code = DRW::DwgHardPointer;
    rtext.styleH.ref = 0xB750u;
    checkEntityDwgEncodeAllocationRollback(
        t, rtext, version, DRW_RText::kDwgClassNum,
        version == DRW::AC1015 ? "AC1015 RTEXT"
        : version == DRW::AC1018 ? "AC1018 RTEXT"
        : version == DRW::AC1021 ? "AC1021 RTEXT" : "AC1024 RTEXT");
  }
}

void testAlignedLinearDimDwgEncodeAllocationRollback(TestContext &t) {
  for (const DRW::Version version : {DRW::AC1015, DRW::AC1018,
                                     DRW::AC1021, DRW::AC1024}) {
    DimAlignedCodecProbe aligned;
    aligned.handle = 0xB810u + static_cast<std::uint32_t>(version);
    aligned.parentHandle = 0xB820u;
    aligned.reactorHandles = {0xB830u};
    aligned.xDictHandle = 0xB840u;
    aligned.setDwgType(0x777);
    aligned.setName("*D_ALIGNED_TRANSACTION");
    aligned.setText("ALIGNED DIMENSION \xCE\xA9");
    aligned.setStyle("STANDARD");
    aligned.setTextPoint(DRW_Coord(2.0, 3.0, 0.0));
    aligned.setDimPoint(DRW_Coord(1.0, 2.0, 0.0));
    aligned.setDef1Point(DRW_Coord(0.0, 0.0, 0.0));
    aligned.setDef2Point(DRW_Coord(5.0, 0.0, 0.0));
    aligned.setOblique(5.0);
    aligned.setHandles(0xB850u, 0xB860u);
    checkEntityDwgEncodeAllocationRollback(
        t, aligned, version, 22u,
        version == DRW::AC1015 ? "AC1015 DIMENSION aligned"
        : version == DRW::AC1018 ? "AC1018 DIMENSION aligned"
        : version == DRW::AC1021 ? "AC1021 DIMENSION aligned"
                                 : "AC1024 DIMENSION aligned");

    DimLinearCodecProbe linear;
    linear.handle = 0xB910u + static_cast<std::uint32_t>(version);
    linear.parentHandle = 0xB920u;
    linear.reactorHandles = {0xB930u};
    linear.xDictHandle = 0xB940u;
    linear.setDwgType(0x777);
    linear.setName("*D_LINEAR_TRANSACTION");
    linear.setText("LINEAR DIMENSION \xCE\xA9");
    linear.setStyle("STANDARD");
    linear.setTextPoint(DRW_Coord(2.0, 3.0, 0.0));
    linear.setDimPoint(DRW_Coord(1.0, 2.0, 0.0));
    linear.setDef1Point(DRW_Coord(0.0, 0.0, 0.0));
    linear.setDef2Point(DRW_Coord(5.0, 0.0, 0.0));
    linear.setAngles(5.0, 30.0);
    linear.setHandles(0xB950u, 0xB960u);
    checkEntityDwgEncodeAllocationRollback(
        t, linear, version, 21u,
        version == DRW::AC1015 ? "AC1015 DIMENSION linear"
        : version == DRW::AC1018 ? "AC1018 DIMENSION linear"
        : version == DRW::AC1021 ? "AC1021 DIMENSION linear"
                                 : "AC1024 DIMENSION linear");
  }
}

void testRadialDimDwgEncodeAllocationRollback(TestContext &t) {
  for (const DRW::Version version : {DRW::AC1015, DRW::AC1018,
                                     DRW::AC1021, DRW::AC1024}) {
    DimRadialCodecProbe radial;
    radial.handle = 0xBA10u + static_cast<std::uint32_t>(version);
    radial.parentHandle = 0xBA20u;
    radial.reactorHandles = {0xBA30u};
    radial.xDictHandle = 0xBA40u;
    radial.setDwgType(0x777);
    radial.setName("*D_RADIAL_TRANSACTION");
    radial.setText("RADIAL DIMENSION \xCE\xA9");
    radial.setStyle("STANDARD");
    radial.setTextPoint(DRW_Coord(2.0, 3.0, 0.0));
    radial.setCenterPoint(DRW_Coord(1.0, 2.0, 0.0));
    radial.setDiameterPoint(DRW_Coord(5.0, 0.0, 0.0));
    radial.setLeaderLength(0.75);
    radial.setHandles(0xBA50u, 0xBA60u);
    checkEntityDwgEncodeAllocationRollback(
        t, radial, version, 25u,
        version == DRW::AC1015 ? "AC1015 DIMENSION radial"
        : version == DRW::AC1018 ? "AC1018 DIMENSION radial"
        : version == DRW::AC1021 ? "AC1021 DIMENSION radial"
                                 : "AC1024 DIMENSION radial");
  }

  for (const DRW::Version version : {DRW::AC1018, DRW::AC1021,
                                     DRW::AC1024}) {
    DimLargeRadialCodecProbe radial;
    radial.handle = 0xBB10u + static_cast<std::uint32_t>(version);
    radial.parentHandle = 0xBB20u;
    radial.reactorHandles = {0xBB30u};
    radial.xDictHandle = 0xBB40u;
    radial.setDwgType(0x777);
    radial.setName("*D_LARGE_RADIAL_TRANSACTION");
    radial.setText("JOGGED RADIAL \xCE\xA9");
    radial.setStyle("STANDARD");
    radial.setTextPoint(DRW_Coord(2.0, 3.0, 0.0));
    radial.setCenterPoint(DRW_Coord(1.0, 2.0, 0.0));
    radial.setChordPoint(DRW_Coord(5.0, 0.0, 0.0));
    radial.jogPoint = DRW_Coord(3.0, 2.0, 0.0);
    radial.jogAngle = 0.5;
    radial.overrideCenterPoint = DRW_Coord(1.25, 2.25, 0.0);
    radial.setHandles(0xBB50u, 0xBB60u);
    checkEntityDwgEncodeAllocationRollback(
        t, radial, version, DRW_DimLargeRadial::kDwgClassNum,
        version == DRW::AC1018 ? "AC1018 DIMENSION large radial"
        : version == DRW::AC1021 ? "AC1021 DIMENSION large radial"
                                 : "AC1024 DIMENSION large radial");
  }
}

void testDiameterAngularDimDwgEncodeAllocationRollback(TestContext &t) {
  const auto prepare = [](auto &dimension, std::uint32_t base) {
    dimension.handle = base;
    dimension.parentHandle = base + 1u;
    dimension.reactorHandles = {base + 2u};
    dimension.xDictHandle = base + 3u;
    dimension.setDwgType(0x777);
    dimension.setName("*D_DIMENSION_TRANSACTION");
    dimension.setText("DIMENSION \xCE\xA9");
    dimension.setStyle("STANDARD");
    dimension.setTextPoint(DRW_Coord(2.0, 3.0, 0.0));
    dimension.setHandles(base + 4u, base + 5u);
  };

  for (const DRW::Version version : {DRW::AC1015, DRW::AC1018,
                                     DRW::AC1021, DRW::AC1024}) {
    const std::uint32_t base =
        0xBC00u + static_cast<std::uint32_t>(version) * 0x10u;
    DimDiametricCodecProbe diametric;
    prepare(diametric, base);
    diametric.setDiameter1Point(DRW_Coord(5.0, 0.0, 0.0));
    diametric.setDiameter2Point(DRW_Coord(-5.0, 0.0, 0.0));
    diametric.setLeaderLength(0.75);
    checkEntityDwgEncodeAllocationRollback(
        t, diametric, version, 26u,
        version == DRW::AC1015 ? "AC1015 DIMENSION diametric"
        : version == DRW::AC1018 ? "AC1018 DIMENSION diametric"
        : version == DRW::AC1021 ? "AC1021 DIMENSION diametric"
                                 : "AC1024 DIMENSION diametric");

    DimAngularCodecProbe angular;
    prepare(angular, base + 8u);
    angular.setDimPoint(DRW_Coord(2.0, 4.0, 0.0));
    angular.setFirstLine1(DRW_Coord(0.0, 0.0, 0.0));
    angular.setFirstLine2(DRW_Coord(3.0, 0.0, 0.0));
    angular.setSecondLine1(DRW_Coord(0.0, 0.0, 0.0));
    angular.setSecondLine2(DRW_Coord(0.0, 3.0, 0.0));
    checkEntityDwgEncodeAllocationRollback(
        t, angular, version, 24u,
        version == DRW::AC1015 ? "AC1015 DIMENSION angular"
        : version == DRW::AC1018 ? "AC1018 DIMENSION angular"
        : version == DRW::AC1021 ? "AC1021 DIMENSION angular"
                                 : "AC1024 DIMENSION angular");

    DimAngular3pCodecProbe angular3p;
    prepare(angular3p, base + 0xCu);
    angular3p.setDimPoint(DRW_Coord(2.0, 4.0, 0.0));
    angular3p.setFirstLine(DRW_Coord(0.0, 0.0, 0.0));
    angular3p.setSecondLine(DRW_Coord(3.0, 0.0, 0.0));
    angular3p.SetVertexPoint(DRW_Coord(0.0, 0.0, 0.0));
    checkEntityDwgEncodeAllocationRollback(
        t, angular3p, version, 23u,
        version == DRW::AC1015 ? "AC1015 DIMENSION angular 3-point"
        : version == DRW::AC1018 ? "AC1018 DIMENSION angular 3-point"
        : version == DRW::AC1021 ? "AC1021 DIMENSION angular 3-point"
                                 : "AC1024 DIMENSION angular 3-point");
  }
}

void testArcOrdinateDimDwgEncodeAllocationRollback(TestContext &t) {
  const auto prepare = [](auto &dimension, std::uint32_t base) {
    dimension.handle = base;
    dimension.parentHandle = base + 1u;
    dimension.reactorHandles = {base + 2u};
    dimension.xDictHandle = base + 3u;
    dimension.setDwgType(0x777);
    dimension.setName("*D_DIMENSION_TRANSACTION");
    dimension.setText("DIMENSION \xCE\xA9");
    dimension.setStyle("STANDARD");
    dimension.setTextPoint(DRW_Coord(2.0, 3.0, 0.0));
    dimension.setHandles(base + 4u, base + 5u);
  };

  for (const DRW::Version version : {DRW::AC1018, DRW::AC1021,
                                     DRW::AC1024}) {
    const std::uint32_t base =
        0xBE00u + static_cast<std::uint32_t>(version) * 0x10u;
    DimArcCodecProbe arc;
    prepare(arc, base);
    arc.setArcDefPoint(DRW_Coord(2.0, 4.0, 0.0));
    arc.setExtLine1(DRW_Coord(0.0, 0.0, 0.0));
    arc.setExtLine2(DRW_Coord(3.0, 0.0, 0.0));
    arc.setArcCenter(DRW_Coord(1.0, 1.0, 0.0));
    arc.setLeaderPt1(DRW_Coord(1.0, 2.0, 0.0));
    arc.leaderPt2 = DRW_Coord(2.0, 1.0, 0.0);
    arc.arcStartAngle = 0.25;
    arc.arcEndAngle = 1.25;
    arc.isPartial = true;
    arc.hasLeader = true;
    checkEntityDwgEncodeAllocationRollback(
        t, arc, version, DRW_DimArc::kDwgClassNum,
        version == DRW::AC1018 ? "AC1018 DIMENSION arc"
        : version == DRW::AC1021 ? "AC1021 DIMENSION arc"
                                 : "AC1024 DIMENSION arc");
  }

  for (const DRW::Version version : {DRW::AC1015, DRW::AC1018,
                                     DRW::AC1021, DRW::AC1024}) {
    const std::uint32_t base =
        0xBF00u + static_cast<std::uint32_t>(version) * 0x10u;
    DimOrdinateCodecProbe ordinate;
    prepare(ordinate, base);
    ordinate.type = 0x40;
    ordinate.setOriginPoint(DRW_Coord(1.0, 2.0, 0.0));
    ordinate.setFirstLine(DRW_Coord(3.0, 4.0, 0.0));
    ordinate.setSecondLine(DRW_Coord(5.0, 6.0, 0.0));
    checkEntityDwgEncodeAllocationRollback(
        t, ordinate, version, 20u,
        version == DRW::AC1015 ? "AC1015 DIMENSION ordinate"
        : version == DRW::AC1018 ? "AC1018 DIMENSION ordinate"
        : version == DRW::AC1021 ? "AC1021 DIMENSION ordinate"
                                 : "AC1024 DIMENSION ordinate");
  }
}

void testImageWipeoutDwgEncodeAllocationRollback(TestContext &t) {
  for (const DRW::Version version : {DRW::AC1018, DRW::AC1021,
                                     DRW::AC1024, DRW::AC1032}) {
    ImageCodecProbe image;
    image.handle = 0xC100u + static_cast<std::uint32_t>(version);
    image.parentHandle = 0xC110u;
    image.reactorHandles = {0xC120u};
    image.xDictHandle = 0xC130u;
    image.setDwgType(0x777);
    image.basePoint = DRW_Coord(10.0, 20.0, 0.0);
    image.secPoint = DRW_Coord(74.0, 20.0, 0.0);
    image.vVector = DRW_Coord(0.0, 1.0, 0.0);
    image.sizeu = 64.0;
    image.sizev = 48.0;
    image.m_displayProps = 3;
    image.clip = 1;
    image.brightness = 50;
    image.contrast = 60;
    image.fade = 10;
    image.clipMode = true;
    image.ref = 0xC140u;
    image.m_imageDefReactorHandle = 0xC150u;
    // The encoder infers the rectangle type for output but keeps the caller's
    // unset type unchanged, including when a staged write fails.
    image.clipPath = {DRW_Coord(0.0, 0.0, 0.0),
                      DRW_Coord(64.0, 48.0, 0.0)};
    const std::uint16_t imageType = 101u;
    checkEntityDwgEncodeAllocationRollback(
        t, image, version, imageType,
        version == DRW::AC1018 ? "AC1018 IMAGE inferred rectangle"
        : version == DRW::AC1021 ? "AC1021 IMAGE inferred rectangle"
        : version == DRW::AC1024 ? "AC1024 IMAGE inferred rectangle"
                                 : "AC1032 IMAGE inferred rectangle");

    if (version == DRW::AC1024) {
      DRW_TextCodec codec;
      codec.setVersion(version, false);
      dwgBufferW expectedBody(&codec), expectedHandles(&codec);
      expectedBody.putBitLong(0x5A17u);
      dwgHandle seed;
      seed.code = DRW::DwgSoftPointer;
      seed.size = 1u;
      seed.ref = seed.ref64 = 0xAAu;
      expectedHandles.putHandle(seed);
      ImageCodecProbe expected = image;
      const bool expectedOk = expected.encodeDwg(
          version, &expectedBody, 0u, nullptr, &expectedHandles);
      ImageCodecProbe failed = image;
      dwgBufferW body(&codec), handles(&codec);
      body.putBitLong(0x5A17u);
      handles.putHandle(seed);
      const auto bodyBefore = body.data();
      const auto handlesBefore = handles.data();
      allocationFailureCountdown = 8;
      bool encoded = false;
      bool threw = false;
      try {
        encoded = failed.encodeDwg(version, &body, 0u, nullptr, &handles);
      } catch (const std::bad_alloc &) {
        threw = true;
      }
      const long after = allocationFailureCountdown.exchange(-1);
      const bool rolledBack = after < 0 && !encoded && !threw
          && body.data() == bodyBefore && handles.data() == handlesBefore
          && failed.m_clipBoundaryType == 0;
      const bool retried = failed.encodeDwg(
              version, &body, 0u, nullptr, &handles)
          && body.data() == expectedBody.data()
          && handles.data() == expectedHandles.data()
          && failed.m_clipBoundaryType == 0;
      t.expect(expectedOk && rolledBack && retried,
               "IMAGE inferred clip type stays unmutated through allocation rollback and retry");
    }

    WipeoutCodecProbe wipeout;
    wipeout.handle = 0xC200u + static_cast<std::uint32_t>(version);
    wipeout.parentHandle = 0xC210u;
    wipeout.reactorHandles = {0xC220u};
    wipeout.xDictHandle = 0xC230u;
    wipeout.setDwgType(0x777);
    wipeout.basePoint = DRW_Coord(1.0, 2.0, 0.0);
    wipeout.secPoint = DRW_Coord(8.0, 2.0, 0.0);
    wipeout.vVector = DRW_Coord(0.0, 1.0, 0.0);
    wipeout.sizeu = 7.0;
    wipeout.sizev = 5.0;
    wipeout.clip = 1;
    wipeout.brightness = 0;
    wipeout.contrast = 50;
    wipeout.fade = 0;
    wipeout.ref = 0xC240u;
    wipeout.m_imageDefReactorHandle = 0xC250u;
    wipeout.m_clipBoundaryType = 2;
    wipeout.clipPath = {DRW_Coord(0.0, 0.0, 0.0),
                        DRW_Coord(7.0, 0.0, 0.0),
                        DRW_Coord(7.0, 5.0, 0.0),
                        DRW_Coord(0.0, 5.0, 0.0)};
    checkEntityDwgEncodeAllocationRollback(
        t, wipeout, version, static_cast<std::uint16_t>(dwgType::WIPEOUT),
        version == DRW::AC1018 ? "AC1018 WIPEOUT"
        : version == DRW::AC1021 ? "AC1021 WIPEOUT"
        : version == DRW::AC1024 ? "AC1024 WIPEOUT" : "AC1032 WIPEOUT");
  }
}

void testNavisworksModelDwgEncodeAllocationRollback(TestContext &t) {
  for (const DRW::Version version : {DRW::AC1015, DRW::AC1018,
                                     DRW::AC1021, DRW::AC1024}) {
    NavisworksModelCodecProbe model;
    model.handle = 0xC300u + static_cast<std::uint32_t>(version);
    model.parentHandle = 0xC310u;
    model.reactorHandles = {0xC320u};
    model.xDictHandle = 0xC330u;
    model.setDwgType(0x777);
    model.flags = 3u;
    model.definitionHandle = 0xC340u;
    model.transform = {1.0, 0.0, 0.0, 10.0,
                       0.0, 2.0, 0.0, 20.0,
                       0.0, 0.0, 3.0, 30.0,
                       0.0, 0.0, 0.0, 1.0};
    model.unitFactor = 0.001;
    checkEntityDwgEncodeAllocationRollback(
        t, model, version, DRW_NavisworksModel::kDwgClassNum,
        version == DRW::AC1015 ? "AC1015 NAVISWORKSMODEL"
        : version == DRW::AC1018 ? "AC1018 NAVISWORKSMODEL"
        : version == DRW::AC1021 ? "AC1021 NAVISWORKSMODEL"
                                 : "AC1024 NAVISWORKSMODEL");
  }
}

void testPointCloudExDwgEncodeAllocationRollback(TestContext &t) {
  for (const DRW::Version version : {DRW::AC1027, DRW::AC1032}) {
    for (const bool cropped : {false, true}) {
      PointCloudExCodecProbe cloud;
      cloud.handle = 0xC900u + static_cast<std::uint32_t>(version);
      cloud.parentHandle = 0xC910u;
      cloud.reactorHandles = {0xC920u};
      cloud.xDictHandle = 0xC930u;
      cloud.setDwgType(0x777);
      cloud.classVersion = 1;
      cloud.extentsMin = DRW_Coord(-1.0, -2.0, -3.0);
      cloud.extentsMax = DRW_Coord(4.0, 5.0, 6.0);
      cloud.name = "POINTCLOUDEX transaction";
      cloud.definitionHandle = 0xC940u;
      cloud.reactorHandle = 0xC950u;
      cloud.isLocked = true;
      cloud.showIntensity = true;
      if (cropped) {
        cloud.showCropping = true;
        DRW_PointCloudExCropping clip;
        clip.type = 1;
        clip.isInside = true;
        clip.cropPlane = DRW_Coord(0.0, 0.0, 1.0);
        clip.cropXDirection = DRW_Coord(1.0, 0.0, 0.0);
        clip.cropYDirection = DRW_Coord(0.0, 1.0, 0.0);
        clip.pointCount = 3;
        clip.points = {DRW_Coord(0.0, 0.0, 0.0),
                       DRW_Coord(4.0, 0.0, 0.0),
                       DRW_Coord(4.0, 3.0, 0.0)};
        cloud.croppingCount = 1;
        cloud.croppings = {clip};
      } else {
        cloud.unknownInt0 = 3;
        cloud.unknownInt1 = 4;
        cloud.stylizationType = 1;
        cloud.intensityColorScheme = "Intensity transaction";
        cloud.currentColorScheme = "Current transaction";
        cloud.classificationColorScheme = "Classification transaction";
        cloud.elevationMin = -2.0;
        cloud.elevationMax = 5.0;
        cloud.intensityMin = 3;
        cloud.intensityMax = 42;
        cloud.intensityOutOfRangeBehavior = 1;
        cloud.elevationOutOfRangeBehavior = 1;
        cloud.elevationApplyToFixedRange = true;
        cloud.intensityAsGradient = true;
        cloud.elevationAsGradient = true;
      }
      checkEntityDwgEncodeAllocationRollback(
          t, cloud, version, DRW_PointCloudEx::kDwgClassNum,
          std::string(version == DRW::AC1027 ? "AC1027" : "AC1032") +
              (cropped ? " POINTCLOUDEX cropped" : " POINTCLOUDEX uncropped"));
    }
  }
}

void testPointCloudDwgRepresentability(TestContext &t) {
  using Mutation = std::pair<const char *, std::function<void(PointCloudCodecProbe &)>>;
  const std::vector<Mutation> extended = {
      {"definition", [](PointCloudCodecProbe &p) { p.definitionHandle = 42; }},
      {"reactor", [](PointCloudCodecProbe &p) { p.reactorHandle = 43; }},
      {"show intensity", [](PointCloudCodecProbe &p) { p.showIntensity = true; }},
      {"scheme", [](PointCloudCodecProbe &p) { p.intensityScheme = 1; }},
      {"min intensity", [](PointCloudCodecProbe &p) { p.intensityStyle.minIntensity = 1; }},
      {"max intensity", [](PointCloudCodecProbe &p) { p.intensityStyle.maxIntensity = 1; }},
      {"low threshold", [](PointCloudCodecProbe &p) { p.intensityStyle.lowThreshold = 1; }},
      {"high threshold", [](PointCloudCodecProbe &p) { p.intensityStyle.highThreshold = 1; }},
      {"show clipping", [](PointCloudCodecProbe &p) { p.showClipping = true; }},
      {"clipping", [](PointCloudCodecProbe &p) {
         DRW_PointCloudClipping c; c.type = 2; c.vertexCount = 2;
         c.vertices = {DRW_Coord(0, 0, 0), DRW_Coord(1, 1, 0)};
         p.clippingCount = 1; p.clippings = {c}; }}
  };
  const std::vector<Mutation> sourceOnly = {
      {"extents min", [](PointCloudCodecProbe &p) { p.extentsMin.x = 1; }},
      {"extents max", [](PointCloudCodecProbe &p) { p.extentsMax.y = 1; }},
      {"point count", [](PointCloudCodecProbe &p) { p.pointCount = 1; }},
      {"ucs name", [](PointCloudCodecProbe &p) { p.ucsName = "UCS"; }},
      {"ucs origin", [](PointCloudCodecProbe &p) { p.ucsOrigin.z = 1; }},
      {"ucs x", [](PointCloudCodecProbe &p) { p.ucsXDirection.x = 2; }},
      {"ucs y", [](PointCloudCodecProbe &p) { p.ucsYDirection.y = 2; }},
      {"ucs z", [](PointCloudCodecProbe &p) { p.ucsZDirection.z = 2; }}
  };
  const auto check = [&](DRW::Version version, const PointCloudCodecProbe &base,
                         const Mutation &mutation) {
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    dwgBufferW body(&codec), strings(&codec), handles(&codec);
    body.putBitLong(0x5A17u);
    strings.putVariableText(version, "sentinel");
    dwgHandle seed; seed.code = DRW::DwgSoftPointer; seed.size = 1;
    seed.ref = seed.ref64 = 0xAAu; handles.putHandle(seed);
    dwgBufferW expectedBody = body, expectedStrings = strings, expectedHandles = handles;
    PointCloudCodecProbe expected = base;
    const bool clean = expected.encodeDwg(version, &expectedBody, 0,
                                          &expectedStrings, &expectedHandles);
    const auto bodyBefore = body.data(), stringsBefore = strings.data(),
               handlesBefore = handles.data();
    const auto bodyBits = body.bitCount(), stringBits = strings.bitCount(),
               handleBits = handles.bitCount();
    const auto handleCount = handles.handleOccurrences().size();
    PointCloudCodecProbe actual = base;
    mutation.second(actual);
    const bool refused = !actual.encodeDwg(version, &body, 0, &strings, &handles)
        && actual.dwgType() == base.dwgType() && body.data() == bodyBefore
        && strings.data() == stringsBefore && handles.data() == handlesBefore
        && body.bitCount() == bodyBits && strings.bitCount() == stringBits
        && handles.bitCount() == handleBits
        && handles.handleOccurrences().size() == handleCount;
    actual = base;
    const bool retried = actual.encodeDwg(version, &body, 0, &strings, &handles)
        && body.data() == expectedBody.data() && body.bitCount() == expectedBody.bitCount()
        && strings.data() == expectedStrings.data() && strings.bitCount() == expectedStrings.bitCount()
        && handles.data() == expectedHandles.data() && handles.bitCount() == expectedHandles.bitCount()
        && handles.handleOccurrences().size() == expectedHandles.handleOccurrences().size();
    t.expect(clean && refused && retried, std::string("POINTCLOUD omitted ") + mutation.first
             + " refuses atomically and retries for version " + std::to_string(version));
  };
  for (const DRW::Version version : {DRW::AC1021, DRW::AC1024,
                                     DRW::AC1027, DRW::AC1032}) {
    PointCloudCodecProbe base;
    base.handle = 0xC810u;
    base.parentHandle = 0xC820u;
    base.setDwgType(0x777);
    base.savedFilename = "test.pcg";
    base.sourceFileCount = 1;
    base.sourceFiles = {"source.pcg"};
    for (const auto &mutation : extended) check(version, base, mutation);
    for (const auto &mutation : sourceOnly) check(version, base, mutation);
    if (version <= DRW::AC1024) {
      base.sourceFileCount = 0;
      base.sourceFiles.clear();
      for (const auto &mutation : extended) check(version, base, mutation);
    } else {
      base.sourceFileCount = 0;
      base.sourceFiles.clear();
      for (int type : {1, 2, 3}) {
        DRW_PointCloudClipping clip;
        clip.type = type;
        clip.vertexCount = type == 3 ? 3 : 2;
        clip.vertices.assign(static_cast<std::size_t>(clip.vertexCount), DRW_Coord(1, 2, 0));
        base.clippingCount = 1;
        base.clippings = {clip};
        if (type == 1) {
          DRW_TextCodec codec;
          codec.setVersion(version, false);
          PointCloudCodecProbe zero = base, withDepth = base;
          withDepth.clippings[0].zMin = -2.0;
          withDepth.clippings[0].zMax = 4.0;
          dwgBufferW zeroBody(&codec), zeroStrings(&codec), zeroHandles(&codec);
          dwgBufferW depthBody(&codec), depthStrings(&codec), depthHandles(&codec);
          const bool zeroOk = zero.encodeDwg(version, &zeroBody, 0, &zeroStrings, &zeroHandles);
          const bool depthOk = withDepth.encodeDwg(version, &depthBody, 0, &depthStrings, &depthHandles);
          t.expect(zeroOk && depthOk && zeroBody.data() != depthBody.data(),
                   "POINTCLOUD type 1 clip retains nonzero depth fields");
        }
        check(version, base, {"clip vertex z", [](PointCloudCodecProbe &p) {
          p.clippings[0].vertices[0].z = 1; }});
        if (type != 1) {
          check(version, base, {"clip zMin", [](PointCloudCodecProbe &p) { p.clippings[0].zMin = 1; }});
          check(version, base, {"clip zMax", [](PointCloudCodecProbe &p) { p.clippings[0].zMax = 1; }});
        }
      }
    }
  }
}

void testPointCloudDwgEncodeAllocationRollback(TestContext &t) {
  for (const DRW::Version version : {DRW::AC1021, DRW::AC1024,
                                     DRW::AC1027, DRW::AC1032}) {
    for (const bool hasSources : {false, true}) {
      PointCloudCodecProbe cloud;
      cloud.handle = 0xC700u + static_cast<std::uint32_t>(version);
      cloud.parentHandle = 0xC710u;
      cloud.reactorHandles = {0xC720u};
      cloud.xDictHandle = 0xC730u;
      cloud.setDwgType(0x777);
      cloud.classVersion = 1;
      cloud.origin = DRW_Coord(1.0, 2.0, 3.0);
      cloud.savedFilename = "transaction-pointcloud.pcg";
      if (hasSources) {
        cloud.sourceFileCount = 2;
        cloud.sourceFiles = {"source-one.pcg", "source-two.pcg"};
      } else {
        cloud.extentsMin = DRW_Coord(-1.0, -2.0, -3.0);
        cloud.extentsMax = DRW_Coord(4.0, 5.0, 6.0);
        cloud.pointCount = 12345;
        cloud.ucsName = "transaction-ucs";
        if (version > DRW::AC1024) {
          cloud.definitionHandle = 0xC740u;
          cloud.reactorHandle = 0xC750u;
          cloud.showIntensity = true;
          cloud.intensityScheme = 2;
          cloud.intensityStyle.maxIntensity = 1.0;
          cloud.showClipping = true;
          DRW_PointCloudClipping clip;
          clip.type = 3;
          clip.vertexCount = 3;
          clip.vertices = {DRW_Coord(0.0, 0.0, 0.0),
                           DRW_Coord(4.0, 0.0, 0.0),
                           DRW_Coord(4.0, 3.0, 0.0)};
          cloud.clippingCount = 1;
          cloud.clippings = {clip};
        }
      }
      checkEntityDwgEncodeAllocationRollback(
          t, cloud, version, DRW_PointCloud::kDwgClassNum,
          std::string(version == DRW::AC1021 ? "AC1021" : version == DRW::AC1024
                          ? "AC1024" : version == DRW::AC1027 ? "AC1027" : "AC1032") +
              (hasSources ? " POINTCLOUD sources" : " POINTCLOUD extents"));
    }
  }
}

void testUnderlayDwgEncodeAllocationRollback(TestContext &t) {
  for (const DRW::Version version : {DRW::AC1021, DRW::AC1024, DRW::AC1032}) {
    for (const DRW_Underlay::Kind kind : {DRW_Underlay::PDF, DRW_Underlay::DGN,
                                          DRW_Underlay::DWF}) {
      UnderlayCodecProbe underlay;
      underlay.handle = 0xC600u + static_cast<std::uint32_t>(version);
      underlay.parentHandle = 0xC610u;
      underlay.reactorHandles = {0xC620u};
      underlay.xDictHandle = 0xC630u;
      underlay.setDwgType(0x777);
      underlay.kind = kind;
      underlay.position = DRW_Coord(1.0, 2.0, 3.0);
      underlay.scale = DRW_Coord(2.0, 3.0, 4.0);
      underlay.rotation = 0.5;
      underlay.definitionHandle = 0xC640u;
      underlay.clipBoundary = {DRW_Coord(0.0, 0.0, 0.0),
                               DRW_Coord(4.0, 0.0, 0.0),
                               DRW_Coord(4.0, 3.0, 0.0)};
      if (version > DRW::AC1021)
        underlay.inverseClipBoundary = {DRW_Coord(1.0, 1.0, 0.0),
                                        DRW_Coord(2.0, 1.0, 0.0),
                                        DRW_Coord(2.0, 2.0, 0.0)};
      const std::uint16_t type = kind == DRW_Underlay::PDF
          ? DRW_Underlay::kDwgClassNumPdf : kind == DRW_Underlay::DGN
          ? DRW_Underlay::kDwgClassNumDgn : DRW_Underlay::kDwgClassNumDwf;
      checkEntityDwgEncodeAllocationRollback(
          t, underlay, version, type,
          std::string(version == DRW::AC1021 ? "AC1021" : version == DRW::AC1024
                          ? "AC1024" : "AC1032") +
              (kind == DRW_Underlay::PDF ? " PDFUNDERLAY" : kind == DRW_Underlay::DGN
                          ? " DGNUNDERLAY" : " DWFUNDERLAY"));
    }
  }
}

void testViewportDwgEncodeAllocationRollback(TestContext &t) {
  for (const DRW::Version version : {DRW::AC1015, DRW::AC1018,
                                     DRW::AC1021, DRW::AC1024}) {
    ViewportCodecProbe viewport;
    viewport.handle = 0xC500u + static_cast<std::uint32_t>(version);
    viewport.parentHandle = 0xC510u;
    viewport.reactorHandles = {0xC520u};
    viewport.xDictHandle = 0xC530u;
    viewport.setDwgType(0x777);
    viewport.styleSheet = "Viewport transaction style";
    viewport.vpHeaderHandle = 0xC540u;
    viewport.frozenLayerHandles = {0xC550u, 0xC551u};
    viewport.clipBoundaryHandle = 0xC560u;
    viewport.namedUcsHandle = 0xC570u;
    viewport.baseUcsHandle = 0xC580u;
    viewport.backgroundHandle = 0xC590u;
    viewport.visualStyleHandle = 0xC5A0u;
    viewport.shadePlotHandle = 0xC5B0u;
    viewport.m_sunHandle = 0xC5C0u;
    if (version > DRW::AC1018) {
      viewport.ambientColor = 256u;
    }
    checkEntityDwgEncodeAllocationRollback(
        t, viewport, version, 34u,
        version == DRW::AC1015 ? "AC1015 VIEWPORT"
        : version == DRW::AC1018 ? "AC1018 VIEWPORT"
        : version == DRW::AC1021 ? "AC1021 VIEWPORT"
                                 : "AC1024 VIEWPORT");
  }
}

void testCircleDwgEncodeAllocationRollback(TestContext &t) {
  for (const DRW::Version version : {DRW::AC1021, DRW::AC1024}) {
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    CircleCodecProbe source;
    source.handle = version == DRW::AC1021 ? 0xAE10u : 0xAE20u;
    source.parentHandle = 0xAE30u;
    source.reactorHandles = {0xAE40u};
    source.xDictHandle = 0xAE50u;
    source.setDwgType(0x777u);
    source.basePoint = DRW_Coord(1.25, 2.5, 3.75);
    source.radious = 6.5;
    source.extPoint = DRW_Coord(0.0, 0.0, 1.0);
    source.thickness = 0.5;

    dwgBufferW expectedBody(&codec), expectedStrings(&codec),
        expectedHandles(&codec);
    expectedBody.putBitLong(0x5A17u);
    expectedStrings.putVariableText(version, "retry-string-sentinel");
    dwgHandle seedHandle;
    seedHandle.code = DRW::DwgSoftPointer;
    seedHandle.size = 1u;
    seedHandle.ref = 0xAAu;
    seedHandle.ref64 = 0xAAu;
    expectedHandles.putHandle(seedHandle);
    CircleCodecProbe expectedSource = source;
    const bool expectedEncoded = expectedSource.encodeDwg(
        version, &expectedBody, 0u, &expectedStrings, &expectedHandles);

    unsigned failures = 0u;
    bool reachedFailureFreeOffset = false;
    bool rollbackAndRetry = true;
    for (long failAt = 0; failAt < 512; ++failAt) {
      CircleCodecProbe attempt = source;
      dwgBufferW body(&codec), strings(&codec), handles(&codec);
      body.putBitLong(0x5A17u);
      strings.putVariableText(version, "retry-string-sentinel");
      handles.putHandle(seedHandle);
      const auto bodyBefore = body.data();
      const auto stringsBefore = strings.data();
      const auto handlesBefore = handles.data();
      const auto bodyBitsBefore = body.bitCount();
      const auto stringBitsBefore = strings.bitCount();
      const auto handleBitsBefore = handles.bitCount();
      const auto handleCountBefore = handles.handleOccurrences().size();

      allocationFailureCountdown = failAt;
      bool encoded = false;
      bool threw = false;
      try {
        encoded = attempt.encodeDwg(version, &body, 0u, &strings, &handles);
      } catch (const std::bad_alloc &) {
        threw = true;
      }
      const long countdownAfter = allocationFailureCountdown.exchange(-1);
      if (countdownAfter >= 0) {
        reachedFailureFreeOffset =
            encoded && !threw && body.data() == expectedBody.data() &&
            strings.data() == expectedStrings.data() &&
            handles.data() == expectedHandles.data() &&
            handles.handleOccurrences().size() ==
                expectedHandles.handleOccurrences().size() &&
            attempt.dwgType() == 18u &&
            body.bitCount() == expectedBody.bitCount() &&
            strings.bitCount() == expectedStrings.bitCount() &&
            handles.bitCount() == expectedHandles.bitCount();
        break;
      }

      ++failures;
      const bool rolledBack =
          !encoded && !threw && body.data() == bodyBefore &&
          strings.data() == stringsBefore && handles.data() == handlesBefore &&
          body.bitCount() == bodyBitsBefore &&
          strings.bitCount() == stringBitsBefore &&
          handles.bitCount() == handleBitsBefore &&
          handles.handleOccurrences().size() == handleCountBefore &&
          attempt.dwgType() == source.dwgType();
      const bool retried =
          attempt.encodeDwg(version, &body, 0u, &strings, &handles) &&
          body.data() == expectedBody.data() &&
          strings.data() == expectedStrings.data() &&
          handles.data() == expectedHandles.data() &&
          handles.handleOccurrences().size() ==
              expectedHandles.handleOccurrences().size() &&
          attempt.dwgType() == 18u &&
          body.bitCount() == expectedBody.bitCount() &&
          strings.bitCount() == expectedStrings.bitCount() &&
          handles.bitCount() == expectedHandles.bitCount();
      rollbackAndRetry = rollbackAndRetry && rolledBack && retried;
      if (!rolledBack || !retried)
        break;
    }
    const std::string label =
        version == DRW::AC1021 ? "AC1021 CIRCLE" : "AC1024 CIRCLE";
    t.expect(expectedEncoded && failures > 0u && reachedFailureFreeOffset &&
                 rollbackAndRetry,
             label +
                 " encoder rolls back allocation failures and retries exactly");

    CircleCodecProbe cleanAliased = source;
    CircleCodecProbe retryAliased = source;
    dwgBufferW expectedAlias(&codec), actualAlias(&codec);
    const bool expectedAliasOk = cleanAliased.encodeDwg(
        version, &expectedAlias, 0u, &expectedAlias, &expectedAlias);
    allocationFailureCountdown = 0;
    bool aliasThrew = false;
    bool aliasEncoded = false;
    try {
      aliasEncoded = retryAliased.encodeDwg(version, &actualAlias, 0u,
                                            &actualAlias, &actualAlias);
    } catch (const std::bad_alloc &) {
      aliasThrew = true;
    }
    allocationFailureCountdown = -1;
    const bool aliasRolledBack = !aliasEncoded && !aliasThrew &&
                                 actualAlias.data().empty() &&
                                 actualAlias.bitCount() == 0u &&
                                 actualAlias.handleOccurrences().empty() &&
                                 retryAliased.dwgType() == source.dwgType();
    const bool aliasRetried =
        retryAliased.encodeDwg(version, &actualAlias, 0u, &actualAlias,
                               &actualAlias) &&
        actualAlias.data() == expectedAlias.data() &&
        actualAlias.handleOccurrences().size() ==
            expectedAlias.handleOccurrences().size() &&
        retryAliased.dwgType() == 18u &&
        actualAlias.bitCount() == expectedAlias.bitCount();
    t.expect(expectedAliasOk && aliasRolledBack && aliasRetried,
             label + " preserves all-stream alias state on failure and retry");
    std::cout << label << " allocation failures=" << failures
              << " rollback/retry="
              << (rollbackAndRetry && reachedFailureFreeOffset &&
                          aliasRolledBack && aliasRetried
                      ? "PASS"
                      : "FAIL")
              << '\n';
  }
}

void testMTextDxfBackgroundTrueColor(TestContext &t) {
  // DXF stores both an ACI fallback (63) and active RGB (421). It has no
  // parsed native CMC provenance. DWG C2 has one RGB value and a reserved
  // zero index, not a second active ACI. Preserve the caller's fallback.
  for (const auto version : {DRW::AC1024, DRW::AC1032}) {
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    for (const int fallback : {0, 3, 42, 255, 256}) {
      for (const std::int32_t rgb : {0, 0x123456, 0xFFFFFF}) {
        for (const std::string name : {"", "swatch", "book$swatch"}) {
          MTextCodecProbe source;
          source.handle = 0xA880u;
          source.text = "DXF_RGB_BACKGROUND";
          source.height = 2.5;
          source.m_definedHeight = 7.25;
          source.m_backgroundFlags = 1;
          source.m_backgroundScale = 1.75;
          source.m_backgroundColor = fallback;
          source.m_backgroundColorTrue = rgb;
          source.m_backgroundColorName = name;
          source.m_backgroundTransparency = 1234;
          MTextFrame frame;
          const bool encoded = makeMTextFrame(version, source, frame);
          t.expect(encoded,
                   "DXF MTEXT RGB with independent ACI fallback encodes");
          if (!encoded)
            continue;
          t.expect(source.m_backgroundColor == fallback &&
                       source.m_backgroundColorTrue == rgb &&
                       source.m_backgroundColorName == name &&
                       source.m_backgroundColorDwgMethod == 0xFFu &&
                       !source.m_backgroundColorDwgMetadataPresent,
                   "native color projection leaves DXF source color fields "
                   "unchanged");

          dwgBuffer wire(frame.bodyBytes.data(), frame.bodyBytes.size(),
                         &codec);
          dwgBuffer strings(frame.stringBytes.data(), frame.stringBytes.size(),
                            &codec);
          bool positioned =
              wire.setPosition(frame.commonPrefixBits >> 3u) &&
              strings.setPosition(frame.commonPrefixStringBits >> 3u);
          wire.setBitPos(
              static_cast<std::uint8_t>(frame.commonPrefixBits & 7u));
          strings.setBitPos(
              static_cast<std::uint8_t>(frame.commonPrefixStringBits & 7u));
          for (int i = 0; i < 3; ++i)
            (void)wire.get3BitDouble();
          for (int i = 0; i < 3; ++i)
            (void)wire.getBitDouble();
          (void)wire.getBitShort();
          (void)wire.getBitShort();
          (void)wire.getBitDouble();
          (void)wire.getBitDouble();
          const auto text = strings.getVariableText(version, false);
          (void)wire.getBitShort();
          (void)wire.getBitDouble();
          (void)wire.getBit();
          const auto background = wire.getBitLong();
          const auto scale = wire.getBitDouble();
          // Inspect the CMC envelope literally, not through getCmColor's
          // projection: reserved BS 0, method-tagged BL, RC flags and names.
          const auto index = wire.getBitShort();
          const auto packed = static_cast<std::uint32_t>(wire.getBitLong());
          const auto flags = wire.getRawChar8();
          const auto colorName = (flags & 1u)
                                     ? strings.getVariableText(version, false)
                                     : UTF8STRING{};
          const auto bookName = (flags & 2u)
                                    ? strings.getVariableText(version, false)
                                    : UTF8STRING{};
          const auto transparency = wire.getBitLong();
          const auto expectedFlags = name.empty()                          ? 0u
                                     : name.find('$') == std::string::npos ? 1u
                                                                           : 3u;
          t.expect(positioned && wire.isGood() && strings.isGood() &&
                       text == source.text && background == 1 &&
                       scale == 1.75 && index == 0 &&
                       packed ==
                           (0xC2000000u | static_cast<std::uint32_t>(rgb)) &&
                       flags == expectedFlags &&
                       colorName == (name.empty() ? "" : "swatch") &&
                       bookName == (expectedFlags == 3u ? "book" : "") &&
                       transparency == 1234,
                   "DXF RGB projection emits exact C2 CMC and following "
                   "transparency");

          dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
          MTextCodecProbe parsed;
          const bool read = parsed.parseDwg(version, &input, frame.handleBits);
          t.expect(read && parsed.text == source.text &&
                       parsed.m_definedHeight == 7.25 &&
                       parsed.m_backgroundColor == 256 &&
                       parsed.m_backgroundColorTrue == rgb &&
                       parsed.m_backgroundColorName == name &&
                       parsed.m_backgroundScale == 1.75 &&
                       parsed.m_backgroundTransparency == 1234 &&
                       parsed.m_backgroundColorDwgMethod == dwgColor::RGB &&
                       parsed.m_backgroundColorDwgMetadataPresent &&
                       parsed.m_backgroundColorDwgIndex == 0u,
                   "native parse preserves active RGB, names, height and "
                   "transparency");
          const auto sentinel = input.getHandle();
          t.expect(read && input.isGood() && sentinel.ref == 0xCAFEu,
                   "RGB projection preserves following-handle alignment");
          MTextFrame repeated;
          t.expect(read && makeMTextFrame(version, parsed, repeated),
                   "canonical native C2 state can be written again");

          if (fallback != 256) {
            for (unsigned provenance = 0u; provenance < 3u; ++provenance) {
              MTextCodecProbe inconsistent(source);
              inconsistent.m_backgroundColorDwgMethod =
                  provenance == 0u ? 0xFFu : dwgColor::RGB;
              inconsistent.m_backgroundColorDwgMetadataPresent =
                  provenance != 1u;
              inconsistent.m_backgroundColorDwgFlags =
                  static_cast<std::uint8_t>(expectedFlags);
              dwgBufferW body(&codec), stringOutput(&codec), handles(&codec);
              const bool ok = inconsistent.encodeDwg(version, &body, 0,
                                                     &stringOutput, &handles);
              t.expect(!ok && body.bitCount() == 0u && stringOutput.bitCount() == 0u
                           && handles.bitCount() == 0u,
                       "explicit native CMC provenance still rejects inconsistent ACI/RGB state before output");
            }
          }
        }
      }
    }
    for (const int fallback : {-1, 257}) {
      MTextCodecProbe invalid;
      invalid.m_backgroundFlags = 1;
      invalid.m_backgroundColor = fallback;
      invalid.m_backgroundColorTrue = 0x123456;
      dwgBufferW body(&codec), strings(&codec), handles(&codec);
      t.expect(!invalid.encodeDwg(version, &body, 0, &strings, &handles)
                   && body.bitCount() == 0u && strings.bitCount() == 0u && handles.bitCount() == 0u,
               "out-of-range ACI remains invalid even with active RGB");
    }
  }
}

struct MLeaderRootFrame {
  std::vector<std::uint8_t> bytes;
  std::vector<std::uint8_t> stringBytes;
  std::uint32_t handleBits{0};
  std::uint64_t rootStartBit{0};
  std::size_t lineColorNameStringStartByte{0};
};

struct MLeaderRootWireBoundaries {
  std::uint64_t flagsEndBit{0};
  std::uint64_t connectionPointEndBit{0};
  std::uint64_t directionEndBit{0};
  std::uint64_t lineColorMethodBit{0};
  std::array<std::uint64_t, 3> entityColorMethodBits{};
  std::array<std::uint64_t, 3> contextColorMethodBits{};
  std::uint8_t lineColorMethod{0};
  std::uint32_t lineColorPayload{0};
  std::uint8_t lineColorFlags{0};
  std::string lineColorName;
  std::string lineColorBookName;
  std::array<std::uint8_t, 3> entityColorMethods{};
  std::array<std::uint32_t, 3> entityColorPayloads{};
  std::array<std::uint8_t, 3> entityColorFlags{};
  std::array<std::string, 3> entityColorNames{};
  std::array<std::string, 3> entityColorBookNames{};
  std::array<std::uint8_t, 3> contextColorMethods{};
  std::array<std::uint32_t, 3> contextColorPayloads{};
  std::array<std::uint8_t, 3> contextColorFlags{};
  std::array<std::string, 3> contextColorNames{};
  std::array<std::string, 3> contextColorBookNames{};
};
}
