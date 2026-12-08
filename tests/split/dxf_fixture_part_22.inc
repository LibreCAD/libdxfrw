namespace {
namespace mlineLtypeAppIdXdataControls {
bool runTemporary() {
    const auto dir=std::filesystem::temp_directory_path()/("libdxfrw-mline-ltype-appid-xdata-"
        +std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);const auto input=dir/"input.dxf",output=dir/"output.dxf";
    std::size_t profiles=0u,readbacks=0u,refusals=0u,retries=0u;
    if (!runMlineAppIdProfiles(input, output, profiles, readbacks, refusals, retries))
        return false;
    if (!runMlineBinaryXdataProfiles(input, output, profiles, readbacks, refusals, retries))
        return false;
    if (!runMlineEntityHandleProfiles(input, output, profiles, readbacks, refusals, retries))
        return false;
    if (!runMlineBlockLineProfiles(input, output, profiles, readbacks, refusals, retries))
        return false;
    if (!runMlineMixedSectionProfiles(input, output, profiles, readbacks, refusals, retries))
        return false;
    if (!runMlineGeometrySectionControls(input, output, profiles, readbacks, refusals, retries))
        return false;
    std::error_code error;std::filesystem::remove_all(dir,error);
    std::cout<<"MLINE LTYPE APPID/XDATA profiles="<<profiles<<"; readbacks="<<readbacks
        <<"; refusals="<<refusals<<"; retries="<<retries<<'\n';
    return profiles==452u&&readbacks==1038u&&refusals==586u&&retries==586u;
}
}
}
