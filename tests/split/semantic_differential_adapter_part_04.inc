#line 6186 "tests/semantic_differential_adapter.cpp"
int main(int argc, char** argv) {
    try {
        Options options = parseOptions(argc, argv);
        if (options.printCapabilityProfile) {
            if (argc != 2 || std::string(argv[1]) != "--capability-profile")
                throw std::runtime_error(
                    "--capability-profile must be used alone");
            emitCapabilityProfile(std::cout);
            std::cout << '\n';
            return 0;
        }
        if (options.selfTest)
            return selfTest();
        if (options.input.empty() && options.recipe.empty())
            throw std::runtime_error("--input is required");
        if (options.facade != "dxfRW" && options.facade != "dwgRW")
            throw std::runtime_error("--facade must be dxfRW or dwgRW");
        if (options.direction != "read" && options.direction != "write")
            throw std::runtime_error("--direction must be read or write");
        if (options.compatibilityProfile != "default")
            throw std::runtime_error(
                "only the cross-package default compatibility profile is supported");

        const bool writeMode = options.direction == "write";
        if (writeMode) {
            if (options.recipe.empty())
                options.recipe = options.input == "minimal-line-v1"
                    ? "minimal-line-v1" : "minimal-line-v1";
            if (options.recipe != "minimal-line-v1")
                throw std::runtime_error("only the minimal-line-v1 recipe is supported");
            if (options.output.empty())
                throw std::runtime_error("--output is required for write direction");
            if (options.originKind == "localFile")
                options.originKind = "localFromScratch";
            if (options.inputId.empty())
                options.inputId = "minimal-line-v1";
            if (options.inputPathHint.empty())
                options.inputPathHint = "local/minimal-line-v1";
            if (options.generatorDigest.empty())
                options.generatorDigest = sha256(minimalLineRecipe());
        } else {
            if (options.inputId.empty())
                options.inputId = logicalBasename(options.input);
            if (options.inputPathHint.empty())
                options.inputPathHint = logicalBasename(options.input);
        }
        if (!validPathHint(options.inputPathHint))
            throw std::runtime_error("--input-path-hint must be a normalized relative POSIX path");

        InputInfo input;
        if (writeMode) {
            if (options.input != "minimal-line-v1" && !options.input.empty()) {
                verifyMinimalLineRecipe(options.input);
                input = inspectInput(options.input);
                input.format = "recipe-json";
                input.version = "AC1024";
            } else {
                input = recipeInputInfo(options.facade);
                input.format = "recipe-json";
            }
        } else {
            input = inspectInput(options.input);
        }
        SemanticSink sink(options.facade, options.direction);
        const bool dwgFacade = options.facade == "dwgRW";
        std::string inputReadObservations = unavailableObservationEnvelope(
            "inputRead", dwgFacade && !writeMode ? "unavailable" : "notApplicable",
            dwgFacade && !writeMode ? "readerApiNotPresent" :
                (writeMode ? "writeRecipeNotDwg" : "facadeIsDxf"),
            dwgFacade && !writeMode ? input.version : "");
        std::string outputReadbackObservations = unavailableObservationEnvelope(
            "outputReadback",
            dwgFacade && writeMode ? "notRun" : "notApplicable",
            dwgFacade && writeMode ? "writeFailedBeforeReadback" :
                (writeMode ? "facadeIsDxf" : "readOnlyNoOutputReadback"),
            "");
        bool succeeded = false;
        int error = 1;
        std::string stage = "invocation";
        if (writeMode) {
            bool wrote = false;
            if (options.facade == "dxfRW") {
                dxfRW writer(options.output.c_str());
                sink.configureWrite(&writer);
                wrote = writer.write(&sink, DRW::AC1024, false);
                error = static_cast<int>(writer.getError());
            } else {
                dwgRW writer(options.output.c_str());
                sink.configureWrite(&writer);
                wrote = writer.write(&sink, DRW::AC1024, false);
                error = static_cast<int>(writer.getError());
            }
            wrote = wrote && sink.writeRecipeSucceeded();
            if (!wrote) {
                stage = "write";
                sink.addOperationFailure(error, stage, "/output", "write");
            } else {
                const InputInfo generated = inspectInput(options.output);
                if (!sink.addWriteResult(options.output, generated.digest,
                                         generated.size, generated.format,
                                         generated.version)) {
                    error = 1;
                    stage = "writeResult";
                    sink.addOperationFailure(error, stage, "/output", "write-result");
                } else if (options.facade == "dxfRW") {
                    dxfRW reader(options.output.c_str());
                    succeeded = reader.read(&sink, options.applyExtrusion);
                    error = static_cast<int>(reader.getError());
                    stage = succeeded ? "none" : "readback";
                    if (!succeeded)
                        sink.addOperationFailure(error, stage, "/output", "readback");
                } else {
                    dwgRW reader(options.output.c_str());
                    succeeded = reader.read(&sink, options.applyExtrusion);
                    error = static_cast<int>(reader.getError());
                    outputReadbackObservations = serializeDwgObservationEnvelope(
                        reader, "outputReadback", generated.version);
                    stage = succeeded ? "none" : "readback";
                    if (!succeeded)
                        sink.addOperationFailure(error, stage, "/output", "readback");
                    for (const DwgIntegrityDiagnostic& diagnostic :
                         reader.getIntegrityDiagnostics())
                        sink.addIntegrityDiagnostic(diagnostic);
                }
            }
        } else if (options.facade == "dxfRW") {
            dxfRW reader(options.input.c_str());
            succeeded = reader.read(&sink, options.applyExtrusion);
            error = static_cast<int>(reader.getError());
            stage = failureStage(error);
            if (!succeeded)
                sink.addOperationFailure(error, stage, "/input", "read");
        } else {
            dwgRW reader(options.input.c_str());
            succeeded = reader.read(&sink, options.applyExtrusion);
            error = static_cast<int>(reader.getError());
            stage = failureStage(error);
            if (!succeeded)
                sink.addOperationFailure(error, stage, "/input", "read");
            const std::vector<DwgIntegrityDiagnostic> diagnostics =
                reader.getIntegrityDiagnostics();
            for (const DwgIntegrityDiagnostic& diagnostic : diagnostics)
                sink.addIntegrityDiagnostic(diagnostic);
            inputReadObservations = serializeDwgObservationEnvelope(
                reader, "inputRead", input.version);
        }
        emitResult(std::cout, options, input, sink, succeeded, error, stage,
                   inputReadObservations, outputReadbackObservations);
        return succeeded ? 0 : 1;
    } catch (const std::exception& error) {
        std::cerr << "semantic adapter: " << error.what() << '\n';
        return 2;
    }
}
