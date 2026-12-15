namespace {
struct MaterialRawCaptureExpectations {
    std::vector<int> expectedCodes;
    std::vector<std::int32_t> expectedColorMethods;
    std::vector<double> expectedColorFactors;
    std::vector<std::uint32_t> expectedColors;
    std::vector<double> expectedSpecularGlossValues;
    std::vector<double> expectedSpecularMapBlendFactors;
    std::vector<double> expectedReflectionMapBlendFactors;
    std::vector<double> expectedOpacityPercents;
    std::vector<double> expectedOpacityMapBlendFactors;
    std::vector<double> expectedBumpMapBlendFactors;
    std::vector<double> expectedRefractionIndices;
    std::vector<double> expectedRefractionMapBlendFactors;
    std::vector<double> expectedPhysicalScales;
    std::vector<std::int32_t> expectedSpecularMapSources;
    std::vector<std::int32_t> expectedSpecularMapProjections;
    std::vector<std::int32_t> expectedSpecularMapTilings;
    std::vector<std::int32_t> expectedSpecularMapAutoTransforms;
    std::vector<std::string> expectedSpecularMapFileNames;
    std::vector<std::string> expectedReflectionMapFileNames;
    std::vector<std::string> expectedOpacityMapFileNames;
    std::vector<std::string> expectedBumpMapFileNames;
    std::vector<std::string> expectedRefractionMapFileNames;
    std::vector<std::string> expectedNormalMapFileNames;
    std::vector<std::int32_t> expectedMapSources;
    std::vector<std::int32_t> expectedMapProjections;
    std::vector<std::int32_t> expectedMapTilings;
    std::vector<std::int32_t> expectedMapAutoTransforms;
    std::vector<double> expectedMapperValues;
    std::vector<double> expectedDiffuseMapperValues;
    std::vector<double> expectedSpecularMapperValues;
    std::vector<double> expectedReflectionMapperValues;
    std::vector<double> expectedOpacityMapperValues;
    std::vector<double> expectedBumpMapperValues;
    std::vector<double> expectedRefractionMapperValues;
    std::vector<double> expectedNormalMapperValues;
    std::vector<std::string> expectedMapNames;

    MaterialRawCaptureExpectations() {
        expectedCodes = {
            5, 330, 100, 1, 2, 70, 40, 90, 71, 41, 91,
            42, 72, 3, 73, 74, 75};
        expectedCodes.insert(expectedCodes.end(), 16, 43);
        expectedCodes.insert(expectedCodes.end(), {44, 76, 45, 92});
        expectedCodes.insert(expectedCodes.end(), {46, 77, 4, 78, 79, 170});
        expectedCodes.insert(expectedCodes.end(), 16, 47);
        expectedCodes.insert(expectedCodes.end(), {48, 171, 6, 172, 173, 174});
        expectedCodes.insert(expectedCodes.end(), 16, 49);
        expectedCodes.insert(expectedCodes.end(), {140, 141, 175, 7, 176, 177, 178});
        expectedCodes.insert(expectedCodes.end(), 16, 142);
        expectedCodes.insert(expectedCodes.end(), {143, 179, 8, 270, 271, 272});
        expectedCodes.insert(expectedCodes.end(), 16, 144);
        expectedCodes.insert(expectedCodes.end(), {145, 146, 273, 9, 274, 275, 276});
        expectedCodes.insert(expectedCodes.end(), 16, 147);
        expectedCodes.insert(expectedCodes.end(),
                             {460, 461, 462, 463, 290, 464, 270, 271, 465,
                              273, 42, 72, 3, 73, 74, 75});
        expectedCodes.insert(expectedCodes.end(), 16, 43);
        expectedColorMethods = {1, 1, 1};
        expectedColorFactors = {0.8, 0.6, 0.8};
        expectedColors = {0xFFFFFFFFu, 0x80000001u, 0xFEDCBA98u};
        expectedSpecularGlossValues = {0.65};
        expectedSpecularMapBlendFactors = {0.45};
        expectedReflectionMapBlendFactors = {0.35};
        expectedOpacityPercents = {0.7};
        expectedOpacityMapBlendFactors = {0.4};
        expectedBumpMapBlendFactors = {0.5};
        expectedRefractionIndices = {1.33};
        expectedRefractionMapBlendFactors = {0.45};
        expectedPhysicalScales = {0.6, 0.7, 0.8, 0.9};
        expectedSpecularMapSources = {1};
        expectedSpecularMapProjections = {3};
        expectedSpecularMapTilings = {2};
        expectedSpecularMapAutoTransforms = {6};
        expectedSpecularMapFileNames = {"specular-map.hdr"};
        expectedReflectionMapFileNames = {"reflection-map.exr"};
        expectedOpacityMapFileNames = {"opacity-map.png"};
        expectedBumpMapFileNames = {"bump-map.png"};
        expectedRefractionMapFileNames = {"refraction-map.exr"};
        expectedNormalMapFileNames = {"normal-map.png"};
        expectedMapSources = {1, 0};
        expectedMapProjections = {2, 4};
        expectedMapTilings = {3, 2};
        expectedMapAutoTransforms = {3, 4};
        for (int index = 0; index < 16; ++index)
            expectedMapperValues.push_back(100.0 + index);
        for (int index = 0; index < 16; ++index)
            expectedMapperValues.push_back(200.0 + index);
        expectedDiffuseMapperValues.assign(expectedMapperValues.begin(),
                                           expectedMapperValues.begin() + 16);
        for (int index = 0; index < 16; ++index)
            expectedSpecularMapperValues.push_back(300.0 + index);
        for (int index = 0; index < 16; ++index)
            expectedReflectionMapperValues.push_back(500.0 + index);
        for (int index = 0; index < 16; ++index)
            expectedOpacityMapperValues.push_back(700.0 + index);
        for (int index = 0; index < 16; ++index)
            expectedBumpMapperValues.push_back(900.0 + index);
        for (int index = 0; index < 16; ++index)
            expectedRefractionMapperValues.push_back(1100.0 + index);
        for (int index = 0; index < 16; ++index)
            expectedNormalMapperValues.push_back(200.0 + index);
        expectedMapNames = {"diffuse-map.png", "normal-map.png"};
    }
};

struct MaterialRawCaptureState {
    bool binary{false};
    std::string encoding;
    std::filesystem::path path;
    dx_iface importer;
    dx_data data;
    bool imported{false};
};

void runMaterialRawCaptureInputProfiles(
    TestContext& t, MaterialRawCaptureState& state,
    const MaterialRawCaptureExpectations& expected);
void runMaterialRawCaptureFieldProfiles(
    TestContext& t, MaterialRawCaptureState& state,
    const MaterialRawCaptureExpectations& expected);
void runMaterialRawCaptureGraphProfiles(
    TestContext& t, MaterialRawCaptureState& state,
    const MaterialRawCaptureExpectations& expected);
void runTypedMaterialWriterProfiles(
    TestContext& t, const std::filesystem::path& directory);

void testMaterialRawCapture(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-material-raw-capture-" + std::to_string(nonce));
    std::error_code error;
    if (!std::filesystem::create_directory(directory, error) || error) {
        t.expect(false, "temporary MATERIAL capture directory is available");
        return;
    }
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code error;
            std::filesystem::remove_all(path, error);
        }
    } cleanup{directory};

    const MaterialRawCaptureExpectations expected;
    for (const bool binary : {false, true}) {
        MaterialRawCaptureState state;
        state.binary = binary;
        state.encoding = binary ? "binary" : "ascii";
        state.path = directory / (state.encoding + ".dxf");
        runMaterialRawCaptureInputProfiles(t, state, expected);
        runMaterialRawCaptureFieldProfiles(t, state, expected);
        runMaterialRawCaptureGraphProfiles(t, state, expected);
    }
    runTypedMaterialWriterProfiles(t, directory);
}
}
