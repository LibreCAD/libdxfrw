namespace {
int dispatchDxfFixtureCommandGroupAPart1(int argc, char** argv) {
if (argc == 2 && std::string(argv[1]) == "--sortents-paper-layout-ownership") {
        TestContext context;
        testSortEntsPaperLayoutOwnership(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--raw-control-groups") {
        TestContext context;
        testRawControls(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--plot-custom-dpi-admission") {
        TestContext context;
        testPlotCustomDpiAdmission(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--dynamic-table-capacity-matrix") {
        TestContext context;
        testDynamicTableCapacityMatrix(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-flag-edits")
        return mlineFlagEditControls::runTemporary() ? 0 : 1;
    if(argc==2&&std::string(argv[1])=="--visual-style-properties") {
        TestContext context;visualStylePropertyControls::run(context);return context.failures == 0 ? 0 : 1;
    }
    if(argc==2&&std::string(argv[1])=="--rendering-model-replay") {
        TestContext context;renderingModelControls::run(context);return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--rendering-publications") {
        TestContext context;
        renderingPublicationControls::run(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--rendering-projections") {
        TestContext context;
        renderingProjectionControls::run(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--dxf-consumer-finalization") {
        TestContext focused;
        testDxfConsumerFinalization(focused);
        std::cout << "DXF consumer finalization: " << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--consumer-write-facade") {
        TestContext focused;
        testConsumerSourceVersionSnapshot(focused);
        testExplicitReservationQuery(focused);
        testDxfReferenceResolver(focused);
        testDxfWriteBlockRemapPhase(focused);
        testDxfWriteLeftOutReporting(focused);
        std::cout << "DXF consumer write facade: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--consumer-reservation-query") {
        TestContext focused;
        testExplicitReservationQuery(focused);
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--consumer-block-remap") {
        TestContext focused;
        testDxfWriteBlockRemapPhase(focused);
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--material-body-transactions") {
        TestContext context;testMaterialBodyTransactions(context);return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--material-normal-boundaries") {
        TestContext context;testMaterialNormalBoundaries(context);return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--material-source-order") {
        TestContext context;testMaterialSourceOrder(context);return context.failures == 0 ? 0 : 1;
    }
    if (argc == 3 && std::string(argv[1]) == "--material-source-order-probe") {
        return materialSourceOrderControls::peer(argv[2]) ? 0 : 1;
    }
    if (argc == 5 && std::string(argv[1]) == "--scale-edit-probe") {
        return scaleBodyTransactionControls::peer(argv[2],argv[3],std::string(argv[4])=="bin") ? 0 : 1;
    }
    if (argc == 5 && std::string(argv[1]) == "--mline-style-scalar-probe") {
        return mlineStyleBodyTransactionControls::scalarPeer(argv[2],argv[3],std::string(argv[4])=="bin") ? 0 : 1;
    }
    if (argc == 6 && std::string(argv[1]) == "--mline-style-unused-offset-probe") {
        return mlineUnusedOffsetControls::peer(argv[2],argv[3],std::string(argv[4])=="bin",argv[5]) ? 0 : 1;
    }
    if (argc == 6 && std::string(argv[1]) == "--mline-style-retarget-probe") {
        return mlineRetargetControls::peer(argv[2],argv[3],std::string(argv[4])=="bin",argv[5]) ? 0 : 1;
    }
    if (argc == 6 && std::string(argv[1]) == "--mline-style-ltype-probe") {
        return mlineLtypeEditControls::peer(argv[2],argv[3],std::string(argv[4])=="bin",argv[5]) ? 0 : 1;
    }
    if (argc == 5 && std::string(argv[1]) == "--mline-style-aci-probe") {
        return mlineStyleBodyTransactionControls::aciPeer(argv[2],argv[3],std::string(argv[4])=="bin") ? 0 : 1;
    }
    if ((argc == 5 || argc == 6) && std::string(argv[1]) == "--mline-style-text-probe") {
        return mlineStyleBodyTransactionControls::textPeer(argv[2],argv[3],std::string(argv[4])=="bin",
            argc==6?std::string_view(argv[5]):std::string_view{}) ? 0 : 1;
    }
    if ((argc == 5 || argc == 6) && std::string(argv[1]) == "--mline-style-key-probe") {
        return mlineStyleAuthorityControls::peer(argv[2],argv[3],std::string(argv[4])=="bin",
            argc==6?std::string_view(argv[5]):std::string_view{}) ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-style-authority") {
        TestContext context;testMLineStyleAuthority(context);return context.failures==0?0:1;
    }
    if (argc == 5 && std::string(argv[1]) == "--mline-style-edit-probe") {
        return mlineStyleBodyTransactionControls::peer(argv[2],argv[3],std::string(argv[4])=="bin") ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-style-body-transactions") {
        TestContext context;testMLineStyleBodyTransactions(context);return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-ltype-referenced-flags")
        return mlineLtypeReferencedFlagControls::runTemporary()?0:1;
    if (argc == 2 && std::string(argv[1]) == "--mline-ltype-provider-profiles")
        return mlineLtypeProviderControls::runTemporary()?0:1;
    if (argc == 2 && std::string(argv[1]) == "--mline-ltype-appid-xdata")
        return mlineLtypeAppIdXdataControls::runTemporary()?0:1;
    if (argc == 2 && std::string(argv[1]) == "--mline-ltype-appid-flag64")
        return mlineLtypeAppIdXdataControls::runReferencedAppIdFlag64Temporary()?0:1;
    if (argc == 2 && std::string(argv[1]) == "--mline-ltype-appid-budget")
        return mlineLtypeAppIdXdataControls::runBudgetTemporary()?0:1;
    if (argc == 2 && std::string(argv[1]) == "--mline-style-xdata")
        return mlineStyleXdataControls::runTemporary()?0:1;
    if (argc == 2 && std::string(argv[1]) == "--mline-ltype-text-style-provider")
        return mlineLtypeTextStyleControls::runTemporary()?0:1;
    if (argc == 2 && std::string(argv[1]) == "--mline-ltype-shape-style-provider")
        return mlineLtypeShapeStyleControls::runTemporary()?0:1;
    if (argc == 2 && std::string(argv[1]) == "--mline-ltype-mixed-segments")
        return mlineLtypeMixedSegmentControls::runTemporary()
            &&mlineLtypeMixedShapeTextControls::runTemporary()?0:1;
    if (argc == 2 && std::string(argv[1]) == "--mline-ltype-reverse-shape-text")
        return mlineLtypeMixedShapeTextControls::runReverseTemporary()?0:1;
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-offset-projection") {
        return mlineConsumedOffsetControls::runTemporary()?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-offset-cap-flags") {
        return mlineConsumedOffsetControls::runConsumedOffsetCapFlagsTemporary()?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-vertex-flag-profiles") {
        return mlineConsumedOffsetControls::runVertexCountFlagProfilesTemporary()?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-fill-parameter-profiles") {
        return mlineConsumedOffsetControls::runFillParameterProfilesTemporary()?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-retarget-offset-projection") {
        return mlineConsumedOffsetControls::runRetargetOffsetTemporary()?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-retarget-angle-projection") {
        return mlineConsumedOffsetControls::runRetargetAnglesTemporary()?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-retarget-append-projection") {
        return mlineConsumedOffsetControls::runRetargetAppendTemporary()?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-retarget-removal-projection") {
        return mlineConsumedOffsetControls::runRetargetRemovalTemporary()?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-append") {
        return mlineConsumedOffsetControls::runConsumedAppendTemporary()?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-append-cap-flags") {
        return mlineConsumedOffsetControls::runConsumedAppendCapFlagsTemporary()?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-multi-append") {
        return mlineConsumedOffsetControls::runConsumedMultiAppendTemporary()?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-triple-append") {
        return mlineConsumedOffsetControls::runConsumedTripleAppendTemporary()?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-quad-append") {
        return mlineConsumedOffsetControls::runConsumedQuadAppendTemporary()?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-quint-append") {
        return mlineConsumedOffsetControls::runConsumedQuintAppendTemporary()?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-sext-append") {
        return mlineConsumedOffsetControls::runConsumedSextAppendTemporary()?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-sept-append") {
        return mlineConsumedOffsetControls::runConsumedSeptAppendTemporary()?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-oct-append") {
        return mlineConsumedOffsetControls::runConsumedOctAppendTemporary()?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-append-range") {
        return mlineConsumedOffsetControls::runConsumedAppendRangeTemporary()?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-four-source-append") {
        return mlineConsumedOffsetControls::runConsumedFourSourceAppendTemporary()?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-three-source-append") {
        return mlineConsumedOffsetControls::runConsumedThreeSourceAppendTemporary()?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-five-source-append") {
        return mlineConsumedOffsetControls::runConsumedFiveSourceAppendTemporary()?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-six-source-append") {
        return mlineConsumedOffsetControls::runConsumedSixSourceAppendTemporary()?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-seven-source-append") {
        return mlineConsumedOffsetControls::runConsumedSevenSourceAppendTemporary()?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-eight-source-append") {
        return mlineConsumedOffsetControls::runConsumedEightSourceAppendTemporary()?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-nine-source-append") {
        return mlineConsumedOffsetControls::runConsumedNineSourceAppendTemporary()?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-ten-source-append") {
        return mlineConsumedOffsetControls::runConsumedTenSourceAppendTemporary()?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-eleven-source-append") {
        return mlineConsumedOffsetControls::runConsumedElevenSourceAppendTemporary()?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-twelve-source-append") {
        return mlineConsumedOffsetControls::runConsumedTwelveSourceAppendTemporary()?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-selected-source-counts") {
        return mlineConsumedOffsetControls::runSelectedConsumedAppendSourceCountsTemporary(13u,128u)?0:1;
    }
    if ((argc == 4 || argc == 5)
        && std::string(argv[1]) == "--mline-consumed-source-count-append-range") {
        try {
            const auto first=std::stoul(argv[2]);
            const auto last=std::stoul(argv[3]);
            const auto appendCount=argc==5?std::stoul(argv[4]):1u;
            if(first>254u||last>254u||appendCount>UINT8_MAX)return 2;
            return mlineConsumedOffsetControls::runSelectedConsumedAppendSourceCountsTemporary(
                static_cast<unsigned>(first),static_cast<unsigned>(last),
                static_cast<unsigned>(appendCount))?0:1;
        } catch (const std::exception& error) {
            std::cerr<<"MLINE append-range exception: "<<error.what()<<'\n';
            return 2;
        } catch (...) {
            return 2;
        }
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-removal") {
        return mlineConsumedOffsetControls::runConsumedRemovalTemporary()?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-removal-cap-flags") {
        return mlineConsumedOffsetControls::runConsumedRemovalCapFlagsTemporary()?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-multi-removal") {
        return mlineConsumedOffsetControls::runConsumedMultiRemovalTemporary()?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-three-removal") {
        return mlineConsumedOffsetControls::runConsumedThreeRemovalTemporary()?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-single-from-four-removal") {
        return mlineConsumedOffsetControls::runConsumedSingleFromFourTemporary()?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-single-from-five-removal") {
        return mlineConsumedOffsetControls::runConsumedFiveReductionTemporary(1u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-two-from-five-removal") {
        return mlineConsumedOffsetControls::runConsumedFiveReductionTemporary(2u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-three-from-five-removal") {
        return mlineConsumedOffsetControls::runConsumedFiveReductionTemporary(3u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-four-from-five-removal") {
        return mlineConsumedOffsetControls::runConsumedFiveReductionTemporary(4u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-removal-matrix-six") {
        return mlineConsumedOffsetControls::runConsumedSourceCountRemovalMatrixTemporary(6u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-removal-matrix-seven") {
        return mlineConsumedOffsetControls::runConsumedSourceCountRemovalMatrixTemporary(7u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-removal-matrix-eight") {
        return mlineConsumedOffsetControls::runConsumedSourceCountRemovalMatrixTemporary(8u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-single-from-nine-removal") {
        return mlineConsumedOffsetControls::runConsumedNineReductionTemporary(1u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-two-from-nine-removal") {
        return mlineConsumedOffsetControls::runConsumedNineReductionTemporary(2u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-three-from-nine-removal") {
        return mlineConsumedOffsetControls::runConsumedNineReductionTemporary(3u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-four-from-nine-removal") {
        return mlineConsumedOffsetControls::runConsumedNineReductionTemporary(4u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-five-from-nine-removal") {
        return mlineConsumedOffsetControls::runConsumedNineReductionTemporary(5u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-six-from-nine-removal") {
        return mlineConsumedOffsetControls::runConsumedNineReductionTemporary(6u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-seven-from-nine-removal") {
        return mlineConsumedOffsetControls::runConsumedNineReductionTemporary(7u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-eight-from-nine-removal") {
        return mlineConsumedOffsetControls::runConsumedNineReductionTemporary(8u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-single-from-ten-removal") {
        return mlineConsumedOffsetControls::runConsumedTenReductionTemporary(1u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-two-from-ten-removal") {
        return mlineConsumedOffsetControls::runConsumedTenReductionTemporary(2u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-three-from-ten-removal") {
        return mlineConsumedOffsetControls::runConsumedTenReductionTemporary(3u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-four-from-ten-removal") {
        return mlineConsumedOffsetControls::runConsumedTenReductionTemporary(4u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-five-from-ten-removal") {
        return mlineConsumedOffsetControls::runConsumedTenReductionTemporary(5u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-six-from-ten-removal") {
        return mlineConsumedOffsetControls::runConsumedTenReductionTemporary(6u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-seven-from-ten-removal") {
        return mlineConsumedOffsetControls::runConsumedTenReductionTemporary(7u)?0:1;
    }
    return -1;
}

int dispatchDxfFixtureCommandGroupAPart2(int argc, char** argv) {
if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-eight-from-ten-removal") {
        return mlineConsumedOffsetControls::runConsumedTenReductionTemporary(8u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-nine-from-ten-removal") {
        return mlineConsumedOffsetControls::runConsumedTenReductionTemporary(9u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-one-from-eleven-removal") {
        return mlineConsumedOffsetControls::runConsumedElevenReductionTemporary(1u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-two-from-eleven-removal") {
        return mlineConsumedOffsetControls::runConsumedElevenReductionTemporary(2u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-three-from-eleven-removal") {
        return mlineConsumedOffsetControls::runConsumedElevenReductionTemporary(3u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-four-from-eleven-removal") {
        return mlineConsumedOffsetControls::runConsumedElevenReductionTemporary(4u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-five-from-eleven-removal") {
        return mlineConsumedOffsetControls::runConsumedElevenReductionTemporary(5u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-six-from-eleven-removal") {
        return mlineConsumedOffsetControls::runConsumedElevenReductionTemporary(6u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-seven-from-eleven-removal") {
        return mlineConsumedOffsetControls::runConsumedElevenReductionTemporary(7u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-eight-from-eleven-removal") {
        return mlineConsumedOffsetControls::runConsumedElevenReductionTemporary(8u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-nine-from-eleven-removal") {
        return mlineConsumedOffsetControls::runConsumedElevenReductionTemporary(9u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-ten-from-eleven-removal") {
        return mlineConsumedOffsetControls::runConsumedElevenReductionTemporary(10u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-one-from-twelve-removal") {
        return mlineConsumedOffsetControls::runConsumedTwelveReductionTemporary(1u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-two-from-twelve-removal") {
        return mlineConsumedOffsetControls::runConsumedTwelveReductionTemporary(2u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-three-from-twelve-removal") {
        return mlineConsumedOffsetControls::runConsumedTwelveReductionTemporary(3u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-four-from-twelve-removal") {
        return mlineConsumedOffsetControls::runConsumedTwelveReductionTemporary(4u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-five-from-twelve-removal") {
        return mlineConsumedOffsetControls::runConsumedTwelveReductionTemporary(5u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-six-from-twelve-removal") {
        return mlineConsumedOffsetControls::runConsumedTwelveReductionTemporary(6u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-seven-from-twelve-removal") {
        return mlineConsumedOffsetControls::runConsumedTwelveReductionTemporary(7u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-eight-from-twelve-removal") {
        return mlineConsumedOffsetControls::runConsumedTwelveReductionTemporary(8u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-nine-from-twelve-removal") {
        return mlineConsumedOffsetControls::runConsumedTwelveReductionTemporary(9u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-ten-from-twelve-removal") {
        return mlineConsumedOffsetControls::runConsumedTwelveReductionTemporary(10u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-eleven-from-twelve-removal") {
        return mlineConsumedOffsetControls::runConsumedTwelveReductionTemporary(11u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-one-from-thirteen-removal") {
        return mlineConsumedOffsetControls::runConsumedThirteenReductionTemporary(1u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-two-from-thirteen-removal") {
        return mlineConsumedOffsetControls::runConsumedThirteenReductionTemporary(2u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-three-from-thirteen-removal") {
        return mlineConsumedOffsetControls::runConsumedThirteenReductionTemporary(3u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-four-from-thirteen-removal") {
        return mlineConsumedOffsetControls::runConsumedThirteenReductionTemporary(4u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-five-from-thirteen-removal") {
        return mlineConsumedOffsetControls::runConsumedThirteenReductionTemporary(5u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-six-from-thirteen-removal") {
        return mlineConsumedOffsetControls::runConsumedThirteenReductionTemporary(6u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-seven-from-thirteen-removal") {
        return mlineConsumedOffsetControls::runConsumedThirteenReductionTemporary(7u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-eight-from-thirteen-removal") {
        return mlineConsumedOffsetControls::runConsumedThirteenReductionTemporary(8u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-nine-from-thirteen-removal") {
        return mlineConsumedOffsetControls::runConsumedThirteenReductionTemporary(9u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-ten-from-thirteen-removal") {
        return mlineConsumedOffsetControls::runConsumedThirteenReductionTemporary(10u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-eleven-from-thirteen-removal") {
        return mlineConsumedOffsetControls::runConsumedThirteenReductionTemporary(11u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-twelve-from-thirteen-removal") {
        return mlineConsumedOffsetControls::runConsumedThirteenReductionTemporary(12u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-one-from-fourteen-removal") {
        return mlineConsumedOffsetControls::runConsumedFourteenReductionTemporary(1u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-two-from-fourteen-removal") {
        return mlineConsumedOffsetControls::runConsumedFourteenReductionTemporary(2u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-three-from-fourteen-removal") {
        return mlineConsumedOffsetControls::runConsumedFourteenReductionTemporary(3u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-four-from-fourteen-removal") {
        return mlineConsumedOffsetControls::runConsumedFourteenReductionTemporary(4u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-five-from-fourteen-removal") {
        return mlineConsumedOffsetControls::runConsumedFourteenReductionTemporary(5u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-six-from-fourteen-removal") {
        return mlineConsumedOffsetControls::runConsumedFourteenReductionTemporary(6u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-seven-from-fourteen-removal") {
        return mlineConsumedOffsetControls::runConsumedFourteenReductionTemporary(7u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-eight-from-fourteen-removal") {
        return mlineConsumedOffsetControls::runConsumedFourteenReductionTemporary(8u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-nine-from-fourteen-removal") {
        return mlineConsumedOffsetControls::runConsumedFourteenReductionTemporary(9u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-ten-from-fourteen-removal") {
        return mlineConsumedOffsetControls::runConsumedFourteenReductionTemporary(10u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-eleven-from-fourteen-removal") {
        return mlineConsumedOffsetControls::runConsumedFourteenReductionTemporary(11u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-twelve-from-fourteen-removal") {
        return mlineConsumedOffsetControls::runConsumedFourteenReductionTemporary(12u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-style-thirteen-from-fourteen-removal") {
        return mlineConsumedOffsetControls::runConsumedFourteenReductionTemporary(13u)?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-three-to-two-removal") {
        return mlineConsumedOffsetControls::runConsumedThreeToTwoRemovalTemporary()?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-consumed-three-to-one-removal") {
        return mlineConsumedOffsetControls::runConsumedThreeToOneRemovalTemporary()?0:1;
    }
    if (argc == 2 && std::string(argv[1]) == "--scale-body-transactions") {
        TestContext context;testScaleBodyTransactions(context);return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--dictionaryvar-legacy") {
        TestContext context;testLegacyDictionaryVars(context);return context.failures == 0 ? 0 : 1;
    }
    if ((argc == 5 || argc == 6) && std::string(argv[1]) == "--dictionaryvar-edit-probe") {
        return dictionaryVarTransactionControls::peer(argv[2],argv[3],std::string(argv[4])=="bin",argc==6?std::string_view(argv[5]):std::string_view{}) ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--dictionaryvar-transactions") {
        TestContext context;testDictionaryVarTransactions(context);return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--dictionaryvar-custom-owners") {
        TestContext context;testCustomDictionaryVarOwners(context);return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--header-material-bindings") {
        TestContext context;testHeaderMaterialBindings(context);return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--layer-material-bindings") {
        TestContext context;testLayerMaterialBindings(context);return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--material-consumer-bindings") {
        TestContext context;testMaterialConsumerBindings(context);return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--material-object-order") {
        TestContext context;
        testMaterialRawCapture(context);
        std::cout << "MATERIAL payload and OBJECTS owner-order ASCII/Binary: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--block-record-xdata-roundtrip") {
        TestContext context;
        testBlockRecordXdataRoundTrip(context);
        std::cout << "BLOCK_RECORD XDATA ASCII/Binary round-trip: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--block-xref-path-roundtrip") {
        TestContext context;
        testBlockXrefPathRoundTrip(context);
        std::cout << "BLOCK XREF literal path ASCII/Binary round-trip: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--image-def-pixel-size-code-forms") {
        TestContext context;
        testImageDefPixelSizeCodeForms(context);
        std::cout << "IMAGEDEF pixel-size group-12/group-21 wire matrix: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--typed-object-common-graphs") {
        TestContext context;
        testTypedObjectCommonGraphs(context);
        std::cout << "Typed object common graphs and XRECORD binary chunks: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--generated-common-carriers") {
        TestContext context;
        testGeneratedObjectCommonCarriers(context);
        std::cout << "Generated dictionary and GROUP carriers: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--hidden-zero-height-attrib") {
        TestContext context;
        testHiddenZeroHeightAttrib(context);
        std::cout << "Hidden zero-height ATTRIB and INSERT footer roundtrip: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--xdata-binary-chunk-boundary") {
        TestContext context;
        testXdataBinaryChunkBoundary(context);
        std::cout << "XDATA binary group-1004 chunk boundaries: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--xrecord-coordinate-writer-domain") {
        TestContext context;
        testXRecordCoordinateWriterDomain(context);
        std::cout << "Typed XRECORD DXF value-domain refusal: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--xrecord-xdata-channels") {
        TestContext context;
        testXRecordXdataChannels(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--xrecord-point18") {
        TestContext context; testXRecordPoint18(context); return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--table-entry-datastorage-refusal") {
        TestContext context; testTableEntryDataStorageRefusal(context); return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--xrecord-normal-string-codes") {
        TestContext context;
        testXRecordNormalStringCodes(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && (std::string(argv[1]) == "--xrecord-legacy-double-codes" || std::string(argv[1]) == "--xrecord-legacy-boolean-codes")) {
        TestContext context;
        testXRecordLegacyScalarKinds(context,std::string(argv[1]) == "--xrecord-legacy-boolean-codes");
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mesh-raw-field-tags") {
        TestContext context;
        testMeshRawFieldTags(context);
        std::cout << "MESH raw-field and coordinate-triplet controls: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--lwpolyline-point-component-order") {
        TestContext context;
        testLwPolylinePointComponentOrder(context);
        std::cout << "LWPOLYLINE per-vertex group-order controls: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--leader-point-component-order") {
        TestContext context;
        testLeaderPointComponentOrder(context);
        std::cout << "LEADER coordinate-group ordering controls: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--leader-dxf-allocation-failure") {
        TestContext context;
        testLeaderDxfAllocationFailure(context);
        std::cout << "LEADER DXF allocation-failure and retry controls: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--spline-dxf-allocation-failure") {
        TestContext context;
        testSplineDxfAllocationFailure(context);
        std::cout << "SPLINE DXF allocation-failure and retry controls: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--mleader-column-size-allocation-failure") {
        TestContext context;
        testMLeaderColumnSizeAllocationFailure(context);
        std::cout << "MLEADER column-size allocation-failure and retry controls: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--mleader-arrowhead-allocation-failure") {
        TestContext context;
        testMLeaderArrowHeadAllocationFailure(context);
        std::cout << "MLEADER arrowhead allocation-failure and retry controls: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--mleader-block-label-allocation-failure") {
        TestContext context;
        testMLeaderBlockLabelAllocationFailure(context);
        std::cout << "MLEADER block-label allocation-failure and retry controls: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--mleader-nested-allocation-failure") {
        TestContext context;
        testMLeaderNestedAllocationFailure(context);
        std::cout << "MLEADER nested allocation-failure and retry controls: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    return -1;
}

int dispatchDxfFixtureCommandGroupAPart3(int argc, char** argv) {
if (argc == 2
        && std::string(argv[1]) == "--hatch-spline-dxf-allocation-failure") {
        TestContext context;
        testHatchSplineDxfAllocationFailure(context);
        std::cout << "HATCH spline DXF allocation-failure and retry controls: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--mpolygon-degenerate-count-domain") {
        TestContext context;
        testMPolygonDegenerateCountDomain(context);
        std::cout << "MPOLYGON group-99 count-domain controls: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mpolygon-aci-domain") {
        TestContext context;
        testMPolygonAciDomain(context);
        std::cout << "MPOLYGON group-63 ACI-domain controls: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--hatch-gradient-stop-color-domain") {
        TestContext context;
        testHatchGradientStopColorDomain(context);
        std::cout << "HATCH gradient-stop color-domain controls: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--hatch-dxf-allocation-failure") {
        TestContext context;
        testHatchDxfAllocationFailure(context);
        std::cout << "HATCH DXF allocation-failure and retry controls: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--mesh-dxf-allocation-failure") {
        TestContext context;
        testMeshDxfAllocationFailure(context);
        std::cout << "MESH DXF allocation-failure and retry controls: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--hatch-spline-point-component-order") {
        TestContext context;
        testHatchSplinePointComponentOrder(context);
        std::cout << "HATCH spline-edge coordinate ordering controls: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--mline-vector-component-order") {
        TestContext context;
        testMLineVectorComponentOrder(context);
        std::cout << "MLINE vector coordinate-group ordering controls: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--mline-dxf-allocation-failure") {
        TestContext context;
        testMLineDxfAllocationFailure(context);
        std::cout << "MLINE DXF allocation-failure and retry controls: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--hatch-spline-point-component-order") {
        TestContext context;
        testHatchSplinePointComponentOrder(context);
        std::cout << "HATCH spline-edge coordinate ordering controls: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--seqend-footer") {
        TestContext context;
        testHiddenZeroHeightAttrib(context);
        testClassicVertexIdentifierRetention(context);
        std::cout << "DXF compound-entity SEQEND footer retention: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--zero-height-text-family") {
        TestContext context;
        testZeroHeightTextFamily(context);
        std::cout << "DXF zero-height TEXT/ATTDEF reader controls: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--mtext-chunk-wire-boundaries") {
        TestContext context;
        testMTextChunkWireBoundaries(context);
        std::cout << "DXF MTEXT chunk wire boundaries: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--classic-vertex-xdata") {
        TestContext context;
        testClassicVertexXdata(context);
        std::cout << "Classic VERTEX XDATA/polyface raw wire matrix: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--polyline-wcs-extrusion-loss-guard") {
        TestContext context;
        testPolylineWcsExtrusionLossGuard(context);
        std::cout << "WCS POLYLINE extrusion loss guard: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--polyline-vertex-role-closure") {
        TestContext context;
        testPolylineVertexRoleClosure(context);
        std::cout << "POLYLINE/VERTEX topology-role closure: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--insert-child-handle-rollback") {
        TestContext context;
        testInsertChildHandleRollback(context);
        std::cout << "INSERT child rollback/retry/readback: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--insert-attribute-count-bound") {
        TestContext context;
        testInsertAttributeCountBound(context);
        std::cout << "INSERT attribute count bound: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--table-attribute-count-bound") {
        TestContext context;
        testTableAttributeCountBound(context);
        std::cout << "TABLE attribute count bound: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--group-setter-bounds") {
        TestContext context;
        testGroupSetterBounds(context);
        std::cout << "GROUP setter resource bounds: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    return -1;
}

int dispatchDxfFixtureCommandGroupA(int argc, char** argv) {
    const int part1 = dispatchDxfFixtureCommandGroupAPart1(argc, argv);
    if (part1 >= 0) return part1;
    const int part2 = dispatchDxfFixtureCommandGroupAPart2(argc, argv);
    if (part2 >= 0) return part2;
    const int part3 = dispatchDxfFixtureCommandGroupAPart3(argc, argv);
    if (part3 >= 0) return part3;
    return -1;
}

int dispatchDxfFixtureCommandGroupBPart1(int argc, char** argv) {
if (argc == 2
        && std::string(argv[1])
            == "--generated-dictionary-source-allocation-failure") {
        TestContext context;
        testGeneratedDictionarySourceAllocationFailure(context);
        std::cout << "Generated dictionary source allocation recovery: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--root-dict-entry-count-bound") {
        TestContext context;
        testRootDictEntryCountBound(context);
        std::cout << "Root dictionary entry count bound: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--named-dict-object-count-bound") {
        TestContext context;
        testNamedDictObjectCountBound(context);
        std::cout << "Named dictionary object count bound: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-class-count-bound") {
        TestContext context;
        testDxfClassCountBound(context);
        std::cout << "DXF CLASS count bound: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--raw-dxf-section-setter-bound") {
        TestContext context;
        testRawDxfSectionSetterBound(context);
        std::cout << "Raw DXF section setter bounds: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--resolved-write-reference-setter-bounds") {
        TestContext context;
        testResolvedWriteReferenceSetterBounds(context);
        std::cout << "Resolved DXF write-reference setter bounds: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-handle-remap-setter-bound") {
        TestContext context;
        testDxfHandleRemapSetterBound(context);
        std::cout << "DXF handle-remap setter bound: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-source-table-metadata-setter-bounds") {
        TestContext context;
        testDxfSourceTableMetadataSetterBounds(context);
        std::cout << "DXF source table metadata setter bounds: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--classic-vertex-subclass-omission") {
        TestContext context;
        testClassicVertexSubclassOmission(context);
        std::cout << "R12/R14 classic VERTEX subclass-marker compatibility: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--xdata-appid-structure-validation") {
        TestContext context;
        testDxfXdataStructureValidation(context);
        std::cout << "Structured XDATA/APPID validation: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--reference-resolver-appdata") {
        TestContext context;
        testDxfReferenceResolver(context);
        std::cout << "DXF application-data reference emission: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--xdata-writer-validation") {
        TestContext context;
        testDxfXdataStructureValidation(context);
        testDxfReferenceResolver(context);
        testOrderedPointXdata(context);
        testXdataTextWritePolicy(context);
        testXdataBinaryChunkBoundary(context);
        std::cout << "Focused DXF XDATA writer/text controls: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--proxy-graphic-loss-policy") {
        TestContext context;
        testTypedProxyGraphicLossPolicy(context);
        testProxyGraphicsReplayProvenance(context);
        std::cout << "Typed proxy-graphics loss policy: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--r2018-outer-annotation-dxf-refusal") {
        TestContext context;
        testR2018OuterAnnotativeDxfRefusal(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 3 && (std::string(argv[1]) == "--generate-nod-owned-first"
                     || std::string(argv[1]) == "--generate-nod-owned-first-binary")) {
        const bool binary = std::string(argv[1]) == "--generate-nod-owned-first-binary";
        return writeNodOrderControl(argv[2], binary, true, true, true) ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--legacy-dimension-point-order") {
        TestContext context;
        testLegacyDimensionPointOrder(context);
        std::cout << "AC1009 DIMENSION point order: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--dimension-dstyle-read") {
        TestContext context;
        testDimensionDstyleRead(context);
        std::cout << "DIMENSION ACAD/DSTYLE read projection: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--wipeout-subclass-payload") {
        TestContext context; testWipeoutSubclassPayload(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--layout-graph-read-contract") {
        TestContext context;
        testLayoutGraphReadContract(context);
        testLayoutShadePlotClosure(context);
        std::cout << "DXF LAYOUT/NOD/UCS/shade graph contract: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--layout-objects-allocation-retry") {
        TestContext context;
        testLayoutObjectsAllocationRetry(context);
        std::cout << "LAYOUT/RapidRT OBJECTS allocation rollback/retry: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--layer-viewport-overrides") {
        TestContext context;
        testLayerViewportOverrideXRecordTransport(context);
        std::cout << "DXF Layer viewport override XRECORD transport: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--dwg-viewport-projection") {
        TestContext context;
        testDwgViewportProjection(context);
        std::cout << "DWG-origin VIEWPORT projection: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--entity-material-handle-remap") {
        TestContext context;
        testEntityMaterialHandleRemapping(context);
        std::cout << "Common entity MATERIAL handle remapping: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--material-strict-color-closure") {
        TestContext context;
        testMaterialColorLexemes(context, true);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--material-color-lexemes") {
        TestContext context;
        testMaterialColorLexemes(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--material-raw-capture") {
        TestContext context;
        testMaterialRawCapture(context);
        std::cout << "MATERIAL typed/raw import capture: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--top-level-section-framing") {
        TestContext context;
        testDxfTopLevelRecordFraming(context);
        std::cout << "DXF top-level section framing: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--unknown-nested-table-skip") {
        TestContext context;
        testUnknownNestedTableSkip(context);
        std::cout << "Unknown nested TABLE bounded skip: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 3 && (std::string(argv[1]) == "--generate-wipeout-payload"
                     || std::string(argv[1]) == "--generate-wipeout-payload-binary"))
        return generateWipeoutPayload(argv[2], std::string(argv[1]) == "--generate-wipeout-payload-binary") ? 0 : 1;
    if (argc == 3 && (std::string(argv[1]) == "--generate-wipeout-block-payload"
                     || std::string(argv[1]) == "--generate-wipeout-block-payload-binary"))
        return generateWipeoutBlockPayload(argv[2], std::string(argv[1]) == "--generate-wipeout-block-payload-binary") ? 0 : 1;
    if (argc == 3 && (std::string(argv[1]) == "--verify-wipeout-payload"
                     || std::string(argv[1]) == "--verify-wipeout-block-payload")) {
        std::ifstream stream(argv[2], std::ios::binary); char prefix[22]{}; stream.read(prefix, sizeof(prefix));
        const bool binary = std::string(prefix, sizeof(prefix)) == std::string("AutoCAD Binary DXF\r\n\x1a\0", 22);
        return (std::string(argv[1]) == "--verify-wipeout-block-payload"
            ? verifyWipeoutBlockPayload(argv[2], binary) : verifyWipeoutPayload(argv[2], binary)) ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--dictionary-key-admission") {
        TestContext context;
        testDictionaryKeyAdmission(context);
        std::cout << "Dictionary key admission: " << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--dictionary-with-default-writer") {
        TestContext context;
        testDictionaryWithDefaultWriter(context);
        std::cout << "DICTIONARYWDFLT writer: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--image-definition-plan-failure-retry") {
        TestContext context;
        testImageDefinitionPlanFailureRetry(context);
        std::cout << "IMAGEDEF plan failure/retry: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--generated-group-dictionary-objects-allocation-retry") {
        TestContext context;
        testGeneratedGroupDictionaryObjectsAllocationRetry(context);
        std::cout << "Generated GROUP dictionary OBJECTS allocation retry: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--generated-image-dictionary-objects-allocation-retry") {
        TestContext context;
        testGeneratedImageDictionaryObjectsAllocationRetry(context);
        std::cout << "Generated IMAGE dictionary OBJECTS allocation retry: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--image-definition-plan-resource-bounds") {
        TestContext context;
        testImageDefinitionPlanResourceBounds(context);
        std::cout << "IMAGEDEF plan resource bounds: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--image-adjustment-admission") {
        TestContext context;
        testImageAdjustmentAdmission(context);
        testImageBoundaryAdmission(context);
        std::cout << "IMAGE/WIPEOUT adjustment admission: " << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--view-vport-ambient-cmc") {
        TestContext context;
        testViewVportAmbientColorCmc(context);
        std::cout << "VIEW/VPORT ambient CMC round-trip: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--layer-dxf-color-policy") {
        TestContext context;
        testLayerDxfColorPolicy(context);
        testLayerDxfGroup70Flags(context);
        std::cout << "Generated LAYER color and group-70 policies: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--layer-truecolor-version-loss-retry") {
        TestContext context;
        testLayerTrueColorVersionLossRefusalAndRetry(context);
        std::cout << "LAYER truecolor version-loss refusal and retry: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--layer-dxf-read-compatibility") {
        TestContext context;
        testLayerDxfReadCompatibility(context);
        std::cout << "DXF LAYER tolerant-read policy: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--text-oblique-dxf-wire-degrees") {
        TestContext context;
        testTextObliqueDxfWireDegrees(context);
        std::cout << "Generated TEXT DXF group-51 degree wire check: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--text-ocs-extrusion") {
        TestContext context;
        testTextOcsExtrusion(context);
        std::cout << "DXF TEXT/INSERT/ATTRIB OCS extrusion controls: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    return -1;
}

int dispatchDxfFixtureCommandGroupBPart2(int argc, char** argv) {
if (argc == 2
        && std::string(argv[1]) == "--hatch-ocs-wcs-coordinate") {
        TestContext context;
        testHatchOcsWcsCoordinateMapping(context);
        std::cout << "HATCH/MPOLYGON OCS to WCS coordinate mapping: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--polyline-ocs-extrusion") {
        TestContext context;
        testPolylineOcsExtrusion(context);
        std::cout << "DXF classic POLYLINE OCS extrusion controls: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--underlay-ocs-extrusion") {
        TestContext context;
        testUnderlayOcsExtrusion(context);
        std::cout << "DXF underlay OCS extrusion controls: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--underlay-dxf-allocation-failure") {
        TestContext context;
        testUnderlayDxfAllocationFailure(context);
        std::cout << "UNDERLAY DXF allocation-failure and retry controls: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--dimension-ocs-extrusion") {
        TestContext context;
        testDimensionOcsExtrusion(context);
        std::cout << "DXF DIMENSION OCS extrusion controls: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-binary-group-width-guard") {
        TestContext context;
        testDxfBinaryGroupWidthGuard(context);
        testLwPolylineBinaryGroupWidths(context);
        std::cout << "Binary-DXF primitive and LWPOLYLINE group-width guards: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--ltype-mirror-authority") {
        TestContext context;
        testLTypeMirrorAuthority(context);
        std::cout << "LTYPE path/segment authority: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--complex-ltype-r12-refusal-retry") {
        TestContext context;
        testComplexLTypeR12RefusalAndRetry(context);
        std::cout << "Complex LTYPE R12 refusal and retry: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--linetype-extension-graph") {
        TestContext context;
        testLinetypeExtensionGraphRoundTrip(context);
        std::cout << "LTYPE extension graph: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--ltype-style-handle-remap") {
        TestContext context;
        testComplexLTypeStyleHandleRemap(context);
        std::cout << "Complex LTYPE forward STYLE handle remapping: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--viewport-typed-handle-remap") {
        TestContext context;
        testViewportTypedHandleRemapping(context);
        std::cout << "VIEWPORT typed reference handle remapping: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--viewport-background-sun-fail-closed") {
        TestContext context;
        testViewportBackgroundAndSunFailClosed(context);
        std::cout << "VIEWPORT Background/SUN fail-closed export: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--background-sun-callback-retention") {
        TestContext context;
        testBackgroundSunCallbackRetention(context);
        std::cout << "Background/SUN typed and raw callback retention: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--vport-background-sun-fail-closed") {
        TestContext context;
        testVportBackgroundAndSunFailClosed(context);
        std::cout << "VPORT Background/SUN fail-closed export: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--vport-sun-owner-graph") {
        TestContext context;
        testVportSunOwnerGraph(context);
        std::cout << "VPORT/SUN owner-graph replay and handle remapping: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--viewport-sun-owner-graph") {
        TestContext context;
        testViewportSunOwnerGraph(context);
        std::cout << "VIEWPORT/SUN owner-graph replay and handle remapping: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--vport-shadeplot-retention") {
        TestContext context;
        testVportShadePlotRetention(context);
        std::cout << "VPORT shade-plot retention and fail-closed output: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--vport-version-loss-refusal-retry") {
        TestContext context;
        testVportVersionLossRefusalAndRetry(context);
        std::cout << "VPORT version-loss refusal and retry: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--viewport-shadeplot-style-closure") {
        TestContext context;
        testVisualStyleRetention(context);
        std::cout << "VIEWPORT mode-4 refusal and VPORT/HEADER VisualStyle closure: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--header-visual-style-references") {
        TestContext context;
        testVisualStyleRetention(context);
        std::cout << "HEADER VisualStyle hard-reference closure: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--vport-visual-style-reference") {
        TestContext context;
        testVisualStyleRetention(context);
        std::cout << "VPORT code-348 rooted VisualStyle reference closure: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--view-live-section-fail-closed") {
        TestContext context;
        testViewLiveSectionFailClosed(context);
        std::cout << "VIEW code-334 LiveSection fail-closed export: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--view-live-section-reference-closure") {
        TestContext context;
        testViewLiveSectionReferenceClosure(context);
        std::cout << "VIEW code-334 LiveSection graph closure: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--section-objects-allocation-retry") {
        TestContext context;
        testSectionObjectsAllocationRetry(context);
        std::cout << "SECTION OBJECTS allocation rollback/retry: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--xrecord-objects-allocation-retry") {
        TestContext context;
        testXRecordObjectsAllocationRetry(context);
        std::cout << "XRECORD OBJECTS allocation rollback/retry: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dictionaryvar-objects-allocation-retry") {
        TestContext context;
        testDictionaryVarObjectsAllocationRetry(context);
        std::cout << "DICTIONARYVAR OBJECTS allocation rollback/retry: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--pointcloud-objects-allocation-retry") {
        TestContext context;
        testPointCloudObjectsAllocationRetry(context);
        std::cout << "POINTCLOUD OBJECTS allocation rollback/retry: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--view-background-sun-fail-closed") {
        TestContext context;
        testViewBackgroundAndSunFailClosed(context);
        std::cout << "VIEW background/SUN fail-closed export: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--insunits-presence-wire-policy") {
        TestContext context;
        testDxfInsunitsPresenceWrite(context);
        std::cout << "Generated DXF INSUNITS presence wire policy: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--header-wide-variable-wire-values") {
        TestContext context;
        testDxfHeaderWideVariableWireValues(context);
        std::cout << "Generated DXF HEADER wide-variable wire values: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--header-custom-property-roundtrip") {
        TestContext context;
        testDxfHeaderCustomPropertyRoundTrip(context);
        std::cout << "Generated DXF HEADER custom-property retention: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--header-required-versions") {
        TestContext context;
        testDxfHeaderRequiredVersions(context);
        std::cout << "Generated DXF HEADER REQUIREDVERSIONS retention: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--header-cepsnid") {
        TestContext context;
        testDxfHeaderPlotStyleId(context);
        std::cout << "Generated DXF HEADER CEPSNID null/refusal: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--header-repeated-groups") {
        TestContext context;
        testDxfHeaderRepeatedGroups(context);
        std::cout << "Generated DXF HEADER repeated-group disposition: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--header-unknown-variable-roundtrip") {
        TestContext context;
        testDxfHeaderUnknownVariables(context);
        std::cout << "Generated DXF HEADER unknown-variable preservation: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && (std::string(argv[1]) == "--insert-missing-zscale-roundtrip"
            || std::string(argv[1]) == "--insert-omitted-scale-roundtrip")) {
        TestContext context;
        testDxfInsertOmittedScaleRoundTrip(context);
        std::cout << "Generated DXF INSERT omitted-scale combinations: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--leader-annotation-reference") {
        TestContext context;
        testLeaderAnnotationReference(context);
        std::cout << "DXF LEADER annotation reference identity: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--legacy-mtext-xdata-identity") {
        TestContext context;
        testLegacyMTextColumnXdataPreservation(context);
        std::cout << "Legacy MTEXT source identities and physical XDATA links: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mtext-column-object-scope") {
        TestContext context;
        testMTextColumnObjectScope(context);
        testLegacyMTextColumnXdataPreservation(context);
        testMTextOrientationPrecedence(context);
        std::cout << "Legacy and R2018 MTEXT DXF column scopes: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--mtext-legacy-truecolor-compatibility") {
        TestContext context;
        testMTextLegacyTrueColorCompatibility(context);
        std::cout << "MTEXT legacy true colour API compatibility: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--ucs-orthographic-options") {
        TestContext context;
        testUcsOrthographicOptions(context);
        std::cout << "UCS orthographic DXF option tuples: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    return -1;
}

int dispatchDxfFixtureCommandGroupBPart3(int argc, char** argv) {
if (argc == 2
        && std::string(argv[1]) == "--dimstyle-subclass-wire-census") {
        TestContext context;
        testDimstyleSubclassWireCensus(context);
        std::cout << "DIMSTYLE table/record subclass wire census: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--classes-wire-census") {
        TestContext context;
        testClassesWireCensus(context);
        std::cout << "Generated CLASSES exact wire census: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--sortents-key-roles") {
        TestContext context;
        testSortEntsKeyRoles(context);
        std::cout << "SORTENTSTABLE raw/body reference roles: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--sortents-carrier-agreement") {
        TestContext context;
        testSortEntsCarrierAgreement(context);
        std::cout << "SORTENTSTABLE carrier agreement: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 3 && (std::string(argv[1]) == "--generate-image-adjustments"
                     || std::string(argv[1]) == "--generate-image-adjustments-binary")) {
        TestContext context;
        const std::filesystem::path retained(argv[2]);
        testImageAdjustmentAdmission(context, &retained,
            std::string(argv[1]) == "--generate-image-adjustments-binary");
        return context.failures == 0 ? 0 : 1;
    }
    // Invoked only as an owned bounded child by the focused locale check.
    // Never change CTYPE during the ordinary registered test invocation.
    if (argc == 3 && std::string(argv[1]) == "--ascii-folding-locale") {
        const char* selected = std::setlocale(LC_CTYPE, argv[2]);
        if (selected == nullptr) {
            std::cout << "CTYPE unavailable: " << argv[2] << '\n';
            return 77;
        }
        const std::string initial(selected);
        TestContext context;
        testAsciiOnlySymbolCasing(context);
        context.expect(initial == std::setlocale(LC_CTYPE, nullptr),
                       "drawing operations leave the selected process CTYPE unchanged");
        std::cout << "CTYPE " << initial << ": "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 3 && (std::string(argv[1]) == "--generate-leader-advisory-counts"
                     || std::string(argv[1]) == "--generate-leader-advisory-counts-binary"))
        return generateLeaderAdvisoryCounts(argv[2], std::string(argv[1]) == "--generate-leader-advisory-counts-binary") ? 0 : 1;
    if (argc == 3 && std::string(argv[1]) == "--verify-leader-advisory-counts")
        return verifyLeaderAdvisoryCounts(argv[2]) ? 0 : 1;
    if (argc == 5 && std::string(argv[1]) == "--generate-xrecord-coordinates") {
        const std::string inputMode(argv[3]), outputMode(argv[4]);
        if ((inputMode != "ascii" && inputMode != "binary")
            || (outputMode != "ascii" && outputMode != "binary"))
            return 2;
        return generateXRecordCoordinateDxf(argv[2], inputMode == "binary",
                                             outputMode == "binary") ? 0 : 1;
    }
    if (argc == 3 && (std::string(argv[1]) == "--generate-vertex-presence"
                     || std::string(argv[1]) == "--generate-vertex-presence-binary"
                     || std::string(argv[1]) == "--generate-vertex-presence-negative"
                     || std::string(argv[1]) == "--generate-vertex-presence-negative-binary")) {
        const std::string mode(argv[1]);
        return generateClassicVertexPresence(argv[2], mode.find("binary") != std::string::npos, 8,
                   mode.find("negative") != std::string::npos ? 1 : -1, 20) ? 0 : 1;
    }
    if (argc == 3 && std::string(argv[1]) == "--verify-vertex-presence")
        return verifyClassicVertexPresence(argv[2]) ? 0 : 1;
    if (argc == 3 && (std::string(argv[1]) == "--generate-classic-vertex-ids"
                     || std::string(argv[1]) == "--generate-classic-vertex-ids-binary"))
        return generateClassicVertexIdentifiers(argv[2], std::string(argv[1]) == "--generate-classic-vertex-ids-binary") ? 0 : 1;
    if (argc == 3 && std::string(argv[1]) == "--verify-classic-vertex-ids")
        return verifyClassicVertexIdentifiers(argv[2]) ? 0 : 1;
    if (argc == 3 && (std::string(argv[1]) == "--generate-mtext-orientation"
                     || std::string(argv[1]) == "--generate-mtext-orientation-binary"))
        return generateMTextOrientationDxf(argv[2], std::string(argv[1]) == "--generate-mtext-orientation-binary") ? 0 : 1;
    if (argc == 3 && std::string(argv[1]) == "--verify-mtext-orientation")
        return verifyMTextOrientationDxf(argv[2]) ? 0 : 1;
    if (argc == 3) {
        const std::string mode(argv[1]);
        if (mode == "--generate-ellipse-carriers" || mode == "--generate-ellipse-carriers-binary")
            return generateLegacyEllipseCarriers(argv[2], mode == "--generate-ellipse-carriers-binary") ? 0 : 1;
        if (mode == "--verify-ellipse-carriers")
            return verifyLegacyEllipseCarriers(argv[2]) ? 0 : 1;
    }
    if (argc == 4 && std::string(argv[1]) == "--generate-xdata-points") {
        const std::string encoding(argv[3]);
        if (encoding != "ascii" && encoding != "binary")
            return 2;
        return generatePointXdataDxf(argv[2], encoding == "binary") ? 0 : 1;
    }
    if (argc == 5 && (std::string(argv[1]) == "--generate-table-owners"
                     || std::string(argv[1]) == "--generate-common-scopes"
                     || std::string(argv[1]) == "--generate-object-common-graphs"
                     || std::string(argv[1]) == "--generate-generated-common-carriers")) {
        const std::map<std::string, DRW::Version> versions{
            {"R14", DRW::AC1014}, {"R2000", DRW::AC1015},
            {"R2007", DRW::AC1021}, {"R2018", DRW::AC1032}};
        const auto version = versions.find(argv[3]);
        const std::string encoding = argv[4];
        if (version == versions.end()
            || (encoding != "ascii" && encoding != "binary"))
            return 2;
        if (std::string(argv[1]) == "--generate-table-owners")
            return generateTableOwnerDxf(argv[2], version->second,
                                         encoding == "binary") ? 0 : 1;
        if (std::string(argv[1]) == "--generate-object-common-graphs")
            return generateTypedObjectCommonGraphs(argv[2], version->second,
                                                     encoding == "binary") ? 0 : 1;
        if (std::string(argv[1]) == "--generate-generated-common-carriers")
            return generateGeneratedObjectCommonCarriers(argv[2], version->second,
                                                        encoding == "binary") ? 0 : 1;
        TestContext context;
        const std::filesystem::path output(argv[2]);
        testLinetypeExtensionGraphRoundTrip(context, &output, version->second,
                                           encoding == "binary");
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--datalink-roundtrip") {
        TestContext context;
        testTypedDataLinkWriter(context);
        testDataLinkAdapterExport(context);
        testDxfOriginTableContentFieldReplay(context);
        std::cout << "Generated DATALINK writer and adapter routes: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--tablecontent-multicell-block") {
        TestContext context;
        testTableContentMultiCellBlockReferences(context);
        std::cout << "TABLECONTENT multi-cell block references: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--tablecontent-multicell-field") {
        TestContext context;
        testDataLinkAdapterExport(context);
        testDxfOriginTableContentFieldReplay(context);
        std::cout << "TABLECONTENT multi-cell FIELD references: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--ac1018-table-top-border") {
        TestContext context;
        testLegacyTableCellBorderOverrides(context);
        std::cout << "AC1018 TABLE cell-border override profiles: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--dxf-write-attempt-failure") {
        TestContext context;
        testDxfWriteAttemptFailure(context);
        std::cout << "DXF write attempt rollback/retry: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    return -1;
}

int dispatchDxfFixtureCommandGroupB(int argc, char** argv) {
    const int part1 = dispatchDxfFixtureCommandGroupBPart1(argc, argv);
    if (part1 >= 0) return part1;
    const int part2 = dispatchDxfFixtureCommandGroupBPart2(argc, argv);
    if (part2 >= 0) return part2;
    const int part3 = dispatchDxfFixtureCommandGroupBPart3(argc, argv);
    if (part3 >= 0) return part3;
    return -1;
}
} // namespace

int main(int argc, char** argv) {
    const int firstCommand = dispatchDxfFixtureCommandGroupA(argc, argv);
    if (firstCommand >= 0)
        return firstCommand;
    const int secondCommand = dispatchDxfFixtureCommandGroupB(argc, argv);
    if (secondCommand >= 0)
        return secondCommand;
    if (argc == 2
        && std::string(argv[1]) == "--block-xref-path-roundtrip") {
        TestContext context;
        testBlockXrefPathRoundTrip(context);
        std::cout << "BLOCK XREF path round-trip: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc != 1)
        return 2;
    TestContext context;
    testDictionaryKeyAdmission(context);
    testDictionaryWithDefaultWriter(context);
    testImageDefPixelSizeCodeForms(context);
    testImageDefinitionPlanFailureRetry(context);
    testImageAdjustmentAdmission(context);
    testImageBoundaryAdmission(context);
    testWipeoutSubclassPayload(context);
    testAsciiOnlySymbolCasing(context);
    testDxfConsumerFinalization(context);
    testInfiniteLineDirections(context);
    testSortEntsKeyRoles(context);
    testSortEntsCarrierAgreement(context);
    testPlotCustomDpiAdmission(context);
    testLeaderAdvisoryCounts(context);
    testLeaderAnnotationReference(context);
    testLeaderPointComponentOrder(context);
    testHatchSplinePointComponentOrder(context);
    testDxfWriteAttemptFailure(context);
    testClassicVertexXdata(context);
    testPolylineWcsExtrusionLossGuard(context);
    testPolylineVertexRoleClosure(context);
    testBlockRecordXdataRoundTrip(context);
    testClassicVertexPresenceBoundaries(context);
    testClassicVertexIdentifierRetention(context);
    testMTextColumnObjectScope(context);
    testLegacyMTextColumnXdataPreservation(context);
    testEntityMaterialHandleRemapping(context);
    testMTextOrientationPrecedence(context);
    testZeroYHatch(context);
    testR2018OuterAnnotativeDxfRefusal(context);
    testInsertChildHandleRollback(context);
    testLegacyEllipseCarrierTransfer(context);
    testTableRecordOwners(context);
    testBig5(context);
    testBig5Hkscs(context);
    testUhc(context);
    testBlockPreview(context);
    testBlockRecordXdata(context);
    testOrderedPointXdata(context);
    testXdataTextCodecs(context);
    testTypedProxyGraphicLossPolicy(context);
    testProxyGraphicsReplayProvenance(context);
    testNamedColorCodecs(context);
    testRawXdataTextBytes(context);
    testLegacyDimensionPointOrder(context);
    testDimensionDstyleRead(context);
    testHiddenZeroHeightAttrib(context);
    testZeroHeightTextFamily(context);
    testMeshRawFieldTags(context);
    testMeshDxfAllocationFailure(context);
    testLwPolylinePointComponentOrder(context);
    testTextObliqueDxfWireDegrees(context);
    testDxfBinaryGroupWidthGuard(context);
    testLwPolylineBinaryGroupWidths(context);
    testLTypeMirrorAuthority(context);
    testComplexLTypeStyleHandleRemap(context);
    testDxfTableCapacityCountBounds(context);
    testDynamicTableCapacityBasics(context);
    testLayerDxfColorPolicy(context);
    testLayerDxfGroup70Flags(context);
    testLayerDxfReadCompatibility(context);
    testDynamicTableCapacityMatrix(context);
    testDynamicTableCapacityRollback(context);
    testDimstyleSubclassWireCensus(context);
    testHeaderMetadataOrder(context);
    testDxfInsunitsPresenceWrite(context);
    testDxfHeaderWideVariableWireValues(context);
    testDxfHeaderCustomPropertyRoundTrip(context);
    testDxfInsertOmittedScaleRoundTrip(context);
    testUcsOrthographicOptions(context);
    testHeaderMetadataBoundaries(context);
    testHeaderAliasProvenance(context);
    testDimensionVariableMigration(context);
    testAdapterAcceptedDxfVersion(context);
    testDxfXdataStructureValidation(context);
    testDxfTextEncodingCodecs(context);
    testDxfTextEncodingReads(context);
    testDxfTextEncodingLifecycle(context);
    testDxfTextEncodingExportIsolation(context);
    testXdataTextWritePolicy(context);
    testXdataBinaryChunkBoundary(context);
    testRawClassEntity(context);
    testEed(context);
    testRawControls(context);
    testMaterialColorLexemes(context);
    testMaterialRawCapture(context);
    testDictionaryWithoutOwner(context);
    testNodRootOrdering(context);
    testDxfTopLevelRecordFraming(context);
    testVisualStyleRetention(context);
    testViewLiveSectionFailClosed(context);
    testViewBackgroundAndSunFailClosed(context);
    testVisualStyleTypeScope(context);
    renderingProjectionControls::run(context);
    renderingPublicationControls::run(context);
    renderingModelControls::run(context);
    visualStylePropertyControls::run(context);
    testGeoDataVersionedMappings(context);
    testLayoutGraphReadContract(context);
    testDwgViewportProjection(context);
    testViewportTypedHandleRemapping(context);
    testSortEntsPaperLayoutOwnership(context);
    testXRecordDataOrder(context);
    testXRecordXdataChannels(context);
    testXRecordCoordinateTuples(context);
    testXRecordPoint18(context);
    testTableEntryDataStorageRefusal(context);
    testLegacyTableCellBorderOverrides(context);
    testXRecordCoordinateBoundaries(context);
    testXRecordVersionedHeaderAndPayload(context);
    testLinetypeExtensionGraphRoundTrip(context);
    testCanonicalLinetypeCommonScope(context);
    testTypedDataLinkWriter(context);
    testDataLinkAdapterExport(context);
    testTypedObjectCommonGraphs(context);
    testGeneratedObjectCommonCarriers(context);
    testIncompleteLinetypeExtensionGraphRejected(context);
    testUnsafeLinetypeExtensionGraphsRejected(context);
    testMTextBackgroundFillAndDefinedHeight(context);
    testMTextDefinedHeightPresence(context);
    testMTextWithoutBackgroundFillIsUnchanged(context);
    testMTextBackgroundModesWriteOnlyTheirOwnGroups(context);
    testMTextLegacyTrueColorCompatibility(context);
    testMTextBlackBackgroundColourSurvives(context);
    testMTextRejectsAnUnsafeBackgroundColourName(context);
    if (context.failures != 0) {
        std::cerr << context.failures << " DXF fixture assertion(s) failed\n";
        return 1;
    }
    std::cout << "DXF target fixtures: PASS\n";
    return 0;
}
