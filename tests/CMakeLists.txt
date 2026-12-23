# Sample-backed DWG reader smoke tests for libdxfrw.
#
# These tests call the reader directly so successful parsing is not conflated
# with the CLI's intentionally stricter complete-export admission. DXF writer
# behavior and strict conversion refusal are tested in their own lanes.
#
# Sample files live in tests/samples/<AC_VERSION>/. A test is registered
# for every .dwg under each version directory at configure time. Drop a
# new .dwg in to register a new test on next CMake reconfigure.
#
# The harness verifies:
#   1. The sample's first 6 bytes literally match its declared AC version.
#   2. DWG import succeeds with no entity/object parse failures.
#
# Test labels: "dwg_read", the AC version (AC1021 / AC1024 / ...), and
# "sample". This lane makes no DXF export or semantic-completeness claim.
#
# Run:
#   cd build && ctest -L dwg_read --output-on-failure
#   cd build && ctest -L AC1024 --output-on-failure
#   cd build && ctest -R '^dwg_read_' --output-on-failure

# The AC1018 candidate codecs and source verifiers are private to the
# converter and regression tests; keep their objects out of the library.
add_library(libdxfrw_test_support STATIC support/dwg_source_verifiers.cpp)
target_compile_features(libdxfrw_test_support PRIVATE cxx_std_17)
target_compile_options(libdxfrw_test_support PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_test_support PUBLIC
    ${PROJECT_SOURCE_DIR}/dwg2dxf
    )
target_include_directories(libdxfrw_test_support PRIVATE
    ${PROJECT_SOURCE_DIR}/src
    ${PROJECT_SOURCE_DIR}/src/intern
    ${PROJECT_SOURCE_DIR}/tests)
target_link_libraries(libdxfrw_test_support PRIVATE
    libdxfrw_dwg2dxf_candidate_support)
link_libraries(libdxfrw_test_support)

add_executable(libdxfrw_layout_associations_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/layout_associations_tests.cpp)
target_compile_features(libdxfrw_layout_associations_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_layout_associations_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_layout_associations_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf ${CMAKE_SOURCE_DIR}/src)
libdxfrw_add_test(NAME libdxfrw_layout_associations
    COMMAND libdxfrw_layout_associations_tests
    LABELS "fast;dwg;dxf;layout;graph;transaction"
    TIMEOUT 30)


add_executable(libdxfrw_raster_legacy_owner_wire_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/raster_legacy_owner_wire_tests.cpp)
target_compile_features(libdxfrw_raster_legacy_owner_wire_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_raster_legacy_owner_wire_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_raster_legacy_owner_wire_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/dwg2dxf)
target_link_libraries(libdxfrw_raster_legacy_owner_wire_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_raster_legacy_owner_wire
    COMMAND libdxfrw_raster_legacy_owner_wire_tests
    LABELS "fast;dwg;raster;AC1012;AC1014;AC1015;transaction"
    TIMEOUT 30)


add_executable(libdxfrw_table_legacy_prefix_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/table_legacy_prefix_tests.cpp)
target_compile_features(libdxfrw_table_legacy_prefix_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_table_legacy_prefix_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_table_legacy_prefix_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_table_legacy_prefix_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_table_legacy_prefix
    COMMAND libdxfrw_table_legacy_prefix_tests
    LABELS "security;fast;dwg;table;AC1012;AC1014;generated;truncation;retry;transaction"
    TIMEOUT 30)


add_executable(libdxfrw_legacy_layout_handle_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/legacy_layout_handle_tests.cpp)
target_compile_features(libdxfrw_legacy_layout_handle_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_legacy_layout_handle_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_legacy_layout_handle_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/dwg2dxf)
target_link_libraries(libdxfrw_legacy_layout_handle_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_legacy_layout_handles
    COMMAND libdxfrw_legacy_layout_handle_tests
    LABELS "fast;dwg;layout;AC1012;AC1014;transaction"
    TIMEOUT 30)


add_executable(libdxfrw_block_record_relative_handle_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/block_record_relative_handle_tests.cpp)
target_compile_features(libdxfrw_block_record_relative_handle_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_block_record_relative_handle_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_block_record_relative_handle_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/dwg2dxf)
target_link_libraries(libdxfrw_block_record_relative_handle_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_block_record_relative_handles
    COMMAND libdxfrw_block_record_relative_handle_tests
    LABELS "fast;dwg;blocks;handles;transaction"
    TIMEOUT 30)


# Optional external qualification for AC1015 SAT-v1 modeler carriers. Neither
# the DWG nor independent reference DXF is vendored; callers provide paths to
# their local evidence. The generated input/output copies remain in build/.
function(libdxfrw_require_test_cli control)
    if(NOT TARGET dwg2dxf)
        message(FATAL_ERROR
            "${control} requires LIBDXFRW_BUILD_DWG2DXF=ON")
    endif()
endfunction()

add_executable(libdxfrw_batch_output_names_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dx_batch_output_names_tests.cpp
    ${CMAKE_SOURCE_DIR}/dwg2dxf/dx_batch_output_names.cpp)
target_compile_features(libdxfrw_batch_output_names_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_batch_output_names_tests
    PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_batch_output_names_tests
    PRIVATE ${CMAKE_SOURCE_DIR}/dwg2dxf)
libdxfrw_add_test(NAME libdxfrw_batch_output_names
    COMMAND libdxfrw_batch_output_names_tests
    LABELS "fast;cli;filesystem"
    TIMEOUT 30)


option(LIBDXFRW_ENABLE_EXTERNAL_SAT_V1_CLI_CONTROL
    "Enable external AC1015 SAT-v1 dwg2dxf comparison" OFF)
set(LIBDXFRW_SAT_V1_DWG "" CACHE FILEPATH
    "External AC1015 DWG with a qualified SAT-v1 3DSOLID carrier")
set(LIBDXFRW_SAT_V1_REFERENCE_DXF "" CACHE FILEPATH
    "Independent DXF export of the same AC1015 SAT-v1 DWG")
if(LIBDXFRW_ENABLE_EXTERNAL_SAT_V1_CLI_CONTROL)
    libdxfrw_require_test_cli(LIBDXFRW_ENABLE_EXTERNAL_SAT_V1_CLI_CONTROL)
    foreach(_sat_v1_input IN ITEMS
            LIBDXFRW_SAT_V1_DWG LIBDXFRW_SAT_V1_REFERENCE_DXF)
        if(NOT EXISTS "${${_sat_v1_input}}")
            message(FATAL_ERROR
                "Set ${_sat_v1_input} to an existing external evidence file")
        endif()
    endforeach()
    add_executable(libdxfrw_modeler_sat_dxf_compare
        ${CMAKE_CURRENT_SOURCE_DIR}/modeler_sat_dxf_compare.cpp)
    target_compile_features(libdxfrw_modeler_sat_dxf_compare PRIVATE cxx_std_17)
    target_compile_options(libdxfrw_modeler_sat_dxf_compare
        PRIVATE ${LIBDXFRW_WARNING_FLAGS})
libdxfrw_add_test(NAME dwg2dxf_freecad_external_sat_v1_cli
    COMMAND ${CMAKE_COMMAND} -DDWG2DXF=$<TARGET_FILE:dwg2dxf> -DSAMPLE=${LIBDXFRW_SAT_V1_DWG} -DREFERENCE_DXF=${LIBDXFRW_SAT_V1_REFERENCE_DXF} -DCOMPARATOR=$<TARGET_FILE:libdxfrw_modeler_sat_dxf_compare> -DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/run_freecad_sat_v1_external_cli_test.cmake.in
    LABELS "freecad;cli;external;integration"
    TIMEOUT 120)

endif()

# Explicit legacy-applied CIRCLE/ARC recovery is opt-in and leaves legacy
# reader/writer and public entity layouts unchanged.
add_executable(libdxfrw_dxf_legacy_extrusion_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dxf_legacy_extrusion_conversion_tests.cpp)
target_compile_features(libdxfrw_dxf_legacy_extrusion_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dxf_legacy_extrusion_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dxf_legacy_extrusion_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dxf_legacy_extrusion_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dxf_legacy_extrusion
    COMMAND libdxfrw_dxf_legacy_extrusion_tests
    LABELS "dxf;fast;extrusion"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_ac1024_layer_source_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1024_layer_source_tests.cpp)
target_compile_features(libdxfrw_dwg_ac1024_layer_source_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_ac1024_layer_source_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_ac1024_layer_source_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(libdxfrw_dwg_ac1024_layer_source_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_ac1024_layer_source_receipt
    COMMAND libdxfrw_dwg_ac1024_layer_source_tests ${CMAKE_CURRENT_BINARY_DIR}/ac1024-layer-source-scratch
    LABELS "fast;dwg;layer;generated;source"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_ac1024_plotstyle_wire_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1024_plotstyle_wire_tests.cpp)
target_compile_features(libdxfrw_dwg_ac1024_plotstyle_wire_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_ac1024_plotstyle_wire_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_ac1024_plotstyle_wire_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_ac1024_plotstyle_wire_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_ac1024_plotstyle_wire
    COMMAND libdxfrw_dwg_ac1024_plotstyle_wire_tests
    LABELS "fast;dwg;plotstyle;generated;source"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_ac1024_material_wire_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1024_material_wire_tests.cpp)
target_compile_features(libdxfrw_dwg_ac1024_material_wire_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_ac1024_material_wire_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_ac1024_material_wire_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_ac1024_material_wire_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_ac1024_material_wire
    COMMAND libdxfrw_dwg_ac1024_material_wire_tests
    LABELS "fast;dwg;material;generated;source"
    TIMEOUT 30)


# Plotstyle root collision checks preserve the caller's spelling and avoid
# changing admission rules for unrelated dictionary keys.
add_executable(libdxfrw_dwg_plotstyle_nod_admission_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_plotstyle_nod_admission_tests.cpp)
target_compile_features(libdxfrw_dwg_plotstyle_nod_admission_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_plotstyle_nod_admission_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_plotstyle_nod_admission_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_plotstyle_nod_admission_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_plotstyle_nod_admission
    COMMAND libdxfrw_dwg_plotstyle_nod_admission_tests
    LABELS "dwg;fast;plotstyle"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_default_plotstyle_optin_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_default_plotstyle_optin_tests.cpp)
target_compile_features(libdxfrw_dwg_default_plotstyle_optin_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_default_plotstyle_optin_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_default_plotstyle_optin_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_default_plotstyle_optin_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_default_plotstyle_optin
    COMMAND libdxfrw_dwg_default_plotstyle_optin_tests
    LABELS "dwg;fast;plotstyle"
    TIMEOUT 30)


# AC1024 default MATERIAL source-profile constructor and following handles.
add_executable(libdxfrw_dwg_ac1024_default_material_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1024_default_material_tests.cpp)
target_compile_features(libdxfrw_dwg_ac1024_default_material_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_ac1024_default_material_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_ac1024_default_material_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_ac1024_default_material_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_ac1024_default_material
    COMMAND libdxfrw_dwg_ac1024_default_material_tests
    LABELS "dwg;fast;material"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_default_material_optin_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_default_material_optin_tests.cpp)
target_compile_features(libdxfrw_dwg_default_material_optin_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_default_material_optin_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_default_material_optin_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_default_material_optin_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_default_material_optin
    COMMAND libdxfrw_dwg_default_material_optin_tests
    LABELS "dwg;fast;material"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_ac1027_material_dictionary_wire_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1027_material_dictionary_wire_tests.cpp)
target_compile_features(libdxfrw_dwg_ac1027_material_dictionary_wire_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_ac1027_material_dictionary_wire_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_ac1027_material_dictionary_wire_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_ac1027_material_dictionary_wire_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_ac1027_material_dictionary_wire
    COMMAND libdxfrw_dwg_ac1027_material_dictionary_wire_tests
    LABELS "dwg;fast;material;AC1027;generated"
    TIMEOUT 10)


add_executable(libdxfrw_dwg_modern_header_defaults_tests ${CMAKE_CURRENT_SOURCE_DIR}/dwg_modern_header_default_tests.cpp)
target_compile_features(libdxfrw_dwg_modern_header_defaults_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_modern_header_defaults_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_modern_header_defaults_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_modern_header_defaults_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_modern_header_defaults
    COMMAND libdxfrw_dwg_modern_header_defaults_tests
    LABELS "dwg;fast;header;AC1027;AC1032"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_polyline_1018_1024_membership_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_polyline_1018_1024_membership_tests.cpp)
target_compile_features(libdxfrw_dwg_polyline_1018_1024_membership_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_polyline_1018_1024_membership_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_polyline_1018_1024_membership_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_polyline_1018_1024_membership_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_polyline_1018_1024_membership
    COMMAND libdxfrw_dwg_polyline_1018_1024_membership_tests
    LABELS "dwg;fast;polyline;transaction;AC1018;AC1024"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_polyline_cross_scope_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_polyline_cross_scope_tests.cpp)
target_compile_features(libdxfrw_dwg_polyline_cross_scope_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_polyline_cross_scope_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_polyline_cross_scope_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_polyline_cross_scope_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_polyline_cross_scope
    COMMAND libdxfrw_dwg_polyline_cross_scope_tests
    LABELS "dwg;fast;polyline;transaction;AC1018;AC1024"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_polyline_cross_scope_group_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_polyline_cross_scope_group_tests.cpp)
target_compile_features(libdxfrw_dwg_polyline_cross_scope_group_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_polyline_cross_scope_group_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_polyline_cross_scope_group_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_polyline_cross_scope_group_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_polyline_cross_scope_group
    COMMAND libdxfrw_dwg_polyline_cross_scope_group_tests
    LABELS "dwg;fast;polyline;transaction;AC1018;AC1024"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_ac1021_solid_trace_footer_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1021_solid_trace_footer_tests.cpp)
target_compile_features(libdxfrw_dwg_ac1021_solid_trace_footer_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_ac1021_solid_trace_footer_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_ac1021_solid_trace_footer_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_ac1021_solid_trace_footer_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_ac1021_solid_trace_footer
    COMMAND libdxfrw_dwg_ac1021_solid_trace_footer_tests
    LABELS "dwg;fast;AC1021;transaction"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_circle_arc_positive_radius_reader_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_circle_arc_positive_radius_reader_tests.cpp)
target_compile_features(libdxfrw_dwg_circle_arc_positive_radius_reader_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_circle_arc_positive_radius_reader_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_circle_arc_positive_radius_reader_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_circle_arc_positive_radius_reader_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_circle_arc_positive_radius_reader
    COMMAND libdxfrw_dwg_circle_arc_positive_radius_reader_tests
    LABELS "dwg;fast;reader;circle;arc;AC1021;retry"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_ac1021_circle_arc_truncation
    COMMAND libdxfrw_dwg_circle_arc_positive_radius_reader_tests --security-truncation
    LABELS "security;dwg;generated;truncation;retry"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_ac1021_arc_end_angle_truncation
    COMMAND libdxfrw_dwg_circle_arc_positive_radius_reader_tests --security-end-angle-truncation
    LABELS "security;dwg;AC1021;generated;truncation;arc;retry"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_basic_geometry_wire_layout_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_basic_geometry_wire_layout_tests.cpp)
target_compile_features(libdxfrw_dwg_basic_geometry_wire_layout_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_basic_geometry_wire_layout_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_basic_geometry_wire_layout_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_basic_geometry_wire_layout_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_line_wire_layout
    COMMAND libdxfrw_dwg_basic_geometry_wire_layout_tests line
    LABELS "dwg;fast;generated;line;wire-readback;retry"
    TIMEOUT 30)
libdxfrw_add_test(NAME libdxfrw_dwg_point_wire_layout
    COMMAND libdxfrw_dwg_basic_geometry_wire_layout_tests point
    LABELS "dwg;fast;generated;point;wire-readback;retry"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_dwg_circle_wire_layout
    COMMAND libdxfrw_dwg_basic_geometry_wire_layout_tests circle
    LABELS "dwg;fast;generated;circle;wire-readback;retry"
    TIMEOUT 30)
libdxfrw_add_test(NAME libdxfrw_dwg_arc_wire_layout
    COMMAND libdxfrw_dwg_basic_geometry_wire_layout_tests arc
    LABELS "dwg;fast;generated;arc;wire-readback;retry"
    TIMEOUT 30)

add_executable(libdxfrw_dwg_basic_geometry_witness
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_basic_geometry_witness.cpp)
target_compile_features(libdxfrw_dwg_basic_geometry_witness PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_basic_geometry_witness PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_basic_geometry_witness PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_basic_geometry_witness PRIVATE dxfrw)

add_executable(libdxfrw_dwg_basic_geometry_writer
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_basic_geometry_writer.cpp)
target_compile_features(libdxfrw_dwg_basic_geometry_writer PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_basic_geometry_writer PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_basic_geometry_writer PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_basic_geometry_writer PRIVATE dxfrw)
add_executable(libdxfrw_header_dimension_flags_witness
    ${CMAKE_CURRENT_SOURCE_DIR}/header_dimension_flags_witness.cpp)
target_compile_features(libdxfrw_header_dimension_flags_witness PRIVATE cxx_std_17)
target_compile_options(libdxfrw_header_dimension_flags_witness PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_header_dimension_flags_witness PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_header_dimension_flags_witness PRIVATE dxfrw)

add_executable(libdxfrw_header_dimension_layout_witness
    ${CMAKE_CURRENT_SOURCE_DIR}/header_dimension_flags_witness.cpp)
target_compile_features(libdxfrw_header_dimension_layout_witness PRIVATE cxx_std_17)
target_compile_definitions(libdxfrw_header_dimension_layout_witness PRIVATE LIBDXFRW_HEADER_DIMENSION_LAYOUT)
target_compile_options(libdxfrw_header_dimension_layout_witness PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_header_dimension_layout_witness PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_header_dimension_layout_witness PRIVATE dxfrw)

add_executable(libdxfrw_dwg_header_modern_dimension_witness
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_header_modern_dimension_witness.cpp)
target_compile_features(libdxfrw_dwg_header_modern_dimension_witness PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_header_modern_dimension_witness PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_header_modern_dimension_witness PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_header_modern_dimension_witness PRIVATE dxfrw)

add_executable(libdxfrw_header_orthographic_ucs_witness
    ${CMAKE_CURRENT_SOURCE_DIR}/header_orthographic_ucs_witness.cpp)
target_compile_features(libdxfrw_header_orthographic_ucs_witness PRIVATE cxx_std_17)
target_compile_options(libdxfrw_header_orthographic_ucs_witness PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_header_orthographic_ucs_witness PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_header_orthographic_ucs_witness PRIVATE dxfrw)

add_executable(libdxfrw_line_profile_witness
    ${CMAKE_CURRENT_SOURCE_DIR}/line_profile_witness.cpp)
target_compile_features(libdxfrw_line_profile_witness PRIVATE cxx_std_17)
target_compile_options(libdxfrw_line_profile_witness PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_line_profile_witness PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_line_profile_witness PRIVATE dxfrw)

add_executable(libdxfrw_linear_dimension_profile_witness
    ${CMAKE_CURRENT_SOURCE_DIR}/linear_dimension_profile_witness.cpp)
target_compile_features(libdxfrw_linear_dimension_profile_witness PRIVATE cxx_std_17)
target_compile_options(libdxfrw_linear_dimension_profile_witness PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_linear_dimension_profile_witness PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_linear_dimension_profile_witness PRIVATE dxfrw)

find_program(LIBDXFRW_BASIC_GEOMETRY_DWGREAD NAMES dwgread)
set(mleader_tail_reader_args)
if(LIBDXFRW_BASIC_GEOMETRY_DWGREAD)
    list(APPEND mleader_tail_reader_args --dwgread ${LIBDXFRW_BASIC_GEOMETRY_DWGREAD})
endif()
libdxfrw_add_test(NAME libdxfrw_dwg_mleader_tail_layout
    COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
        ${CMAKE_CURRENT_SOURCE_DIR}/dwg_dimension_native_oracle.py
        --generated-only --codec $<TARGET_FILE:libdxfrw_linear_dimension_profile_witness>
        ${mleader_tail_reader_args}
    LABELS "dwg;mleader;generated;wire;fast" TIMEOUT 120)
set(LIBDXFRW_ACADSHARP_DIMENSION_CORPUS "" CACHE PATH
    "ACadSharp samples directory for pinned dimension read qualification")
if(LIBDXFRW_ACADSHARP_DIMENSION_CORPUS)
    if(NOT LIBDXFRW_BASIC_GEOMETRY_DWGREAD)
        message(FATAL_ERROR "Dimension corpus qualification requires dwgread")
    endif()
    libdxfrw_add_test(NAME libdxfrw_dwg_dimension_native_corpus
        COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/dwg_dimension_native_oracle.py
            --corpus ${LIBDXFRW_ACADSHARP_DIMENSION_CORPUS}
            --codec $<TARGET_FILE:libdxfrw_linear_dimension_profile_witness>
            --dwgread ${LIBDXFRW_BASIC_GEOMETRY_DWGREAD}
        LABELS "dwg;dimension;independent;native-corpus" TIMEOUT 300)
endif()

add_executable(libdxfrw_dimension_wire_profile_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dimension_wire_profile_tests.cpp)
target_compile_features(libdxfrw_dimension_wire_profile_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dimension_wire_profile_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dimension_wire_profile_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dimension_wire_profile_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dimension_wire_profile
    COMMAND libdxfrw_dimension_wire_profile_tests
    LABELS "dwg;dimension;wire;fast" TIMEOUT 30)

add_executable(libdxfrw_leader_profile_witness
    ${CMAKE_CURRENT_SOURCE_DIR}/leader_profile_witness.cpp)
target_compile_features(libdxfrw_leader_profile_witness PRIVATE cxx_std_17)
target_compile_options(libdxfrw_leader_profile_witness PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_leader_profile_witness PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_leader_profile_witness PRIVATE dxfrw)

add_executable(libdxfrw_tolerance_profile_witness
    ${CMAKE_CURRENT_SOURCE_DIR}/tolerance_profile_witness.cpp)
target_compile_features(libdxfrw_tolerance_profile_witness PRIVATE cxx_std_17)
target_compile_options(libdxfrw_tolerance_profile_witness PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_tolerance_profile_witness PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_tolerance_profile_witness PRIVATE dxfrw)

add_executable(libdxfrw_round_geometry_profile_witness
    ${CMAKE_CURRENT_SOURCE_DIR}/round_geometry_profile_witness.cpp)
target_compile_features(libdxfrw_round_geometry_profile_witness PRIVATE cxx_std_17)
target_compile_options(libdxfrw_round_geometry_profile_witness PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_round_geometry_profile_witness PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_round_geometry_profile_witness PRIVATE dxfrw)

add_executable(libdxfrw_insert_profile_witness
    ${CMAKE_CURRENT_SOURCE_DIR}/insert_profile_witness.cpp)
target_compile_features(libdxfrw_insert_profile_witness PRIVATE cxx_std_17)
target_compile_options(libdxfrw_insert_profile_witness PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_insert_profile_witness PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_insert_profile_witness PRIVATE dxfrw)

add_executable(libdxfrw_attdef_profile_witness
    ${CMAKE_CURRENT_SOURCE_DIR}/attdef_profile_witness.cpp)
target_compile_features(libdxfrw_attdef_profile_witness PRIVATE cxx_std_17)
target_compile_options(libdxfrw_attdef_profile_witness PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_attdef_profile_witness PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_attdef_profile_witness PRIVATE dxfrw)

add_executable(libdxfrw_attributed_insert_profile_witness
    ${CMAKE_CURRENT_SOURCE_DIR}/attributed_insert_profile_witness.cpp)
target_compile_features(libdxfrw_attributed_insert_profile_witness PRIVATE cxx_std_17)
target_compile_options(libdxfrw_attributed_insert_profile_witness PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_attributed_insert_profile_witness PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_attributed_insert_profile_witness PRIVATE dxfrw)

add_executable(libdxfrw_spline_profile_witness
    ${CMAKE_CURRENT_SOURCE_DIR}/spline_profile_witness.cpp)
target_compile_features(libdxfrw_spline_profile_witness PRIVATE cxx_std_17)
target_compile_options(libdxfrw_spline_profile_witness PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_spline_profile_witness PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_spline_profile_witness PRIVATE dxfrw)

add_executable(libdxfrw_polyline_profile_witness
    ${CMAKE_CURRENT_SOURCE_DIR}/polyline_profile_witness.cpp)
target_compile_features(libdxfrw_polyline_profile_witness PRIVATE cxx_std_17)
target_compile_options(libdxfrw_polyline_profile_witness PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_polyline_profile_witness PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_polyline_profile_witness PRIVATE dxfrw)

add_executable(libdxfrw_lwpolyline_profile_witness
    ${CMAKE_CURRENT_SOURCE_DIR}/lwpolyline_profile_witness.cpp)
target_compile_features(libdxfrw_lwpolyline_profile_witness PRIVATE cxx_std_17)
target_compile_options(libdxfrw_lwpolyline_profile_witness PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_lwpolyline_profile_witness PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_lwpolyline_profile_witness PRIVATE dxfrw)

if(LIBDXFRW_ACADSHARP_DIMENSION_CORPUS)
    libdxfrw_add_test(NAME libdxfrw_dwg_lwpolyline_native_corpus
        COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/dwg_lwpolyline_native_oracle.py
            --corpus ${LIBDXFRW_ACADSHARP_DIMENSION_CORPUS}
            --codec $<TARGET_FILE:libdxfrw_lwpolyline_profile_witness>
            --dwgread ${LIBDXFRW_BASIC_GEOMETRY_DWGREAD}
        LABELS "dwg;lwpolyline;independent;native-corpus" TIMEOUT 300)
endif()

add_executable(libdxfrw_text_profile_witness
    ${CMAKE_CURRENT_SOURCE_DIR}/text_profile_witness.cpp)
target_compile_features(libdxfrw_text_profile_witness PRIVATE cxx_std_17)
target_compile_options(libdxfrw_text_profile_witness PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_text_profile_witness PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_text_profile_witness PRIVATE dxfrw)

add_executable(libdxfrw_mtext_profile_witness
    ${CMAKE_CURRENT_SOURCE_DIR}/mtext_profile_witness.cpp)
target_compile_features(libdxfrw_mtext_profile_witness PRIVATE cxx_std_17)
target_compile_options(libdxfrw_mtext_profile_witness PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_mtext_profile_witness PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_mtext_profile_witness PRIVATE dxfrw)

add_executable(libdxfrw_additional_geometry_profile_witness
    ${CMAKE_CURRENT_SOURCE_DIR}/additional_geometry_profile_witness.cpp)
target_compile_features(libdxfrw_additional_geometry_profile_witness PRIVATE cxx_std_17)
target_compile_options(libdxfrw_additional_geometry_profile_witness PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_additional_geometry_profile_witness PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_additional_geometry_profile_witness PRIVATE dxfrw)

add_executable(libdxfrw_header_scales_witness
    ${CMAKE_CURRENT_SOURCE_DIR}/header_scales_witness.cpp)
target_compile_features(libdxfrw_header_scales_witness PRIVATE cxx_std_17)
target_compile_options(libdxfrw_header_scales_witness PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_header_scales_witness PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_header_scales_witness PRIVATE dxfrw)
set(_basic_geometry_oracle)
if(LIBDXFRW_BASIC_GEOMETRY_DWGREAD)
    list(APPEND _basic_geometry_oracle --dwgread ${LIBDXFRW_BASIC_GEOMETRY_DWGREAD})
endif()
libdxfrw_add_test(NAME libdxfrw_dwg_basic_geometry_file_roundtrip
    COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
        ${CMAKE_CURRENT_SOURCE_DIR}/dwg_basic_geometry_writer.py
        --writer $<TARGET_FILE:libdxfrw_dwg_basic_geometry_writer>
        --reader $<TARGET_FILE:libdxfrw_dwg_basic_geometry_witness>
        ${_basic_geometry_oracle}
    LABELS "dwg;basic-geometry;generated;independent-output"
    TIMEOUT 60)

option(LIBDXFRW_ENABLE_ODA_BASIC_GEOMETRY
    "Check generated basic geometry with ODA File Converter and LibreDWG" OFF)
if(LIBDXFRW_ENABLE_ODA_BASIC_GEOMETRY)
    find_program(LIBDXFRW_BASIC_GEOMETRY_ODA NAMES ODAFileConverter)
    if(NOT LIBDXFRW_BASIC_GEOMETRY_ODA OR NOT LIBDXFRW_BASIC_GEOMETRY_DWGREAD)
        message(FATAL_ERROR "Native basic geometry control requires ODAFileConverter and dwgread")
    endif()
    libdxfrw_add_test(NAME libdxfrw_dwg_basic_geometry_oda
        COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/dwg_basic_geometry_native.py
            --writer $<TARGET_FILE:libdxfrw_dwg_basic_geometry_writer>
            --dwgread ${LIBDXFRW_BASIC_GEOMETRY_DWGREAD}
            --oda-converter ${LIBDXFRW_BASIC_GEOMETRY_ODA}
        LABELS "dwg;basic-geometry;native;independent-output"
        TIMEOUT 300)
    foreach(kind linear aligned radial diametric angular angular3p ordinate)
        libdxfrw_add_test(NAME libdxfrw_dwg_${kind}_dimension_profile_oda
            COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
                ${CMAKE_CURRENT_SOURCE_DIR}/linear_dimension_profile_oracle.py --kind ${kind}
                --codec $<TARGET_FILE:libdxfrw_linear_dimension_profile_witness>
                --dwgread ${LIBDXFRW_BASIC_GEOMETRY_DWGREAD}
                --oda ${LIBDXFRW_BASIC_GEOMETRY_ODA}
            LABELS "dwg;dimension;independent;native" TIMEOUT 300)
    endforeach()
    libdxfrw_add_test(NAME libdxfrw_dwg_leader_profile_oda
        COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/leader_profile_oracle.py
            --codec $<TARGET_FILE:libdxfrw_leader_profile_witness>
            --dwgread ${LIBDXFRW_BASIC_GEOMETRY_DWGREAD}
            --oda ${LIBDXFRW_BASIC_GEOMETRY_ODA}
        LABELS "dwg;leader;independent;native" TIMEOUT 300)
    libdxfrw_add_test(NAME libdxfrw_dwg_tolerance_profile_oda
        COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/tolerance_profile_oracle.py
            --codec $<TARGET_FILE:libdxfrw_tolerance_profile_witness>
            --dwgread ${LIBDXFRW_BASIC_GEOMETRY_DWGREAD}
            --oda ${LIBDXFRW_BASIC_GEOMETRY_ODA}
        LABELS "dwg;tolerance;independent;native" TIMEOUT 300)
    libdxfrw_add_test(NAME libdxfrw_dwg_additional_geometry_profile_oda
        COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/additional_geometry_profile_oracle.py --dwg
            --codec $<TARGET_FILE:libdxfrw_additional_geometry_profile_witness>
            --dwgread ${LIBDXFRW_BASIC_GEOMETRY_DWGREAD}
            --oda ${LIBDXFRW_BASIC_GEOMETRY_ODA}
        LABELS "dwg;geometry;independent;native" TIMEOUT 300)
    libdxfrw_add_test(NAME libdxfrw_dwg_attdef_profile_oda
        COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/attdef_profile_oracle.py --dwg
            --codec $<TARGET_FILE:libdxfrw_attdef_profile_witness>
            --dwgread ${LIBDXFRW_BASIC_GEOMETRY_DWGREAD}
            --oda ${LIBDXFRW_BASIC_GEOMETRY_ODA}
        LABELS "dwg;blocks;independent;native" TIMEOUT 300)
    libdxfrw_add_test(NAME libdxfrw_dwg_attributed_insert_profile_oda
        COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/attributed_insert_profile_oracle.py --dwg
            --codec $<TARGET_FILE:libdxfrw_attributed_insert_profile_witness>
            --dwgread ${LIBDXFRW_BASIC_GEOMETRY_DWGREAD}
            --oda ${LIBDXFRW_BASIC_GEOMETRY_ODA}
        LABELS "dwg;blocks;independent;native" TIMEOUT 300)
    libdxfrw_add_test(NAME libdxfrw_dwg_insert_profile_oda
        COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/insert_profile_oracle.py --dwg
            --codec $<TARGET_FILE:libdxfrw_insert_profile_witness>
            --dwgread ${LIBDXFRW_BASIC_GEOMETRY_DWGREAD}
            --oda ${LIBDXFRW_BASIC_GEOMETRY_ODA}
        LABELS "dwg;blocks;independent;native" TIMEOUT 300)
    libdxfrw_add_test(NAME libdxfrw_dwg_spline_profile_oda
        COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/spline_profile_oracle.py --dwg
            --codec $<TARGET_FILE:libdxfrw_spline_profile_witness>
            --dwgread ${LIBDXFRW_BASIC_GEOMETRY_DWGREAD}
            --oda ${LIBDXFRW_BASIC_GEOMETRY_ODA}
        LABELS "dwg;geometry;independent;native" TIMEOUT 300)
    libdxfrw_add_test(NAME libdxfrw_dwg_polyline_profile_oda
        COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/polyline_profile_oracle.py --dwg
            --codec $<TARGET_FILE:libdxfrw_polyline_profile_witness>
            --dwgread ${LIBDXFRW_BASIC_GEOMETRY_DWGREAD}
            --oda ${LIBDXFRW_BASIC_GEOMETRY_ODA}
        LABELS "dwg;geometry;independent;native" TIMEOUT 300)
    libdxfrw_add_test(NAME libdxfrw_dwg_lwpolyline_profile_oda
        COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/lwpolyline_profile_oracle.py --dwg
            --codec $<TARGET_FILE:libdxfrw_lwpolyline_profile_witness>
            --dwgread ${LIBDXFRW_BASIC_GEOMETRY_DWGREAD}
            --oda ${LIBDXFRW_BASIC_GEOMETRY_ODA}
        LABELS "dwg;geometry;independent;native" TIMEOUT 300)
    libdxfrw_add_test(NAME libdxfrw_dwg_lwpolyline_vertex_ids_oda
        COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/lwpolyline_profile_oracle.py --dwg-ids
            --codec $<TARGET_FILE:libdxfrw_lwpolyline_profile_witness>
            --dwgread ${LIBDXFRW_BASIC_GEOMETRY_DWGREAD}
            --oda ${LIBDXFRW_BASIC_GEOMETRY_ODA}
        LABELS "dwg;geometry;independent;native" TIMEOUT 300)
    libdxfrw_add_test(NAME libdxfrw_dwg_text_profile_oda
        COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/text_profile_oracle.py --dwg
            --codec $<TARGET_FILE:libdxfrw_text_profile_witness>
            --dwgread ${LIBDXFRW_BASIC_GEOMETRY_DWGREAD}
            --oda ${LIBDXFRW_BASIC_GEOMETRY_ODA}
        LABELS "dwg;text;independent;native" TIMEOUT 300)
    libdxfrw_add_test(NAME libdxfrw_dwg_mtext_profile_oda
        COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/mtext_profile_oracle.py --dwg
            --codec $<TARGET_FILE:libdxfrw_mtext_profile_witness>
            --dwgread ${LIBDXFRW_BASIC_GEOMETRY_DWGREAD}
            --oda ${LIBDXFRW_BASIC_GEOMETRY_ODA}
        LABELS "dwg;text;independent;native" TIMEOUT 300)
    libdxfrw_add_test(NAME libdxfrw_dwg_round_geometry_profile_oda
        COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/round_geometry_profile_oracle.py --dwg
            --codec $<TARGET_FILE:libdxfrw_round_geometry_profile_witness>
            --dwgread ${LIBDXFRW_BASIC_GEOMETRY_DWGREAD}
            --oda ${LIBDXFRW_BASIC_GEOMETRY_ODA}
        LABELS "dwg;geometry;independent;native" TIMEOUT 300)
    libdxfrw_add_test(NAME libdxfrw_dwg_line_profile_oda
        COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/line_profile_oracle.py --dwg
            --codec $<TARGET_FILE:libdxfrw_line_profile_witness>
            --dwgread ${LIBDXFRW_BASIC_GEOMETRY_DWGREAD}
            --oda ${LIBDXFRW_BASIC_GEOMETRY_ODA}
        LABELS "dwg;line;independent;native" TIMEOUT 300)
endif()

option(LIBDXFRW_ENABLE_DWG_HEADER_UNITS_ORACLE
    "Check DWG HEADER units with ODA and LibreDWG" OFF)
if(LIBDXFRW_ENABLE_DWG_HEADER_UNITS_ORACLE)
    find_program(LIBDXFRW_HEADER_UNITS_ODA NAMES ODAFileConverter)
    find_program(LIBDXFRW_HEADER_UNITS_DWGREAD NAMES dwgread)
    if(NOT LIBDXFRW_PYTHON_EXECUTABLE OR NOT LIBDXFRW_HEADER_UNITS_ODA
       OR NOT LIBDXFRW_HEADER_UNITS_DWGREAD)
        message(FATAL_ERROR "HEADER units oracle requires Python, ODAFileConverter and dwgread")
    endif()
    libdxfrw_add_test(NAME libdxfrw_dwg_header_units_native
        COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/dwg_header_units_native.py
            --codec $<TARGET_FILE:libdxfrw_dwg_basic_geometry_writer>
            --dwgread ${LIBDXFRW_HEADER_UNITS_DWGREAD}
            --oda ${LIBDXFRW_HEADER_UNITS_ODA}
        LABELS "dwg;header;units;independent;native"
        TIMEOUT 600)
    libdxfrw_add_test(NAME libdxfrw_dwg_header_flags_native
        COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/dwg_header_units_native.py
            --codec $<TARGET_FILE:libdxfrw_dwg_basic_geometry_writer>
            --dwgread ${LIBDXFRW_HEADER_UNITS_DWGREAD}
            --oda ${LIBDXFRW_HEADER_UNITS_ODA} --flags
        LABELS "dwg;header;flags;independent;native" TIMEOUT 600)
    libdxfrw_add_test(NAME libdxfrw_dwg_header_drafting_native
        COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/dwg_header_units_native.py
            --codec $<TARGET_FILE:libdxfrw_dwg_basic_geometry_writer>
            --dwgread ${LIBDXFRW_HEADER_UNITS_DWGREAD}
            --oda ${LIBDXFRW_HEADER_UNITS_ODA} --more-flags
        LABELS "dwg;header;flags;independent;native" TIMEOUT 600)
    libdxfrw_add_test(NAME libdxfrw_dwg_header_dimension_flags_native
        COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/header_dimension_flags_oracle.py dwg
            --codec $<TARGET_FILE:libdxfrw_header_dimension_flags_witness>
            --dwgread ${LIBDXFRW_HEADER_UNITS_DWGREAD}
            --oda ${LIBDXFRW_HEADER_UNITS_ODA}
        LABELS "dwg;header;dimension;independent;native" TIMEOUT 600)
    libdxfrw_add_test(NAME libdxfrw_dwg_header_dimension_layout_native
        COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/header_dimension_flags_oracle.py dwg --layout
            --codec $<TARGET_FILE:libdxfrw_header_dimension_layout_witness>
            --dwgread ${LIBDXFRW_HEADER_UNITS_DWGREAD}
            --oda ${LIBDXFRW_HEADER_UNITS_ODA}
        LABELS "dwg;header;dimension;independent;native" TIMEOUT 600)
    libdxfrw_add_test(NAME libdxfrw_dwg_header_orthographic_ucs_native
        COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/header_orthographic_ucs_oracle.py --dwg
            --codec $<TARGET_FILE:libdxfrw_header_orthographic_ucs_witness>
            --dwgread ${LIBDXFRW_HEADER_UNITS_DWGREAD}
            --oda ${LIBDXFRW_HEADER_UNITS_ODA}
        LABELS "dwg;header;ucs;independent;native" TIMEOUT 600)
    libdxfrw_add_test(NAME libdxfrw_dwg_header_ucs_axes_native
        COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/header_orthographic_ucs_oracle.py --dwg --axes
            --codec $<TARGET_FILE:libdxfrw_header_orthographic_ucs_witness>
            --dwgread ${LIBDXFRW_HEADER_UNITS_DWGREAD}
            --oda ${LIBDXFRW_HEADER_UNITS_ODA}
        LABELS "dwg;header;ucs;independent;native" TIMEOUT 600)
    libdxfrw_add_test(NAME libdxfrw_dwg_header_modern_dimension_native
        COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/dwg_header_modern_dimension_oracle.py
            --codec $<TARGET_FILE:libdxfrw_dwg_header_modern_dimension_witness>
            --dwgread ${LIBDXFRW_HEADER_UNITS_DWGREAD}
            --oda ${LIBDXFRW_HEADER_UNITS_ODA}
        LABELS "dwg;header;dimension;independent;native" TIMEOUT 600)
    libdxfrw_add_test(NAME libdxfrw_dwg_header_scales_native
        COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/header_scales_oracle.py dwg
            --codec $<TARGET_FILE:libdxfrw_header_scales_witness>
            --dwgread ${LIBDXFRW_HEADER_UNITS_DWGREAD}
            --oda ${LIBDXFRW_HEADER_UNITS_ODA}
        LABELS "dwg;header;scales;independent;native" TIMEOUT 600)
endif()

option(LIBDXFRW_ENABLE_ODA_UCS_WITNESS
    "Check generated UCS records with ODA File Converter and LibreDWG" OFF)
if(LIBDXFRW_ENABLE_ODA_UCS_WITNESS)
    find_program(LIBDXFRW_UCS_ODA NAMES ODAFileConverter)
    if(NOT LIBDXFRW_UCS_ODA OR NOT LIBDXFRW_BASIC_GEOMETRY_DWGREAD
       OR NOT EXISTS "${LIBDXFRW_EZDXF_PYTHON_EXECUTABLE}")
        message(FATAL_ERROR "UCS witness requires ODAFileConverter, dwgread and LIBDXFRW_EZDXF_PYTHON_EXECUTABLE")
    endif()
    execute_process(COMMAND "${LIBDXFRW_EZDXF_PYTHON_EXECUTABLE}" -I -B -c "import ezdxf"
        RESULT_VARIABLE _ucs_ezdxf_result)
    if(NOT _ucs_ezdxf_result EQUAL 0)
        message(FATAL_ERROR "UCS witness Python must import ezdxf")
    endif()
    libdxfrw_add_test(NAME libdxfrw_dwg_ucs_oda_witness
        COMMAND ${LIBDXFRW_EZDXF_PYTHON_EXECUTABLE} -I -B
            ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ucs_oda_witness.py
            --reader $<TARGET_FILE:libdxfrw_dwg_class_witness>
            --dwgread ${LIBDXFRW_BASIC_GEOMETRY_DWGREAD}
            --oda-converter ${LIBDXFRW_UCS_ODA}
        LABELS "dwg;ucs;native;source-witness"
        TIMEOUT 600)
    add_executable(libdxfrw_dwg_ucs_native_writer
        ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ucs_native_writer.cpp)
    target_compile_features(libdxfrw_dwg_ucs_native_writer PRIVATE cxx_std_17)
    target_compile_options(libdxfrw_dwg_ucs_native_writer PRIVATE ${LIBDXFRW_WARNING_FLAGS})
    target_include_directories(libdxfrw_dwg_ucs_native_writer PRIVATE ${CMAKE_SOURCE_DIR}/src)
    target_link_libraries(libdxfrw_dwg_ucs_native_writer PRIVATE dxfrw)
    libdxfrw_add_test(NAME libdxfrw_dwg_ucs_native_witness
        COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ucs_native_witness.py
            --writer $<TARGET_FILE:libdxfrw_dwg_ucs_native_writer>
            --reader $<TARGET_FILE:libdxfrw_dwg_class_witness>
            --dwgread ${LIBDXFRW_BASIC_GEOMETRY_DWGREAD}
            --oda-converter ${LIBDXFRW_UCS_ODA}
        LABELS "dwg;ucs;native;independent-output"
        TIMEOUT 300)
    add_executable(libdxfrw_dwg_view_native_writer
        ${CMAKE_CURRENT_SOURCE_DIR}/dwg_view_native_writer.cpp)
    target_compile_features(libdxfrw_dwg_view_native_writer PRIVATE cxx_std_17)
    target_compile_options(libdxfrw_dwg_view_native_writer PRIVATE ${LIBDXFRW_WARNING_FLAGS})
    target_include_directories(libdxfrw_dwg_view_native_writer PRIVATE ${CMAKE_SOURCE_DIR}/src)
    target_link_libraries(libdxfrw_dwg_view_native_writer PRIVATE dxfrw)
    libdxfrw_add_test(NAME libdxfrw_dwg_view_native_witness
        COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/dwg_view_native_witness.py
            --writer $<TARGET_FILE:libdxfrw_dwg_view_native_writer>
            --reader $<TARGET_FILE:libdxfrw_dwg_class_witness>
            --dwgread ${LIBDXFRW_BASIC_GEOMETRY_DWGREAD}
            --oda-converter ${LIBDXFRW_UCS_ODA}
        LABELS "dwg;view;vport;native;independent-output"
        TIMEOUT 300)

endif()

set(_polyline_width_oracle)
if(LIBDXFRW_ENABLE_INDEPENDENT_DXF_ORACLE)
libdxfrw_add_test(NAME libdxfrw_independent_dxf_text_profile
    COMMAND "${LIBDXFRW_EZDXF_PYTHON_EXECUTABLE}" -I -B
        ${CMAKE_CURRENT_SOURCE_DIR}/text_profile_oracle.py --dxf
        --codec $<TARGET_FILE:libdxfrw_text_profile_witness>
    LABELS "advisory;independent;dxf;text" TIMEOUT 120)
libdxfrw_add_test(NAME libdxfrw_independent_dxf_mtext_profile
    COMMAND "${LIBDXFRW_EZDXF_PYTHON_EXECUTABLE}" -I -B
        ${CMAKE_CURRENT_SOURCE_DIR}/mtext_profile_oracle.py --dxf
        --codec $<TARGET_FILE:libdxfrw_mtext_profile_witness>
    LABELS "advisory;independent;dxf;text" TIMEOUT 120)
libdxfrw_add_test(NAME libdxfrw_independent_dxf_attdef_profile
    COMMAND "${LIBDXFRW_EZDXF_PYTHON_EXECUTABLE}" -I -B
        ${CMAKE_CURRENT_SOURCE_DIR}/attdef_profile_oracle.py --dxf
        --codec $<TARGET_FILE:libdxfrw_attdef_profile_witness>
    LABELS "advisory;independent;dxf;blocks" TIMEOUT 120)
libdxfrw_add_test(NAME libdxfrw_independent_dxf_attributed_insert_profile
    COMMAND "${LIBDXFRW_EZDXF_PYTHON_EXECUTABLE}" -I -B
        ${CMAKE_CURRENT_SOURCE_DIR}/attributed_insert_profile_oracle.py --dxf
        --codec $<TARGET_FILE:libdxfrw_attributed_insert_profile_witness>
    LABELS "advisory;independent;dxf;blocks" TIMEOUT 120)
libdxfrw_add_test(NAME libdxfrw_independent_dxf_insert_profile
    COMMAND "${LIBDXFRW_EZDXF_PYTHON_EXECUTABLE}" -I -B
        ${CMAKE_CURRENT_SOURCE_DIR}/insert_profile_oracle.py --dxf
        --codec $<TARGET_FILE:libdxfrw_insert_profile_witness>
    LABELS "advisory;independent;dxf;blocks" TIMEOUT 120)
libdxfrw_add_test(NAME libdxfrw_independent_dxf_spline_profile
    COMMAND "${LIBDXFRW_EZDXF_PYTHON_EXECUTABLE}" -I -B
        ${CMAKE_CURRENT_SOURCE_DIR}/spline_profile_oracle.py --dxf
        --codec $<TARGET_FILE:libdxfrw_spline_profile_witness>
    LABELS "advisory;independent;dxf;geometry" TIMEOUT 120)
libdxfrw_add_test(NAME libdxfrw_independent_dxf_polyline_profile
    COMMAND "${LIBDXFRW_EZDXF_PYTHON_EXECUTABLE}" -I -B
        ${CMAKE_CURRENT_SOURCE_DIR}/polyline_profile_oracle.py --dxf
        --codec $<TARGET_FILE:libdxfrw_polyline_profile_witness>
    LABELS "advisory;independent;dxf;geometry" TIMEOUT 120)
libdxfrw_add_test(NAME libdxfrw_independent_dxf_lwpolyline_profile
    COMMAND "${LIBDXFRW_EZDXF_PYTHON_EXECUTABLE}" -I -B
        ${CMAKE_CURRENT_SOURCE_DIR}/lwpolyline_profile_oracle.py --dxf
        --codec $<TARGET_FILE:libdxfrw_lwpolyline_profile_witness>
    LABELS "advisory;independent;dxf;geometry" TIMEOUT 120)
libdxfrw_add_test(NAME libdxfrw_independent_dxf_leader_profile
    COMMAND "${LIBDXFRW_EZDXF_PYTHON_EXECUTABLE}" -I -B
        ${CMAKE_CURRENT_SOURCE_DIR}/leader_profile_oracle.py --dxf
        --codec $<TARGET_FILE:libdxfrw_leader_profile_witness>
    LABELS "advisory;independent;dxf;leader" TIMEOUT 120)
libdxfrw_add_test(NAME libdxfrw_independent_dxf_tolerance_profile
    COMMAND "${LIBDXFRW_EZDXF_PYTHON_EXECUTABLE}" -I -B
        ${CMAKE_CURRENT_SOURCE_DIR}/tolerance_profile_oracle.py --dxf
        --codec $<TARGET_FILE:libdxfrw_tolerance_profile_witness>
    LABELS "advisory;independent;dxf;tolerance" TIMEOUT 120)
libdxfrw_add_test(NAME libdxfrw_independent_dxf_additional_geometry_profile
    COMMAND "${LIBDXFRW_EZDXF_PYTHON_EXECUTABLE}" -I -B
        ${CMAKE_CURRENT_SOURCE_DIR}/additional_geometry_profile_oracle.py --dxf
        --codec $<TARGET_FILE:libdxfrw_additional_geometry_profile_witness>
    LABELS "advisory;independent;dxf;geometry" TIMEOUT 120)
libdxfrw_add_test(NAME libdxfrw_independent_dxf_round_geometry_profile
    COMMAND "${LIBDXFRW_EZDXF_PYTHON_EXECUTABLE}" -I -B
        ${CMAKE_CURRENT_SOURCE_DIR}/round_geometry_profile_oracle.py --dxf
        --codec $<TARGET_FILE:libdxfrw_round_geometry_profile_witness>
    LABELS "advisory;independent;dxf;geometry" TIMEOUT 120)
libdxfrw_add_test(NAME libdxfrw_independent_dxf_line_profile
    COMMAND "${LIBDXFRW_EZDXF_PYTHON_EXECUTABLE}" -I -B
        ${CMAKE_CURRENT_SOURCE_DIR}/line_profile_oracle.py --dxf
        --codec $<TARGET_FILE:libdxfrw_line_profile_witness>
    LABELS "advisory;independent;dxf;line" TIMEOUT 120)
    list(APPEND _polyline_width_oracle --oracle-python ${LIBDXFRW_EZDXF_PYTHON_EXECUTABLE})
endif()
foreach(version AC1015 AC1018)
    libdxfrw_add_test(NAME libdxfrw_dwg_lwpolyline_width_${version}
        COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/dwg_lwpolyline_width_witness.py
            --reader $<TARGET_FILE:libdxfrw_dwg_basic_geometry_witness>
            --version ${version} ${_basic_geometry_oracle} ${_polyline_width_oracle}
        LABELS "dwg;lwpolyline;source-witness;variable-width;dxf-projection"
        TIMEOUT 60)
endforeach()

set(LIBDXFRW_BASIC_GEOMETRY_WITNESS_DIR "" CACHE PATH
    "Directory containing pinned ACadSharp basic geometry DWG/DXF pairs")
if(LIBDXFRW_BASIC_GEOMETRY_WITNESS_DIR)
    foreach(version AC1021 AC1024 AC1027 AC1032)
        if(NOT EXISTS "${LIBDXFRW_BASIC_GEOMETRY_WITNESS_DIR}/${version}.dwg"
           OR NOT EXISTS "${LIBDXFRW_BASIC_GEOMETRY_WITNESS_DIR}/${version}.dxf")
            message(FATAL_ERROR "Missing basic geometry witness pair: ${version}")
        endif()
        libdxfrw_add_test(NAME libdxfrw_dwg_basic_geometry_witness_${version}
            COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
                ${CMAKE_CURRENT_SOURCE_DIR}/dwg_basic_geometry_witness.py
                --reader $<TARGET_FILE:libdxfrw_dwg_basic_geometry_witness>
                --version ${version}
                --dwg ${LIBDXFRW_BASIC_GEOMETRY_WITNESS_DIR}/${version}.dwg
                --dxf ${LIBDXFRW_BASIC_GEOMETRY_WITNESS_DIR}/${version}.dxf
                ${_basic_geometry_oracle}
            LABELS "dwg;basic-geometry;source-witness"
            TIMEOUT 60)
        libdxfrw_add_test(NAME libdxfrw_dwg_text_witness_${version}
            COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
                ${CMAKE_CURRENT_SOURCE_DIR}/dwg_text_witness.py
                --reader $<TARGET_FILE:libdxfrw_dwg_basic_geometry_witness>
                --version ${version}
                --dwg ${LIBDXFRW_BASIC_GEOMETRY_WITNESS_DIR}/${version}.dwg
                --dxf ${LIBDXFRW_BASIC_GEOMETRY_WITNESS_DIR}/${version}.dxf
                ${_basic_geometry_oracle}
            LABELS "dwg;text;source-witness"
            TIMEOUT 60)
    endforeach()
endif()

set(LIBDXFRW_AC1024_CLASS_WITNESS_DIR "" CACHE PATH
    "Directory containing pinned local AC1024 class witnesses")
add_executable(libdxfrw_dwg_class_witness ${CMAKE_CURRENT_SOURCE_DIR}/dwg_class_witness.cpp)
target_compile_features(libdxfrw_dwg_class_witness PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_class_witness PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_class_witness PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_class_witness PRIVATE dxfrw)
add_executable(libdxfrw_dwg_layer_writer ${CMAKE_CURRENT_SOURCE_DIR}/dwg_layer_writer.cpp)
target_compile_features(libdxfrw_dwg_layer_writer PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_layer_writer PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_layer_writer PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_layer_writer PRIVATE dxfrw)
find_program(LIBDXFRW_LAYER_DWGREAD NAMES dwgread)
set(_layer_oracle)
if(LIBDXFRW_LAYER_DWGREAD)
    list(APPEND _layer_oracle --dwgread ${LIBDXFRW_LAYER_DWGREAD})
endif()
libdxfrw_add_test(NAME libdxfrw_dwg_layer_file_roundtrip
    COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
        ${CMAKE_CURRENT_SOURCE_DIR}/dwg_layer_writer.py
        --writer $<TARGET_FILE:libdxfrw_dwg_layer_writer>
        --reader $<TARGET_FILE:libdxfrw_dwg_class_witness>
        ${_layer_oracle}
    LABELS "dwg;layer;generated;independent-output"
    TIMEOUT 120)

add_executable(libdxfrw_dwg_style_writer ${CMAKE_CURRENT_SOURCE_DIR}/dwg_style_writer.cpp)
target_compile_features(libdxfrw_dwg_style_writer PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_style_writer PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_style_writer PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_style_writer PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_style_file_roundtrip
    COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
        ${CMAKE_CURRENT_SOURCE_DIR}/dwg_style_writer.py
        --probe $<TARGET_FILE:libdxfrw_dwg_style_writer> ${_layer_oracle}
    LABELS "dwg;dxf;style;generated;independent-output"
    TIMEOUT 120)

add_executable(libdxfrw_dxf_view_profile ${CMAKE_CURRENT_SOURCE_DIR}/dxf_view_profile.cpp)
target_compile_features(libdxfrw_dxf_view_profile PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dxf_view_profile PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dxf_view_profile PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dxf_view_profile PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dxf_view_profile
    COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
        ${CMAKE_CURRENT_SOURCE_DIR}/dxf_view_profile.py
        --probe $<TARGET_FILE:libdxfrw_dxf_view_profile>
    LABELS "dxf;view;vport;generated;independent-output"
    TIMEOUT 120)
option(LIBDXFRW_ENABLE_ODA_STYLE "Check simple STYLE resaves with ODA and LibreDWG" OFF)
if(LIBDXFRW_ENABLE_ODA_STYLE)
    find_program(LIBDXFRW_STYLE_ODA NAMES ODAFileConverter)
    if(NOT LIBDXFRW_STYLE_ODA OR NOT LIBDXFRW_LAYER_DWGREAD)
        message(FATAL_ERROR "STYLE resave control requires ODAFileConverter and dwgread")
    endif()
    libdxfrw_add_test(NAME libdxfrw_dwg_style_native_resave
        COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/dwg_style_writer.py
            --probe $<TARGET_FILE:libdxfrw_dwg_style_writer>
            --dwgread ${LIBDXFRW_LAYER_DWGREAD} --oda ${LIBDXFRW_STYLE_ODA}
        LABELS "dwg;dxf;style;native;independent-output"
        TIMEOUT 300)
endif()

add_executable(libdxfrw_dwg_ac1015_object_nulls_tests dwg_ac1015_object_nulls_tests.cpp)
target_compile_features(libdxfrw_dwg_ac1015_object_nulls_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_ac1015_object_nulls_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_ac1015_object_nulls_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_ac1015_object_nulls_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_ac1015_object_nulls
    COMMAND libdxfrw_dwg_ac1015_object_nulls_tests
    LABELS "dwg;AC1015;layer;dictionary;xrecord;generated;wire-readback"
    TIMEOUT 30)
option(LIBDXFRW_ENABLE_ODA_AC1015_OBJECT_NULLS
    "Check legacy objects, MATERIAL and six RENDERENTRY versions with ODA and LibreDWG" OFF)
if(LIBDXFRW_ENABLE_ODA_AC1015_OBJECT_NULLS)
    find_program(LIBDXFRW_AC1015_OBJECT_ODA NAMES ODAFileConverter)
    if(NOT LIBDXFRW_AC1015_OBJECT_ODA OR NOT LIBDXFRW_LAYER_DWGREAD)
        message(FATAL_ERROR "R2000 object control requires ODAFileConverter and dwgread")
    endif()
    libdxfrw_add_test(NAME libdxfrw_dwg_ac1015_object_nulls_native
        COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1015_object_nulls_native.py
            --writer $<TARGET_FILE:libdxfrw_dwg_ac1015_object_nulls_tests>
            --dwgread ${LIBDXFRW_LAYER_DWGREAD}
            --oda-converter ${LIBDXFRW_AC1015_OBJECT_ODA}
        LABELS "dwg;AC1015;AC1018;AC1021;AC1024;AC1027;AC1032;layer;dictionary;xrecord;material;lightlist;idbuffer;layer-index;renderentry;native;independent-output"
        TIMEOUT 300)
endif()

if(LIBDXFRW_BASIC_GEOMETRY_WITNESS_DIR AND LIBDXFRW_LAYER_DWGREAD)
    libdxfrw_add_test(NAME libdxfrw_dwg_view_table_source_witness
        COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/dwg_view_table_witness.py
            --reader $<TARGET_FILE:libdxfrw_dwg_class_witness>
            --dwgread ${LIBDXFRW_LAYER_DWGREAD}
            --dir ${LIBDXFRW_BASIC_GEOMETRY_WITNESS_DIR}
        LABELS "dwg;view;vport;source-witness"
        TIMEOUT 120)
endif()
if(LIBDXFRW_AC1024_CLASS_WITNESS_DIR)
    find_program(LIBDXFRW_CLASS_WITNESS_DWGREAD NAMES dwgread)
    if(NOT LIBDXFRW_CLASS_WITNESS_DWGREAD)
        message(FATAL_ERROR "AC1024 class witnesses require dwgread")
    endif()
    libdxfrw_add_test(NAME libdxfrw_dwg_ac1024_class_source_witness
        COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/dwg_class_witness.py
            --reader $<TARGET_FILE:libdxfrw_dwg_class_witness>
            --dwgread ${LIBDXFRW_CLASS_WITNESS_DWGREAD}
            --dir ${LIBDXFRW_AC1024_CLASS_WITNESS_DIR}
        LABELS "dwg;AC1024;classes;source-witness"
        TIMEOUT 120)
    libdxfrw_add_test(NAME libdxfrw_dwg_ac1024_layer_source_witness
        COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/dwg_layer_witness.py
            --reader $<TARGET_FILE:libdxfrw_dwg_class_witness>
            --dwgread ${LIBDXFRW_CLASS_WITNESS_DWGREAD}
            --dir ${LIBDXFRW_AC1024_CLASS_WITNESS_DIR}
        LABELS "dwg;AC1024;layer;source-witness"
        TIMEOUT 120)
endif()

add_executable(libdxfrw_dwg_ac1021_line_extrusion_truncation_security_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1021_line_extrusion_truncation_security_tests.cpp)
target_compile_features(libdxfrw_dwg_ac1021_line_extrusion_truncation_security_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_ac1021_line_extrusion_truncation_security_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_ac1021_line_extrusion_truncation_security_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_ac1021_line_extrusion_truncation_security_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_security_ac1021_line_extrusion_truncation
    COMMAND libdxfrw_dwg_ac1021_line_extrusion_truncation_security_tests
    LABELS "security;dwg;AC1021;generated;truncation;line;retry"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_ellipse_geometry_reader_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ellipse_geometry_reader_tests.cpp)
target_compile_features(libdxfrw_dwg_ellipse_geometry_reader_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_ellipse_geometry_reader_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_ellipse_geometry_reader_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_ellipse_geometry_reader_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_ellipse_geometry_reader
    COMMAND libdxfrw_dwg_ellipse_geometry_reader_tests
    LABELS "dwg;fast;reader;ellipse;AC1021;retry"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_ac1021_ellipse_end_angle_truncation_corpus
    COMMAND libdxfrw_dwg_ellipse_geometry_reader_tests --security-end-angle-truncation
    LABELS "security;dwg;AC1021;generated;truncation;ellipse;retry"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_solid_trace_elevation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_solid_trace_elevation_tests.cpp)
target_compile_features(libdxfrw_dwg_solid_trace_elevation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_solid_trace_elevation_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_solid_trace_elevation_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_solid_trace_elevation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_solid_trace_elevation
    COMMAND libdxfrw_dwg_solid_trace_elevation_tests
    LABELS "security;dwg;fast;AC1021;generated;truncation;retry;transaction"
    TIMEOUT 30)


add_executable(libdxfrw_dxf_lwpoly_wcs_vertices_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dxf_lwpoly_wcs_vertices_tests.cpp)
target_compile_features(libdxfrw_dxf_lwpoly_wcs_vertices_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dxf_lwpoly_wcs_vertices_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dxf_lwpoly_wcs_vertices_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dxf_lwpoly_wcs_vertices_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dxf_lwpoly_wcs_vertices
    COMMAND libdxfrw_dxf_lwpoly_wcs_vertices_tests
    LABELS "dxf;fast;geometry"
    TIMEOUT 30)


add_executable(libdxfrw_dxf_r12_ellipse_wrap_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dxf_r12_ellipse_wrap_tests.cpp)
target_compile_features(libdxfrw_dxf_r12_ellipse_wrap_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dxf_r12_ellipse_wrap_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dxf_r12_ellipse_wrap_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dxf_r12_ellipse_wrap_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dxf_r12_ellipse_wrap
    COMMAND libdxfrw_dxf_r12_ellipse_wrap_tests
    LABELS "dxf;fast;geometry;transaction"
    TIMEOUT 30)


add_executable(libdxfrw_dxf_r12_ellipse_boundary_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dxf_r12_ellipse_boundary_tests.cpp)
target_compile_features(libdxfrw_dxf_r12_ellipse_boundary_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dxf_r12_ellipse_boundary_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dxf_r12_ellipse_boundary_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dxf_r12_ellipse_boundary_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dxf_r12_ellipse_boundary
    COMMAND libdxfrw_dxf_r12_ellipse_boundary_tests
    LABELS "dxf;fast;geometry;transaction"
    TIMEOUT 30)


add_executable(libdxfrw_dxf_mtext_legacy_columns_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dxf_mtext_legacy_columns_tests.cpp
    ${CMAKE_SOURCE_DIR}/dwg2dxf/dx_iface.cpp)
target_compile_features(libdxfrw_dxf_mtext_legacy_columns_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dxf_mtext_legacy_columns_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dxf_mtext_legacy_columns_tests PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/dwg2dxf)
target_link_libraries(libdxfrw_dxf_mtext_legacy_columns_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dxf_mtext_legacy_columns
    COMMAND libdxfrw_dxf_mtext_legacy_columns_tests
    LABELS "dxf;fast;mtext;compatibility;transaction"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_mtext_rotation_direction_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_mtext_rotation_direction_tests.cpp)
target_compile_features(libdxfrw_dwg_mtext_rotation_direction_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_mtext_rotation_direction_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_mtext_rotation_direction_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_mtext_rotation_direction_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_mtext_rotation_direction
    COMMAND libdxfrw_dwg_mtext_rotation_direction_tests
    LABELS "dwg;fast;mtext;geometry;transaction"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_text_style_resolution_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_text_style_resolution_tests.cpp)
target_compile_features(libdxfrw_dwg_text_style_resolution_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_text_style_resolution_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_text_style_resolution_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_text_style_resolution_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_text_style_resolution
    COMMAND libdxfrw_dwg_text_style_resolution_tests
    LABELS "dwg;fast;text;transaction"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_hatch_edge_subtype_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_hatch_edge_subtype_tests.cpp)
target_compile_features(libdxfrw_dwg_hatch_edge_subtype_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_hatch_edge_subtype_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_hatch_edge_subtype_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_hatch_edge_subtype_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_hatch_edge_subtype
    COMMAND libdxfrw_dwg_hatch_edge_subtype_tests
    LABELS "dwg;fast;hatch;transaction"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_entity_encoder_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_hatch_encoder_allocation_tests.cpp)
target_compile_features(libdxfrw_dwg_entity_encoder_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_entity_encoder_allocation_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_entity_encoder_allocation_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_entity_encoder_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME dwg_entity_encoder_allocation_rollback_retry
    COMMAND libdxfrw_dwg_entity_encoder_allocation_tests
    LABELS "dwg;fast;entity;transaction;allocation"
    TIMEOUT 30)
libdxfrw_add_test(NAME libdxfrw_dwg_staged_entity_encoder_allocation_rollback
    COMMAND libdxfrw_dwg_entity_encoder_allocation_tests --staged-entities
    LABELS "dwg;fast;entity;transaction;allocation;retry"
    TIMEOUT 60)
libdxfrw_add_test(NAME libdxfrw_dwg_staged_object_encoder_allocation_rollback
    COMMAND libdxfrw_dwg_entity_encoder_allocation_tests --staged-objects
    LABELS "dwg;fast;object;transaction;allocation;retry"
    TIMEOUT 60)


add_executable(libdxfrw_dwg_hatch_ellipse_edge_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_hatch_ellipse_edge_dwg_tests.cpp)
target_compile_features(libdxfrw_dwg_hatch_ellipse_edge_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_hatch_ellipse_edge_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_hatch_ellipse_edge_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_hatch_ellipse_edge_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_hatch_ellipse_edge
    COMMAND libdxfrw_dwg_hatch_ellipse_edge_tests
    LABELS "dwg;fast;hatch;transaction"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_polyline_owned_handle_roles_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_polyline_owned_handle_roles_tests.cpp)
target_compile_features(libdxfrw_dwg_polyline_owned_handle_roles_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_polyline_owned_handle_roles_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_polyline_owned_handle_roles_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_polyline_owned_handle_roles_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_polyline_owned_handle_roles
    COMMAND libdxfrw_dwg_polyline_owned_handle_roles_tests
    LABELS "dwg;fast;polyline"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_polyline_owner_facade_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_polyline_owner_facade_tests.cpp)
target_compile_features(libdxfrw_dwg_polyline_owner_facade_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_polyline_owner_facade_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_polyline_owner_facade_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_polyline_owner_facade_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_polyline_owner_facade
    COMMAND libdxfrw_dwg_polyline_owner_facade_tests
    LABELS "dwg;fast;polyline"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_modern_repeated_header_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_modern_repeated_header_tests.cpp)
target_compile_features(libdxfrw_dwg_modern_repeated_header_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_modern_repeated_header_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_modern_repeated_header_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_modern_repeated_header_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_modern_repeated_header
    COMMAND libdxfrw_dwg_modern_repeated_header_tests
    LABELS "dwg;fast;transaction;AC1018;AC1024;AC1027;AC1032"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_modern_repeated_header_fault_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_modern_repeated_header_tests.cpp
    ${CMAKE_SOURCE_DIR}/src/intern/dwgwriter18.cpp
    ${CMAKE_SOURCE_DIR}/src/intern/dwgwriterlayoutvalidation.cpp)
target_compile_features(libdxfrw_dwg_modern_repeated_header_fault_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_modern_repeated_header_fault_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_compile_definitions(libdxfrw_dwg_modern_repeated_header_fault_tests PRIVATE DWG_LAYOUT_VALIDATION_TESTS)
target_include_directories(libdxfrw_dwg_modern_repeated_header_fault_tests PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/intern)
target_link_libraries(libdxfrw_dwg_modern_repeated_header_fault_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_modern_repeated_header_fault
    COMMAND libdxfrw_dwg_modern_repeated_header_fault_tests
    LABELS "dwg;fast;transaction;AC1018;AC1024;AC1027;AC1032"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_modern_header_section_size_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_modern_header_section_size_tests.cpp)
target_compile_features(libdxfrw_dwg_modern_header_section_size_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_modern_header_section_size_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_modern_header_section_size_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_modern_header_section_size_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_modern_header_section_size
    COMMAND libdxfrw_dwg_modern_header_section_size_tests
    LABELS "dwg;fast;transaction;AC1027;AC1032"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_ac1021_polyline_block_membership_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1021_polyline_block_membership_tests.cpp)
target_compile_features(libdxfrw_dwg_ac1021_polyline_block_membership_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_ac1021_polyline_block_membership_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_ac1021_polyline_block_membership_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_ac1021_polyline_block_membership_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_ac1021_polyline_block_membership
    COMMAND libdxfrw_dwg_ac1021_polyline_block_membership_tests
    LABELS "dwg;fast;polyline;transaction;AC1021"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_ac1021_polyline_group_targets_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1021_polyline_group_targets_tests.cpp)
target_compile_features(libdxfrw_dwg_ac1021_polyline_group_targets_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_ac1021_polyline_group_targets_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_ac1021_polyline_group_targets_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_ac1021_polyline_group_targets_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_ac1021_polyline_group_targets
    COMMAND libdxfrw_dwg_ac1021_polyline_group_targets_tests
    LABELS "dwg;fast;polyline;group;transaction;AC1021"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_ac1015_compound_link_slots_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1015_compound_link_slots_tests.cpp)
target_compile_features(libdxfrw_dwg_ac1015_compound_link_slots_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_ac1015_compound_link_slots_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_ac1015_compound_link_slots_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_ac1015_compound_link_slots_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_ac1015_compound_link_slots
    COMMAND libdxfrw_dwg_ac1015_compound_link_slots_tests
    LABELS "dwg;fast;AC1015;legacy-chain;polyline"
)

find_program(LIBDXFRW_COMPOUND_LINK_DWGREAD NAMES dwgread)
if(LIBDXFRW_COMPOUND_LINK_DWGREAD)
    libdxfrw_add_test(NAME libdxfrw_dwg_ac1015_compound_link_reference
        COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1015_compound_link_reference.py
            --probe $<TARGET_FILE:libdxfrw_dwg_ac1015_compound_link_slots_tests>
            --dwgread ${LIBDXFRW_COMPOUND_LINK_DWGREAD}
        LABELS "dwg;AC1015;legacy-chain;independent-output"
        TIMEOUT 60)
endif()

add_executable(libdxfrw_dwg_facade_attribute_ownership_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_facade_attribute_ownership_tests.cpp)
target_compile_features(libdxfrw_dwg_facade_attribute_ownership_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_facade_attribute_ownership_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_facade_attribute_ownership_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_facade_attribute_ownership_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_facade_attribute_ownership
    COMMAND libdxfrw_dwg_facade_attribute_ownership_tests
    LABELS "dwg;fast;ownership;attribute"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_facade_rollback_receipt_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_facade_rollback_receipt_tests.cpp)
target_compile_features(libdxfrw_dwg_facade_rollback_receipt_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_facade_rollback_receipt_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_facade_rollback_receipt_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_facade_rollback_receipt_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_facade_rollback_receipt
    COMMAND libdxfrw_dwg_facade_rollback_receipt_tests
    LABELS "dwg;fast;transaction;receipt"
    TIMEOUT 30)
libdxfrw_add_test(NAME libdxfrw_dwg_table_receipt_order
    COMMAND libdxfrw_dwg_facade_rollback_receipt_tests --table-order
        ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dwg/ordinary_enc_AC1015.dwg
    LABELS "dwg;fast;receipt;table"
    TIMEOUT 30)



add_executable(libdxfrw_dwg_legacy_model_chain_optin_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_legacy_model_chain_optin_tests.cpp)
target_compile_features(libdxfrw_dwg_legacy_model_chain_optin_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_legacy_model_chain_optin_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_legacy_model_chain_optin_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_legacy_model_chain_optin_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_legacy_model_chain_optin
    COMMAND libdxfrw_dwg_legacy_model_chain_optin_tests
    LABELS "dwg;fast;legacy-chain"
    TIMEOUT 30)

if(LIBDXFRW_BASIC_GEOMETRY_DWGREAD)
    libdxfrw_add_test(NAME libdxfrw_dwg_legacy_text_chain_libredwg
        COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/dwg_legacy_text_chain_libredwg.py
            --writer $<TARGET_FILE:libdxfrw_dwg_legacy_model_chain_optin_tests>
            --dwgread ${LIBDXFRW_BASIC_GEOMETRY_DWGREAD}
        LABELS "dwg;AC1015;legacy-chain;text;independent-output"
        TIMEOUT 120)
endif()


add_executable(libdxfrw_dwg_legacy_polyline_chain_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_legacy_polyline_chain_tests.cpp)
target_compile_features(libdxfrw_dwg_legacy_polyline_chain_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_legacy_polyline_chain_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_legacy_polyline_chain_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_legacy_polyline_chain_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_legacy_polyline_chain
    COMMAND libdxfrw_dwg_legacy_polyline_chain_tests
    LABELS "dwg;fast;legacy-chain;polyline"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_legacy_insert_chain_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_legacy_insert_chain_tests.cpp)
target_compile_features(libdxfrw_dwg_legacy_insert_chain_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_legacy_insert_chain_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_legacy_insert_chain_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_legacy_insert_chain_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_legacy_insert_chain
    COMMAND libdxfrw_dwg_legacy_insert_chain_tests
    LABELS "dwg;fast;legacy-chain;insert"
    TIMEOUT 30)


if(LIBDXFRW_ENABLE_ODA_BASIC_GEOMETRY)
    libdxfrw_add_test(NAME libdxfrw_dwg_legacy_compound_oda
        COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/dwg_legacy_compound_oda.py
            --polyline $<TARGET_FILE:libdxfrw_dwg_legacy_polyline_chain_tests>
            --insert $<TARGET_FILE:libdxfrw_dwg_legacy_insert_chain_tests>
            --text $<TARGET_FILE:libdxfrw_dwg_legacy_model_chain_optin_tests>
            --dwgread ${LIBDXFRW_BASIC_GEOMETRY_DWGREAD}
            --oda ${LIBDXFRW_BASIC_GEOMETRY_ODA}
        LABELS "dwg;AC1015;legacy-chain;polyline;insert;text;native;independent-output"
        TIMEOUT 300)
endif()

add_executable(libdxfrw_dwg_legacy_block_content_chain_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_legacy_block_content_chain_tests.cpp)
target_compile_features(libdxfrw_dwg_legacy_block_content_chain_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_legacy_block_content_chain_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_legacy_block_content_chain_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_legacy_block_content_chain_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_legacy_block_content_chain
    COMMAND libdxfrw_dwg_legacy_block_content_chain_tests
    LABELS "dwg;fast;legacy-chain;block"
    TIMEOUT 30)


add_executable(libdxfrw_dxf_fourth_corner_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dxf_fourth_corner_tests.cpp)
target_compile_features(libdxfrw_dxf_fourth_corner_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dxf_fourth_corner_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dxf_fourth_corner_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dxf_fourth_corner_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dxf_fourth_corner
    COMMAND libdxfrw_dxf_fourth_corner_tests
    LABELS "dxf;fast;geometry"
    TIMEOUT 30)


add_executable(libdxfrw_dxf_ellipse_extreme_axis_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dxf_ellipse_extreme_axis_tests.cpp)
target_compile_features(libdxfrw_dxf_ellipse_extreme_axis_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dxf_ellipse_extreme_axis_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dxf_ellipse_extreme_axis_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dxf_ellipse_extreme_axis_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dxf_ellipse_extreme_axis
    COMMAND libdxfrw_dxf_ellipse_extreme_axis_tests
    LABELS "dxf;fast;geometry"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_ltype_multiversion_count_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ltype_multiversion_count_tests.cpp)
target_compile_features(libdxfrw_dwg_ltype_multiversion_count_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_ltype_multiversion_count_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_ltype_multiversion_count_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_ltype_multiversion_count_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_ltype_multiversion_count
    COMMAND libdxfrw_dwg_ltype_multiversion_count_tests
    LABELS "dwg;fast;ltype"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_ac1024_ltype_control_owned_count
    COMMAND libdxfrw_dwg_ltype_multiversion_count_tests --security-owned-count
    LABELS "security;dwg;generated;count;limit;retry"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_block_record_count_security_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_block_record_count_security_tests.cpp)
target_compile_features(libdxfrw_dwg_block_record_count_security_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_block_record_count_security_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_block_record_count_security_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_block_record_count_security_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_security_ac1024_block_record_owned_count
    COMMAND libdxfrw_dwg_block_record_count_security_tests --security-owned-count
    LABELS "security;dwg;generated;count;limit;retry"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_ac1024_block_record_insert_count
    COMMAND libdxfrw_dwg_block_record_count_security_tests --security-insert-count
    LABELS "security;dwg;generated;count;limit;retry"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_security_ac1024_block_record_preview_size
    COMMAND libdxfrw_dwg_block_record_count_security_tests --security-preview-size
    LABELS "security;dwg;generated;length;limit;retry"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_ac1024_block_record_reactor_count
    COMMAND libdxfrw_dwg_block_record_count_security_tests --security-reactor-count
    LABELS "security;dwg;generated;count;limit;retry"
    TIMEOUT 60)


add_executable(libdxfrw_dwg_group_handle_count_security_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_group_handle_count_security_tests.cpp)
target_compile_features(libdxfrw_dwg_group_handle_count_security_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_group_handle_count_security_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_group_handle_count_security_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_group_handle_count_security_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_security_ac1024_group_handle_count
    COMMAND libdxfrw_dwg_group_handle_count_security_tests
    LABELS "security;dwg;generated;count;limit;retry"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_table_geometry_cell_count_security_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_table_geometry_cell_count_security_tests.cpp)
target_compile_features(libdxfrw_dwg_table_geometry_cell_count_security_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_table_geometry_cell_count_security_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_table_geometry_cell_count_security_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_table_geometry_cell_count_security_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_security_ac1024_table_geometry_cell_count
    COMMAND libdxfrw_dwg_table_geometry_cell_count_security_tests
    LABELS "security;dwg;generated;count;limit;retry"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_spatial_filter_point_count_security_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_spatial_filter_point_count_security_tests.cpp)
target_compile_features(libdxfrw_dwg_spatial_filter_point_count_security_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_spatial_filter_point_count_security_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_spatial_filter_point_count_security_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_spatial_filter_point_count_security_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_security_ac1024_spatial_filter_point_count
    COMMAND libdxfrw_dwg_spatial_filter_point_count_security_tests
    LABELS "security;dwg;generated;count;limit;retry"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_dictionary_item_count_security_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_dictionary_item_count_security_tests.cpp)
target_compile_features(libdxfrw_dwg_dictionary_item_count_security_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_dictionary_item_count_security_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_dictionary_item_count_security_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_dictionary_item_count_security_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_security_ac1024_dictionary_item_count
    COMMAND libdxfrw_dwg_dictionary_item_count_security_tests
    LABELS "security;dwg;generated;count;limit;retry"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_field_list_count_security_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_field_list_count_security_tests.cpp)
target_compile_features(libdxfrw_dwg_field_list_count_security_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_field_list_count_security_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_field_list_count_security_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_field_list_count_security_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_security_ac1024_field_list_count
    COMMAND libdxfrw_dwg_field_list_count_security_tests
    LABELS "security;dwg;generated;count;limit;retry"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_sort_ents_table_count_security_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_sort_ents_table_count_security_tests.cpp)
target_compile_features(libdxfrw_dwg_sort_ents_table_count_security_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_sort_ents_table_count_security_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_sort_ents_table_count_security_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_sort_ents_table_count_security_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_security_ac1024_sort_ents_table_count
    COMMAND libdxfrw_dwg_sort_ents_table_count_security_tests
    LABELS "security;dwg;generated;count;limit;retry"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_cell_style_map_count_security_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_cell_style_map_count_security_tests.cpp)
target_compile_features(libdxfrw_dwg_cell_style_map_count_security_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_cell_style_map_count_security_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_cell_style_map_count_security_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_cell_style_map_count_security_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_security_ac1021_cell_style_map_count
    COMMAND libdxfrw_dwg_cell_style_map_count_security_tests
    LABELS "security;dwg;generated;count;limit;retry"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_r24_table_style_count_security_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_r24_table_style_count_security_tests.cpp)
target_compile_features(libdxfrw_dwg_r24_table_style_count_security_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_r24_table_style_count_security_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_r24_table_style_count_security_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_r24_table_style_count_security_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_security_ac1032_table_style_count
    COMMAND libdxfrw_dwg_r24_table_style_count_security_tests
    LABELS "security;dwg;AC1032;generated;count;border-count;limit;retry"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_ac1021_page_map_physical_extent_security_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1021_page_map_physical_extent_security_tests.cpp)
target_compile_features(libdxfrw_dwg_ac1021_page_map_physical_extent_security_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_ac1021_page_map_physical_extent_security_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_ac1021_page_map_physical_extent_security_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_ac1021_page_map_physical_extent_security_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_security_ac1021_page_map_physical_extent
    COMMAND libdxfrw_dwg_ac1021_page_map_physical_extent_security_tests
    LABELS "security;dwg;AC1021;generated;page-map;range;retry"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_ac1024_layer_index_count_security_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1024_layer_index_count_security_tests.cpp)
target_compile_features(libdxfrw_dwg_ac1024_layer_index_count_security_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_ac1024_layer_index_count_security_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_ac1024_layer_index_count_security_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_ac1024_layer_index_count_security_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_security_ac1024_layer_index_entry_count
    COMMAND libdxfrw_dwg_ac1024_layer_index_count_security_tests
    LABELS "security;dwg;generated;count;limit;retry"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_ac1024_spline_knot_count_security_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1024_spline_knot_count_security_tests.cpp)
target_compile_features(libdxfrw_dwg_ac1024_spline_knot_count_security_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_ac1024_spline_knot_count_security_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_ac1024_spline_knot_count_security_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_ac1024_spline_knot_count_security_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_security_ac1024_spline_knot_count
    COMMAND libdxfrw_dwg_ac1024_spline_knot_count_security_tests
    LABELS "security;dwg;generated;count;limit;retry"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_ac1024_spline_fit_point_count
    COMMAND libdxfrw_dwg_ac1024_spline_knot_count_security_tests --fit-count
    LABELS "security;dwg;generated;count;limit;retry"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_ac1024_spline_fit_point_tail_truncation
    COMMAND libdxfrw_dwg_ac1024_spline_knot_count_security_tests --fit-point-tail-truncation
    LABELS "security;dwg;generated;truncation;retry"
    TIMEOUT 30)


add_executable(libdxfrw_security_ac1024_spline_control_point_count_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1024_spline_control_point_count_security_tests.cpp)
target_compile_features(libdxfrw_security_ac1024_spline_control_point_count_tests PRIVATE cxx_std_14)
target_compile_options(libdxfrw_security_ac1024_spline_control_point_count_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_security_ac1024_spline_control_point_count_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_security_ac1024_spline_control_point_count_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_security_ac1024_spline_control_point_count_corpus
    COMMAND libdxfrw_security_ac1024_spline_control_point_count_tests
    LABELS "security;dwg;fast;AC1024;generated;spline;control;count;retry"
    TIMEOUT 240)


add_executable(libdxfrw_security_ac1024_leader_point_count_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1024_leader_point_count_security_tests.cpp)
target_compile_features(libdxfrw_security_ac1024_leader_point_count_tests PRIVATE cxx_std_14)
target_compile_options(libdxfrw_security_ac1024_leader_point_count_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_security_ac1024_leader_point_count_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_security_ac1024_leader_point_count_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_security_ac1024_leader_point_count_corpus
    COMMAND libdxfrw_security_ac1024_leader_point_count_tests
    LABELS "security;dwg;fast;AC1024;generated;leader;point;count;retry"
    TIMEOUT 180)


add_executable(libdxfrw_dwg_ac1024_geodata_face_count_security_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1024_geodata_face_count_security_tests.cpp)
target_compile_features(libdxfrw_dwg_ac1024_geodata_face_count_security_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_ac1024_geodata_face_count_security_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_ac1024_geodata_face_count_security_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_ac1024_geodata_face_count_security_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_security_ac1024_geodata_face_count
    COMMAND libdxfrw_dwg_ac1024_geodata_face_count_security_tests
    LABELS "security;dwg;generated;count;limit;retry"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_ac1024_geodata_point_count
    COMMAND libdxfrw_dwg_ac1024_geodata_face_count_security_tests --point-count
    LABELS "security;dwg;generated;count;limit;retry"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_id_buffer_count_security_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_id_buffer_count_security_tests.cpp)
target_compile_features(libdxfrw_dwg_id_buffer_count_security_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_id_buffer_count_security_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_id_buffer_count_security_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_id_buffer_count_security_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_security_ac1024_idbuffer_object_id_count
    COMMAND libdxfrw_dwg_id_buffer_count_security_tests
    LABELS "security;dwg;generated;count;limit;retry"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_hatch_path_count_security_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1024_hatch_path_count_security_tests.cpp)
target_compile_features(libdxfrw_dwg_hatch_path_count_security_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_hatch_path_count_security_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_hatch_path_count_security_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_hatch_path_count_security_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_security_ac1024_hatch_path_count
    COMMAND libdxfrw_dwg_hatch_path_count_security_tests
    LABELS "security;dwg;generated;count;limit;retry"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_ac1024_hatch_polyline_vertex_count
    COMMAND libdxfrw_dwg_hatch_path_count_security_tests --polyline-vertex-count
    LABELS "security;dwg;generated;count;limit;retry"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_ac1024_hatch_boundary_handle_count
    COMMAND libdxfrw_dwg_hatch_path_count_security_tests --boundary-handle-count
    LABELS "security;dwg;generated;count;limit;retry"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_ac1021_hatch_pattern_dash_count
    COMMAND libdxfrw_dwg_hatch_path_count_security_tests --pattern-dash-count
    LABELS "security;dwg;generated;count;limit;retry"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_ac1021_hatch_seed_point_count
    COMMAND libdxfrw_dwg_hatch_path_count_security_tests --seed-point-count
    LABELS "security;dwg;generated;count;limit;retry"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_ac1021_hatch_pattern_line_count
    COMMAND libdxfrw_dwg_hatch_path_count_security_tests --pattern-line-count
    LABELS "security;dwg;generated;count;limit;retry"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_ac1021_hatch_boundary_spline_knot_count
    COMMAND libdxfrw_dwg_hatch_path_count_security_tests --boundary-spline-knot-count
    LABELS "security;dwg;generated;count;limit;retry"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_ac1021_hatch_boundary_spline_control_count
    COMMAND libdxfrw_dwg_hatch_path_count_security_tests --boundary-spline-control-count
    LABELS "security;dwg;generated;count;limit;retry"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_ac1024_hatch_boundary_spline_fit_point_count
    COMMAND libdxfrw_dwg_hatch_path_count_security_tests --boundary-spline-fit-point-count
    LABELS "security;dwg;generated;count;limit;retry"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_ac1021_hatch_gradient_color_count
    COMMAND libdxfrw_dwg_hatch_path_count_security_tests --gradient-color-count
    LABELS "security;dwg;generated;count;limit;retry"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_ac1021_hatch_gradient_text_budget_length
    COMMAND libdxfrw_dwg_hatch_path_count_security_tests --gradient-string-budget-length
    LABELS "security;dwg;generated;length;limit;retry"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_security_ac1021_hatch_gradient_book_text_budget_length
    COMMAND libdxfrw_dwg_hatch_path_count_security_tests --gradient-book-string-budget-length
    LABELS "security;dwg;generated;length;limit;retry"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_security_ac1021_hatch_gradient_name_text_budget_length
    COMMAND libdxfrw_dwg_hatch_path_count_security_tests --gradient-all-field-budget-length
    LABELS "security;dwg;generated;length;limit;retry"
    TIMEOUT 60)


add_executable(libdxfrw_dwg_field_handle_count_security_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_field_handle_count_security_tests.cpp)
target_compile_features(libdxfrw_dwg_field_handle_count_security_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_field_handle_count_security_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_field_handle_count_security_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_field_handle_count_security_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_security_ac1021_field_handle_counts
    COMMAND libdxfrw_dwg_field_handle_count_security_tests
    LABELS "security;dwg;generated;count;limit;retry"
    TIMEOUT 30)


# Optional independently produced large LTYPE_CONTROL callback graph. ODA
# and LibreDWG are external and generated drawings stay in the build tree.
option(LIBDXFRW_ENABLE_ODA_LARGE_LTYPE_CONTROL
    "Enable the ODA and LibreDWG AC1024 large LTYPE control" OFF)
if(LIBDXFRW_ENABLE_ODA_LARGE_LTYPE_CONTROL)
    find_package(Python3 COMPONENTS Interpreter REQUIRED)
    find_program(LIBDXFRW_LARGE_LTYPE_ODA NAMES ODAFileConverter)
    find_program(LIBDXFRW_LARGE_LTYPE_DWGREAD NAMES dwgread)
    if(NOT LIBDXFRW_LARGE_LTYPE_ODA OR NOT LIBDXFRW_LARGE_LTYPE_DWGREAD)
        message(FATAL_ERROR "Large LTYPE control requires ODAFileConverter and dwgread")
    endif()
    add_executable(libdxfrw_dwg_large_ltype_callback_tests
        ${CMAKE_CURRENT_SOURCE_DIR}/dwg_large_ltype_callback_tests.cpp)
    target_compile_features(libdxfrw_dwg_large_ltype_callback_tests PRIVATE cxx_std_17)
    target_compile_options(libdxfrw_dwg_large_ltype_callback_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
    target_include_directories(libdxfrw_dwg_large_ltype_callback_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
    target_link_libraries(libdxfrw_dwg_large_ltype_callback_tests PRIVATE dxfrw)
    add_executable(libdxfrw_ac1024_object_section_probe
        ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1024_object_section_probe.cpp)
    target_compile_features(libdxfrw_ac1024_object_section_probe PRIVATE cxx_std_17)
    target_compile_options(libdxfrw_ac1024_object_section_probe PRIVATE ${LIBDXFRW_WARNING_FLAGS})
    target_include_directories(libdxfrw_ac1024_object_section_probe PRIVATE ${CMAKE_SOURCE_DIR}/src)
    target_link_libraries(libdxfrw_ac1024_object_section_probe PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_large_ltype_oda
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/run_dwg_large_ltype_control.py --source ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dxf/ac1015_helix_freecad_control.dxf --oda ${LIBDXFRW_LARGE_LTYPE_ODA} --dwgread ${LIBDXFRW_LARGE_LTYPE_DWGREAD} --extract $<TARGET_FILE:libdxfrw_ac1024_object_section_probe> --probe $<TARGET_FILE:libdxfrw_dwg_large_ltype_callback_tests> --workdir ${CMAKE_CURRENT_BINARY_DIR}
    LABELS "dwg_read;AC1024;ltype;generated;oda"
    TIMEOUT 300)

endif()

add_executable(libdxfrw_dwg_ltype_ac1021_count_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ltype_ac1021_count_tests.cpp)
target_compile_features(libdxfrw_dwg_ltype_ac1021_count_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_ltype_ac1021_count_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_ltype_ac1021_count_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_ltype_ac1021_count_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_ltype_ac1021_count
    COMMAND libdxfrw_dwg_ltype_ac1021_count_tests
    LABELS "dwg;fast;ltype"
    TIMEOUT 30)


add_executable(libdxfrw_dxf_hatch_boundary_payload_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dxf_hatch_boundary_payload_tests.cpp)
target_compile_features(libdxfrw_dxf_hatch_boundary_payload_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dxf_hatch_boundary_payload_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dxf_hatch_boundary_payload_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dxf_hatch_boundary_payload_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dxf_hatch_boundary_payload
    COMMAND libdxfrw_dxf_hatch_boundary_payload_tests
    LABELS "dxf;fast;geometry"
    TIMEOUT 30)


# Keep the no-version FreeCAD CLI revision policy independently tested from
# full DWG input availability. The source-version mapping is pure policy.
add_executable(libdxfrw_dwg2dxf_version_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg2dxf_version_tests.cpp
)
target_compile_features(libdxfrw_dwg2dxf_version_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg2dxf_version_tests
    PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg2dxf_version_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf
    ${CMAKE_SOURCE_DIR}/src
)
libdxfrw_add_test(NAME dwg2dxf_version_policy
    COMMAND libdxfrw_dwg2dxf_version_tests
    LABELS "cli;fast")


# Keep the concrete dwg2dxf adapter's cross-callback image link alive. The
# source DXF is generated at test time, passed through the real CLI twice, and
# read back through the same adapter; no image/DXF fixture is committed.
# Default-off codec guard; generated drawings exercise the actual replay boundary.
add_executable(libdxfrw_dwg_preview_tests dwg_preview_tests.cpp)
target_compile_features(libdxfrw_dwg_preview_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_preview_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_preview_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_preview_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_preview
    COMMAND libdxfrw_dwg_preview_tests
    LABELS "fast;dwg;preview;transaction" TIMEOUT 30)

add_executable(libdxfrw_dwg_summary_section_tests dwg_summary_section_tests.cpp)
target_compile_features(libdxfrw_dwg_summary_section_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_summary_section_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_summary_section_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_summary_section_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_summary_section
    COMMAND libdxfrw_dwg_summary_section_tests
    LABELS "fast;dwg;summary;transaction" TIMEOUT 30)

add_executable(libdxfrw_dwg_file_dependency_section_tests dwg_file_dependency_section_tests.cpp)
target_compile_features(libdxfrw_dwg_file_dependency_section_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_file_dependency_section_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_file_dependency_section_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_file_dependency_section_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_file_dependency_section
    COMMAND libdxfrw_dwg_file_dependency_section_tests
    LABELS "fast;dwg;section;transaction" TIMEOUT 60)

set(LIBDXFRW_SUMMARY_WITNESS_DIR "" CACHE PATH "Optional pinned SummaryInfo DWG witnesses")
set(LIBDXFRW_SUMMARY_ODA "" CACHE FILEPATH "Optional ODA converter for SummaryInfo qualification")
find_package(Python3 COMPONENTS Interpreter QUIET)
find_program(LIBDXFRW_DWGREAD_EXECUTABLE NAMES dwgread)
if(Python3_Interpreter_FOUND AND LIBDXFRW_DWGREAD_EXECUTABLE)
    set(_summary_witness)
    if(LIBDXFRW_SUMMARY_WITNESS_DIR)
        list(APPEND _summary_witness --directory ${LIBDXFRW_SUMMARY_WITNESS_DIR})
    endif()
    if(LIBDXFRW_SUMMARY_ODA)
        list(APPEND _summary_witness --oda-converter ${LIBDXFRW_SUMMARY_ODA})
    endif()
    libdxfrw_add_test(NAME libdxfrw_dwg_summary_libredwg
        COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/dwg_summary_reference.py
            --probe $<TARGET_FILE:libdxfrw_dwg_summary_section_tests>
            --dwgread ${LIBDXFRW_DWGREAD_EXECUTABLE} ${_summary_witness}
        LABELS "dwg;fast;summary;external" TIMEOUT 120)
endif()

add_executable(libdxfrw_dxf_thumbnail_section_tests dxf_thumbnail_section_tests.cpp)
target_compile_features(libdxfrw_dxf_thumbnail_section_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dxf_thumbnail_section_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dxf_thumbnail_section_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dxf_thumbnail_section_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dxf_thumbnail_section
    COMMAND libdxfrw_dxf_thumbnail_section_tests
    LABELS "fast;dxf;thumbnail;transaction" TIMEOUT 30)

add_executable(libdxfrw_no_raw_sections_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dxf_no_raw_sections_tests.cpp)
target_compile_features(libdxfrw_no_raw_sections_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_no_raw_sections_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_no_raw_sections_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_no_raw_sections_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_no_raw_sections
    COMMAND libdxfrw_no_raw_sections_tests
    LABELS "dxf;fast;transaction"
    TIMEOUT 30)


include(${CMAKE_SOURCE_DIR}/cmake/libdxfrwTestAdapter.cmake)
# The generated document exercises the same source-frame checks in a clean
# checkout. Producer witnesses remain available as an additional pinned lane.
set(LIBDXFRW_DWG_SOURCE_FIXTURE_DIR "" CACHE PATH
    "Directory containing the pinned title_block-iso.dwg and lineweights.dwg")
if(LIBDXFRW_DWG_SOURCE_FIXTURE_DIR)
    set(_title_source "${LIBDXFRW_DWG_SOURCE_FIXTURE_DIR}/title_block-iso.dwg")
    set(_lineweights_source "${LIBDXFRW_DWG_SOURCE_FIXTURE_DIR}/lineweights.dwg")
    foreach(_fixture IN ITEMS _title_source _lineweights_source)
        if(NOT EXISTS "${${_fixture}}")
            message(FATAL_ERROR "Missing pinned DWG source fixture: ${${_fixture}}")
        endif()
        file(SHA256 "${${_fixture}}" _digest)
        if((_fixture STREQUAL "_title_source" AND NOT _digest STREQUAL
                "b874d82c5ee04f8a4fa6e907408c4ed770ee8208740fe4e1eb0f96fb2f793bc2")
            OR (_fixture STREQUAL "_lineweights_source" AND NOT _digest STREQUAL
                "ad2656f141675aeda06ede347f8921516700b60a0f5ba17af042419be5397b4d"))
            message(FATAL_ERROR "Wrong SHA-256 for pinned DWG source fixture: ${${_fixture}}")
        endif()
    endforeach()
endif()

add_executable(libdxfrw_pr106_generated_source ${CMAKE_CURRENT_SOURCE_DIR}/pr106_generated_source.cpp)
target_compile_features(libdxfrw_pr106_generated_source PRIVATE cxx_std_17)
target_compile_options(libdxfrw_pr106_generated_source PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_pr106_generated_source PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_pr106_generated_source PRIVATE dxfrw)
set(_generated_source "${CMAKE_CURRENT_BINARY_DIR}/pr106-generated-source.dwg")
set(_other_source "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dwg/ordinary_enc_AC1021.dwg")
libdxfrw_add_test(NAME libdxfrw_pr106_generated_source_setup
    COMMAND libdxfrw_pr106_generated_source ${_generated_source}
    LABELS "fast;dwg;source" TIMEOUT 30)
set_tests_properties(libdxfrw_pr106_generated_source_setup PROPERTIES
    FIXTURES_SETUP pr106_generated_source)

add_executable(libdxfrw_dwg_ac1024_dictionary_source_verify_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1024_dictionary_source_verify_tests.cpp)
target_compile_features(libdxfrw_dwg_ac1024_dictionary_source_verify_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_ac1024_dictionary_source_verify_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_ac1024_dictionary_source_verify_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_ac1024_dictionary_source_verify_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_ac1024_dictionary_source_verify
    COMMAND libdxfrw_dwg_ac1024_dictionary_source_verify_tests ${_generated_source} --generated
    LABELS "fast;dwg;dictionary;source"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_block_preview_delivery_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_block_preview_delivery_tests.cpp)
target_compile_features(libdxfrw_dwg_block_preview_delivery_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_block_preview_delivery_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_block_preview_delivery_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_block_preview_delivery_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_block_preview_delivery
    COMMAND libdxfrw_dwg_block_preview_delivery_tests ${_generated_source} --generated
    LABELS "dwg;fast;block"
    TIMEOUT 30)

add_executable(libdxfrw_dwg_ac1024_empty_xrecord_source_verify_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1024_empty_xrecord_source_verify_tests.cpp)
target_compile_features(libdxfrw_dwg_ac1024_empty_xrecord_source_verify_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_ac1024_empty_xrecord_source_verify_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_ac1024_empty_xrecord_source_verify_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_ac1024_empty_xrecord_source_verify_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_ac1024_empty_xrecord_source_verify
    COMMAND libdxfrw_dwg_ac1024_empty_xrecord_source_verify_tests
    LABELS "dwg;fast;xrecord"
    TIMEOUT 30)

add_executable(libdxfrw_dwg_ac1024_empty_sortents_source_verify_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1024_empty_sortents_source_verify_tests.cpp)
target_compile_features(libdxfrw_dwg_ac1024_empty_sortents_source_verify_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_ac1024_empty_sortents_source_verify_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_ac1024_empty_sortents_source_verify_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_ac1024_empty_sortents_source_verify_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_ac1024_empty_sortents_source_verify
    COMMAND libdxfrw_dwg_ac1024_empty_sortents_source_verify_tests ${_generated_source} --generated
    LABELS "fast;dwg;sortents;source"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_ac1024_layer_control_source_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1024_layer_control_source_tests.cpp)
target_compile_features(libdxfrw_dwg_ac1024_layer_control_source_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_ac1024_layer_control_source_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_ac1024_layer_control_source_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_ac1024_layer_control_source_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_ac1024_layer_control_source
    COMMAND libdxfrw_dwg_ac1024_layer_control_source_tests ${_generated_source} ${_other_source} --generated
    LABELS "fast;dwg;layer;control;source"
    TIMEOUT 30)

libdxfrw_add_test(NAME dwg2dxf_ac1024_layer_control_source_session
    COMMAND libdxfrw_dwg2dxf_adapter_tests --layer-control-source-session ${_generated_source}
    LABELS "fast;dwg;layer;control;adapter;source"
    TIMEOUT 45)


set_tests_properties(
    libdxfrw_dwg_ac1024_dictionary_source_verify
    libdxfrw_dwg_block_preview_delivery
    libdxfrw_dwg_ac1024_empty_sortents_source_verify
    libdxfrw_dwg_ac1024_layer_control_source
    dwg2dxf_ac1024_layer_control_source_session
    PROPERTIES FIXTURES_REQUIRED pr106_generated_source)

if(LIBDXFRW_DWG_SOURCE_FIXTURE_DIR)
    libdxfrw_add_test(NAME libdxfrw_dwg_ac1024_dictionary_real_source_verify
        COMMAND libdxfrw_dwg_ac1024_dictionary_source_verify_tests ${_title_source}
        LABELS "dwg;dictionary;source;producer" TIMEOUT 30)
    libdxfrw_add_test(NAME libdxfrw_dwg_block_preview_real_source_delivery
        COMMAND libdxfrw_dwg_block_preview_delivery_tests ${_title_source}
        LABELS "dwg;block;source;producer" TIMEOUT 30)
    libdxfrw_add_test(NAME libdxfrw_dwg_ac1024_empty_sortents_real_source_verify
        COMMAND libdxfrw_dwg_ac1024_empty_sortents_source_verify_tests ${_title_source}
        LABELS "dwg;sortents;source;producer" TIMEOUT 30)
    libdxfrw_add_test(NAME libdxfrw_dwg_ac1024_layer_control_real_source
        COMMAND libdxfrw_dwg_ac1024_layer_control_source_tests ${_title_source} ${_lineweights_source}
        LABELS "dwg;layer;control;source;producer" TIMEOUT 30)
    libdxfrw_add_test(NAME dwg2dxf_ac1024_layer_control_real_source_session
        COMMAND libdxfrw_dwg2dxf_adapter_tests --layer-control-source-session ${_title_source}
        LABELS "dwg;layer;control;adapter;source;producer" TIMEOUT 45)
endif()


add_executable(libdxfrw_dxf_empty_named_sortents_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dxf_empty_named_sortents_tests.cpp)
target_compile_features(libdxfrw_dxf_empty_named_sortents_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dxf_empty_named_sortents_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dxf_empty_named_sortents_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dxf_empty_named_sortents_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dxf_empty_named_sortents
    COMMAND libdxfrw_dxf_empty_named_sortents_tests
    LABELS "fast;dxf;sortents;transaction"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_dictionary_cloning_source_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_dictionary_cloning_source_tests.cpp
    ${_libdxfrw_test_adapter_source})
target_compile_features(libdxfrw_dwg_dictionary_cloning_source_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_dictionary_cloning_source_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_dictionary_cloning_source_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_dictionary_cloning_source_tests PRIVATE dxfrw)
libdxfrw_check_test_adapter_context(libdxfrw_dwg_dictionary_cloning_source_tests)
libdxfrw_add_test(NAME libdxfrw_dwg_dictionary_cloning_source
    COMMAND libdxfrw_dwg_dictionary_cloning_source_tests ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dwg/librecad-layer-flags-ac1012.dwg ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dwg/librecad-layer-flags-ac1014.dwg ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dwg/generated-dictionary-zero-ac1015.dwg ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dwg/mpolygon_solid.dwg
    LABELS "fast;dwg;dictionary;source;fixture"
    TIMEOUT 30)


# Invoked by the scratch whole-file mutation harness; no binary fixtures.
add_executable(libdxfrw_dwg_physical_source_file_retry
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_physical_source_file_retry.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_physical_source_consumer.cpp)
target_compile_features(libdxfrw_dwg_physical_source_file_retry PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_physical_source_file_retry PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_physical_source_file_retry PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_physical_source_file_retry PRIVATE dxfrw)

add_executable(libdxfrw_dwg_ac1024_layer_binding_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1024_layer_binding_tests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1024_layer_binding_allocator.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_physical_source_consumer.cpp
    ${_libdxfrw_test_adapter_source})
target_compile_features(libdxfrw_dwg_ac1024_layer_binding_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_ac1024_layer_binding_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_ac1024_layer_binding_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_ac1024_layer_binding_tests PRIVATE dxfrw)
libdxfrw_check_test_adapter_context(libdxfrw_dwg_ac1024_layer_binding_tests)
libdxfrw_add_test(NAME libdxfrw_dwg_ac1024_layer_source_binding
    COMMAND libdxfrw_dwg_ac1024_layer_binding_tests ${CMAKE_CURRENT_BINARY_DIR}/ac1024-layer-binding-scratch
    LABELS "fast;dwg;layer;generated;source;transaction"
    TIMEOUT 30)


# Locally authored ODA-produced AC1024 MINSERT source, not redistributed.
# This opt-in lane changes neither the default test list nor output qualification.
option(LIBDXFRW_ENABLE_EXTERNAL_AC1024_MINSERT_CONTROL
    "Enable selected ODA AC1024 MINSERT callback witness" OFF)
set(LIBDXFRW_AC1024_MINSERT_SOURCE "" CACHE FILEPATH
    "External authored ODA AC1024 MINSERT witness")
set(LIBDXFRW_AC1024_MINSERT_EXPECTED_SHA256
    "ab74496b6f9d92557a1a7358cf9b1b46922c20451f8bd632b34239bd8a15767e"
    CACHE STRING "Expected SHA-256 of the selected external MINSERT witness")
if(LIBDXFRW_ENABLE_EXTERNAL_AC1024_MINSERT_CONTROL)
    string(LENGTH "${LIBDXFRW_AC1024_MINSERT_EXPECTED_SHA256}" _minsert_hash_length)
    if(NOT _minsert_hash_length EQUAL 64 OR NOT LIBDXFRW_AC1024_MINSERT_EXPECTED_SHA256 MATCHES "^[0-9a-f]+$")
        message(FATAL_ERROR "MINSERT expected SHA-256 must be 64 lowercase hexadecimal characters")
    endif()
    if(NOT EXISTS "${LIBDXFRW_AC1024_MINSERT_SOURCE}")
        message(FATAL_ERROR "Set LIBDXFRW_AC1024_MINSERT_SOURCE to the documented witness")
    endif()
    file(SHA256 "${LIBDXFRW_AC1024_MINSERT_SOURCE}" _minsert_source_sha256)
    if(NOT _minsert_source_sha256 STREQUAL LIBDXFRW_AC1024_MINSERT_EXPECTED_SHA256)
        message(FATAL_ERROR "AC1024 MINSERT witness SHA-256 does not match the expected digest")
    endif()
    add_executable(libdxfrw_dwg_ac1024_minsert_callback_tests
        ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1024_minsert_callback_tests.cpp)
    target_compile_features(libdxfrw_dwg_ac1024_minsert_callback_tests PRIVATE cxx_std_17)
    target_compile_options(libdxfrw_dwg_ac1024_minsert_callback_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
    target_include_directories(libdxfrw_dwg_ac1024_minsert_callback_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
    target_link_libraries(libdxfrw_dwg_ac1024_minsert_callback_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_ac1024_minsert_producer_callbacks
    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${LIBDXFRW_AC1024_MINSERT_SOURCE}" "-DEXPECTED_SHA256=${LIBDXFRW_AC1024_MINSERT_EXPECTED_SHA256}" "-DTEST_EXECUTABLE=$<TARGET_FILE:libdxfrw_dwg_ac1024_minsert_callback_tests>" -P "${CMAKE_CURRENT_SOURCE_DIR}/run_ac1024_minsert_callback_test.cmake"
    LABELS "dwg;external;source;transaction"
    TIMEOUT 60)

    find_program(LIBDXFRW_MINSERT_DWGREAD NAMES dwgread)
    find_program(LIBDXFRW_MINSERT_LIBREDWG_DWG2DXF NAMES dwg2dxf)
    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(LIBDXFRW_MINSERT_DWGREAD AND LIBDXFRW_MINSERT_LIBREDWG_DWG2DXF AND Python3_Interpreter_FOUND)
libdxfrw_add_test(NAME libdxfrw_dwg_ac1024_minsert_libredwg
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1024_minsert_libredwg_check.py" "${LIBDXFRW_MINSERT_DWGREAD}" "${LIBDXFRW_MINSERT_LIBREDWG_DWG2DXF}" "${LIBDXFRW_AC1024_MINSERT_SOURCE}" "${CMAKE_CURRENT_BINARY_DIR}/ac1024-minsert-libredwg" "${LIBDXFRW_AC1024_MINSERT_EXPECTED_SHA256}"
    LABELS "dwg;external;source;independent"
    TIMEOUT 60)

    endif()
endif()

# Optional locally authored ODA-converted source and checksum-valid mutants.
# These inputs are not redistributed. This lane checks one source edge only.
option(LIBDXFRW_ENABLE_EXTERNAL_AC1024_LINE_LAYER_CONTROL
    "Enable selected AC1024 LINE/LAYER source-edge controls" OFF)
set(LIBDXFRW_AC1024_LINE_LAYER_SOURCE "" CACHE FILEPATH "External AC1024 LINE source")
set(LIBDXFRW_AC1024_LINE_LAYER_ROLE_MUTANT "" CACHE FILEPATH "External role mutant")
set(LIBDXFRW_AC1024_LINE_LAYER_TARGET_MUTANT "" CACHE FILEPATH "External target mutant")
if(LIBDXFRW_ENABLE_EXTERNAL_AC1024_LINE_LAYER_CONTROL)
    libdxfrw_require_test_cli(LIBDXFRW_ENABLE_EXTERNAL_AC1024_LINE_LAYER_CONTROL)
    foreach(_line_layer_input IN ITEMS LIBDXFRW_AC1024_LINE_LAYER_SOURCE
            LIBDXFRW_AC1024_LINE_LAYER_ROLE_MUTANT LIBDXFRW_AC1024_LINE_LAYER_TARGET_MUTANT)
        if(NOT EXISTS "${${_line_layer_input}}")
            message(FATAL_ERROR "Set ${_line_layer_input} to an existing AC1024 input")
        endif()
    endforeach()
libdxfrw_add_test(NAME libdxfrw_dwg_ac1024_line_layer_reader_identity
    COMMAND libdxfrw_dwg_ac1024_layer_binding_tests --native-bound-line "${LIBDXFRW_AC1024_LINE_LAYER_SOURCE}" "${LIBDXFRW_AC1024_LINE_LAYER_ROLE_MUTANT}" "${LIBDXFRW_AC1024_LINE_LAYER_TARGET_MUTANT}"
    LABELS "dwg;layer;source;external;transaction"
    TIMEOUT 60)
    set(LIBDXFRW_AC1024_BLOCK_MUTANT_DIR "" CACHE PATH
        "Optional directory of four checksum-resealed BLOCK source mutants")
    if(LIBDXFRW_AC1024_BLOCK_MUTANT_DIR)
        foreach(_block_mutant control-role control-target member-role member-target)
            if(NOT EXISTS "${LIBDXFRW_AC1024_BLOCK_MUTANT_DIR}/block-${_block_mutant}.dwg")
                message(FATAL_ERROR "Missing block-${_block_mutant}.dwg in mutant directory")
            endif()
        endforeach()
libdxfrw_add_test(NAME libdxfrw_dwg_ac1024_block_source_mutants
    COMMAND libdxfrw_dwg_ac1024_layer_binding_tests --native-block-mutants "${LIBDXFRW_AC1024_LINE_LAYER_SOURCE}" "${LIBDXFRW_AC1024_BLOCK_MUTANT_DIR}/block-control-role.dwg" "${LIBDXFRW_AC1024_BLOCK_MUTANT_DIR}/block-control-target.dwg" "${LIBDXFRW_AC1024_BLOCK_MUTANT_DIR}/block-member-role.dwg" "${LIBDXFRW_AC1024_BLOCK_MUTANT_DIR}/block-member-target.dwg"
    LABELS "dwg;external;source;transaction")

    endif()
    set(LIBDXFRW_AC1024_OBSERVATION_SHAPES_DIR "" CACHE PATH
        "Optional directory of ODA-converted empty, circle, and multi-LINE sources")
    if(LIBDXFRW_AC1024_OBSERVATION_SHAPES_DIR)
        foreach(_shape empty circle multi)
            if(NOT EXISTS "${LIBDXFRW_AC1024_OBSERVATION_SHAPES_DIR}/${_shape}.dwg")
                message(FATAL_ERROR "Missing ${_shape}.dwg in observation shapes directory")
            endif()
        endforeach()
libdxfrw_add_test(NAME libdxfrw_dwg_ac1024_observation_shapes
    COMMAND libdxfrw_dwg_ac1024_layer_binding_tests --native-observation-shapes "${LIBDXFRW_AC1024_OBSERVATION_SHAPES_DIR}/empty.dwg" "${LIBDXFRW_AC1024_OBSERVATION_SHAPES_DIR}/circle.dwg" "${LIBDXFRW_AC1024_OBSERVATION_SHAPES_DIR}/multi.dwg"
    LABELS "dwg;external;source;transaction")

    endif()
    set(LIBDXFRW_AC1024_CLAYER_MUTANT_DIR "" CACHE PATH
        "Optional directory with role, target and CRC HEADER mutants")
    if(LIBDXFRW_AC1024_CLAYER_MUTANT_DIR)
        foreach(_clayer_mutant role target crc)
            if(NOT EXISTS "${LIBDXFRW_AC1024_CLAYER_MUTANT_DIR}/clayer-${_clayer_mutant}.dwg")
                message(FATAL_ERROR "Missing clayer-${_clayer_mutant}.dwg")
            endif()
        endforeach()
libdxfrw_add_test(NAME libdxfrw_dwg_ac1024_clayer_source_binding
    COMMAND libdxfrw_dwg_ac1024_layer_binding_tests --native-clayer "${LIBDXFRW_AC1024_LINE_LAYER_SOURCE}" "${LIBDXFRW_AC1024_CLAYER_MUTANT_DIR}/clayer-role.dwg" "${LIBDXFRW_AC1024_CLAYER_MUTANT_DIR}/clayer-target.dwg" "${LIBDXFRW_AC1024_CLAYER_MUTANT_DIR}/clayer-crc.dwg"
    LABELS "dwg;external;source;transaction"
    TIMEOUT 60)

libdxfrw_add_test(NAME dwg2dxf_ac1024_clayer_destination
    COMMAND ${CMAKE_COMMAND} -DDWG2DXF=$<TARGET_FILE:dwg2dxf> -DSOURCE=${LIBDXFRW_AC1024_LINE_LAYER_SOURCE} -DROLE=${LIBDXFRW_AC1024_LINE_LAYER_ROLE_MUTANT} -DTARGET=${LIBDXFRW_AC1024_LINE_LAYER_TARGET_MUTANT} -DCLAYER_ROLE=${LIBDXFRW_AC1024_CLAYER_MUTANT_DIR}/clayer-role.dwg -DCLAYER_TARGET=${LIBDXFRW_AC1024_CLAYER_MUTANT_DIR}/clayer-target.dwg -DCLAYER_CRC=${LIBDXFRW_AC1024_CLAYER_MUTANT_DIR}/clayer-crc.dwg -DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}/ac1024-clayer-destination -P ${CMAKE_CURRENT_SOURCE_DIR}/run_dwg_ac1024_line_layer_debug.cmake
    LABELS "dwg;external;source;transaction"
    TIMEOUT 60)

    endif()
libdxfrw_add_test(NAME dwg2dxf_ac1024_line_layer_debug_projection
    COMMAND ${CMAKE_COMMAND} -DDWG2DXF=$<TARGET_FILE:dwg2dxf> -DSOURCE=${LIBDXFRW_AC1024_LINE_LAYER_SOURCE} -DROLE=${LIBDXFRW_AC1024_LINE_LAYER_ROLE_MUTANT} -DTARGET=${LIBDXFRW_AC1024_LINE_LAYER_TARGET_MUTANT} -DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}/ac1024-line-layer-debug -P ${CMAKE_CURRENT_SOURCE_DIR}/run_dwg_ac1024_line_layer_debug.cmake
    LABELS "dwg;layer;source;external;transaction"
    TIMEOUT 60)

endif()
add_executable(libdxfrw_dwg_ac1024_plotstyle_graph_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1024_plotstyle_graph_tests.cpp
    ${_libdxfrw_test_adapter_source})
target_compile_features(libdxfrw_dwg_ac1024_plotstyle_graph_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_ac1024_plotstyle_graph_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_ac1024_plotstyle_graph_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_ac1024_plotstyle_graph_tests PRIVATE dxfrw)
libdxfrw_check_test_adapter_context(libdxfrw_dwg_ac1024_plotstyle_graph_tests)
libdxfrw_add_test(NAME libdxfrw_dwg_ac1024_plotstyle_graph
    COMMAND libdxfrw_dwg_ac1024_plotstyle_graph_tests ${CMAKE_CURRENT_BINARY_DIR}/ac1024-plotstyle-graph-scratch
    LABELS "fast;dwg;plotstyle;generated;graph;transaction"
    TIMEOUT 30)

add_executable(libdxfrw_ac1021_group_polyline_dxf_readback_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/ac1021_group_polyline_dxf_readback_tests.cpp
    ${_libdxfrw_test_adapter_source})
target_compile_features(libdxfrw_ac1021_group_polyline_dxf_readback_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_ac1021_group_polyline_dxf_readback_tests
    PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_ac1021_group_polyline_dxf_readback_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_ac1021_group_polyline_dxf_readback_tests PRIVATE dxfrw)

add_executable(libdxfrw_xdata_scalar_profile_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dxf_xdata_scalar_profile_tests.cpp)
target_compile_features(libdxfrw_xdata_scalar_profile_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_xdata_scalar_profile_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_xdata_scalar_profile_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_xdata_scalar_profile_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_xdata_scalar_profile
    COMMAND libdxfrw_xdata_scalar_profile_tests
    LABELS "fast;dxf;xdata;regression")

add_executable(libdxfrw_xdata_int16_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dxf_xdata_int16_tests.cpp
    ${_libdxfrw_test_adapter_source})
target_compile_features(libdxfrw_xdata_int16_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_xdata_int16_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_xdata_int16_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_xdata_int16_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_xdata_int16_exact_numeric
    COMMAND libdxfrw_xdata_int16_tests
    LABELS "fast;dxf;xdata;transaction"
    TIMEOUT 20)

libdxfrw_add_test(NAME libdxfrw_xdata_int16_compat_allocation
    COMMAND libdxfrw_xdata_int16_tests --compat-allocation
    LABELS "dxf;xdata;allocation;transaction"
    TIMEOUT 240)

add_executable(libdxfrw_mline_source_dependency_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dxf_mline_source_dependency_tests.cpp
    ${_libdxfrw_test_adapter_source}
)
target_compile_features(libdxfrw_mline_source_dependency_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_mline_source_dependency_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_mline_source_dependency_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_mline_source_dependency_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_mline_source_dependency
    COMMAND libdxfrw_mline_source_dependency_tests
    LABELS "dxf;fast")


# Optional independent producer/reader witness; drawings stay in the build tree.
option(LIBDXFRW_ENABLE_ODA_TILTED_MLINE_CONTROL
    "Enable ODA and LibreDWG AC1018/AC1021/AC1024/AC1027/AC1032 tilted MLINE control" OFF)
if(LIBDXFRW_ENABLE_ODA_TILTED_MLINE_CONTROL)
    find_package(Python3 COMPONENTS Interpreter REQUIRED)
    find_program(LIBDXFRW_TILTED_MLINE_ODA NAMES ODAFileConverter)
    find_program(LIBDXFRW_TILTED_MLINE_DWGREAD NAMES dwgread)
    if(NOT LIBDXFRW_TILTED_MLINE_ODA OR NOT LIBDXFRW_TILTED_MLINE_DWGREAD)
        message(FATAL_ERROR "Tilted MLINE control requires ODAFileConverter and dwgread")
    endif()
    add_executable(libdxfrw_dwg_tilted_mline_callback_tests
        ${CMAKE_CURRENT_SOURCE_DIR}/dwg_tilted_mline_callback_tests.cpp)
    target_compile_features(libdxfrw_dwg_tilted_mline_callback_tests PRIVATE cxx_std_17)
    target_compile_options(libdxfrw_dwg_tilted_mline_callback_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
    target_include_directories(libdxfrw_dwg_tilted_mline_callback_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
    target_link_libraries(libdxfrw_dwg_tilted_mline_callback_tests PRIVATE dxfrw)
    add_executable(libdxfrw_dwg_tilted_mline_objects_probe
        ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1024_object_section_probe.cpp)
    target_compile_features(libdxfrw_dwg_tilted_mline_objects_probe PRIVATE cxx_std_17)
    target_compile_options(libdxfrw_dwg_tilted_mline_objects_probe PRIVATE ${LIBDXFRW_WARNING_FLAGS})
    target_include_directories(libdxfrw_dwg_tilted_mline_objects_probe PRIVATE ${CMAKE_SOURCE_DIR}/src)
    target_link_libraries(libdxfrw_dwg_tilted_mline_objects_probe PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_tilted_mline_oda
    COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/run_dwg_tilted_mline_control.py --source ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dxf/ac1015_helix_freecad_control.dxf --oda ${LIBDXFRW_TILTED_MLINE_ODA} --dwgread ${LIBDXFRW_TILTED_MLINE_DWGREAD} --probe $<TARGET_FILE:libdxfrw_dwg_tilted_mline_callback_tests> --objects-probe $<TARGET_FILE:libdxfrw_dwg_tilted_mline_objects_probe> --workdir ${CMAKE_CURRENT_BINARY_DIR}
    LABELS "dwg_read;AC1018;AC1021;AC1024;AC1027;AC1032;mline;generated;oda"
    TIMEOUT 300)

endif()
libdxfrw_add_test(NAME libdxfrw_mline_layer_source_live
    COMMAND libdxfrw_mline_source_dependency_tests --layer-source-live
    LABELS "dxf;fast"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_mline_layer_carrier_geometry_guard
    COMMAND libdxfrw_mline_source_dependency_tests --mline-layer-carrier-geometry-guard
    LABELS "dxf;fast;transaction"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_mline_dictionary_carrier_geometry_guard
    COMMAND libdxfrw_mline_source_dependency_tests --mline-dictionary-carrier-geometry-guard
    LABELS "dxf;fast;transaction"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_mline_ltype_provider_geometry_guard
    COMMAND libdxfrw_mline_source_dependency_tests --mline-ltype-provider-geometry-guard
    LABELS "dxf;fast;transaction"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_mline_style_body_geometry_guard
    COMMAND libdxfrw_mline_source_dependency_tests --mline-style-body-geometry-guard
    LABELS "dxf;fast;transaction"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_mline_entity_carrier_geometry_guard
    COMMAND libdxfrw_mline_source_dependency_tests --mline-entity-carrier-geometry-guard
    LABELS "dxf;fast;transaction"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_mline_consumer_census_budget_guard
    COMMAND libdxfrw_mline_source_dependency_tests --mline-consumer-census-budget-guard
    LABELS "dxf;fast;transaction;resource-budget"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_mline_ltype_source_live
    COMMAND libdxfrw_mline_source_dependency_tests --ltype-source-live
    LABELS "dxf;fast"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_mline_root_dictionary_source_live
    COMMAND libdxfrw_mline_source_dependency_tests --mline-root-dictionary-source-live
    LABELS "dxf;fast"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_mline_style_dictionary_source_live
    COMMAND libdxfrw_mline_source_dependency_tests --mline-style-dictionary-source-live
    LABELS "dxf;fast"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_mline_style_body_source_live
    COMMAND libdxfrw_mline_source_dependency_tests --mline-style-body-source-live
    LABELS "dxf;fast"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_mline_deleted_consumer_geometry_guard
    COMMAND libdxfrw_mline_source_dependency_tests --mline-deleted-consumer-geometry-guard
    LABELS "dxf;fast;transaction"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_mline_raw_section_geometry_guard
    COMMAND libdxfrw_mline_source_dependency_tests --mline-raw-section-geometry-guard
    LABELS "dxf;fast;transaction"
    TIMEOUT 30)


libdxfrw_add_test(NAME libdxfrw_ltype_forward_style_identity
    COMMAND libdxfrw_dxf_fixture_tests --ltype-style-handle-remap
    LABELS "dxf;fast;transaction"
    TIMEOUT 30)


# A WCS POLYLINE cannot silently shed a non-default extrusion vector. The
# runtime-authored ASCII/Binary control checks atomic refusal, corrected retry
# on the same adapter, and typed vertex readback; no drawing fixture is added.
libdxfrw_add_test(NAME libdxfrw_polyline_wcs_extrusion_loss_guard
    COMMAND libdxfrw_dxf_fixture_tests --polyline-wcs-extrusion-loss-guard
    LABELS "dxf;fast;transaction"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_polyline_vertex_role_closure
    COMMAND libdxfrw_dxf_fixture_tests --polyline-vertex-role-closure
    LABELS "dxf;fast;transaction"
    TIMEOUT 30)


# The source and output are authored at runtime. This selected AC1027 profile
# proves consumed MLINE group-41 reprojection in ASCII/binary, plus atomic
# refusal and same-adapter retry controls; it adds no drawing fixture.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_offset_projection
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-offset-projection
    LABELS "dxf;fast;transaction"
    TIMEOUT 30)


# Generated at runtime from the selected AC1027 MLINE profile. This proves
# consumed-style offset reprojection with documented cap-suppression flags,
# exact physical group-71/group-41 output and semantic readback, refusal and
# rollback for closed/unknown flags, and same-adapter retry behavior.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_offset_cap_flags
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-offset-cap-flags
    LABELS "dxf;fast;transaction"
    TIMEOUT 30)


# Generated AC1027 sources isolate the interaction between group 71 and
# group-72 vertex counts 2 and 4; the existing consumed-offset selector covers
# the three-vertex profile. These runtime sources add no drawing fixtures.
libdxfrw_add_test(NAME libdxfrw_mline_vertex_flag_profiles
    COMMAND libdxfrw_dxf_fixture_tests --mline-vertex-flag-profiles
    LABELS "dxf;fast;transaction"
    TIMEOUT 30)


# Runtime-authored simple fill boundaries are projected with the documented
# group-41 parameter rule. Cut intervals and mismatched profiles remain refused.
libdxfrw_add_test(NAME libdxfrw_mline_fill_parameter_profiles
    COMMAND libdxfrw_dxf_fixture_tests --mline-fill-parameter-profiles
    LABELS "dxf;fast;transaction"
    TIMEOUT 30)


# Generated at runtime from the selected AC1027 MLINE profiles. This proves
# offset reprojection when retargeting group 340, including documented
# start/end-cap suppression flags, exact redundant group-2/reference/geometry
# output, fresh readback, closed/unknown-flag refusal, rollback and same-adapter
# retry.
libdxfrw_add_test(NAME libdxfrw_mline_retarget_offset_projection
    COMMAND libdxfrw_dxf_fixture_tests --mline-retarget-offset-projection
    LABELS "dxf;fast;transaction"
    TIMEOUT 30)


# Runtime-generated AC1027 retarget profile changes the target's start/end
# angles and verifies projections with documented MLINE cap-suppression flags.
# Check endpoint miters, group-41 values, exact output, and failure/retry.
libdxfrw_add_test(NAME libdxfrw_mline_retarget_angle_projection
    COMMAND libdxfrw_dxf_fixture_tests --mline-retarget-angle-projection
    LABELS "dxf;fast;transaction"
    TIMEOUT 60)


# Runtime-generated AC1027 MLINESTYLE retarget with one appended element.
# Verify style ownership, group 73/74/75/41 output, preserved redundant names,
# fresh readback, rollback and retry across source/output encodings.
libdxfrw_add_test(NAME libdxfrw_mline_retarget_append_projection
    COMMAND libdxfrw_dxf_fixture_tests --mline-retarget-append-projection
    LABELS "dxf;fast;transaction"
    TIMEOUT 60)


# Runtime-generated AC1027 retarget from three- through thirty-two-element styles
# after the selected middle or all single-deletion removals. Verify projected
# parameters, exact references/readback and failure/retry controls.
libdxfrw_add_test(NAME libdxfrw_mline_retarget_removal_projection
    COMMAND libdxfrw_dxf_fixture_tests --mline-retarget-removal-projection
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)


# Runtime-generated AC1027 MLINE consumers qualify the documented closed and
# cap-suppression group-71 edits in ASCII/binary, with literal output, fresh
# readback, destination rollback and same-adapter retry. No fixture is stored.
libdxfrw_add_test(NAME libdxfrw_mline_flag_edits
    COMMAND libdxfrw_dxf_fixture_tests --mline-flag-edits
    LABELS "dxf;fast;transaction"
    TIMEOUT 30)


# Runtime-generated AC1027 profile for appending one style element consumed by
# open, uncut MLINEs. It checks 73/74/41/75/42 output, bottom-offset rebasing,
# readback, refusal and same-adapter retry without adding fixture drawings.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_append
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-append
    LABELS "dxf;fast;transaction"
    TIMEOUT 30)


# Runtime-generated AC1027 2-to-3 consumed-style append profiles preserve
# documented MLINE start/end-cap suppression flags. Prove ASCII/binary
# output/readback, closed/unknown refusal, rollback, and same-adapter retry.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_append_cap_flags
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-append-cap-flags
    LABELS "dxf;fast;transaction"
    TIMEOUT 30)


# Runtime-generated AC1027 profile for appending two tail elements to a style
# consumed by open, uncut MLINEs. It checks offset rebasing, full parameter
# arrays, output/readback and failure/retry behavior without committed fixtures.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_multi_append
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-multi-append
    LABELS "dxf;fast;transaction"
    TIMEOUT 30)


# Runtime-generated AC1027 profile for appending three tail elements to a
# consumed two-element style. It checks projected parameters, output/readback,
# failure/retry, and rollback without fixture files.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_triple_append
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-triple-append
    LABELS "dxf;fast;transaction"
    TIMEOUT 30)


# Runtime-generated AC1027 profile for appending four tail elements to a
# consumed two-element style. It verifies six-element output/readback, exact
# MLINE parameters, failure rollback and retry behavior.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_quad_append
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-quad-append
    LABELS "dxf;fast;transaction"
    TIMEOUT 30)


# Runtime-generated AC1027 profile for appending five tail elements to a
# consumed two-element style. It verifies seven-element output/readback, exact
# provider and MLINE parameter fields, failure rollback and retry without
# committing fixture files.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_quint_append
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-quint-append
    LABELS "dxf;fast;transaction"
    TIMEOUT 30)


# Runtime-generated AC1027 profile for appending six tail elements to a
# consumed two-element style. It verifies eight-element output/readback, exact
# provider and MLINE parameter fields, failure rollback and retry without
# committing fixture files.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_sext_append
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-sext-append
    LABELS "dxf;fast;transaction"
    TIMEOUT 30)


# Runtime-generated AC1027 profile for appending seven tail elements to a
# consumed two-element style. It verifies nine-element output/readback, exact
# provider and MLINE parameter fields, failure rollback and retry without
# committing fixture files.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_sept_append
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-sept-append
    LABELS "dxf;fast;transaction"
    TIMEOUT 30)


# Runtime-generated AC1027 profile for appending eight tail elements to a
# consumed two-element style. It verifies ten-element output/readback, exact
# provider and MLINE parameter fields, failure rollback and retry without
# committing fixture files.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_oct_append
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-oct-append
    LABELS "dxf;fast;transaction"
    TIMEOUT 30)


# Generated AC1027 profiles exercise the generic consumed-style append range:
# representative interior counts, the 255-element cap across all source/output
# encodings, 256 refusal, provider/readback proof and failure/retry behavior.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_append_range
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-append-range
    LABELS "dxf;fast;transaction"
    TIMEOUT 180)


# Runtime-generated AC1027 source-count profile: append one tuple to a
# source-bound four-element style and verify all dependent MLINE arrays,
# output/readback, rollback and same-adapter retries.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_four_source_append
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-four-source-append
    LABELS "dxf;fast;transaction"
    TIMEOUT 60)


# Runtime-generated AC1027 three-element source profile; use the same exact
# output, provider, rollback and retry proof to check a second non-two source.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_three_source_append
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-three-source-append
    LABELS "dxf;fast;transaction"
    TIMEOUT 60)


# Runtime-generated AC1027 five-element source profile; append one tuple and
# verify the complete consumer parameter arrays, output/readback and retries.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_five_source_append
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-five-source-append
    LABELS "dxf;fast;transaction"
    TIMEOUT 60)


# Runtime-generated AC1027 six-element source profile; append one tuple and
# verify exact consumer reprojection, output/readback, rollback and retries.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_six_source_append
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-six-source-append
    LABELS "dxf;fast;transaction"
    TIMEOUT 60)


# Runtime-generated AC1027 seven-element source profile; append one tuple and
# verify exact consumer reprojection, output/readback, rollback and retries.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_seven_source_append
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-seven-source-append
    LABELS "dxf;fast;transaction"
    TIMEOUT 60)


# Runtime-generated AC1027 eight-element source profile; append one tuple and
# verify exact consumer reprojection, output/readback, rollback and retries.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_eight_source_append
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-eight-source-append
    LABELS "dxf;fast;transaction"
    TIMEOUT 60)


# Runtime-generated AC1027 nine-element source profile; append one tuple and
# verify exact consumer reprojection, output/readback, rollback and retries.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_nine_source_append
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-nine-source-append
    LABELS "dxf;fast;transaction"
    TIMEOUT 60)


# Runtime-generated AC1027 ten-element source profile; append one tuple and
# verify exact consumer reprojection, output/readback, rollback and retries.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_ten_source_append
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-ten-source-append
    LABELS "dxf;fast;transaction"
    TIMEOUT 60)


# Runtime-generated AC1027 eleven-element source profile; append one tuple and
# verify exact consumer reprojection, output/readback, rollback and retries.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_eleven_source_append
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-eleven-source-append
    LABELS "dxf;fast;transaction"
    TIMEOUT 60)


# Runtime-generated AC1027 twelve-element source profile; append one tuple and
# verify exact consumer reprojection, output/readback, rollback and retries.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_twelve_source_append
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-twelve-source-append
    LABELS "dxf;fast;transaction"
    TIMEOUT 60)


# Runtime-generated AC1027 selected source-count profiles exercise the shared
# append recipe across intermediate counts; the maximum-count boundary remains
# outside this positive qualification.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_selected_source_counts
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-selected-source-counts
    LABELS "dxf;fast;transaction"
    TIMEOUT 60)


# Run the next source-count batch independently so extending the range does not
# repeat the already-qualified 13..128 profiles on every implementation slice.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_source_count_append_129_173
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-source-count-append-range 129 173
    LABELS "dxf;fast;transaction"
    TIMEOUT 60)


# Runtime-generated AC1027 source counts 174 through 253 after bounded direct
# physical-group decoding; verify output/readback, rollback and same-adapter retry.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_source_count_append_174_253
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-source-count-append-range 174 253
    LABELS "dxf;fast;transaction"
    TIMEOUT 120)


# Highest legal one-element append: source count 254 to target count 255.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_source_count_append_254_255
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-source-count-append-range 254 254
    LABELS "dxf;fast;transaction"
    TIMEOUT 60)


# Runtime-generated AC1027 non-two-element sources exercise a two-tuple
# append with exact consumer reprojection and rollback/retry controls.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_source_count_multi_append_non_two
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-source-count-append-range 3 4 2
    LABELS "dxf;fast;transaction"
    TIMEOUT 60)


# Extend the same two-tuple batch across generated non-two source counts 5..253.
# Split the loop to keep each focused transaction test below its own timeout.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_source_count_multi_append_5_127
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-source-count-append-range 5 127 2
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_source_count_multi_append_128_253
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-source-count-append-range 128 253 2
    LABELS "dxf;fast;transaction"
    TIMEOUT 120)


# Qualify the selected three-tuple recipe across all non-two source counts
# whose target count remains representable in the one-byte MLINESTYLE field.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_source_count_triple_append_3_127
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-source-count-append-range 3 127 3
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_source_count_triple_append_128_190
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-source-count-append-range 128 190 3
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_source_count_triple_append_191_252
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-source-count-append-range 191 252 3
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)


# Qualify a selected four-tuple batch across all non-two source counts whose
# resulting MLINESTYLE count fits its one-byte field; split for bounded runtime.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_source_count_quad_append_3_127
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-source-count-append-range 3 127 4
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_source_count_quad_append_128_251
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-source-count-append-range 128 251 4
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)


# Qualify the selected five-tuple recipe over all non-two source counts whose
# resulting MLINESTYLE count fits its one-byte field; split the focused matrix.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_source_count_quint_append_3_127
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-source-count-append-range 3 127 5
    LABELS "dxf;fast;transaction"
    TIMEOUT 120)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_source_count_quint_append_128_250
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-source-count-append-range 128 250 5
    LABELS "dxf;fast;transaction"
    TIMEOUT 120)


# Qualify the selected six-tuple recipe across the count-valid non-two sources.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_source_count_six_append_3_127
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-source-count-append-range 3 127 6
    LABELS "dxf;fast;transaction"
    TIMEOUT 120)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_source_count_six_append_128_249
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-source-count-append-range 128 249 6
    LABELS "dxf;fast;transaction"
    TIMEOUT 120)


# Qualify the selected seven-tuple recipe over all count-valid non-two sources.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_source_count_seven_append_3_127
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-source-count-append-range 3 127 7
    LABELS "dxf;fast;transaction"
    TIMEOUT 120)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_source_count_seven_append_128_248
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-source-count-append-range 128 248 7
    LABELS "dxf;fast;transaction"
    TIMEOUT 120)


# Qualify the selected eight-tuple recipe over all count-valid non-two sources.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_source_count_eight_append_3_127
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-source-count-append-range 3 127 8
    LABELS "dxf;fast;transaction"
    TIMEOUT 120)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_source_count_eight_append_128_247
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-source-count-append-range 128 247 8
    LABELS "dxf;fast;transaction"
    TIMEOUT 120)


# Qualify the selected nine-tuple recipe over all count-valid non-two sources.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_source_count_nine_append_3_127
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-source-count-append-range 3 127 9
    LABELS "dxf;fast;transaction"
    TIMEOUT 120)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_source_count_nine_append_128_246
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-source-count-append-range 128 246 9
    LABELS "dxf;fast;transaction"
    TIMEOUT 120)


# Qualify the selected ten-tuple recipe over all count-valid non-two sources.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_source_count_ten_append_3_127
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-source-count-append-range 3 127 10
    LABELS "dxf;fast;transaction"
    TIMEOUT 120)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_source_count_ten_append_128_245
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-source-count-append-range 128 245 10
    LABELS "dxf;fast;transaction"
    TIMEOUT 120)


# Qualify the selected eleven-tuple recipe over all count-valid non-two sources.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_source_count_eleven_append_3_127
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-source-count-append-range 3 127 11
    LABELS "dxf;fast;transaction"
    TIMEOUT 120)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_source_count_eleven_append_128_244
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-source-count-append-range 128 244 11
    LABELS "dxf;fast;transaction"
    TIMEOUT 120)


# Qualify the selected twelve-tuple recipe over all count-valid non-two sources.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_source_count_twelve_append_3_127
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-source-count-append-range 3 127 12
    LABELS "dxf;fast;transaction"
    TIMEOUT 120)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_source_count_twelve_append_128_243
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-source-count-append-range 128 243 12
    LABELS "dxf;fast;transaction"
    TIMEOUT 120)


# Qualify the selected thirteen-tuple recipe over all count-valid non-two sources.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_source_count_thirteen_append_3_127
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-source-count-append-range 3 127 13
    LABELS "dxf;fast;transaction"
    TIMEOUT 120)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_source_count_thirteen_append_128_242
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-source-count-append-range 128 242 13
    LABELS "dxf;fast;transaction"
    TIMEOUT 120)


# Runtime-generated AC1027 profile for removing either element from a two-item
# style used by open, uncut MLINEs. It checks parameter remapping, exact output,
# zero-count refusal, rollback and same-adapter retry.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 30)


# Runtime-generated AC1027 2-to-1 consumed-style removal profiles preserve
# start/end-cap suppression flags and prove both survivor positions, exact
# parameter output/readback, closed/unknown refusal, rollback and retry.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_removal_cap_flags
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-removal-cap-flags
    LABELS "dxf;fast;transaction"
    TIMEOUT 30)


# Runtime-generated AC1027 profile for removing two middle elements from a
# four-element style used by open, uncut MLINEs. It checks ordered survivor
# mapping, exact fields/readback, failure rollback, a narrow count boundary and
# same-adapter retry without committing fixture drawings.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_multi_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-multi-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 30)


# Runtime-generated AC1027 profiles remove each possible element in turn from
# a four-element style consumed by open, uncut MLINEs. The test checks unique
# survivor maps, emitted fields/readback, rollback and retry in both DXF forms.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_three_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-three-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 30)


# Runtime-generated AC1027 profiles retain each possible element in turn from
# a four-element style consumed by open, uncut MLINEs. It checks exact survivor
# mapping/readback, caller/destination rollback and same-adapter retry.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_single_from_four_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-single-from-four-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 30)


# Runtime-generated AC1027 profile retains each possible tuple from a
# five-element consumed style. Verify all survivor positions, consumer
# reprojection, exact readback, refusal rollback and retry.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_single_from_five_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-single-from-five-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 60)


# Runtime-generated AC1027 profiles retain every ordered two-tuple subset
# from a five-element consumed style; verify projection and transaction guards.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_two_from_five_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-two-from-five-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 60)


# Continue the selected five-element source through the remaining nonzero
# target counts; every ordered survivor subset is checked by the shared harness.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_three_from_five_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-three-from-five-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_four_from_five_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-four-from-five-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 60)


# Runtime-generated full ordered-survivor matrices for six-, seven-, and
# eight-element AC1027 source styles, with a separate bounded test per source.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_removal_matrix_six
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-removal-matrix-six
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_removal_matrix_seven
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-removal-matrix-seven
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_removal_matrix_eight
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-removal-matrix-eight
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)


# Extend single-survivor removal to a nine-element style, covering all nine
# survivor positions through the established exact-output and retry inspector.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_single_from_nine_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-single-from-nine-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_two_from_nine_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-two-from-nine-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_three_from_nine_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-three-from-nine-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_four_from_nine_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-four-from-nine-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_five_from_nine_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-five-from-nine-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_six_from_nine_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-six-from-nine-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_seven_from_nine_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-seven-from-nine-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_eight_from_nine_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-eight-from-nine-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_single_from_ten_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-single-from-ten-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_two_from_ten_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-two-from-ten-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_three_from_ten_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-three-from-ten-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_four_from_ten_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-four-from-ten-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_five_from_ten_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-five-from-ten-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_six_from_ten_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-six-from-ten-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_seven_from_ten_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-seven-from-ten-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_eight_from_ten_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-eight-from-ten-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_nine_from_ten_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-nine-from-ten-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_one_from_eleven_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-one-from-eleven-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_two_from_eleven_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-two-from-eleven-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_three_from_eleven_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-three-from-eleven-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_four_from_eleven_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-four-from-eleven-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_five_from_eleven_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-five-from-eleven-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_six_from_eleven_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-six-from-eleven-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_seven_from_eleven_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-seven-from-eleven-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_eight_from_eleven_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-eight-from-eleven-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_nine_from_eleven_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-nine-from-eleven-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_ten_from_eleven_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-ten-from-eleven-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_one_from_twelve_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-one-from-twelve-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_two_from_twelve_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-two-from-twelve-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_three_from_twelve_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-three-from-twelve-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_four_from_twelve_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-four-from-twelve-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_five_from_twelve_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-five-from-twelve-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_six_from_twelve_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-six-from-twelve-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_seven_from_twelve_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-seven-from-twelve-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_eight_from_twelve_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-eight-from-twelve-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_nine_from_twelve_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-nine-from-twelve-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_ten_from_twelve_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-ten-from-twelve-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_eleven_from_twelve_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-eleven-from-twelve-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_one_from_thirteen_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-one-from-thirteen-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_two_from_thirteen_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-two-from-thirteen-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_three_from_thirteen_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-three-from-thirteen-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_four_from_thirteen_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-four-from-thirteen-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_five_from_thirteen_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-five-from-thirteen-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 120)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_six_from_thirteen_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-six-from-thirteen-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 120)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_seven_from_thirteen_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-seven-from-thirteen-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 120)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_eight_from_thirteen_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-eight-from-thirteen-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 120)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_nine_from_thirteen_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-nine-from-thirteen-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 120)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_ten_from_thirteen_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-ten-from-thirteen-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 120)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_eleven_from_thirteen_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-eleven-from-thirteen-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 120)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_twelve_from_thirteen_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-twelve-from-thirteen-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 120)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_one_from_fourteen_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-one-from-fourteen-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 120)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_two_from_fourteen_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-two-from-fourteen-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 120)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_three_from_fourteen_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-three-from-fourteen-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 120)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_four_from_fourteen_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-four-from-fourteen-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 120)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_five_from_fourteen_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-five-from-fourteen-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 180)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_six_from_fourteen_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-six-from-fourteen-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 240)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_seven_from_fourteen_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-seven-from-fourteen-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 240)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_eight_from_fourteen_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-eight-from-fourteen-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 240)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_nine_from_fourteen_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-nine-from-fourteen-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 240)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_ten_from_fourteen_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-ten-from-fourteen-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 180)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_eleven_from_fourteen_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-eleven-from-fourteen-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 120)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_twelve_from_fourteen_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-twelve-from-fourteen-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_mline_consumed_style_thirteen_from_fourteen_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-style-thirteen-from-fourteen-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 90)


# Runtime-generated AC1027 profiles remove each element in turn from a
# three-element style consumed by open, uncut MLINEs. Check parameter
# reprojection, exact output/readback, rollback and retries across DXF encodings.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_three_to_two_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-three-to-two-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 60)


# Runtime-generated AC1027 profile retains each possible element from a
# three-element consumed style. Verify exact single-survivor parameter mapping,
# output/readback, rollback and same-adapter retries.
libdxfrw_add_test(NAME libdxfrw_mline_consumed_three_to_one_removal
    COMMAND libdxfrw_dxf_fixture_tests --mline-consumed-three-to-one-removal
    LABELS "dxf;fast;transaction"
    TIMEOUT 60)

add_executable(libdxfrw_whole_source_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dxf_whole_source_tests.cpp
    ${_libdxfrw_test_adapter_source}
)
target_compile_features(libdxfrw_whole_source_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_whole_source_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_whole_source_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_whole_source_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_whole_source_capture
    COMMAND libdxfrw_whole_source_tests
    LABELS "security;dxf;fast;generated;ascii;binary;truncation;retry;transaction"
    TIMEOUT 30)

if(TARGET dwg2dxf)
libdxfrw_add_test(NAME libdxfrw_security_binary_dxf_group90_cli_destination
    COMMAND ${CMAKE_COMMAND} "-DGENERATOR=$<TARGET_FILE:libdxfrw_whole_source_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_binary_dxf_group90_cli_output_test.cmake
    LABELS "security;dxf;binary;cli;destination;truncation;generated;retry;transaction"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_ascii_dxf_group10_cli_destination
    COMMAND ${CMAKE_COMMAND} "-DGENERATOR=$<TARGET_FILE:libdxfrw_whole_source_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_ascii_dxf_group10_cli_output_test.cmake
    LABELS "security;dxf;ascii;cli;destination;truncation;generated;retry;transaction"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_binary_dxf_group10_cli_destination
    COMMAND ${CMAKE_COMMAND} "-DGENERATOR=$<TARGET_FILE:libdxfrw_whole_source_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_binary_dxf_group10_cli_output_test.cmake
    LABELS "security;dxf;binary;cli;destination;truncation;generated;retry;transaction"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_binary_dxf_group310_cli_destination
    COMMAND ${CMAKE_COMMAND} "-DGENERATOR=$<TARGET_FILE:libdxfrw_whole_source_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_binary_dxf_group310_cli_output_test.cmake
    LABELS "security;dxf;binary;cli;destination;truncation;generated;retry;transaction"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_binary_dxf_group310_size_limit_cli_destination
    COMMAND ${CMAKE_COMMAND} "-DGENERATOR=$<TARGET_FILE:libdxfrw_whole_source_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_binary_dxf_group310_size_limit_test.cmake
    LABELS "security;dxf;binary;cli;destination;size-limit;generated;retry;transaction"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_binary_dxf_group319_cli_destination
    COMMAND ${CMAKE_COMMAND} "-DGENERATOR=$<TARGET_FILE:libdxfrw_whole_source_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_binary_dxf_group319_cli_output_test.cmake
    LABELS "security;dxf;binary;cli;destination;truncation;generated;retry;transaction"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_binary_dxf_group311_318_cli_destination
    COMMAND ${CMAKE_COMMAND} "-DGENERATOR=$<TARGET_FILE:libdxfrw_whole_source_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_binary_dxf_group311_318_cli_output_test.cmake
    LABELS "security;dxf;binary;cli;destination;truncation;generated;retry;transaction"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_binary_dxf_group1004_cli_destination
    COMMAND ${CMAKE_COMMAND} "-DGENERATOR=$<TARGET_FILE:libdxfrw_whole_source_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_binary_dxf_group1004_cli_output_test.cmake
    LABELS "security;dxf;binary;cli;destination;truncation;generated;retry;transaction;xdata"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_binary_dxf_group1004_size_limit_cli_destination
    COMMAND ${CMAKE_COMMAND} "-DGENERATOR=$<TARGET_FILE:libdxfrw_whole_source_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_binary_dxf_group1004_size_limit_cli_output_test.cmake
    LABELS "security;dxf;binary;cli;destination;size-limit;generated;retry;transaction;xdata"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_binary_dxf_group1001_terminator_cli_destination
    COMMAND ${CMAKE_COMMAND} "-DGENERATOR=$<TARGET_FILE:libdxfrw_whole_source_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_binary_dxf_group1001_terminator_cli_output_test.cmake
    LABELS "security;dxf;binary;cli;destination;truncation;generated;retry;transaction;xdata;terminator"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_binary_dxf_xdata_string_family_cli_destination
    COMMAND ${CMAKE_COMMAND} "-DGENERATOR=$<TARGET_FILE:libdxfrw_whole_source_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_binary_dxf_xdata_string_family_cli_output_test.cmake
    LABELS "security;dxf;binary;cli;destination;truncation;generated;retry;transaction;xdata;string"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_binary_dxf_xdata_brace_output_destination
    COMMAND ${CMAKE_COMMAND} "-DGENERATOR=$<TARGET_FILE:libdxfrw_whole_source_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_binary_dxf_xdata_brace_output_test.cmake
    LABELS "security;dxf;binary;cli;destination;generated;retry;transaction;xdata;structure;output"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_binary_dxf_xdata_vector_family_cli_output
    COMMAND ${CMAKE_COMMAND} "-DGENERATOR=$<TARGET_FILE:libdxfrw_whole_source_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_binary_dxf_xdata_vector_family_cli_output_test.cmake
    LABELS "security;dxf;binary;cli;destination;truncation;generated;retry;transaction;xdata;vector"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_binary_dxf_xdata_scalar_double_cli_output
    COMMAND ${CMAKE_COMMAND} "-DGENERATOR=$<TARGET_FILE:libdxfrw_whole_source_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_binary_dxf_xdata_scalar_double_cli_output_test.cmake
    LABELS "security;dxf;binary;cli;destination;truncation;generated;retry;transaction;xdata;double"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_binary_dxf_xdata_double_1043_cli_output
    COMMAND ${CMAKE_COMMAND} "-DGENERATOR=$<TARGET_FILE:libdxfrw_whole_source_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_binary_dxf_xdata_double_1043_cli_output_test.cmake
    LABELS "security;dxf;binary;cli;destination;truncation;generated;retry;transaction;xdata;double;unmodeled"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_binary_dxf_xdata_doubles_1044_1059_cli_output
    COMMAND ${CMAKE_COMMAND} "-DGENERATOR=$<TARGET_FILE:libdxfrw_whole_source_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_binary_dxf_xdata_doubles_1044_1059_cli_output_test.cmake
    LABELS "security;dxf;binary;cli;destination;truncation;generated;retry;transaction;xdata;double;unmodeled"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_binary_dxf_xdata_integers_1060_1069_cli_output
    COMMAND ${CMAKE_COMMAND} "-DGENERATOR=$<TARGET_FILE:libdxfrw_whole_source_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_binary_dxf_xdata_integers_1060_1069_cli_output_test.cmake
    LABELS "security;dxf;binary;cli;destination;truncation;generated;retry;transaction;xdata;integer;unmodeled"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_binary_dxf_xrecord_i64_groups_160_169_cli_output
    COMMAND ${CMAKE_COMMAND} "-DGENERATOR=$<TARGET_FILE:libdxfrw_whole_source_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_binary_dxf_xrecord_i64_160_169_cli_output_test.cmake
    LABELS "security;dxf;binary;cli;destination;truncation;generated;retry;transaction;xrecord;i64"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_binary_dxf_xrecord_i16_groups_170_179_cli_output
    COMMAND ${CMAKE_COMMAND} "-DGENERATOR=$<TARGET_FILE:libdxfrw_whole_source_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_binary_dxf_xrecord_i16_170_179_cli_output_test.cmake
    LABELS "security;dxf;binary;cli;destination;truncation;generated;retry;transaction;xrecord;i16"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_binary_dxf_xrecord_i16_groups_60_79_cli_output
    COMMAND ${CMAKE_COMMAND} "-DGENERATOR=$<TARGET_FILE:libdxfrw_whole_source_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_binary_dxf_xrecord_i16_60_79_cli_output_test.cmake
    LABELS "security;dxf;binary;cli;destination;truncation;generated;retry;transaction;xrecord;i16"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_binary_dxf_xrecord_i16_groups_270_279_cli_output
    COMMAND ${CMAKE_COMMAND} "-DGENERATOR=$<TARGET_FILE:libdxfrw_whole_source_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_binary_dxf_xrecord_i16_270_279_cli_output_test.cmake
    LABELS "security;dxf;binary;cli;destination;truncation;generated;retry;transaction;xrecord;i16"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_binary_dxf_xrecord_i32_groups_90_99_cli_output
    COMMAND ${CMAKE_COMMAND} "-DGENERATOR=$<TARGET_FILE:libdxfrw_whole_source_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_binary_dxf_xrecord_i32_90_99_cli_output_test.cmake
    LABELS "security;dxf;binary;cli;destination;truncation;generated;retry;transaction;xrecord;i32"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_binary_dxf_xrecord_doubles_140_149_cli_output
    COMMAND ${CMAKE_COMMAND} "-DGENERATOR=$<TARGET_FILE:libdxfrw_whole_source_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_binary_dxf_xrecord_doubles_140_149_cli_output_test.cmake
    LABELS "security;dxf;binary;cli;destination;truncation;generated;retry;transaction;xrecord;double"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_binary_dxf_xrecord_doubles_38_59_cli_output
    COMMAND ${CMAKE_COMMAND} "-DGENERATOR=$<TARGET_FILE:libdxfrw_whole_source_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_binary_dxf_xrecord_doubles_38_59_cli_output_test.cmake
    LABELS "security;dxf;binary;cli;destination;truncation;generated;retry;transaction;xrecord;double"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_security_binary_dxf_xrecord_text_1_4_cli_output
    COMMAND ${CMAKE_COMMAND} "-DGENERATOR=$<TARGET_FILE:libdxfrw_whole_source_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_binary_dxf_xrecord_text_1_4_cli_output_test.cmake
    LABELS "security;dxf;binary;cli;destination;truncation;generated;retry;transaction;xrecord;text"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_binary_dxf_xrecord_text_6_9_cli_output
    COMMAND ${CMAKE_COMMAND} "-DGENERATOR=$<TARGET_FILE:libdxfrw_whole_source_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_binary_dxf_xrecord_text_6_9_cli_output_test.cmake
    LABELS "security;dxf;binary;cli;destination;truncation;generated;retry;transaction;xrecord;text"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_binary_dxf_xrecord_text_300_309_cli_output
    COMMAND ${CMAKE_COMMAND} "-DGENERATOR=$<TARGET_FILE:libdxfrw_whole_source_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_binary_dxf_xrecord_text_300_309_cli_output_test.cmake
    LABELS "security;dxf;binary;cli;destination;truncation;generated;retry;transaction;xrecord;text"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_binary_dxf_xrecord_group102_control_cli_output
    COMMAND ${CMAKE_COMMAND} "-DGENERATOR=$<TARGET_FILE:libdxfrw_whole_source_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_binary_dxf_xrecord_group102_control_cli_output_test.cmake
    LABELS "security;dxf;binary;cli;destination;truncation;generated;retry;transaction;xrecord;control-string"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_binary_dxf_xrecord_binary_310_319_cli_output
    COMMAND ${CMAKE_COMMAND} "-DGENERATOR=$<TARGET_FILE:libdxfrw_whole_source_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_binary_dxf_xrecord_binary_310_319_cli_output_test.cmake
    LABELS "security;dxf;binary;cli;destination;truncation;generated;retry;transaction;xrecord;chunk"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_binary_dxf_xrecord_handles_320_329_cli_output
    COMMAND ${CMAKE_COMMAND} "-DGENERATOR=$<TARGET_FILE:libdxfrw_whole_source_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_binary_dxf_xrecord_handles_320_329_cli_output_test.cmake
    LABELS "security;dxf;binary;cli;destination;truncation;generated;retry;transaction;xrecord;handle"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_binary_dxf_xrecord_soft_pointers_330_339_cli_output
    COMMAND ${CMAKE_COMMAND} "-DGENERATOR=$<TARGET_FILE:libdxfrw_whole_source_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_binary_dxf_xrecord_soft_pointers_330_339_cli_output_test.cmake
    LABELS "security;dxf;binary;cli;destination;truncation;generated;retry;transaction;xrecord;soft-pointer"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_binary_dxf_xrecord_hard_pointers_340_349_cli_output
    COMMAND ${CMAKE_COMMAND} "-DGENERATOR=$<TARGET_FILE:libdxfrw_whole_source_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_binary_dxf_xrecord_hard_pointers_340_349_cli_output_test.cmake
    LABELS "security;dxf;binary;cli;destination;truncation;generated;retry;transaction;xrecord;hard-pointer"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_binary_dxf_xrecord_soft_owners_350_359_cli_output
    COMMAND ${CMAKE_COMMAND} "-DGENERATOR=$<TARGET_FILE:libdxfrw_whole_source_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_binary_dxf_xrecord_soft_owners_350_359_cli_output_test.cmake
    LABELS "security;dxf;binary;cli;destination;truncation;generated;retry;transaction;xrecord;soft-owner"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_binary_dxf_xrecord_hard_owners_360_369_cli_output
    COMMAND ${CMAKE_COMMAND} "-DGENERATOR=$<TARGET_FILE:libdxfrw_whole_source_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_binary_dxf_xrecord_hard_owners_360_369_cli_output_test.cmake
    LABELS "security;dxf;binary;cli;destination;truncation;generated;retry;transaction;xrecord;hard-owner"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_binary_dxf_xrecord_byte_280_289_cli_output
    COMMAND ${CMAKE_COMMAND} "-DGENERATOR=$<TARGET_FILE:libdxfrw_whole_source_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_binary_dxf_xrecord_byte_280_289_cli_output_test.cmake
    LABELS "security;dxf;binary;ascii;cli;destination;truncation;generated;retry;transaction;xrecord;byte"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_binary_dxf_dictionary_byte_280_281_cli_output
    COMMAND ${CMAKE_COMMAND} "-DGENERATOR=$<TARGET_FILE:libdxfrw_whole_source_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_binary_dxf_dictionary_byte_280_281_cli_output_test.cmake
    LABELS "security;dxf;binary;ascii;cli;destination;truncation;generated;retry;transaction;dictionary;byte"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_binary_dxf_xrecord_points_10_17_cli_output
    COMMAND ${CMAKE_COMMAND} "-DGENERATOR=$<TARGET_FILE:libdxfrw_whole_source_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_binary_dxf_xrecord_points_10_17_cli_output_test.cmake
    LABELS "security;dxf;binary;cli;destination;truncation;generated;retry;transaction;xrecord;point"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_binary_dxf_xrecord_points_210_219_cli_output
    COMMAND ${CMAKE_COMMAND} "-DGENERATOR=$<TARGET_FILE:libdxfrw_whole_source_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_binary_dxf_xrecord_points_210_219_cli_output_test.cmake
    LABELS "security;dxf;binary;cli;destination;truncation;generated;retry;transaction;xrecord;point"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_security_binary_dxf_xdata_integer_cli_output
    COMMAND ${CMAKE_COMMAND} "-DGENERATOR=$<TARGET_FILE:libdxfrw_whole_source_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_binary_dxf_xdata_integer_cli_output_test.cmake
    LABELS "security;dxf;binary;cli;destination;truncation;generated;retry;transaction;xdata;integer"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_binary_dxf_xdata_unknown_type_cli_output
    COMMAND ${CMAKE_COMMAND} "-DGENERATOR=$<TARGET_FILE:libdxfrw_whole_source_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_binary_dxf_xdata_unknown_type_cli_output_test.cmake
    LABELS "security;dxf;binary;cli;destination;generated;retry;transaction;xdata;unknown"
    TIMEOUT 30)

endif()
add_executable(libdxfrw_dxf_ascii_group10_truncated_real_security_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dxf_ascii_group10_truncated_real_security_tests.cpp)
target_compile_features(libdxfrw_dxf_ascii_group10_truncated_real_security_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dxf_ascii_group10_truncated_real_security_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dxf_ascii_group10_truncated_real_security_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dxf_ascii_group10_truncated_real_security_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_security_ascii_dxf_group10_truncated_real
    COMMAND libdxfrw_dxf_ascii_group10_truncated_real_security_tests
    LABELS "security;dxf;ascii;binary;string;terminator;generated;truncation;record;retry"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_binary_dxf_group90_int32_truncation
    COMMAND libdxfrw_dxf_ascii_group10_truncated_real_security_tests --binary-group90-int32-truncation
    LABELS "security;dxf;binary;int32;generated;truncation;record;retry"
    TIMEOUT 30)

add_executable(libdxfrw_dwg2dxf_adapter_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg2dxf_adapter_tests.cpp
    ${_libdxfrw_test_adapter_source}
)
add_executable(libdxfrw_dwg_group_member_role_adapter_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_group_member_role_adapter_tests.cpp
    ${_libdxfrw_test_adapter_source})
add_executable(libdxfrw_dwg_modeler_tail_adapter_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_modeler_tail_adapter_tests.cpp
    ${_libdxfrw_test_adapter_source})
target_compile_features(libdxfrw_dwg_modeler_tail_adapter_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_modeler_tail_adapter_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_modeler_tail_adapter_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_modeler_tail_adapter_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_modeler_tail_adapter
    COMMAND libdxfrw_dwg_modeler_tail_adapter_tests
    LABELS "dwg;fast;modeler;transaction;generated"
    TIMEOUT 30)

target_compile_features(libdxfrw_dwg_group_member_role_adapter_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_group_member_role_adapter_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_group_member_role_adapter_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_group_member_role_adapter_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_group_member_role_adapter
    COMMAND libdxfrw_dwg_group_member_role_adapter_tests
    LABELS "dwg;fast;group"
    TIMEOUT 30)
libdxfrw_add_test(NAME libdxfrw_dwg_idbuffer_role_adapter
    COMMAND libdxfrw_dwg_group_member_role_adapter_tests idbuffer
    LABELS "dwg;fast;idbuffer"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_idbuffer_rc_range_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_idbuffer_rc_range_tests.cpp)
target_compile_features(libdxfrw_dwg_idbuffer_rc_range_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_idbuffer_rc_range_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_idbuffer_rc_range_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_idbuffer_rc_range_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_idbuffer_rc_range
    COMMAND libdxfrw_dwg_idbuffer_rc_range_tests
    LABELS "dwg;fast;generated;idbuffer"
    TIMEOUT 30)
libdxfrw_add_test(NAME libdxfrw_dxf_idbuffer_reference_domain
    COMMAND libdxfrw_dwg_idbuffer_rc_range_tests --dxf
    LABELS "dxf;fast;generated;idbuffer"
    TIMEOUT 30)

add_executable(libdxfrw_dxf_object_ptr_reference_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dxf_object_ptr_reference_tests.cpp)
target_link_libraries(libdxfrw_dxf_object_ptr_reference_tests PRIVATE dxfrw)
target_include_directories(libdxfrw_dxf_object_ptr_reference_tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../src ${CMAKE_CURRENT_SOURCE_DIR}/../src/intern)
target_compile_options(libdxfrw_dxf_object_ptr_reference_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
libdxfrw_add_test(NAME libdxfrw_dxf_object_ptr_reference
    COMMAND libdxfrw_dxf_object_ptr_reference_tests
    LABELS "fast;dxf;object-ptr;generated" TIMEOUT 30)

add_executable(libdxfrw_dxf_layer_index_reference_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dxf_layer_index_reference_tests.cpp)
target_compile_features(libdxfrw_dxf_layer_index_reference_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dxf_layer_index_reference_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dxf_layer_index_reference_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dxf_layer_index_reference_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dxf_layer_index_reference_order
    COMMAND libdxfrw_dxf_layer_index_reference_tests
    LABELS "dxf;fast;generated;layer-index"
    TIMEOUT 30)

add_executable(libdxfrw_dwg_layer_index_reference_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_layer_index_reference_tests.cpp)
target_compile_features(libdxfrw_dwg_layer_index_reference_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_layer_index_reference_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_layer_index_reference_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_layer_index_reference_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_layer_index_reference_roundtrip
    COMMAND libdxfrw_dwg_layer_index_reference_tests
    LABELS "dwg;fast;generated;layer-index"
    TIMEOUT 60)
find_package(Python3 COMPONENTS Interpreter QUIET)
find_program(LIBDXFRW_DWGREAD_EXECUTABLE NAMES dwgread)
if(Python3_Interpreter_FOUND AND LIBDXFRW_DWGREAD_EXECUTABLE)
    libdxfrw_add_test(NAME libdxfrw_dwg_idbuffer_libredwg_reference
        COMMAND ${Python3_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/dwg_idbuffer_reference.py
            --probe $<TARGET_FILE:libdxfrw_dwg_layer_index_reference_tests>
            --dwgread ${LIBDXFRW_DWGREAD_EXECUTABLE}
        LABELS "dwg;fast;generated;idbuffer;external"
        TIMEOUT 120)
    libdxfrw_add_test(NAME libdxfrw_dwg_layer_index_libredwg_reference
        COMMAND ${Python3_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/dwg_layer_index_reference.py
            --probe $<TARGET_FILE:libdxfrw_dwg_layer_index_reference_tests>
            --dwgread ${LIBDXFRW_DWGREAD_EXECUTABLE}
        LABELS "dwg;fast;generated;layer-index;external"
        TIMEOUT 120)
endif()

add_executable(libdxfrw_dwg_dictionary_oracle_dump
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_dictionary_oracle_dump.cpp)
target_compile_features(libdxfrw_dwg_dictionary_oracle_dump PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_dictionary_oracle_dump PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_dictionary_oracle_dump PRIVATE
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(libdxfrw_dwg_dictionary_oracle_dump PRIVATE dxfrw)
if(Python3_Interpreter_FOUND AND LIBDXFRW_DWGREAD_EXECUTABLE)
    libdxfrw_add_test(NAME libdxfrw_dwg_dictionary_libredwg_reference
        COMMAND ${Python3_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/dwg_dictionary_reference.py
            --probe $<TARGET_FILE:libdxfrw_dwg_dictionary_oracle_dump>
            --dwgread ${LIBDXFRW_DWGREAD_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dwg/generated-dictionary-zero-ac1015.dwg
            ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dwg/large_radial.dwg
            ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dwg/mpolygon_solid.dwg
            ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dwg/rtext_arctext.dwg
        LABELS "dwg;dictionary;external"
        TIMEOUT 120)
endif()

add_executable(libdxfrw_dwg_dictionaryvar_oracle_dump
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_dictionaryvar_oracle_dump.cpp)
target_compile_features(libdxfrw_dwg_dictionaryvar_oracle_dump PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_dictionaryvar_oracle_dump PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_dictionaryvar_oracle_dump PRIVATE
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(libdxfrw_dwg_dictionaryvar_oracle_dump PRIVATE dxfrw)
if(Python3_Interpreter_FOUND AND LIBDXFRW_DWGREAD_EXECUTABLE)
    libdxfrw_add_test(NAME libdxfrw_dwg_dictionaryvar_libredwg_reference
        COMMAND ${Python3_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/dwg_dictionaryvar_reference.py
            --probe $<TARGET_FILE:libdxfrw_dwg_dictionaryvar_oracle_dump>
            --dwgread ${LIBDXFRW_DWGREAD_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dwg/mpolygon_solid.dwg
            ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dwg/large_radial.dwg
            ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dwg/generated-dictionary-zero-ac1015.dwg
        LABELS "dwg;dictionaryvar;external"
        TIMEOUT 120)
endif()

add_executable(libdxfrw_dwg_sortents_oracle_dump
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_sortents_oracle_dump.cpp)
target_compile_features(libdxfrw_dwg_sortents_oracle_dump PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_sortents_oracle_dump PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_sortents_oracle_dump PRIVATE
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(libdxfrw_dwg_sortents_oracle_dump PRIVATE dxfrw)
if(Python3_Interpreter_FOUND AND LIBDXFRW_DWGREAD_EXECUTABLE)
    libdxfrw_add_test(NAME libdxfrw_dwg_sortents_libredwg_reference
        COMMAND ${Python3_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/dwg_sortents_reference.py
            --probe $<TARGET_FILE:libdxfrw_dwg_sortents_oracle_dump>
            --dwgread ${LIBDXFRW_DWGREAD_EXECUTABLE} ${_generated_source}
        LABELS "dwg;sortents;external" TIMEOUT 120)
    set_tests_properties(libdxfrw_dwg_sortents_libredwg_reference PROPERTIES
        FIXTURES_REQUIRED pr106_generated_source)
    if(LIBDXFRW_DWG_SOURCE_FIXTURE_DIR)
        libdxfrw_add_test(NAME libdxfrw_dwg_sortents_real_libredwg_reference
            COMMAND ${Python3_EXECUTABLE} -B
                ${CMAKE_CURRENT_SOURCE_DIR}/dwg_sortents_reference.py
                --probe $<TARGET_FILE:libdxfrw_dwg_sortents_oracle_dump>
                --dwgread ${LIBDXFRW_DWGREAD_EXECUTABLE} ${_title_source}
            LABELS "dwg;sortents;external;source" TIMEOUT 120)
    endif()
endif()

add_executable(libdxfrw_dwg_scale_oracle_dump
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_scale_oracle_dump.cpp)
target_compile_features(libdxfrw_dwg_scale_oracle_dump PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_scale_oracle_dump PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_scale_oracle_dump PRIVATE
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(libdxfrw_dwg_scale_oracle_dump PRIVATE dxfrw)
if(Python3_Interpreter_FOUND AND LIBDXFRW_DWGREAD_EXECUTABLE)
    libdxfrw_add_test(NAME libdxfrw_dwg_scale_libredwg_reference
        COMMAND ${Python3_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/dwg_scale_reference.py
            --probe $<TARGET_FILE:libdxfrw_dwg_scale_oracle_dump>
            --dwgread ${LIBDXFRW_DWGREAD_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dwg/mpolygon_solid.dwg
            ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dwg/large_radial.dwg
            ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dwg/generated-dictionary-zero-ac1015.dwg
        LABELS "dwg;scale;external"
        TIMEOUT 120)
endif()

add_executable(libdxfrw_dwg_vx_reference_probe
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_vx_reference_probe.cpp)
target_compile_features(libdxfrw_dwg_vx_reference_probe PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_vx_reference_probe PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_vx_reference_probe PRIVATE
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(libdxfrw_dwg_vx_reference_probe PRIVATE dxfrw)
if(Python3_Interpreter_FOUND)
    libdxfrw_add_test(NAME libdxfrw_dwg_vx_reference_comparator
        COMMAND ${Python3_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/dwg_vx_reference.py --self-test
        LABELS "dwg;vx;reference")
    libdxfrw_add_test(NAME libdxfrw_dwg_vx_oda_witness
        COMMAND ${Python3_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/dwg_vx_reference.py
            --manifest ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/vx-oda/manifest.json
            --probe $<TARGET_FILE:libdxfrw_dwg_vx_reference_probe>
        LABELS "dwg;vx;reference;fixtures" TIMEOUT 120)
    set(LIBDXFRW_VX_REFERENCE_DWG "" CACHE FILEPATH
        "Optional external DWG with fixed type-71 records")
    set(LIBDXFRW_VX_ODA "" CACHE FILEPATH
        "Optional ODA File Converter for the fixed type-71 resave control")
    if(LIBDXFRW_DWGREAD_EXECUTABLE)
        libdxfrw_add_test(NAME libdxfrw_dwg_vx_oda_libredwg_reference
            COMMAND ${Python3_EXECUTABLE} -B
                ${CMAKE_CURRENT_SOURCE_DIR}/dwg_vx_reference.py
                --manifest ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/vx-oda/manifest.json
                --probe $<TARGET_FILE:libdxfrw_dwg_vx_reference_probe>
                --dwgread ${LIBDXFRW_DWGREAD_EXECUTABLE}
            LABELS "dwg;vx;reference;independent-output" TIMEOUT 180)
        libdxfrw_add_test(NAME libdxfrw_dwg_vx_generated_reference
            COMMAND ${Python3_EXECUTABLE} -B
                ${CMAKE_CURRENT_SOURCE_DIR}/dwg_vx_reference.py --generated
                --probe $<TARGET_FILE:libdxfrw_dwg_vx_reference_probe>
                --dwgread ${LIBDXFRW_DWGREAD_EXECUTABLE}
            LABELS "dwg;vx;generated;independent-output" TIMEOUT 120)
        if(LIBDXFRW_VX_ODA)
            libdxfrw_add_test(NAME libdxfrw_dwg_vx_generated_oda
                COMMAND ${Python3_EXECUTABLE} -B
                    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_vx_reference.py --generated
                    --probe $<TARGET_FILE:libdxfrw_dwg_vx_reference_probe>
                    --dwgread ${LIBDXFRW_DWGREAD_EXECUTABLE}
                    --oda-converter ${LIBDXFRW_VX_ODA}
                LABELS "dwg;vx;native;independent-output" TIMEOUT 300)
        endif()
    endif()
    if(LIBDXFRW_DWGREAD_EXECUTABLE AND LIBDXFRW_VX_REFERENCE_DWG)
        libdxfrw_add_test(NAME libdxfrw_dwg_vx_libredwg_reference
            COMMAND ${Python3_EXECUTABLE} -B
                ${CMAKE_CURRENT_SOURCE_DIR}/dwg_vx_reference.py
                --probe $<TARGET_FILE:libdxfrw_dwg_vx_reference_probe>
                --dwgread ${LIBDXFRW_DWGREAD_EXECUTABLE} ${LIBDXFRW_VX_REFERENCE_DWG}
            LABELS "dwg;vx;external" TIMEOUT 120)
    endif()
endif()

add_executable(libdxfrw_dwg_spatial_index_oracle_dump
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_spatial_index_oracle_dump.cpp)
target_compile_features(libdxfrw_dwg_spatial_index_oracle_dump PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_spatial_index_oracle_dump PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_spatial_index_oracle_dump PRIVATE
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(libdxfrw_dwg_spatial_index_oracle_dump PRIVATE dxfrw)
add_executable(libdxfrw_dwg_spatial_index_frame_probe
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_spatial_index_frame_probe.cpp)
target_compile_features(libdxfrw_dwg_spatial_index_frame_probe PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_spatial_index_frame_probe PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_spatial_index_frame_probe PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_spatial_index_frame_probe PRIVATE dxfrw)
set(LIBDXFRW_SPATIAL_INDEX_AC1032_FRAME "" CACHE FILEPATH
    "Optional independently extracted pinned AC1032 spatial-index frame")
set(LIBDXFRW_SPATIAL_INDEX_WITNESS "" CACHE FILEPATH
    "Optional pinned public AC1014 spatial index witness")
set(LIBDXFRW_SPATIAL_INDEX_DWGREAD "" CACHE FILEPATH
    "Optional LibreDWG executable for spatial index leaf identity checks")
if(Python3_Interpreter_FOUND)
    libdxfrw_add_test(NAME libdxfrw_dwg_spatial_index_reference_controls
        COMMAND ${Python3_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/dwg_spatial_index_reference.py --self-test
        LABELS "dwg;spatial-index;fast" TIMEOUT 30)
    if(LIBDXFRW_SPATIAL_INDEX_AC1032_FRAME)
        libdxfrw_add_test(NAME libdxfrw_dwg_spatial_index_ac1032_frame
            COMMAND ${Python3_EXECUTABLE} -B
                ${CMAKE_CURRENT_SOURCE_DIR}/dwg_spatial_index_ac1032_frame.py
                --frame ${LIBDXFRW_SPATIAL_INDEX_AC1032_FRAME}
                --probe $<TARGET_FILE:libdxfrw_dwg_spatial_index_frame_probe>
            LABELS "dwg;spatial-index;external" TIMEOUT 120)
    endif()
    if(LIBDXFRW_SPATIAL_INDEX_WITNESS)
        set(_spatial_dwgread_args)
        if(LIBDXFRW_SPATIAL_INDEX_DWGREAD)
            list(APPEND _spatial_dwgread_args --dwgread ${LIBDXFRW_SPATIAL_INDEX_DWGREAD})
        endif()
        libdxfrw_add_test(NAME libdxfrw_dwg_spatial_index_public_witness
            COMMAND ${Python3_EXECUTABLE} -B
                ${CMAKE_CURRENT_SOURCE_DIR}/dwg_spatial_index_reference.py
                --source ${LIBDXFRW_SPATIAL_INDEX_WITNESS}
                --probe $<TARGET_FILE:libdxfrw_dwg_spatial_index_oracle_dump> ${_spatial_dwgread_args}
            LABELS "dwg;spatial-index;external" TIMEOUT 120)
    endif()
endif()

add_executable(libdxfrw_dwg_xrecord_oracle_dump
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_xrecord_oracle_dump.cpp)
target_compile_features(libdxfrw_dwg_xrecord_oracle_dump PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_xrecord_oracle_dump PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_xrecord_oracle_dump PRIVATE
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(libdxfrw_dwg_xrecord_oracle_dump PRIVATE dxfrw)
if(Python3_Interpreter_FOUND)
    libdxfrw_add_test(NAME libdxfrw_dwg_xrecord_native_graph_controls
        COMMAND ${Python3_EXECUTABLE} -B
            ${CMAKE_SOURCE_DIR}/tools/research/dwg_xrecord_native_graph.py --self-test
        LABELS "dwg;xrecord;fast"
        TIMEOUT 30)
    libdxfrw_add_test(NAME libdxfrw_dwg_xrecord_handle_summary
        COMMAND ${Python3_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/dwg_xrecord_reference.py
            --probe $<TARGET_FILE:libdxfrw_dwg_xrecord_oracle_dump>
            --handle-summary --expect-summary 38 5 0
            ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dwg/generated-dictionary-zero-ac1015.dwg
        LABELS "dwg;xrecord;fast"
        TIMEOUT 30)
endif()
if(Python3_Interpreter_FOUND AND LIBDXFRW_DWGREAD_EXECUTABLE)
    libdxfrw_add_test(NAME libdxfrw_dwg_xrecord_libredwg_reference
        COMMAND ${Python3_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/dwg_xrecord_reference.py
            --probe $<TARGET_FILE:libdxfrw_dwg_xrecord_oracle_dump>
            --dwgread ${LIBDXFRW_DWGREAD_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dwg/generated-dictionary-zero-ac1015.dwg
        LABELS "dwg;xrecord;external"
        TIMEOUT 120)
endif()

add_executable(libdxfrw_dwg_xrecord_verified_source_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_xrecord_verified_source_tests.cpp
    ${_libdxfrw_test_adapter_source})
target_compile_features(libdxfrw_dwg_xrecord_verified_source_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_xrecord_verified_source_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_xrecord_verified_source_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_xrecord_verified_source_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_xrecord_verified_source
    COMMAND libdxfrw_dwg_xrecord_verified_source_tests ${CMAKE_CURRENT_BINARY_DIR}/generated-xrecord-verified-source.dwg
    LABELS "dwg;fast;xrecord"
    TIMEOUT 30)

add_executable(libdxfrw_dwg_datatable_ac1018_candidate_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_datatable_ac1018_candidate_tests.cpp)
target_compile_features(libdxfrw_dwg_datatable_ac1018_candidate_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_datatable_ac1018_candidate_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_datatable_ac1018_candidate_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_datatable_ac1018_candidate_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_datatable_ac1018_candidate
    COMMAND libdxfrw_dwg_datatable_ac1018_candidate_tests
    LABELS "dwg;fast;datatable"
    TIMEOUT 30)

add_executable(libdxfrw_dwg_tablegeometry_codec_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_tablegeometry_codec_tests.cpp)
target_compile_features(libdxfrw_dwg_tablegeometry_codec_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_tablegeometry_codec_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_tablegeometry_codec_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_tablegeometry_codec_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_tablegeometry_file_writer
    COMMAND libdxfrw_dwg_local_roundtrip --tablegeometry-writer
    LABELS "dwg;fast;tablegeometry;generated;writer")
find_program(LIBDXFRW_TABLEGEOMETRY_DWGREAD NAMES dwgread)
if(LIBDXFRW_TABLEGEOMETRY_DWGREAD)
    libdxfrw_add_test(NAME libdxfrw_dwg_tablegeometry_writer_libredwg
        COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/dwg_tablegeometry_witness.py
            --reader $<TARGET_FILE:libdxfrw_dwg_tablegeometry_codec_tests>
            --writer $<TARGET_FILE:libdxfrw_dwg_local_roundtrip>
            --dwgread ${LIBDXFRW_TABLEGEOMETRY_DWGREAD}
        LABELS "dwg;tablegeometry;generated;writer;source-witness"
        TIMEOUT 60)
endif()
libdxfrw_add_test(NAME libdxfrw_dwg_tablegeometry_codec
    COMMAND libdxfrw_dwg_tablegeometry_codec_tests
    LABELS "dwg;fast;tablegeometry;generated"
    TIMEOUT 30)

set(LIBDXFRW_TABLEGEOMETRY_WITNESS_DIR "" CACHE PATH
    "Directory containing pinned ACadSharp TABLEGEOMETRY witness pairs")
if(LIBDXFRW_TABLEGEOMETRY_WITNESS_DIR)
    libdxfrw_add_test(NAME libdxfrw_dwg_tablegeometry_source_witness
        COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/dwg_tablegeometry_witness.py
            --reader $<TARGET_FILE:libdxfrw_dwg_tablegeometry_codec_tests>
            --dwg ${LIBDXFRW_TABLEGEOMETRY_WITNESS_DIR}/AC1021.dwg
            --dxf ${LIBDXFRW_TABLEGEOMETRY_WITNESS_DIR}/AC1021.dxf
        LABELS "dwg;tablegeometry;source-witness"
        TIMEOUT 60)
    find_program(LIBDXFRW_DWGREAD_EXECUTABLE NAMES dwgread)
    if(LIBDXFRW_DWGREAD_EXECUTABLE)
        libdxfrw_add_test(NAME libdxfrw_dwg_tablegeometry_libredwg_witness
            COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
                ${CMAKE_CURRENT_SOURCE_DIR}/dwg_tablegeometry_witness.py
                --reader $<TARGET_FILE:libdxfrw_dwg_tablegeometry_codec_tests>
                --dwg ${LIBDXFRW_TABLEGEOMETRY_WITNESS_DIR}/AC1021.dwg
                --dxf ${LIBDXFRW_TABLEGEOMETRY_WITNESS_DIR}/AC1021.dxf
                --dwgread ${LIBDXFRW_DWGREAD_EXECUTABLE}
            LABELS "dwg;tablegeometry;source-witness"
            TIMEOUT 60)
    endif()
    foreach(version AC1024 AC1027 AC1032)
        if(EXISTS "${LIBDXFRW_TABLEGEOMETRY_WITNESS_DIR}/${version}.dwg"
           AND EXISTS "${LIBDXFRW_TABLEGEOMETRY_WITNESS_DIR}/${version}.dxf")
            libdxfrw_add_test(NAME libdxfrw_dwg_tablegeometry_source_witness_${version}
                COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
                    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_tablegeometry_witness.py
                    --reader $<TARGET_FILE:libdxfrw_dwg_tablegeometry_codec_tests>
                    --version ${version}
                    --dwg ${LIBDXFRW_TABLEGEOMETRY_WITNESS_DIR}/${version}.dwg
                    --dxf ${LIBDXFRW_TABLEGEOMETRY_WITNESS_DIR}/${version}.dxf
                LABELS "dwg;tablegeometry;source-witness"
                TIMEOUT 60)
            if(LIBDXFRW_DWGREAD_EXECUTABLE)
                libdxfrw_add_test(NAME libdxfrw_dwg_tablegeometry_libredwg_witness_${version}
                    COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
                        ${CMAKE_CURRENT_SOURCE_DIR}/dwg_tablegeometry_witness.py
                        --reader $<TARGET_FILE:libdxfrw_dwg_tablegeometry_codec_tests>
                        --version ${version}
                        --dwg ${LIBDXFRW_TABLEGEOMETRY_WITNESS_DIR}/${version}.dwg
                        --dxf ${LIBDXFRW_TABLEGEOMETRY_WITNESS_DIR}/${version}.dxf
                        --dwgread ${LIBDXFRW_DWGREAD_EXECUTABLE}
                    LABELS "dwg;tablegeometry;source-witness"
                    TIMEOUT 60)
            endif()
        endif()
    endforeach()
endif()

add_executable(libdxfrw_dwg_tablegeometry_ac1018_candidate_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_tablegeometry_ac1018_candidate_tests.cpp)
target_compile_features(libdxfrw_dwg_tablegeometry_ac1018_candidate_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_tablegeometry_ac1018_candidate_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_tablegeometry_ac1018_candidate_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_tablegeometry_ac1018_candidate_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_tablegeometry_ac1018_candidate
    COMMAND libdxfrw_dwg_tablegeometry_ac1018_candidate_tests
    LABELS "dwg;fast;tablegeometry"
    TIMEOUT 30)

add_executable(libdxfrw_dwg_table_roundtrip_xrecord_ac1018_candidate_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_table_roundtrip_xrecord_ac1018_candidate_tests.cpp)
target_compile_features(libdxfrw_dwg_table_roundtrip_xrecord_ac1018_candidate_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_table_roundtrip_xrecord_ac1018_candidate_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_table_roundtrip_xrecord_ac1018_candidate_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_table_roundtrip_xrecord_ac1018_candidate_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_table_roundtrip_xrecord_ac1018_candidate
    COMMAND libdxfrw_dwg_table_roundtrip_xrecord_ac1018_candidate_tests
    LABELS "dwg;fast;xrecord"
    TIMEOUT 30)

add_executable(libdxfrw_dwg_tablecontent_ac1018_candidate_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_tablecontent_ac1018_candidate_tests.cpp)
target_compile_features(libdxfrw_dwg_tablecontent_ac1018_candidate_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_tablecontent_ac1018_candidate_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_tablecontent_ac1018_candidate_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_tablecontent_ac1018_candidate_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_tablecontent_ac1018_candidate
    COMMAND libdxfrw_dwg_tablecontent_ac1018_candidate_tests
    LABELS "dwg;fast;tablecontent"
    TIMEOUT 30)

add_executable(libdxfrw_dwg_table_candidate_binding_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_table_candidate_binding_tests.cpp
    ${_libdxfrw_test_adapter_source})
target_compile_features(libdxfrw_dwg_table_candidate_binding_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_table_candidate_binding_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_table_candidate_binding_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_table_candidate_binding_tests PRIVATE dxfrw)
add_dependencies(libdxfrw_dwg_table_candidate_binding_tests
    libdxfrw_dwg_tablecontent_ac1018_candidate_tests
    libdxfrw_dwg_datatable_ac1018_candidate_tests
    libdxfrw_dwg_tablegeometry_ac1018_candidate_tests
    libdxfrw_dwg_table_roundtrip_xrecord_ac1018_candidate_tests)
libdxfrw_add_test(NAME libdxfrw_dwg_table_candidate_binding
    COMMAND ${CMAKE_COMMAND} -DCONTENT_TEST=$<TARGET_FILE:libdxfrw_dwg_tablecontent_ac1018_candidate_tests> -DDATA_TEST=$<TARGET_FILE:libdxfrw_dwg_datatable_ac1018_candidate_tests> -DGEOMETRY_TEST=$<TARGET_FILE:libdxfrw_dwg_tablegeometry_ac1018_candidate_tests> -DROOT_TEST=$<TARGET_FILE:libdxfrw_dwg_table_roundtrip_xrecord_ac1018_candidate_tests> -DBIND_TEST=$<TARGET_FILE:libdxfrw_dwg_table_candidate_binding_tests> -DTEST_DIR=${CMAKE_CURRENT_BINARY_DIR}/generated-table-binding -P ${CMAKE_CURRENT_SOURCE_DIR}/run_dwg_table_candidate_binding.cmake
    LABELS "dwg;fast;tablecontent;datatable"
    TIMEOUT 30)

add_executable(libdxfrw_underlay_objects_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/underlay_objects_allocation_tests.cpp
    ${_libdxfrw_test_adapter_source}
)
add_executable(libdxfrw_material_objects_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/material_objects_allocation_tests.cpp
    ${_libdxfrw_test_adapter_source}
)
target_compile_features(libdxfrw_material_objects_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_material_objects_allocation_tests
    PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_material_objects_allocation_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf
    ${CMAKE_SOURCE_DIR}/src
)
target_link_libraries(libdxfrw_material_objects_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_material_objects_allocation_retry
    COMMAND libdxfrw_material_objects_allocation_tests "${CMAKE_CURRENT_BINARY_DIR}/material-objects-allocation-scratch"
    LABELS "fast;dxf;material;allocation;transaction;generated"
    TIMEOUT 60)

add_executable(libdxfrw_plotsettings_objects_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/plotsettings_objects_allocation_tests.cpp
    ${_libdxfrw_test_adapter_source}
)
target_compile_features(libdxfrw_plotsettings_objects_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_plotsettings_objects_allocation_tests
    PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_plotsettings_objects_allocation_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf
    ${CMAKE_SOURCE_DIR}/src
)
target_link_libraries(libdxfrw_plotsettings_objects_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_plotsettings_objects_allocation_retry
    COMMAND libdxfrw_plotsettings_objects_allocation_tests "${CMAKE_CURRENT_BINARY_DIR}/plotsettings-objects-allocation-scratch"
    LABELS "fast;dxf;plotsettings;allocation;transaction;generated"
    TIMEOUT 60)

add_executable(libdxfrw_geodata_objects_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/geodata_objects_allocation_tests.cpp
    ${_libdxfrw_test_adapter_source}
)
target_compile_features(libdxfrw_geodata_objects_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_geodata_objects_allocation_tests
    PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_geodata_objects_allocation_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf
    ${CMAKE_SOURCE_DIR}/src
)
target_link_libraries(libdxfrw_geodata_objects_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_geodata_objects_allocation_retry
    COMMAND libdxfrw_geodata_objects_allocation_tests "${CMAKE_CURRENT_BINARY_DIR}/geodata-objects-allocation-scratch"
    LABELS "fast;dxf;geodata;allocation;transaction;generated"
    TIMEOUT 60)

add_executable(libdxfrw_dbcolor_objects_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dbcolor_objects_allocation_tests.cpp
    ${_libdxfrw_test_adapter_source}
)
target_compile_features(libdxfrw_dbcolor_objects_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dbcolor_objects_allocation_tests
    PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dbcolor_objects_allocation_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf
    ${CMAKE_SOURCE_DIR}/src
)
target_link_libraries(libdxfrw_dbcolor_objects_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dbcolor_objects_allocation_retry
    COMMAND libdxfrw_dbcolor_objects_allocation_tests "${CMAKE_CURRENT_BINARY_DIR}/dbcolor-objects-allocation-scratch"
    LABELS "fast;dxf;dbcolor;allocation;transaction;generated"
    TIMEOUT 60)

add_executable(libdxfrw_background_objects_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/background_objects_allocation_tests.cpp
    ${_libdxfrw_test_adapter_source}
)
target_compile_features(libdxfrw_background_objects_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_background_objects_allocation_tests
    PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_background_objects_allocation_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf
    ${CMAKE_SOURCE_DIR}/src
)
target_link_libraries(libdxfrw_background_objects_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_background_objects_allocation_retry
    COMMAND libdxfrw_background_objects_allocation_tests "${CMAKE_CURRENT_BINARY_DIR}/background-objects-allocation-scratch"
    LABELS "fast;dxf;background;allocation;transaction;generated"
    TIMEOUT 60)

add_executable(libdxfrw_spatial_filter_objects_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/spatial_filter_objects_allocation_tests.cpp
    ${_libdxfrw_test_adapter_source}
)
target_compile_features(libdxfrw_spatial_filter_objects_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_spatial_filter_objects_allocation_tests
    PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_spatial_filter_objects_allocation_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf
    ${CMAKE_SOURCE_DIR}/src
)
target_link_libraries(libdxfrw_spatial_filter_objects_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_spatial_filter_objects_allocation_retry
    COMMAND libdxfrw_spatial_filter_objects_allocation_tests "${CMAKE_CURRENT_BINARY_DIR}/spatial-filter-objects-allocation-scratch"
    LABELS "fast;dxf;spatial-filter;allocation;transaction;generated"
    TIMEOUT 60)

add_executable(libdxfrw_partial_viewing_index_objects_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/partial_viewing_index_objects_allocation_tests.cpp
    ${_libdxfrw_test_adapter_source}
)
target_compile_features(libdxfrw_partial_viewing_index_objects_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_partial_viewing_index_objects_allocation_tests
    PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_partial_viewing_index_objects_allocation_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf
    ${CMAKE_SOURCE_DIR}/src
)
target_link_libraries(libdxfrw_partial_viewing_index_objects_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_partial_viewing_index_objects_allocation_retry
    COMMAND libdxfrw_partial_viewing_index_objects_allocation_tests "${CMAKE_CURRENT_BINARY_DIR}/partial-viewing-index-objects-allocation-scratch"
    LABELS "fast;dxf;field;fieldlist;motion-path;curve-path;point-path;objectptr;partial-viewing-index;allocation;transaction;generated"
    TIMEOUT 60)

add_executable(libdxfrw_scale_objects_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/scale_objects_allocation_tests.cpp
    ${_libdxfrw_test_adapter_source}
)
target_compile_features(libdxfrw_scale_objects_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_scale_objects_allocation_tests
    PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_scale_objects_allocation_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf
    ${CMAKE_SOURCE_DIR}/src
)
target_link_libraries(libdxfrw_scale_objects_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_scale_objects_allocation_retry
    COMMAND libdxfrw_scale_objects_allocation_tests "${CMAKE_CURRENT_BINARY_DIR}/scale-objects-allocation-scratch"
    LABELS "fast;dxf;scale;allocation;transaction;generated"
    TIMEOUT 60)

add_executable(libdxfrw_dictionaryvar_objects_version_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dictionaryvar_objects_version_allocation_tests.cpp)
target_compile_features(libdxfrw_dictionaryvar_objects_version_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dictionaryvar_objects_version_allocation_tests
    PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dictionaryvar_objects_version_allocation_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dictionaryvar_objects_version_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dictionaryvar_objects_version_allocation_retry
    COMMAND libdxfrw_dictionaryvar_objects_version_allocation_tests "${CMAKE_CURRENT_BINARY_DIR}/dictionaryvar-objects-version-allocation-scratch"
    LABELS "fast;dxf;dictionaryvar;allocation;transaction;generated"
    TIMEOUT 60)

add_executable(libdxfrw_dwg_ac1014_dictionaryvar_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1014_dictionaryvar_tests.cpp)
target_compile_features(libdxfrw_dwg_ac1014_dictionaryvar_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_ac1014_dictionaryvar_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_ac1014_dictionaryvar_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/dwg2dxf)
target_link_libraries(libdxfrw_dwg_ac1014_dictionaryvar_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_ac1014_dictionaryvar
    COMMAND libdxfrw_dwg_ac1014_dictionaryvar_tests
    LABELS "fast;dwg;dictionaryvar;AC1012;AC1014;AC1015;transaction;generated"
    TIMEOUT 30)

set(LIBDXFRW_AC1014_EXTERNAL_PROFILE "" CACHE FILEPATH
    "Optional external AC1014 DICTIONARYVAR/MLINESTYLE source profile")
option(LIBDXFRW_ENABLE_AC1012_PARTIAL_DWGADD_CONTROL
    "Enable locally generated AC1012 partial-read control using dwgadd 0.14" OFF)
set(LIBDXFRW_AC1012_LAYOUT_WIRE_SAMPLE "" CACHE FILEPATH
    "Optional external AC1012 two-LAYOUT source for physical wire controls")
set(LIBDXFRW_AC1014_LAYOUT_WIRE_SAMPLE "" CACHE FILEPATH
    "Optional external AC1014 two-LAYOUT source for physical wire controls")
set(LIBDXFRW_AC1012_LAYOUT_LIMIT_ACCEPTED "" CACHE FILEPATH
    "Optional generated AC1012 32-child split-layout control")
set(LIBDXFRW_AC1012_LAYOUT_LIMIT_REJECTED "" CACHE FILEPATH
    "Optional generated AC1012 33-child split-layout control")
set(LIBDXFRW_AC1012_BLOCK_PAIR_SOURCE "" CACHE FILEPATH
    "Optional generated AC1012 collision-pair source for BLOCK_HEADER wire control")
set(LIBDXFRW_AC1012_BLOCK_PAIR_DESTINATION "" CACHE FILEPATH
    "Optional generated AC1012 collision-pair destination for BLOCK_HEADER wire control")
set(LIBDXFRW_AC1014_TABLE_SAMPLE "" CACHE FILEPATH
    "Optional ACadSharp sample_AC1014.dwg for the hash-selected TABLE prefix control")
set(LIBDXFRW_AC1012_TABLE_SAMPLE "" CACHE FILEPATH
    "Optional LibreDWG example_r13.dwg for the hash-selected TABLE prefix control")
if(LIBDXFRW_AC1014_TABLE_SAMPLE OR LIBDXFRW_AC1012_TABLE_SAMPLE)
    add_executable(libdxfrw_table_legacy_external_tests
        ${CMAKE_CURRENT_SOURCE_DIR}/table_legacy_external_tests.cpp
        ${_libdxfrw_test_adapter_source})
    target_compile_features(libdxfrw_table_legacy_external_tests PRIVATE cxx_std_17)
    target_compile_options(libdxfrw_table_legacy_external_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
    target_include_directories(libdxfrw_table_legacy_external_tests PRIVATE
        ${CMAKE_SOURCE_DIR}/dwg2dxf ${CMAKE_SOURCE_DIR}/src)
    target_link_libraries(libdxfrw_table_legacy_external_tests PRIVATE dxfrw)
    libdxfrw_check_test_adapter_context(libdxfrw_table_legacy_external_tests)
    foreach(profile IN ITEMS AC1012 AC1014)
        if(LIBDXFRW_${profile}_TABLE_SAMPLE)
            if(NOT EXISTS "${LIBDXFRW_${profile}_TABLE_SAMPLE}")
                message(FATAL_ERROR "LIBDXFRW_${profile}_TABLE_SAMPLE does not exist")
            endif()
            if(profile STREQUAL "AC1012")
                set(table_profile r13)
                set(table_test libdxfrw_table_legacy_r13_external)
            else()
                set(table_profile r14)
                set(table_test libdxfrw_table_legacy_external)
            endif()
libdxfrw_add_test(NAME ${table_test}
    COMMAND ${CMAKE_COMMAND} "-DSAMPLE=${LIBDXFRW_${profile}_TABLE_SAMPLE}" "-DPROFILE=${table_profile}" "-DTEST_EXECUTABLE=$<TARGET_FILE:libdxfrw_table_legacy_external_tests>" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_table_legacy_external.cmake
    LABELS "dwg;table;${profile};external;compatibility"
    TIMEOUT 30)

        endif()
    endforeach()
endif()
if(LIBDXFRW_AC1014_EXTERNAL_PROFILE OR LIBDXFRW_ENABLE_AC1012_PARTIAL_DWGADD_CONTROL
   OR LIBDXFRW_AC1012_LAYOUT_WIRE_SAMPLE OR LIBDXFRW_AC1014_LAYOUT_WIRE_SAMPLE
   OR LIBDXFRW_AC1012_LAYOUT_LIMIT_ACCEPTED OR LIBDXFRW_AC1012_LAYOUT_LIMIT_REJECTED
   OR LIBDXFRW_AC1012_BLOCK_PAIR_SOURCE OR LIBDXFRW_AC1012_BLOCK_PAIR_DESTINATION)
    if(LIBDXFRW_AC1014_EXTERNAL_PROFILE AND NOT EXISTS "${LIBDXFRW_AC1014_EXTERNAL_PROFILE}")
        message(FATAL_ERROR "LIBDXFRW_AC1014_EXTERNAL_PROFILE does not exist")
    endif()
    if(NOT TARGET dwg2dxf)
        message(FATAL_ERROR "AC1012/AC1014 partial controls require dwg2dxf")
    endif()
    add_executable(libdxfrw_dwg_ac1014_output_external_tests
        ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1014_output_external_tests.cpp
        ${_libdxfrw_test_adapter_source})
    target_compile_features(libdxfrw_dwg_ac1014_output_external_tests PRIVATE cxx_std_17)
    target_compile_options(libdxfrw_dwg_ac1014_output_external_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
    target_include_directories(libdxfrw_dwg_ac1014_output_external_tests PRIVATE
        ${CMAKE_SOURCE_DIR}/dwg2dxf ${CMAKE_SOURCE_DIR}/src)
    target_link_libraries(libdxfrw_dwg_ac1014_output_external_tests PRIVATE dxfrw)
    libdxfrw_check_test_adapter_context(libdxfrw_dwg_ac1014_output_external_tests)
    add_dependencies(libdxfrw_dwg_ac1014_output_external_tests dwg2dxf)
    foreach(_side IN ITEMS SOURCE DESTINATION)
        set(_block_sample "${LIBDXFRW_AC1012_BLOCK_PAIR_${_side}}")
        if(_block_sample)
            if(NOT EXISTS "${_block_sample}")
                message(FATAL_ERROR "AC1012 BLOCK_HEADER ${_side} sample does not exist")
            endif()
libdxfrw_add_test(NAME libdxfrw_AC1012_block_pair_${_side}
    COMMAND libdxfrw_dwg_ac1014_output_external_tests --legacy-block-pair-wire "${_block_sample}"
    LABELS "dwg;block;source;transaction;external;AC1012"
    TIMEOUT 30)

        endif()
    endforeach()
    foreach(_layout_version IN ITEMS AC1012 AC1014)
        set(_layout_sample "${LIBDXFRW_${_layout_version}_LAYOUT_WIRE_SAMPLE}")
        if(_layout_sample)
            if(NOT EXISTS "${_layout_sample}")
                message(FATAL_ERROR "${_layout_version} LAYOUT wire sample does not exist")
            endif()
libdxfrw_add_test(NAME libdxfrw_${_layout_version}_layout_wire_external
    COMMAND libdxfrw_dwg_ac1014_output_external_tests --legacy-layout-wire "${_layout_sample}"
    LABELS "dwg;layout;source;external;${_layout_version}"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_${_layout_version}_layout_graph_external
    COMMAND libdxfrw_dwg_ac1014_output_external_tests --legacy-layout-graph "${_layout_sample}"
    LABELS "dwg;layout;graph;transaction;external;${_layout_version}"
    TIMEOUT 30)

        endif()
    endforeach()
    if(LIBDXFRW_AC1012_LAYOUT_LIMIT_ACCEPTED OR LIBDXFRW_AC1012_LAYOUT_LIMIT_REJECTED)
        if(NOT EXISTS "${LIBDXFRW_AC1012_LAYOUT_LIMIT_ACCEPTED}"
           OR NOT EXISTS "${LIBDXFRW_AC1012_LAYOUT_LIMIT_REJECTED}")
            message(FATAL_ERROR "Both AC1012 layout aggregate-limit samples must exist")
        endif()
libdxfrw_add_test(NAME libdxfrw_AC1012_layout_aggregate_limit
    COMMAND libdxfrw_dwg_ac1014_output_external_tests --legacy-layout-aggregate-limit "${LIBDXFRW_AC1012_LAYOUT_LIMIT_REJECTED}" "${LIBDXFRW_AC1012_LAYOUT_LIMIT_ACCEPTED}"
    LABELS "dwg;layout;graph;transaction;external;AC1012"
    TIMEOUT 30)

    endif()
    if(LIBDXFRW_AC1014_EXTERNAL_PROFILE)
libdxfrw_add_test(NAME libdxfrw_dwg_ac1014_output_external
    COMMAND libdxfrw_dwg_ac1014_output_external_tests "${LIBDXFRW_AC1014_EXTERNAL_PROFILE}" "${CMAKE_CURRENT_BINARY_DIR}/ac1014-output-external.dxf"
    LABELS "dwg;AC1014;external;transaction"
    TIMEOUT 60)

libdxfrw_add_test(NAME dwg2dxf_ac1014_partial_external
    COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/dwg2dxf_ac1014_partial_external.py $<TARGET_FILE:dwg2dxf> $<TARGET_FILE:libdxfrw_dwg_ac1014_output_external_tests> "${LIBDXFRW_AC1014_EXTERNAL_PROFILE}"
    LABELS "dwg;AC1014;external;partial;transaction"
    TIMEOUT 60)

    endif()
    if(LIBDXFRW_ENABLE_AC1012_PARTIAL_DWGADD_CONTROL)
        find_program(LIBDXFRW_AC1012_DWGADD_EXECUTABLE NAMES dwgadd REQUIRED)
libdxfrw_add_test(NAME dwg2dxf_ac1012_partial_generated
    COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/dwg2dxf_ac1012_partial_generated.py ${LIBDXFRW_AC1012_DWGADD_EXECUTABLE} $<TARGET_FILE:dwg2dxf> $<TARGET_FILE:libdxfrw_dwg_ac1014_output_external_tests> ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dwg/ac1012_partial_three_line_control.dwgadd
    LABELS "dwg;AC1012;generated;external;partial;transaction"
    TIMEOUT 60)

        find_program(LIBDXFRW_AC1012_DWGREAD_EXECUTABLE NAMES dwgread)
        find_program(LIBDXFRW_AC1012_DWGWRITE_EXECUTABLE NAMES dwgwrite)
        if(LIBDXFRW_AC1012_DWGREAD_EXECUTABLE AND LIBDXFRW_AC1012_DWGWRITE_EXECUTABLE)
libdxfrw_add_test(NAME dwg2dxf_ac1012_ownership_generated
    COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/dwg2dxf_ac1012_ownership_generated.py ${LIBDXFRW_AC1012_DWGADD_EXECUTABLE} ${LIBDXFRW_AC1012_DWGREAD_EXECUTABLE} ${LIBDXFRW_AC1012_DWGWRITE_EXECUTABLE} $<TARGET_FILE:libdxfrw_dwg_ac1014_output_external_tests>
    LABELS "dwg;AC1012;generated;external;partial;transaction"
    TIMEOUT 120)

        endif()
    endif()
endif()
add_executable(libdxfrw_datalink_objects_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/datalink_objects_allocation_tests.cpp
    ${_libdxfrw_test_adapter_source}
)
target_compile_features(libdxfrw_datalink_objects_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_datalink_objects_allocation_tests
    PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_datalink_objects_allocation_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf
    ${CMAKE_SOURCE_DIR}/src
)
target_link_libraries(libdxfrw_datalink_objects_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_datalink_objects_allocation_retry
    COMMAND libdxfrw_datalink_objects_allocation_tests "${CMAKE_CURRENT_BINARY_DIR}/datalink-objects-allocation-scratch"
    LABELS "fast;dxf;datalink;allocation;transaction;generated"
    TIMEOUT 60)

add_executable(libdxfrw_tablecontent_objects_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/tablecontent_objects_allocation_tests.cpp
    ${_libdxfrw_test_adapter_source}
)
target_compile_features(libdxfrw_tablecontent_objects_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_tablecontent_objects_allocation_tests
    PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_tablecontent_objects_allocation_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/src/intern
)
target_link_libraries(libdxfrw_tablecontent_objects_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_tablecontent_objects_allocation_retry
    COMMAND libdxfrw_tablecontent_objects_allocation_tests "${CMAKE_CURRENT_BINARY_DIR}/tablecontent-objects-allocation-scratch"
    LABELS "fast;dxf;tablecontent;allocation;transaction;generated"
    TIMEOUT 60)

add_executable(libdxfrw_associative_network_objects_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/associative_network_objects_allocation_tests.cpp
    ${_libdxfrw_test_adapter_source}
)
target_compile_features(libdxfrw_associative_network_objects_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_associative_network_objects_allocation_tests
    PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_associative_network_objects_allocation_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf
    ${CMAKE_SOURCE_DIR}/src
)
target_link_libraries(libdxfrw_associative_network_objects_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_associative_network_objects_allocation_retry
    COMMAND libdxfrw_associative_network_objects_allocation_tests "${CMAKE_CURRENT_BINARY_DIR}/associative-network-objects-allocation-scratch"
    LABELS "fast;dxf;associative;allocation;transaction;generated"
    TIMEOUT 60)

add_executable(libdxfrw_associative_dependency_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/associative_dependency_allocation_tests.cpp
    ${_libdxfrw_test_adapter_source}
)
target_compile_features(libdxfrw_associative_dependency_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_associative_dependency_allocation_tests
    PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_associative_dependency_allocation_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf
    ${CMAKE_SOURCE_DIR}/src
)
target_link_libraries(libdxfrw_associative_dependency_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_associative_dependency_allocation_retry
    COMMAND libdxfrw_associative_dependency_allocation_tests "${CMAKE_CURRENT_BINARY_DIR}/associative-dependency-objects-scratch"
    LABELS "fast;dxf;associative;allocation;transaction;generated"
    TIMEOUT 60)

add_executable(libdxfrw_associative_geometry_graph_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/associative_geometry_graph_allocation_tests.cpp
    ${_libdxfrw_test_adapter_source}
)
target_compile_features(libdxfrw_associative_geometry_graph_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_associative_geometry_graph_allocation_tests
    PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_associative_geometry_graph_allocation_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf
    ${CMAKE_SOURCE_DIR}/src
)
target_link_libraries(libdxfrw_associative_geometry_graph_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_associative_geometry_graph_allocation_retry
    COMMAND libdxfrw_associative_geometry_graph_allocation_tests "${CMAKE_CURRENT_BINARY_DIR}/associative-geometry-graph-allocation-scratch"
    LABELS "fast;dxf;associative;allocation;transaction;generated"
    TIMEOUT 60)

add_executable(libdxfrw_dictionary_default_objects_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dictionary_default_objects_allocation_tests.cpp
    ${_libdxfrw_test_adapter_source}
)
target_compile_features(libdxfrw_dictionary_default_objects_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dictionary_default_objects_allocation_tests
    PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dictionary_default_objects_allocation_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf
    ${CMAKE_SOURCE_DIR}/src
)
target_link_libraries(libdxfrw_dictionary_default_objects_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dictionary_default_objects_allocation_retry
    COMMAND libdxfrw_dictionary_default_objects_allocation_tests "${CMAKE_CURRENT_BINARY_DIR}/dictionary-default-objects-allocation-scratch"
    LABELS "fast;dxf;dictionary-default;allocation;transaction;generated"
    TIMEOUT 60)

add_executable(libdxfrw_image_writer_version_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/image_writer_version_allocation_tests.cpp
    ${_libdxfrw_test_adapter_source}
)
target_compile_features(libdxfrw_image_writer_version_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_image_writer_version_allocation_tests
    PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_image_writer_version_allocation_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf
    ${CMAKE_SOURCE_DIR}/src
)
target_link_libraries(libdxfrw_image_writer_version_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_image_writer_version_allocation
    COMMAND libdxfrw_image_writer_version_allocation_tests "${CMAKE_CURRENT_BINARY_DIR}/image-writer-version-allocation-scratch"
    LABELS "fast;dxf;image;allocation;transaction;generated"
    TIMEOUT 60)

target_compile_features(libdxfrw_underlay_objects_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_underlay_objects_allocation_tests
    PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_underlay_objects_allocation_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf
    ${CMAKE_SOURCE_DIR}/src
)
target_link_libraries(libdxfrw_underlay_objects_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_underlay_objects_allocation_retry
    COMMAND libdxfrw_underlay_objects_allocation_tests "${CMAKE_CURRENT_BINARY_DIR}/underlay-objects-allocation-scratch"
    LABELS "fast;dxf;underlay;allocation;transaction;generated"
    TIMEOUT 60)

add_executable(libdxfrw_staged_underlay_link_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dxf_staged_underlay_link_tests.cpp)
target_compile_features(libdxfrw_staged_underlay_link_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_staged_underlay_link_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_staged_underlay_link_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_staged_underlay_link_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_staged_underlay_links
    COMMAND libdxfrw_staged_underlay_link_tests
    LABELS "fast;dxf;underlay;transaction;generated"
    TIMEOUT 60)

add_executable(libdxfrw_dwg_raster_image_wire_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_raster_image_wire_tests.cpp)
target_compile_features(libdxfrw_dwg_raster_image_wire_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_raster_image_wire_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_raster_image_wire_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_raster_image_wire_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_raster_image_wire
    COMMAND libdxfrw_dwg_raster_image_wire_tests
    LABELS "dwg;image;wipeout;wire;regression")

add_executable(libdxfrw_wipeout_dwg_proxy_replay_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/wipeout_dwg_proxy_replay_tests.cpp
    ${_libdxfrw_test_adapter_source}
)
target_compile_features(libdxfrw_wipeout_dwg_proxy_replay_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_wipeout_dwg_proxy_replay_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_wipeout_dwg_proxy_replay_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_wipeout_dwg_proxy_replay_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_wipeout_dwg_proxy_replay
    COMMAND libdxfrw_wipeout_dwg_proxy_replay_tests
    LABELS "fast;dwg;dxf;wipeout;transaction"
    TIMEOUT 30)

target_compile_features(libdxfrw_dwg2dxf_adapter_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg2dxf_adapter_tests
    PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg2dxf_adapter_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf
    ${CMAKE_SOURCE_DIR}/src
)
target_link_libraries(libdxfrw_dwg2dxf_adapter_tests PRIVATE dxfrw)
set(_modeler_wireframe_sample
    "${CMAKE_CURRENT_SOURCE_DIR}/samples/AC1024/visualization_-_aerial.dwg")
if(EXISTS "${_modeler_wireframe_sample}")
libdxfrw_add_test(NAME libdxfrw_dwg_ac1024_modeler_wireframe_presence
    COMMAND libdxfrw_dwg2dxf_adapter_tests --modeler-ac1024-wireframe-presence "${_modeler_wireframe_sample}"
    LABELS "fast;dwg;AC1024;modeler;wireframe;physical"
    TIMEOUT 30)

endif()
if(TARGET dwg2dxf)
libdxfrw_add_test(NAME dwg2dxf_generated_ac1021_group_parent_reactor_closure
    COMMAND ${CMAKE_COMMAND} "-DAUTHOR=$<TARGET_FILE:libdxfrw_dwg_ac1021_polyline_group_targets_tests>" "-DADAPTER=$<TARGET_FILE:libdxfrw_dwg2dxf_adapter_tests>" "-DCONVERTER=$<TARGET_FILE:dwg2dxf>" "-DREADBACK=$<TARGET_FILE:libdxfrw_ac1021_group_polyline_dxf_readback_tests>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_ac1021_group_reactor_closure_test.cmake
    LABELS "fast;dwg;dxf;group;adapter;transaction;generated;AC1021"
    TIMEOUT 45)

libdxfrw_add_test(NAME dwg2dxf_dimassoc_adapter_closure_refusal
    COMMAND ${CMAKE_COMMAND} "-DAUTHOR=$<TARGET_FILE:libdxfrw_dimassoc_physical_transport_tests>" "-DCONVERTER=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_dimassoc_adapter_closure_test.cmake
    LABELS "fast;dwg;dxf;dimassoc;adapter;graph;generated;transaction"
    TIMEOUT 30)

endif()
libdxfrw_add_test(NAME dwg2dxf_generated_dimassoc_graph_node
    COMMAND libdxfrw_dwg2dxf_adapter_tests --generated-dimassoc-graph
    LABELS "fast;dwg;dxf;dimassoc;adapter;graph;generated;retry"
    TIMEOUT 15)

libdxfrw_add_test(NAME dwg2dxf_dimassoc_stale_generation_ignored
    COMMAND libdxfrw_dimassoc_physical_transport_tests --stale-generation-output "${CMAKE_CURRENT_BINARY_DIR}/dimassoc-stale-generation-scratch.dxf"
    LABELS "fast;dwg;dxf;dimassoc;adapter;generation;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME dwg2dxf_dimassoc_adapter_closure_retry_ascii
    COMMAND libdxfrw_dimassoc_physical_transport_tests --adapter-closure-retry-ascii "${CMAKE_CURRENT_BINARY_DIR}/dimassoc-adapter-retry-ascii-scratch.dxf"
    LABELS "fast;dwg;dxf;dimassoc;adapter;graph;retry;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME dwg2dxf_dimassoc_adapter_closure_retry_binary
    COMMAND libdxfrw_dimassoc_physical_transport_tests --adapter-closure-retry-binary "${CMAKE_CURRENT_BINARY_DIR}/dimassoc-adapter-retry-binary-scratch.dxf"
    LABELS "fast;dwg;dxf;dimassoc;adapter;graph;retry;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_dimassoc_dxf_allocation_rollback_retry
    COMMAND libdxfrw_dimassoc_physical_transport_tests --allocation-rollback-retry
    LABELS "fast;dxf;dimassoc;allocation;transaction;generated"
    TIMEOUT 120)

libdxfrw_add_test(NAME libdxfrw_dimassoc_numeric_bounds
    COMMAND libdxfrw_dimassoc_physical_transport_tests --numeric-bounds
    LABELS "fast;dxf;dimassoc;numeric;generated")

libdxfrw_add_test(NAME dwg2dxf_sunstudy_dxf_graph
    COMMAND ${CMAKE_COMMAND} "-DADAPTER_TEST=$<TARGET_FILE:libdxfrw_dwg2dxf_adapter_tests>" "-DPYTHON=${LIBDXFRW_PYTHON_EXECUTABLE}" "-DAUTHOR=${CMAKE_SOURCE_DIR}/tools/audit_sunstudy_dxf_graph.py" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_sunstudy_dxf_graph_test.cmake
    LABELS "fast;dxf;graph;adapter;transaction"
    TIMEOUT 30)

add_executable(libdxfrw_sunstudy_objects_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/sunstudy_objects_allocation_tests.cpp
    ${_libdxfrw_test_adapter_source}
)
target_compile_features(libdxfrw_sunstudy_objects_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_sunstudy_objects_allocation_tests
    PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_sunstudy_objects_allocation_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf
    ${CMAKE_SOURCE_DIR}/src
)
target_link_libraries(libdxfrw_sunstudy_objects_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_sunstudy_objects_allocation_retry
    COMMAND ${CMAKE_COMMAND} "-DALLOCATION_TEST=$<TARGET_FILE:libdxfrw_sunstudy_objects_allocation_tests>" "-DPYTHON=${LIBDXFRW_PYTHON_EXECUTABLE}" "-DAUTHOR=${CMAKE_SOURCE_DIR}/tools/audit_sunstudy_dxf_graph.py" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_sunstudy_objects_allocation_test.cmake
    LABELS "fast;dxf;sunstudy;allocation;transaction;generated"
    TIMEOUT 60)

foreach(_sunstudy_version IN ITEMS AC1024 AC1032)
libdxfrw_add_test(NAME dwg2dxf_sunstudy_dxf_graph_${_sunstudy_version}
    COMMAND ${CMAKE_COMMAND} "-DADAPTER_TEST=$<TARGET_FILE:libdxfrw_dwg2dxf_adapter_tests>" "-DPYTHON=${LIBDXFRW_PYTHON_EXECUTABLE}" "-DAUTHOR=${CMAKE_SOURCE_DIR}/tools/audit_sunstudy_dxf_graph.py" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" "-DVERSION=${_sunstudy_version}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_sunstudy_dxf_graph_test.cmake
    LABELS "fast;dxf;graph;adapter;transaction"
    TIMEOUT 30)

endforeach()
libdxfrw_add_test(NAME libdxfrw_ac1018_minimal_dictionary_source
    COMMAND ${CMAKE_COMMAND} "-DADAPTER_TEST=$<TARGET_FILE:libdxfrw_dwg2dxf_adapter_tests>" "-DWRITER=$<TARGET_FILE:libdxfrw_dwg_local_roundtrip>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_ac1018_minimal_dictionary_test.cmake
    LABELS "fast;dwg;dxf;graph;adapter;transaction"
    TIMEOUT 45)

libdxfrw_add_test(NAME libdxfrw_ucs_base_name_target_closure
    COMMAND libdxfrw_dwg2dxf_adapter_tests --ucs-base-name-target-closure
    LABELS "fast;dxf;header;graph;adapter;transaction"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_sortents_adapter
    COMMAND libdxfrw_dwg2dxf_adapter_tests --sortents-adapter "${CMAKE_CURRENT_BINARY_DIR}/sortents-adapter"
    LABELS "fast;dxf;graph;adapter"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_group_adapter_roundtrip
    COMMAND libdxfrw_dwg2dxf_adapter_tests --group-adapter-roundtrip
    LABELS "fast;dxf;graph;adapter"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_field_graph_export_refusal
    COMMAND libdxfrw_dwg2dxf_adapter_tests --field-graph-export-refusal
    LABELS "fast;dxf;graph;adapter;field"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_fieldlist_membership_output
    COMMAND libdxfrw_dwg2dxf_adapter_tests --fieldlist-membership-output
    LABELS "fast;dxf;graph;adapter;field;transaction"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_extension_dictionary_owner_graphs
    COMMAND libdxfrw_dwg2dxf_adapter_tests --extension-dictionary-owner-graphs
    LABELS "fast;dxf;graph;adapter;objects;transaction"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_ase_hierarchy_ac1021_insert_target_roundtrip
    COMMAND libdxfrw_dwg2dxf_adapter_tests --ase-hierarchy-generated-ac1021-insert-targets
    LABELS "fast;dxf;graph;adapter;objects;transaction"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_ase_hierarchy_ac1021_empty_cache_roundtrip
    COMMAND libdxfrw_dwg2dxf_adapter_tests --ase-hierarchy-generated-ac1021-empty-cache
    LABELS "fast;dxf;graph;adapter;objects;transaction"
    TIMEOUT 30)

if(TARGET dwg2dxf)
libdxfrw_add_test(NAME libdxfrw_extension_graph_limits
    COMMAND ${CMAKE_COMMAND} "-DADAPTER_TEST=$<TARGET_FILE:libdxfrw_dwg2dxf_adapter_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_extension_graph_limits_test.cmake
    LABELS "fast;dxf;graph;adapter;cli"
    TIMEOUT 30)

endif()
libdxfrw_add_test(NAME libdxfrw_table_callback_owner_order
    COMMAND libdxfrw_dwg2dxf_adapter_tests --retain-table-callback
    LABELS "fast;dxf;graph;adapter;tables"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_table_dwg_proxy_graphics_roundtrip
    COMMAND libdxfrw_dwg2dxf_adapter_tests --table-dwg-proxy-graphics-roundtrip
    LABELS "fast;dxf;dwg;adapter;tables;proxy-graphics;generated;readback"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_table_fallback_runtime_dispatch
    COMMAND libdxfrw_dwg2dxf_adapter_tests --table-fallback-runtime-type
    LABELS "fast;dxf;adapter;table;transaction;readback"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_tablestyle_nested_raw_net
    COMMAND libdxfrw_dwg2dxf_adapter_tests --tablestyle-nested-raw-net
    LABELS "fast;dxf;tablestyle;generated;raw-net"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_tablestyle_r24_typed_writer
    COMMAND libdxfrw_dwg2dxf_adapter_tests --tablestyle-r24-typed-writer
    LABELS "fast;dxf;adapter;tablestyle;generated;transaction"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_tablestyle_legacy_ordered_writer
    COMMAND libdxfrw_dwg2dxf_adapter_tests --tablestyle-legacy-ordered-writer
    LABELS "fast;dxf;adapter;tablestyle;generated;order;readback"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_table_scalar_override_output
    COMMAND libdxfrw_dwg2dxf_adapter_tests --table-scalar-override-output
    LABELS "fast;dxf;adapter;tables;generated;readback;refusal;retry"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_visual_style_import_evidence
    COMMAND libdxfrw_dwg2dxf_adapter_tests --visual-style-import-evidence ${CMAKE_CURRENT_BINARY_DIR}
    LABELS "fast;dxf;graph;adapter;visualstyle"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_visual_style_ac1024_typed_writer
    COMMAND libdxfrw_dwg2dxf_adapter_tests --visual-style-ac1024-typed-writer ${CMAKE_CURRENT_BINARY_DIR}
    LABELS "fast;dxf;graph;adapter;visualstyle;generated;transaction"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_visual_style_ac1024_extension_profile
    COMMAND libdxfrw_dwg2dxf_adapter_tests --visual-style-ac1024-extension-profile
    LABELS "fast;dxf;graph;adapter;visualstyle;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_visual_style_ac1021_typed_writer
    COMMAND libdxfrw_dwg2dxf_adapter_tests --visual-style-ac1021-typed-writer ${CMAKE_CURRENT_BINARY_DIR}
    LABELS "fast;dxf;graph;adapter;visualstyle;generated;transaction"
    TIMEOUT 30)

libdxfrw_add_test(NAME dwg2dxf_visual_style_raw_capture_limits
    COMMAND libdxfrw_dwg2dxf_adapter_tests --visual-style-raw-capture-limits
    LABELS "fast;dxf;adapter;visualstyle"
    TIMEOUT 10)

libdxfrw_add_test(NAME dwg2dxf_dictionary_default_raw_capture_limits
    COMMAND libdxfrw_dwg2dxf_adapter_tests --dictionary-default-raw-capture-limits
    LABELS "fast;dxf;adapter;objects"
    TIMEOUT 10)

libdxfrw_add_test(NAME dwg2dxf_dictionary_typed_capture_limits
    COMMAND libdxfrw_dwg2dxf_adapter_tests --dictionary-typed-capture-limits
    LABELS "fast;dxf;adapter;objects"
    TIMEOUT 10)

libdxfrw_add_test(NAME dwg2dxf_dxf_class_typed_capture_limits
    COMMAND libdxfrw_dwg2dxf_adapter_tests --dxf-class-typed-capture-limits
    LABELS "fast;dxf;adapter;objects"
    TIMEOUT 10)

libdxfrw_add_test(NAME dwg2dxf_basic_table_typed_capture_limits
    COMMAND libdxfrw_dwg2dxf_adapter_tests --basic-table-typed-capture-limits
    LABELS "fast;dxf;adapter;tables"
    TIMEOUT 10)

libdxfrw_add_test(NAME dwg2dxf_typed_entity_capture_limits
    COMMAND libdxfrw_dwg2dxf_adapter_tests --typed-entity-capture-limits
    LABELS "fast;dxf;adapter;entities"
    TIMEOUT 10)

libdxfrw_add_test(NAME dwg2dxf_action_path_object_capture_limits
    COMMAND libdxfrw_dwg2dxf_adapter_tests --action-path-object-capture-limits
    LABELS "fast;dxf;adapter;objects"
    TIMEOUT 10)

libdxfrw_add_test(NAME dwg2dxf_sunstudy_callback_capture_limits
    COMMAND libdxfrw_dwg2dxf_adapter_tests --sunstudy-callback-capture-limits
    LABELS "fast;dxf;adapter;objects;rendering"
    TIMEOUT 10)

libdxfrw_add_test(NAME dwg2dxf_lightlist_callback_capture_limits
    COMMAND libdxfrw_dwg2dxf_adapter_tests --lightlist-callback-capture-limits
    LABELS "fast;dxf;adapter;objects;rendering"
    TIMEOUT 10)

libdxfrw_add_test(NAME dwg2dxf_geomapimage_callback_capture_limits
    COMMAND libdxfrw_dwg2dxf_adapter_tests --geomapimage-callback-capture-limits
    LABELS "fast;dxf;adapter;objects;rendering"
    TIMEOUT 10)

libdxfrw_add_test(NAME dwg2dxf_hatch_mpolygon_runtime_dispatch
    COMMAND libdxfrw_dwg2dxf_adapter_tests --hatch-mpolygon-runtime-dispatch
    LABELS "fast;dxf;adapter;entities;hatch;mpolygon;transaction"
    TIMEOUT 15)

libdxfrw_add_test(NAME dwg2dxf_viewport_runtime_dispatch
    COMMAND libdxfrw_dwg2dxf_adapter_tests --viewport-runtime-dispatch
    LABELS "fast;dxf;adapter;entities;transaction;viewport"
    TIMEOUT 15)

libdxfrw_add_test(NAME dwg2dxf_insert_runtime_dispatch
    COMMAND libdxfrw_dwg2dxf_adapter_tests --insert-runtime-dispatch
    LABELS "fast;dxf;adapter;entities;transaction;insert"
    TIMEOUT 15)

libdxfrw_add_test(NAME dwg2dxf_entity_runtime_dispatch
    COMMAND libdxfrw_dwg2dxf_adapter_tests --entity-runtime-dispatch
    LABELS "fast;dxf;adapter;entities;transaction;runtime-dispatch"
    TIMEOUT 15)

libdxfrw_add_test(NAME dwg2dxf_point_cloud_adapter_transport
    COMMAND libdxfrw_dwg2dxf_adapter_tests --point-cloud-adapter-transport
    LABELS "fast;dxf;adapter;entities;pointcloud;navisworks;transaction"
    TIMEOUT 20)

libdxfrw_add_test(NAME libdxfrw_tolerance_dimstyle_reference_binding
    COMMAND libdxfrw_dwg2dxf_adapter_tests --tolerance-dimstyle-reference-binding
    LABELS "fast;dwg;dxf;adapter;entities;references;annotation;transaction"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_dimension_dimstyle_reference_binding
    COMMAND libdxfrw_dwg2dxf_adapter_tests --dimension-dimstyle-reference-binding
    LABELS "fast;dwg;dxf;adapter;entities;references;annotation;transaction"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_leader_dimstyle_reference_binding
    COMMAND libdxfrw_dwg2dxf_adapter_tests --leader-dimstyle-reference-binding
    LABELS "fast;dwg;dxf;adapter;entities;references;annotation;transaction"
    TIMEOUT 30)

libdxfrw_add_test(NAME dwg2dxf_proxy_entity_output_gate
    COMMAND libdxfrw_dwg2dxf_adapter_tests --dwg-proxy-entity-output-gate
    LABELS "fast;dxf;adapter;entities;proxy;transaction"
    TIMEOUT 15)

libdxfrw_add_test(NAME dwg2dxf_light_adapter_transport
    COMMAND libdxfrw_dwg2dxf_adapter_tests --light-adapter-transport
    LABELS "fast;dxf;adapter;entities;light;transaction"
    TIMEOUT 15)

libdxfrw_add_test(NAME dwg2dxf_camera_view_reference_closure
    COMMAND libdxfrw_dwg2dxf_adapter_tests --camera-view-reference-closure
    LABELS "fast;dxf;adapter;entities;camera;references;transaction"
    TIMEOUT 15)

libdxfrw_add_test(NAME dwg2dxf_dictionary_default_typed_capture_limits
    COMMAND libdxfrw_dwg2dxf_adapter_tests --dictionary-default-typed-capture-limits
    LABELS "fast;dxf;adapter;objects"
    TIMEOUT 10)

libdxfrw_add_test(NAME dwg2dxf_render_background_sun_raw_capture_limits
    COMMAND libdxfrw_dwg2dxf_adapter_tests --render-background-sun-raw-capture-limits
    LABELS "fast;dxf;adapter;objects"
    TIMEOUT 10)

libdxfrw_add_test(NAME dwg2dxf_field_carrier_raw_capture_limits
    COMMAND libdxfrw_dwg2dxf_adapter_tests --field-carrier-raw-capture-limits
    LABELS "fast;dxf;adapter;objects"
    TIMEOUT 10)

libdxfrw_add_test(NAME dwg2dxf_sort_table_style_raw_capture_limits
    COMMAND libdxfrw_dwg2dxf_adapter_tests --sort-table-style-raw-capture-limits
    LABELS "fast;dxf;adapter;objects"
    TIMEOUT 10)

libdxfrw_add_test(NAME dwg2dxf_render_settings_typed_capture_limits
    COMMAND libdxfrw_dwg2dxf_adapter_tests --render-settings-typed-capture-limits
    LABELS "fast;dxf;adapter;objects;render"
    TIMEOUT 10)

libdxfrw_add_test(NAME dwg2dxf_sortents_typed_capture_limits
    COMMAND libdxfrw_dwg2dxf_adapter_tests --sortents-typed-capture-limits
    LABELS "fast;dxf;adapter;graph;objects"
    TIMEOUT 10)

libdxfrw_add_test(NAME dwg2dxf_table_style_typed_capture_limits
    COMMAND libdxfrw_dwg2dxf_adapter_tests --table-style-typed-capture-limits
    LABELS "fast;dxf;adapter;objects"
    TIMEOUT 10)

libdxfrw_add_test(NAME dwg2dxf_cell_style_map_typed_capture_fail_closed
    COMMAND libdxfrw_dwg2dxf_adapter_tests --cell-style-map-typed-capture-fail-closed
    LABELS "fast;dxf;adapter;objects"
    TIMEOUT 10)

libdxfrw_add_test(NAME dwg2dxf_table_content_style_reference_census
    COMMAND libdxfrw_dwg2dxf_adapter_tests --table-content-style-reference-census
    LABELS "fast;dxf;adapter;graph;table;cellstylemap;generated"
    TIMEOUT 10)

libdxfrw_add_test(NAME dwg2dxf_table_base_style_id_dxf_refusal
    COMMAND libdxfrw_dwg2dxf_adapter_tests --table-base-style-id-dxf-refusal
    LABELS "fast;dxf;adapter;table;generated;refusal"
    TIMEOUT 10)

libdxfrw_add_test(NAME libdxfrw_cellstylemap_dxf_writer
    COMMAND libdxfrw_dwg2dxf_adapter_tests --cell-style-map-dxf-writer
    LABELS "fast;dxf;adapter;objects;cellstylemap;generated"
    TIMEOUT 20)

libdxfrw_add_test(NAME dwg2dxf_modeldoc_view_style_typed_capture_limits
    COMMAND libdxfrw_dwg2dxf_adapter_tests --modeldoc-view-style-typed-capture-limits
    LABELS "fast;dxf;adapter;objects"
    TIMEOUT 10)

libdxfrw_add_test(NAME dwg2dxf_field_carrier_typed_capture_limits
    COMMAND libdxfrw_dwg2dxf_adapter_tests --field-carrier-typed-capture-limits
    LABELS "fast;dxf;adapter;objects"
    TIMEOUT 10)

libdxfrw_add_test(NAME dwg2dxf_datalink_typed_capture_limits
    COMMAND libdxfrw_dwg2dxf_adapter_tests --datalink-typed-capture-limits
    LABELS "fast;dxf;adapter;objects"
    TIMEOUT 10)

libdxfrw_add_test(NAME dwg2dxf_xrecord_typed_capture_limits
    COMMAND libdxfrw_dwg2dxf_adapter_tests --xrecord-typed-capture-limits
    LABELS "fast;dxf;adapter;objects"
    TIMEOUT 10)

libdxfrw_add_test(NAME dwg2dxf_material_typed_capture_limits
    COMMAND libdxfrw_dwg2dxf_adapter_tests --material-typed-capture-limits
    LABELS "fast;dxf;adapter;objects"
    TIMEOUT 10)

libdxfrw_add_test(NAME dwg2dxf_background_sun_typed_capture_limits
    COMMAND libdxfrw_dwg2dxf_adapter_tests --background-sun-typed-capture-limits
    LABELS "fast;dxf;adapter;objects"
    TIMEOUT 10)

libdxfrw_add_test(NAME dwg2dxf_dwg_typed_sun_output
    COMMAND libdxfrw_dwg2dxf_adapter_tests --dwg-typed-sun-output
    LABELS "fast;dxf;adapter;objects"
    TIMEOUT 30)

libdxfrw_add_test(NAME dwg2dxf_visual_style_typed_capture_limits
    COMMAND libdxfrw_dwg2dxf_adapter_tests --visual-style-typed-capture-limits
    LABELS "fast;dxf;adapter;objects"
    TIMEOUT 10)

libdxfrw_add_test(NAME dwg2dxf_mline_style_typed_capture_limits
    COMMAND libdxfrw_dwg2dxf_adapter_tests --mline-style-typed-capture-limits
    LABELS "fast;dxf;adapter;objects"
    TIMEOUT 10)

libdxfrw_add_test(NAME dwg2dxf_named_resource_typed_capture_limits
    COMMAND libdxfrw_dwg2dxf_adapter_tests --named-resource-typed-capture-limits
    LABELS "fast;dxf;adapter;objects"
    TIMEOUT 10)

libdxfrw_add_test(NAME dwg2dxf_named_resource_raw_capture_limits
    COMMAND libdxfrw_dwg2dxf_adapter_tests --named-resource-raw-capture-limits
    LABELS "fast;dxf;adapter;objects"
    TIMEOUT 10)

libdxfrw_add_test(NAME libdxfrw_dimension_picture_block_full_conversion
    COMMAND libdxfrw_dwg2dxf_adapter_tests --dimension-picture-block-full-conversion
    LABELS "fast;dxf;graph;adapter"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_named_resource_import_evidence
    COMMAND libdxfrw_dwg2dxf_adapter_tests --named-resource-import-evidence ${CMAKE_CURRENT_BINARY_DIR} ${CMAKE_SOURCE_DIR}/tests/fixtures/dwg/rtext_arctext.dwg
    LABELS "fast;dxf;graph;adapter;objects"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_mleaderstyle_writer_closure
    COMMAND libdxfrw_dwg2dxf_adapter_tests --mleaderstyle-writer-closure ${CMAKE_CURRENT_BINARY_DIR}
    LABELS "fast;dxf;graph;adapter;objects;mleader"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_mleaderstyle_boolean_source_domain
    COMMAND libdxfrw_dwg2dxf_adapter_tests --mleaderstyle-boolean-source-domain
    LABELS "fast;dxf;adapter;objects;mleader;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_mleaderstyle_integer_source_domains
    COMMAND libdxfrw_dwg2dxf_adapter_tests --mleaderstyle-integer-source-domains
    LABELS "fast;dxf;adapter;objects;mleader;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_mleaderstyle_duplicate_singleton_fields
    COMMAND libdxfrw_dwg2dxf_adapter_tests --mleaderstyle-duplicate-singleton-fields
    LABELS "fast;dxf;adapter;objects;mleader;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_mlinestyle_duplicate_singleton_fields
    COMMAND libdxfrw_dwg2dxf_adapter_tests --mlinestyle-duplicate-singleton-fields
    LABELS "fast;dxf;adapter;objects;mlinestyle;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_dictionary_default_adapter_roundtrip
    COMMAND libdxfrw_dwg2dxf_adapter_tests --dictionary-default-adapter-roundtrip
    LABELS "fast;dxf;graph;adapter;objects"
    TIMEOUT 30)

add_executable(libdxfrw_block_owner_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/block_owner_tests.cpp
    ${_libdxfrw_test_adapter_source})
target_compile_features(libdxfrw_block_owner_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_block_owner_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_block_owner_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_block_owner_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_block_owners
    COMMAND libdxfrw_block_owner_tests
    LABELS "fast;dxf;graph;adapter"
    TIMEOUT 30)

if(TARGET dwg2dxf)
libdxfrw_add_test(NAME dwg2dxf_block_owner_rejection_cli
    COMMAND ${CMAKE_COMMAND} "-DADAPTER_TEST=$<TARGET_FILE:libdxfrw_block_owner_tests>" "-DNOD_TEST=$<TARGET_FILE:libdxfrw_dxf_fixture_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_block_owner_rejection_test.cmake
    LABELS "fast;dxf;graph;cli"
    TIMEOUT 30)

    foreach(_owner_mode IN ITEMS ascii binary)
        set(_owner_generate --generate)
        set(_owner_options "")
        if(_owner_mode STREQUAL "binary")
            set(_owner_generate --generate-binary)
            set(_owner_options -b)
        endif()
libdxfrw_add_test(NAME dwg2dxf_block_owners_${_owner_mode}_cli
    COMMAND ${CMAKE_COMMAND} "-DADAPTER_TEST=$<TARGET_FILE:libdxfrw_block_owner_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" "-DCASE_NAME=block-owners-${_owner_mode}" "-DGENERATE_MODE=${_owner_generate}" "-DVERIFY_MODE=--verify" "-DCONVERSION_OPTIONS=${_owner_options}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_dwg2dxf_image_path_test.cmake
    LABELS "fast;dxf;graph;cli"
    TIMEOUT 30)

    endforeach()
libdxfrw_add_test(NAME dwg2dxf_image_path_cli
    COMMAND ${CMAKE_COMMAND} "-DADAPTER_TEST=$<TARGET_FILE:libdxfrw_dwg2dxf_adapter_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" "-DBINARY_GENERATE_MODE=--generate-binary" "-DBINARY_VERIFY_MODE=--verify-binary" "-DBINARY_CONVERSION_OPTIONS=-b" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_dwg2dxf_image_path_test.cmake
    LABELS "cli;fast;dxf;adapter"
    TIMEOUT 30)


    # HEADER group 90 is 32-bit in AC1032. Generate the literal source without
    # DRW_Header, then exercise two real converter invocations and public readback.
    foreach(_header_mode IN ITEMS ascii binary)
        set(_header_generate_mode --generate-maintenance-header)
        set(_header_conversion_options "")
        if(_header_mode STREQUAL "binary")
            set(_header_generate_mode --generate-maintenance-header-binary)
            set(_header_conversion_options -b)
        endif()
libdxfrw_add_test(NAME dwg2dxf_header_maintenance_${_header_mode}_cli
    COMMAND ${CMAKE_COMMAND} "-DADAPTER_TEST=$<TARGET_FILE:libdxfrw_dwg2dxf_adapter_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" "-DCASE_NAME=header-maintenance-${_header_mode}" "-DGENERATE_MODE=${_header_generate_mode}" "-DVERIFY_MODE=--verify-maintenance-header" "-DNEGATIVE_MODE=--reject-maintenance-downgrade" "-DCONVERSION_OPTIONS=${_header_conversion_options}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_dwg2dxf_image_path_test.cmake
    LABELS "cli;fast;dxf;header;adapter"
    TIMEOUT 30)

    endforeach()

    # Source-generated model/paper ellipses downgrade to R12 through two actual
    # CLI passes; ordinary POLYLINE controls distinguish derivation from policy.
    foreach(_ellipse_mode IN ITEMS ascii binary)
        set(_ellipse_generate --generate-ellipse-carriers)
        set(_ellipse_options -R12)
        if(_ellipse_mode STREQUAL "binary")
            set(_ellipse_generate --generate-ellipse-carriers-binary)
            list(APPEND _ellipse_options -b)
        endif()
libdxfrw_add_test(NAME dwg2dxf_r12_ellipse_carriers_${_ellipse_mode}_cli
    COMMAND ${CMAKE_COMMAND} "-DADAPTER_TEST=$<TARGET_FILE:libdxfrw_dxf_fixture_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" "-DCASE_NAME=r12-ellipse-carriers-${_ellipse_mode}" "-DGENERATE_MODE=${_ellipse_generate}" "-DVERIFY_MODE=--verify-ellipse-carriers" "-DCONVERSION_OPTIONS=${_ellipse_options}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_dwg2dxf_image_path_test.cmake
    LABELS "fast;dxf;cli;ellipse"
    TIMEOUT 30)

    endforeach()
endif()

# The converter transfers its completed AcDs section into its owned document
# model. Existing consumers retain the default const-reference callback.
libdxfrw_add_test(NAME dwg2dxf_datastorage_move_callback
    COMMAND libdxfrw_dwg2dxf_adapter_tests --data-storage-move-callback
    LABELS "fast;dwg;adapter;datastorage"
    TIMEOUT 10)


libdxfrw_add_test(NAME dwg2dxf_datastorage_capture_limits
    COMMAND libdxfrw_dwg2dxf_adapter_tests --data-storage-capture-limits
    LABELS "fast;dwg;adapter;datastorage"
    TIMEOUT 10)


libdxfrw_add_test(NAME dwg2dxf_modeler_geometry_move_callback
    COMMAND libdxfrw_dwg2dxf_adapter_tests --modeler-geometry-move-callback-fallback
    LABELS "fast;dxf;adapter;modeler"
    TIMEOUT 10)


libdxfrw_add_test(NAME dwg2dxf_modeler_dxf_move_dispatch
    COMMAND libdxfrw_dwg2dxf_adapter_tests --dxf-modeler-move-dispatch
    LABELS "fast;dxf;adapter;modeler"
    TIMEOUT 10)


# PurgePreventer and GripLocation have admitted owner-graph routes. Visibility
# Grip has a separate record-body profile; incomplete owner graphs stay refused.
libdxfrw_add_test(NAME dwg2dxf_dynamic_block_purge_preventer
    COMMAND libdxfrw_dwg2dxf_adapter_tests --dynamic-block-purge-preventer
    LABELS "fast;dxf;adapter;dynamic-block"
    TIMEOUT 30)


libdxfrw_add_test(NAME dwg2dxf_dynamic_block_grip_location
    COMMAND libdxfrw_dwg2dxf_adapter_tests --dynamic-block-grip-location
    LABELS "fast;dxf;adapter;dynamic-block"
    TIMEOUT 30)


libdxfrw_add_test(NAME dwg2dxf_dynamic_block_visibility_grip
    COMMAND libdxfrw_dwg2dxf_adapter_tests --dynamic-block-visibility-grip
    LABELS "fast;dxf;adapter;dynamic-block"
    TIMEOUT 30)


libdxfrw_add_test(NAME dwg2dxf_dynamic_block_oriented_grips
    COMMAND libdxfrw_dwg2dxf_adapter_tests --dynamic-block-oriented-grips
    LABELS "fast;dxf;adapter;dynamic-block"
    TIMEOUT 30)


libdxfrw_add_test(NAME dwg2dxf_dynamic_block_visibility_parameter
    COMMAND libdxfrw_dwg2dxf_adapter_tests --dynamic-block-visibility-parameter
    LABELS "fast;dxf;adapter;dynamic-block"
    TIMEOUT 30)


libdxfrw_add_test(NAME dwg2dxf_dynamic_block_visibility_parameter_door_profile
    COMMAND libdxfrw_dwg2dxf_adapter_tests --dynamic-block-visibility-parameter-door-profile
    LABELS "fast;dxf;adapter;dynamic-block"
    TIMEOUT 30)


libdxfrw_add_test(NAME dwg2dxf_block_representation_data_output
    COMMAND libdxfrw_dwg2dxf_adapter_tests --block-representation-data-output
    LABELS "fast;dxf;adapter;dynamic-block"
    TIMEOUT 30)


libdxfrw_add_test(NAME dwg2dxf_insert_block_record_source_handle_binding
    COMMAND libdxfrw_dwg2dxf_adapter_tests --insert-block-record-source-handle-binding
    LABELS "fast;dxf;adapter;ownership"
    TIMEOUT 30)


libdxfrw_add_test(NAME dwg2dxf_ownerless_fixed_space_insert_output
    COMMAND libdxfrw_dwg2dxf_adapter_tests --ownerless-fixed-space-insert-output
    LABELS "fast;dwg;adapter;ownership;generated"
    TIMEOUT 30)


# File-format dispatch folds only ASCII extension letters; non-ASCII suffix
# bytes must be preserved and rejected without locale-dependent ctype calls.
libdxfrw_add_test(NAME dwg2dxf_file_extension_case
    COMMAND libdxfrw_dwg2dxf_adapter_tests --file-extension-case
    LABELS "fast;dxf;adapter;paths"
    TIMEOUT 10)


libdxfrw_add_test(NAME dwg2dxf_mleader_adapter_writer
    COMMAND libdxfrw_dwg2dxf_adapter_tests --mleader-adapter-writer
    LABELS "fast;dxf;adapter;mleader"
    TIMEOUT 10)


libdxfrw_add_test(NAME dwg2dxf_arcalignedtext_d2t_output_guard
    COMMAND libdxfrw_dwg2dxf_adapter_tests --arcalignedtext-d2t-output-guard
    LABELS "fast;dxf;adapter;annotation;generated"
    TIMEOUT 30)


# The concrete converter adapter must own every decoded named-object callback;
# the in-memory WDFLT control also guards copied parse-validity evidence.
libdxfrw_add_test(NAME dwg2dxf_named_object_callback_storage
    COMMAND libdxfrw_dwg2dxf_adapter_tests --retain-named-object-callbacks
    LABELS "fast;dxf;adapter;objects"
    TIMEOUT 10)


add_executable(libdxfrw_table_geometry_dxf_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/table_geometry_dxf_tests.cpp
    ${_libdxfrw_test_adapter_source})
target_compile_features(libdxfrw_table_geometry_dxf_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_table_geometry_dxf_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_table_geometry_dxf_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_table_geometry_dxf_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_table_geometry_dxf_projection
    COMMAND libdxfrw_table_geometry_dxf_tests
    LABELS "fast;dxf;adapter;table;generated"
    TIMEOUT 30)


add_executable(libdxfrw_attdef_source_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/attdef_source_tests.cpp ${_libdxfrw_test_adapter_source})
target_compile_features(libdxfrw_attdef_source_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_attdef_source_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_attdef_source_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_attdef_source_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_attdef_source_transport
    COMMAND libdxfrw_attdef_source_tests
    LABELS "fast;dxf;attdef;source;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_nested_mtext_common_owner_budget
    COMMAND libdxfrw_attdef_source_tests --nested-common-budget
    LABELS "fast;dxf;attdef;mtext;resource-budget;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_attdef_immutable_capture
    COMMAND libdxfrw_attdef_source_tests --immutable-capture
    LABELS "fast;dxf;attdef;source;resource-budget;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_attdef_source_profile
    COMMAND libdxfrw_attdef_source_tests --source-profile
    LABELS "fast;dxf;attdef;source;independent;generated"
    TIMEOUT 60)
libdxfrw_add_test(NAME libdxfrw_attdef_attribute_xrecord
    COMMAND libdxfrw_attdef_source_tests --attribute-xrecord
    LABELS "fast;dxf;attdef;xrecord;source;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_attdef_legacy_observation
    COMMAND libdxfrw_attdef_source_tests --legacy-observation
    LABELS "dxf;adapter;fast")

libdxfrw_add_test(NAME libdxfrw_attdef_legacy_adapter_capture
    COMMAND libdxfrw_attdef_source_tests --legacy-adapter-capture
    LABELS "dxf;adapter;fast")

libdxfrw_add_test(NAME libdxfrw_block_legacy_capture
    COMMAND libdxfrw_attdef_source_tests --legacy-block-capture
    LABELS "dxf;adapter;fast")

libdxfrw_add_test(NAME libdxfrw_legacy_attdef_scope_join
    COMMAND libdxfrw_attdef_source_tests --legacy-attdef-scope
    LABELS "dxf;adapter;source;identity;fast;generated")

libdxfrw_add_test(NAME libdxfrw_block_record_legacy_observation
    COMMAND libdxfrw_attdef_source_tests --legacy-block-record-observation
    LABELS "dxf;adapter;fast")

libdxfrw_add_test(NAME libdxfrw_block_record_legacy_adapter
    COMMAND libdxfrw_attdef_source_tests --legacy-block-record-adapter
    LABELS "dxf;adapter;fast")


libdxfrw_add_test(NAME libdxfrw_attdef_embedded_equal_alignment
    COMMAND libdxfrw_attdef_source_tests --equal-alignment
    LABELS "fast;dxf;attdef;attrib;source;independent;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_attdef_embedded_dual280
    COMMAND libdxfrw_attdef_source_tests --embedded-dual280
    LABELS "fast;dxf;attdef;attrib;source;independent;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_block_source_capture
    COMMAND libdxfrw_attdef_source_tests --block-source
    LABELS "fast;dxf;block;source;resource-budget;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_block_source_proof
    COMMAND libdxfrw_attdef_source_tests --block-proof
    LABELS "fast;dxf;block;source;independent;resource-budget;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_block_children_source
    COMMAND libdxfrw_attdef_source_tests --block-children
    LABELS "fast;dxf;block;source;independent;resource-budget;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_raw_application_identity
    COMMAND libdxfrw_attdef_source_tests --raw-identity
    LABELS "fast;dxf;raw;proxy;application;source;generated"
    TIMEOUT 60)
libdxfrw_add_test(NAME libdxfrw_raw_proxy_application_scope
    COMMAND libdxfrw_attdef_source_tests --proxy-scope
    LABELS "fast;dxf;raw;proxy;application;source;generated"
    TIMEOUT 60)
libdxfrw_add_test(NAME libdxfrw_raw_application_writer
    COMMAND libdxfrw_attdef_source_tests --raw-writer
    LABELS "fast;dxf;raw;proxy;application;source;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_raw_shell_application_scope
    COMMAND libdxfrw_attdef_source_tests --raw-shell
    LABELS "fast;dxf;raw;acsh;application;source;generated"
    TIMEOUT 60)
libdxfrw_add_test(NAME libdxfrw_acsh_projection_application_scope
    COMMAND libdxfrw_attdef_source_tests --acsh-scope
    LABELS "fast;dxf;raw;acsh;application;source;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_block_child_delivery
    COMMAND libdxfrw_attdef_source_tests --block-delivery
    LABELS "fast;dxf;block;source;delivery;independent;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_attdef_original_origin
    COMMAND libdxfrw_attdef_source_tests --attdef-origin
    LABELS "fast;dxf;block;attdef;source;origin;independent;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_block_original_membership
    COMMAND libdxfrw_attdef_source_tests --block-membership
    LABELS "fast;dxf;block;compound;source;independent;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_compound_body_replay
    COMMAND libdxfrw_attdef_source_tests --compound-body
    LABELS "fast;dxf;block;compound;source;independent;generated"
    TIMEOUT 120)

libdxfrw_add_test(NAME libdxfrw_compound_source_profile
    COMMAND libdxfrw_attdef_source_tests --compound-profile
    LABELS "fast;dxf;block;compound;source;profile;independent;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_application_handle_width
    COMMAND libdxfrw_attdef_source_tests --application-width
    LABELS "fast;dxf;application;handles;source;generated"
    TIMEOUT 60)


add_executable(libdxfrw_table_content_dxf_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/table_content_dxf_tests.cpp ${_libdxfrw_test_adapter_source})
target_compile_features(libdxfrw_table_content_dxf_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_table_content_dxf_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_table_content_dxf_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_table_content_dxf_tests PRIVATE dxfrw)
add_executable(libdxfrw_legacy_entities_compound_join_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/legacy_entities_compound_join_tests.cpp ${_libdxfrw_test_adapter_source})
target_compile_features(libdxfrw_legacy_entities_compound_join_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_legacy_entities_compound_join_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_legacy_entities_compound_join_tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/../src ${CMAKE_CURRENT_SOURCE_DIR}/../dwg2dxf)
target_link_libraries(libdxfrw_legacy_entities_compound_join_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_legacy_entities_compound_join
    COMMAND libdxfrw_legacy_entities_compound_join_tests
    LABELS "fast;dxf;adapter;entities;compound;generated"
    TIMEOUT 60)


add_executable(libdxfrw_legacy_blockref_relation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/legacy_blockref_relation_tests.cpp ${_libdxfrw_test_adapter_source})
target_compile_features(libdxfrw_legacy_blockref_relation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_legacy_blockref_relation_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_legacy_blockref_relation_tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/../src ${CMAKE_CURRENT_SOURCE_DIR}/../dwg2dxf)
target_link_libraries(libdxfrw_legacy_blockref_relation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_legacy_blockref_relation
    COMMAND libdxfrw_legacy_blockref_relation_tests
    LABELS "fast;dxf;adapter;entities;source;generated"
    TIMEOUT 60)


# Authentication controls use authored in-memory / temporary DXF records.
foreach(facet codec adapter)
    add_executable(libdxfrw_entities_ledger_${facet}_tests
        ${CMAKE_CURRENT_SOURCE_DIR}/entities_ledger_${facet}_tests.cpp ${_libdxfrw_test_adapter_source})
    target_compile_features(libdxfrw_entities_ledger_${facet}_tests PRIVATE cxx_std_17)
    target_compile_options(libdxfrw_entities_ledger_${facet}_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
    target_include_directories(libdxfrw_entities_ledger_${facet}_tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/../src ${CMAKE_CURRENT_SOURCE_DIR}/../dwg2dxf)
    target_link_libraries(libdxfrw_entities_ledger_${facet}_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_entities_ledger_${facet}
    COMMAND libdxfrw_entities_ledger_${facet}_tests
    LABELS "fast;dxf;adapter;entities;authentication;generated"
    TIMEOUT 60)

endforeach()
add_executable(libdxfrw_acds_delivery_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/acds_delivery_tests.cpp ${_libdxfrw_test_adapter_source})
target_compile_features(libdxfrw_acds_delivery_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_acds_delivery_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_acds_delivery_tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../src ${CMAKE_CURRENT_SOURCE_DIR}/../dwg2dxf)
target_link_libraries(libdxfrw_acds_delivery_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_acds_source_delivery
    COMMAND libdxfrw_acds_delivery_tests
    LABELS "fast;dxf;adapter;acds;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_table_content_dxf_projection
    COMMAND libdxfrw_table_content_dxf_tests
    LABELS "fast;dxf;adapter;table;generated"
    TIMEOUT 30)
libdxfrw_add_test(NAME libdxfrw_table_legacy_override_177
    COMMAND libdxfrw_table_content_dxf_tests --legacy-table-177
    LABELS "fast;dxf;adapter;table;generated;transaction"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_table_row_alignment_override_parse
    COMMAND libdxfrw_table_content_dxf_tests --table-row-alignment-overrides
    LABELS "fast;dxf;table;generated;parser"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_table_legacy_text_height
    COMMAND libdxfrw_table_content_dxf_tests --legacy-table-height
    LABELS "dxf;table")

libdxfrw_add_test(NAME libdxfrw_table_legacy_presence_allocation
    COMMAND libdxfrw_table_content_dxf_tests --legacy-table-presence-allocation
    LABELS "fast;dxf;table;transaction;allocation;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_table_legacy_merge
    COMMAND libdxfrw_table_content_dxf_tests --legacy-table-merge
    LABELS "fast;dxf;table;generated"
    TIMEOUT 60)


libdxfrw_add_test(NAME libdxfrw_table_compound_source
    COMMAND libdxfrw_table_content_dxf_tests --compound-source
    LABELS "fast;dxf;adapter;table;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_table_content_source_proof
    COMMAND libdxfrw_table_content_dxf_tests --compound-content-proof
    LABELS "fast;dxf;adapter;table;generated"
    TIMEOUT 30)


libdxfrw_add_test(NAME libdxfrw_table_content_bindings
    COMMAND libdxfrw_table_content_dxf_tests --compound-bindings
    LABELS "fast;dxf;adapter;table;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_table_block_source_bindings
    COMMAND libdxfrw_table_content_dxf_tests --block-source-bindings
    LABELS "fast;dxf;adapter;table;block;source;independent;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_table_block_name_bindings
    COMMAND libdxfrw_table_content_dxf_tests --block-name-bindings
    LABELS "fast;dxf;adapter;table;block;source;graph;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_entities_source_transport
    COMMAND libdxfrw_table_content_dxf_tests --entities-source
    LABELS "fast;dxf;adapter;source;entities;independent;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_entities_delivery_transport
    COMMAND libdxfrw_table_content_dxf_tests --entities-delivery
    LABELS "fast;dxf;adapter;source;entities;dispatch;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_entities_immutable_origins
    COMMAND libdxfrw_table_content_dxf_tests --entities-origins
    LABELS "fast;dxf;adapter;source;entities;dispatch;independent;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_entities_compound_source
    COMMAND libdxfrw_table_content_dxf_tests --entities-compounds
    LABELS "fast;dxf;adapter;source;entities;compound;independent;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_entities_primary_source
    COMMAND libdxfrw_table_content_dxf_tests --entities-primaries
    LABELS "fast;dxf;adapter;source;entities;primary;independent;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_layout_source_proof
    COMMAND libdxfrw_table_content_dxf_tests --layout-source
    LABELS "fast;dxf;adapter;source;layout;independent;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_identity_source_namespace
    COMMAND libdxfrw_table_content_dxf_tests --identity-source
    LABELS "fast;dxf;adapter;source;identity;independent;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_structural_source_origins
    COMMAND libdxfrw_table_content_dxf_tests --structural-source
    LABELS "fast;dxf;adapter;source;identity;block;dictionary;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_dictionary_source_origins
    COMMAND libdxfrw_table_content_dxf_tests --dictionary-source
    LABELS "fast;dxf;adapter;source;identity;dictionary;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_original_layout_roles
    COMMAND libdxfrw_table_content_dxf_tests --layout-roles
    LABELS "fast;dxf;adapter;source;identity;dictionary;layout;graph;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_original_entities_roles
    COMMAND libdxfrw_table_content_dxf_tests --entities-roles
    LABELS "fast;dxf;adapter;source;identity;entities;layout;graph;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_block_primary_source
    COMMAND libdxfrw_attdef_source_tests --block-primary
    LABELS "fast;dxf;adapter;source;identity;block;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_block_producer_origins
    COMMAND libdxfrw_attdef_source_tests --block-origins
    LABELS "fast;dxf;adapter;source;identity;block;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_block_empty_polyline_source
    COMMAND libdxfrw_attdef_source_tests --empty-block-polyline
    LABELS "fast;dxf;adapter;source;identity;block;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_original_block_roles
    COMMAND libdxfrw_table_content_dxf_tests --block-roles
    LABELS "fast;dxf;adapter;source;identity;block;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_original_attdef_roles
    COMMAND libdxfrw_table_content_dxf_tests --attdef-roles
    LABELS "fast;dxf;adapter;source;identity;attdef;block;entities;independent;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_table_block_source_transport
    COMMAND libdxfrw_table_content_dxf_tests --table-block-source
    LABELS "fast;dxf;adapter;source;table;block;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_table_original_inputs
    COMMAND libdxfrw_table_content_dxf_tests --table-inputs
    LABELS "fast;dxf;adapter;source;identity;table;block;entities;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_table_original_bodies
    COMMAND libdxfrw_table_content_dxf_tests --table-bodies
    LABELS "fast;dxf;adapter;source;identity;table;block;entities;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_table_original_profiles
    COMMAND libdxfrw_table_content_dxf_tests --table-profiles
    LABELS "fast;dxf;adapter;source;identity;table;block;entities;independent;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_table_value_metadata_scopes
    COMMAND libdxfrw_table_content_dxf_tests --table-value-scopes
    LABELS "fast;dxf;adapter;source;table;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_table_content_grid_write
    COMMAND libdxfrw_table_content_dxf_tests --table-grid-write
    LABELS "fast;dxf;adapter;table;generated;transaction"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_table_cell_appearance_override_write
    COMMAND libdxfrw_table_content_dxf_tests --table-cell-appearance-write
    LABELS "fast;dxf;adapter;table;generated;transaction"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_table_content_cell_border_visibility_edges
    COMMAND libdxfrw_table_content_dxf_tests --table-cell-border-visibility-edges
    LABELS "fast;dxf;adapter;table;generated;transaction"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_table_content_linked_grid_write
    COMMAND libdxfrw_table_content_dxf_tests --table-linked-grid-write
    LABELS "fast;dxf;adapter;table;datalink;generated;transaction"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_table_content_row_margin_write
    COMMAND libdxfrw_table_content_dxf_tests --table-row-margin-write
    LABELS "fast;dxf;adapter;table;generated;transaction"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_table_content_column_table_margin_write
    COMMAND libdxfrw_table_content_dxf_tests --table-column-table-margin-write
    LABELS "fast;dxf;adapter;table;generated;transaction"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_table_content_single_cell_style_margin_write
    COMMAND libdxfrw_table_content_dxf_tests --table-single-cell-style-margin-write
    LABELS "fast;dxf;adapter;table;generated;transaction"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_table_content_table_style_format_write
    COMMAND libdxfrw_table_content_dxf_tests --table-style-format-write
    LABELS "fast;dxf;adapter;table;generated;transaction;format"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_table_content_table_style_reference_write
    COMMAND libdxfrw_table_content_dxf_tests --table-style-reference-write
    LABELS "fast;dxf;adapter;table;tablestyle;transaction"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_table_export_reuse
    COMMAND libdxfrw_table_content_dxf_tests --table-export-reuse
    LABELS "fast;dxf;adapter;table;generated;transaction"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_table_strict_block_target
    COMMAND libdxfrw_table_content_dxf_tests --table-strict-target
    LABELS "fast;dxf;adapter;table;generated;transaction"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_table_value_payload
    COMMAND libdxfrw_table_content_dxf_tests --table-value-payload
    LABELS "fast;dxf;adapter;table;generated;value"
    TIMEOUT 30)


libdxfrw_add_test(NAME libdxfrw_table_value_original_profiles
    COMMAND libdxfrw_table_content_dxf_tests --table-value-profiles
    LABELS "fast;dxf;adapter;table;value;source;independent;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_table_original_reference_targets
    COMMAND libdxfrw_table_content_dxf_tests --table-references
    LABELS "fast;dxf;adapter;table;value;source;identity;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_resource_original_publications
    COMMAND libdxfrw_table_content_dxf_tests --resource-origins
    LABELS "fast;dxf;adapter;source;identity;generated;resource"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_symbol_original_publications
    COMMAND libdxfrw_table_content_dxf_tests --symbol-origins
    LABELS "fast;dxf;adapter;source;identity;generated;symbol"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_original_dependency_targets
    COMMAND libdxfrw_table_content_dxf_tests --dependencies
    LABELS "fast;dxf;adapter;source;identity;generated;dependency"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_style_font_xdata_scopes
    COMMAND libdxfrw_table_content_dxf_tests --style-font-xdata
    LABELS "fast;dxf;adapter;source;style;xdata;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_plotstyle_original_sources
    COMMAND libdxfrw_table_content_dxf_tests --plotstyle-sources
    LABELS "fast;dxf;adapter;source;plotstyle;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_plotstyle_default_adapter_output
    COMMAND libdxfrw_table_content_dxf_tests --plotstyle-default-output
    LABELS "fast;dxf;adapter;source;plotstyle;generated;transaction"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_dictionary_effective_ownership
    COMMAND libdxfrw_table_content_dxf_tests --effective-ownership
    LABELS "fast;dxf;adapter;source;ownership;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_table_geometry_dependencies
    COMMAND libdxfrw_table_content_dxf_tests --table-geometry-dependencies
    LABELS "fast;dxf;adapter;source;dependency;table;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_original_entity_dependencies
    COMMAND libdxfrw_table_content_dxf_tests --entity-dependencies
    LABELS "fast;dxf;adapter;source;dependency;entity;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_original_layout_dependencies
    COMMAND libdxfrw_table_content_dxf_tests --layout-dependencies
    LABELS "fast;dxf;adapter;source;dependency;layout;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_view_ucs_original_sources
    COMMAND libdxfrw_table_content_dxf_tests --view-ucs-sources
    LABELS "fast;dxf;adapter;source;dependency;view;ucs;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_viewport_original_sources
    COMMAND libdxfrw_table_content_dxf_tests --viewport-sources
    LABELS "fast;dxf;adapter;source;dependency;viewport;generated"
    TIMEOUT 30)


libdxfrw_add_test(NAME libdxfrw_layout_graph_read_contract
    COMMAND libdxfrw_dxf_fixture_tests --layout-graph-read-contract
    LABELS "fast;dxf;adapter;layout;graph;compatibility"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_layout_objects_allocation_retry
    COMMAND libdxfrw_dxf_fixture_tests --layout-objects-allocation-retry
    LABELS "fast;dxf;adapter;layout;render-settings;allocation;transaction;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_layout_source_identity
    COMMAND libdxfrw_wave1_tests --layout-source-identity
    LABELS "fast;dxf;writer;layout;identity;transaction;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_cellstylemap_source_identity
    COMMAND libdxfrw_wave1_tests --cellstylemap-source-identity
    LABELS "fast;dxf;writer;cellstylemap;identity;transaction;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_layer_viewport_override_xrecord_transport
    COMMAND libdxfrw_dxf_fixture_tests --layer-viewport-overrides
    LABELS "fast;dxf;adapter;layer;viewport;xrecord;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_cellstylemap_source_profiles
    COMMAND libdxfrw_table_content_dxf_tests --cell-style-map-source
    LABELS "fast;dxf;adapter;table;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_cellstylemap_source_proof
    COMMAND libdxfrw_table_content_dxf_tests --cell-style-map-proof
    LABELS "fast;dxf;adapter;table;generated"
    TIMEOUT 60)


libdxfrw_add_test(NAME libdxfrw_tablestyle_source_proof
    COMMAND libdxfrw_table_content_dxf_tests --table-style-proof
    LABELS "fast;dxf;adapter;table;generated"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_symbol_source_proof
    COMMAND libdxfrw_table_content_dxf_tests --symbol-source-proof
    LABELS "fast;dxf;adapter;table;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_complex_symbol_bindings
    COMMAND libdxfrw_table_content_dxf_tests --complex-symbol-bindings
    LABELS "fast;dxf;adapter;table;linetype;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_auxiliary_source_proof
    COMMAND libdxfrw_table_content_dxf_tests --auxiliary-source-proof
    LABELS "fast;dxf;adapter;table;field;datalink;generated"
    TIMEOUT 120)

libdxfrw_add_test(NAME libdxfrw_spine_source_proof
    COMMAND libdxfrw_table_content_dxf_tests --spine-source-proof
    LABELS "fast;dxf;adapter;table;dictionary;xrecord;generated"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_block_record_source_proof
    COMMAND libdxfrw_table_content_dxf_tests --block-record-source-proof
    LABELS "fast;dxf;adapter;table;block-record;generated"
    TIMEOUT 90)

add_executable(libdxfrw_field_retained_budget_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/field_retained_budget_tests.cpp)
target_link_libraries(libdxfrw_field_retained_budget_tests PRIVATE dxfrw)
target_include_directories(libdxfrw_field_retained_budget_tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../src ${CMAKE_CURRENT_SOURCE_DIR}/../src/intern)
target_compile_options(libdxfrw_field_retained_budget_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
libdxfrw_add_test(NAME libdxfrw_field_retained_owner_budget
    COMMAND libdxfrw_field_retained_budget_tests
    LABELS "fast;dxf;reader;field;resource-budget;generated"
    TIMEOUT 30)

if(LIBDXFRW_ENABLE_INDEPENDENT_DXF_ORACLE)
add_executable(libdxfrw_dxf_basic_geometry_projection
    ${CMAKE_CURRENT_SOURCE_DIR}/dxf_basic_geometry_projection.cpp)
target_compile_features(libdxfrw_dxf_basic_geometry_projection PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dxf_basic_geometry_projection PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dxf_basic_geometry_projection PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dxf_basic_geometry_projection PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_independent_basic_geometry
    COMMAND "${LIBDXFRW_EZDXF_PYTHON_EXECUTABLE}" -I -B ${CMAKE_CURRENT_SOURCE_DIR}/dxf_basic_geometry_oracle.py $<TARGET_FILE:libdxfrw_dxf_basic_geometry_projection> $<TARGET_FILE:libdxfrw_dwg_basic_geometry_witness>
    LABELS "advisory;independent;dxf;geometry;ownership" TIMEOUT 90)

if(LIBDXFRW_ENABLE_ODA_BASIC_GEOMETRY)
libdxfrw_add_test(NAME libdxfrw_independent_dxf_to_dwg_geometry
    COMMAND "${LIBDXFRW_EZDXF_PYTHON_EXECUTABLE}" -I -B ${CMAKE_CURRENT_SOURCE_DIR}/dxf_basic_geometry_oracle.py
        $<TARGET_FILE:libdxfrw_dxf_basic_geometry_projection> --dwg
        ${LIBDXFRW_BASIC_GEOMETRY_DWGREAD} ${LIBDXFRW_BASIC_GEOMETRY_ODA}
        $<TARGET_FILE:libdxfrw_dwg_basic_geometry_witness>
    LABELS "advisory;independent;dxf;dwg;geometry;ownership;native" TIMEOUT 300)
endif()

libdxfrw_add_test(NAME libdxfrw_independent_header_units
    COMMAND "${LIBDXFRW_EZDXF_PYTHON_EXECUTABLE}" -I -B ${CMAKE_CURRENT_SOURCE_DIR}/dxf_header_units_oracle.py $<TARGET_FILE:libdxfrw_dwg_modern_header_defaults_tests>
    LABELS "advisory;independent;dxf;header;units"
    TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_independent_header_flags
    COMMAND "${LIBDXFRW_EZDXF_PYTHON_EXECUTABLE}" -I -B ${CMAKE_CURRENT_SOURCE_DIR}/dxf_header_units_oracle.py $<TARGET_FILE:libdxfrw_dwg_modern_header_defaults_tests> --flags
    LABELS "advisory;independent;dxf;header;flags" TIMEOUT 90)

libdxfrw_add_test(NAME libdxfrw_independent_header_drafting
    COMMAND "${LIBDXFRW_EZDXF_PYTHON_EXECUTABLE}" -I -B ${CMAKE_CURRENT_SOURCE_DIR}/dxf_header_units_oracle.py $<TARGET_FILE:libdxfrw_dwg_modern_header_defaults_tests> --more-flags
    LABELS "advisory;independent;dxf;header;flags" TIMEOUT 90)
libdxfrw_add_test(NAME libdxfrw_independent_header_dimension_flags
    COMMAND "${LIBDXFRW_EZDXF_PYTHON_EXECUTABLE}" -I -B
        ${CMAKE_CURRENT_SOURCE_DIR}/header_dimension_flags_oracle.py dxf
        --codec $<TARGET_FILE:libdxfrw_header_dimension_flags_witness>
    LABELS "advisory;independent;dxf;header;dimension" TIMEOUT 120)
libdxfrw_add_test(NAME libdxfrw_independent_header_orthographic_ucs
    COMMAND "${LIBDXFRW_EZDXF_PYTHON_EXECUTABLE}" -I -B
        ${CMAKE_CURRENT_SOURCE_DIR}/header_orthographic_ucs_oracle.py --dxf
        --codec $<TARGET_FILE:libdxfrw_header_orthographic_ucs_witness>
    LABELS "advisory;independent;dxf;header;ucs" TIMEOUT 120)
libdxfrw_add_test(NAME libdxfrw_independent_header_ucs_axes
    COMMAND "${LIBDXFRW_EZDXF_PYTHON_EXECUTABLE}" -I -B
        ${CMAKE_CURRENT_SOURCE_DIR}/header_orthographic_ucs_oracle.py --dxf --axes
        --codec $<TARGET_FILE:libdxfrw_header_orthographic_ucs_witness>
    LABELS "advisory;independent;dxf;header;ucs" TIMEOUT 120)
libdxfrw_add_test(NAME libdxfrw_independent_header_modern_dimension
    COMMAND "${LIBDXFRW_EZDXF_PYTHON_EXECUTABLE}" -I -B
        ${CMAKE_CURRENT_SOURCE_DIR}/dwg_header_modern_dimension_oracle.py --dxf
        --codec $<TARGET_FILE:libdxfrw_dwg_header_modern_dimension_witness>
    LABELS "advisory;independent;dxf;header;dimension" TIMEOUT 120)
libdxfrw_add_test(NAME libdxfrw_independent_header_dimension_layout
    COMMAND "${LIBDXFRW_EZDXF_PYTHON_EXECUTABLE}" -I -B
        ${CMAKE_CURRENT_SOURCE_DIR}/header_dimension_flags_oracle.py dxf --layout
        --codec $<TARGET_FILE:libdxfrw_header_dimension_layout_witness>
    LABELS "advisory;independent;dxf;header;dimension" TIMEOUT 120)
libdxfrw_add_test(NAME libdxfrw_independent_header_scales
    COMMAND "${LIBDXFRW_EZDXF_PYTHON_EXECUTABLE}" -I -B
        ${CMAKE_CURRENT_SOURCE_DIR}/header_scales_oracle.py dxf
        --codec $<TARGET_FILE:libdxfrw_header_scales_witness>
    LABELS "advisory;independent;dxf;header;scales" TIMEOUT 120)

libdxfrw_add_test(NAME libdxfrw_independent_default_material
    COMMAND "${LIBDXFRW_EZDXF_PYTHON_EXECUTABLE}" -I -B ${CMAKE_CURRENT_SOURCE_DIR}/dxf_default_material_oracle.py $<TARGET_FILE:dwg2dxf>
    LABELS "advisory;independent;dxf;material;generated"
    TIMEOUT 40)

libdxfrw_add_test(NAME libdxfrw_independent_empty_named_sortents_output
    COMMAND "${LIBDXFRW_EZDXF_PYTHON_EXECUTABLE}" -I -B ${CMAKE_CURRENT_SOURCE_DIR}/dxf_empty_named_sortents_reference.py $<TARGET_FILE:libdxfrw_dxf_empty_named_sortents_tests>
    LABELS "advisory;independent;dxf;sortents;generated"
    TIMEOUT 40)

libdxfrw_add_test(NAME libdxfrw_independent_object_ptr_output
    COMMAND "${LIBDXFRW_EZDXF_PYTHON_EXECUTABLE}" -I -B ${CMAKE_CURRENT_SOURCE_DIR}/dxf_object_ptr_reference_oracle.py $<TARGET_FILE:libdxfrw_dxf_object_ptr_reference_tests>
    LABELS "advisory;independent;dxf;object-ptr;generated"
    TIMEOUT 40)

libdxfrw_add_test(NAME libdxfrw_independent_layer_index_output
    COMMAND "${LIBDXFRW_EZDXF_PYTHON_EXECUTABLE}" -I -B ${CMAKE_CURRENT_SOURCE_DIR}/dxf_layer_index_reference_oracle.py $<TARGET_FILE:libdxfrw_dxf_layer_index_reference_tests>
    LABELS "advisory;independent;dxf;layer-index;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_independent_idbuffer_output
    COMMAND "${LIBDXFRW_EZDXF_PYTHON_EXECUTABLE}" -I -B ${CMAKE_CURRENT_SOURCE_DIR}/dxf_idbuffer_reference_oracle.py $<TARGET_FILE:libdxfrw_dxf_idbuffer_reference_tests>
    LABELS "advisory;independent;dxf;idbuffer;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_independent_symbol_source
    COMMAND "${LIBDXFRW_EZDXF_PYTHON_EXECUTABLE}" -I -B ${CMAKE_CURRENT_SOURCE_DIR}/table_resource_reference_observer.py --generated-executable $<TARGET_FILE:libdxfrw_table_content_dxf_tests>
    LABELS "advisory;independent;dxf;table;linetype;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_independent_auxiliary_source
    COMMAND "${LIBDXFRW_EZDXF_PYTHON_EXECUTABLE}" -I -B ${CMAKE_CURRENT_SOURCE_DIR}/table_resource_reference_observer.py --generated-auxiliary-executable $<TARGET_FILE:libdxfrw_table_content_dxf_tests>
    LABELS "advisory;independent;dxf;table;field;datalink;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_independent_spine_source
    COMMAND "${LIBDXFRW_EZDXF_PYTHON_EXECUTABLE}" -I -B ${CMAKE_CURRENT_SOURCE_DIR}/table_resource_reference_observer.py --generated-spine-executable $<TARGET_FILE:libdxfrw_table_content_dxf_tests>
    LABELS "advisory;independent;dxf;table;dictionary;xrecord;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_independent_block_record_source
    COMMAND "${LIBDXFRW_EZDXF_PYTHON_EXECUTABLE}" -I -B ${CMAKE_CURRENT_SOURCE_DIR}/table_resource_reference_observer.py --generated-block-record-executable $<TARGET_FILE:libdxfrw_table_content_dxf_tests>
    LABELS "advisory;independent;dxf;table;block-record;generated"
    TIMEOUT 30)

endif()

libdxfrw_add_test(NAME dwg2dxf_field_dxf_multichunk_value
    COMMAND libdxfrw_dwg2dxf_adapter_tests --field-dxf-multichunk-value
    LABELS "fast;dxf;adapter;field"
    TIMEOUT 10)


# Keep the typed/raw view-style overlay roundtrip independently runnable from
# the broader named-object callback collection.
libdxfrw_add_test(NAME dwg2dxf_modeldoc_view_style_callbacks
    COMMAND libdxfrw_dwg2dxf_adapter_tests --modeldoc-view-style-callbacks
    LABELS "fast;dxf;adapter;objects;view-style"
    TIMEOUT 10)


# Typed AcSh history callback copies are bounded before retention and any
# rejected callback makes conversion fail closed; all data is generated here.
libdxfrw_add_test(NAME dwg2dxf_acsh_history_capture_limits
    COMMAND libdxfrw_dwg2dxf_adapter_tests --acsh-history-capture-limits
    LABELS "fast;dxf;adapter;acds"
    TIMEOUT 10)


libdxfrw_add_test(NAME dwg2dxf_acds_history_dwg_frame_capture_limits
    COMMAND libdxfrw_dwg2dxf_adapter_tests --acds-history-dwg-frame-capture-limits
    LABELS "fast;dwg;adapter;acds"
    TIMEOUT 10)


libdxfrw_add_test(NAME dwg2dxf_opaque_source_capture_and_strict_output_gate
    COMMAND libdxfrw_dwg2dxf_adapter_tests --opaque-dwg-source-capture-and-output-gate
    LABELS "fast;dwg;adapter;completeness"
    TIMEOUT 10)


libdxfrw_add_test(NAME dwg2dxf_geodata_dwg_adapter_transport
    COMMAND libdxfrw_dwg2dxf_adapter_tests --geodata-dwg-adapter-transport
    LABELS "fast;dwg;dxf;geodata;adapter;generated;transaction"
    TIMEOUT 30)


libdxfrw_add_test(NAME dwg2dxf_dbcolor_late_callback_binding
    COMMAND libdxfrw_dwg2dxf_adapter_tests --dbcolor-late-callback-binding
    LABELS "fast;dwg;dxf;color;adapter;generated;callback-order"
    TIMEOUT 10)


# Locally authored AC1027 DBCOLOR proves only self-consistency. It cannot
# discharge the independent producer/profile/readback gate for output support.
libdxfrw_add_test(NAME dwg2dxf_dbcolor_external_evidence_gate
    COMMAND libdxfrw_dwg2dxf_adapter_tests --dbcolor-external-evidence-gate
    LABELS "fast;dwg;dxf;color;adapter;generated;transaction"
    TIMEOUT 60)
libdxfrw_add_test(NAME dwg2dxf_dbcolor_eed_source_capture
    COMMAND libdxfrw_dwg2dxf_adapter_tests --dbcolor-eed-source-capture
    LABELS "fast;dwg;dbcolor;eed;transaction"
    TIMEOUT 15)


libdxfrw_add_test(NAME dwg2dxf_default_plotstyle_layer_graph
    COMMAND libdxfrw_dwg2dxf_adapter_tests --dxf-default-plotstyle-layers
    LABELS "fast;dxf;plotstyle;adapter;generated;graph"
    TIMEOUT 30)


libdxfrw_add_test(NAME dwg2dxf_rastervariables_dwg_adapter_transport
    COMMAND libdxfrw_dwg2dxf_adapter_tests --rastervariables-dwg-adapter-transport
    LABELS "fast;dwg;dxf;raster;adapter;generated;transaction"
    TIMEOUT 30)

add_executable(libdxfrw_rastervariables_objects_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/rastervariables_objects_allocation_tests.cpp
    ${_libdxfrw_test_adapter_source}
)
target_compile_features(libdxfrw_rastervariables_objects_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_rastervariables_objects_allocation_tests
    PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_rastervariables_objects_allocation_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf
    ${CMAKE_SOURCE_DIR}/src
)
target_link_libraries(libdxfrw_rastervariables_objects_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_rastervariables_objects_allocation_retry
    COMMAND libdxfrw_rastervariables_objects_allocation_tests "${CMAKE_CURRENT_BINARY_DIR}/rastervariables-objects-allocation-scratch"
    LABELS "fast;dwg;dxf;raster;allocation;transaction;generated"
    TIMEOUT 60)


add_executable(libdxfrw_wipeoutvariables_objects_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/wipeoutvariables_objects_allocation_tests.cpp
    ${_libdxfrw_test_adapter_source}
)
target_compile_features(libdxfrw_wipeoutvariables_objects_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_wipeoutvariables_objects_allocation_tests
    PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_wipeoutvariables_objects_allocation_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf
    ${CMAKE_SOURCE_DIR}/src
)
target_link_libraries(libdxfrw_wipeoutvariables_objects_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_wipeoutvariables_objects_allocation_retry
    COMMAND libdxfrw_wipeoutvariables_objects_allocation_tests "${CMAKE_CURRENT_BINARY_DIR}/wipeoutvariables-objects-allocation-scratch"
    LABELS "fast;dwg;dxf;wipeout;allocation;transaction;generated"
    TIMEOUT 60)

if(LIBDXFRW_BUILD_DWG2DXF)
libdxfrw_add_test(NAME dwg2dxf_wipeoutvariables_incomplete_graph_refusal
    COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/dwg2dxf_wipeoutvariables_cli_contract.py --converter $<TARGET_FILE:dwg2dxf> --generator $<TARGET_FILE:libdxfrw_wipeoutvariables_objects_allocation_tests>
    LABELS "fast;cli;dwg;dxf;wipeout;transaction;generated"
    TIMEOUT 45)

endif()

# The direct NOD -> ACAD_IMAGE_VARS -> RASTERVARIABLES profile is authored
# locally from the observed physical AC1027 ownership shape. It proves only
# adapter transport and typed DXF readback, not producer interoperability.
libdxfrw_add_test(NAME dwg2dxf_rastervariables_direct_nod_adapter_transport
    COMMAND libdxfrw_dwg2dxf_adapter_tests --rastervariables-dwg-adapter-transport-direct-nod
    LABELS "fast;dwg;dxf;raster;adapter;generated;transaction"
    TIMEOUT 30)


# AC1018 exact direct-NOD 0/0/1/3 profile; physical whole-file output remains
# separately unqualified.
libdxfrw_add_test(NAME dwg2dxf_rastervariables_ac1018_direct_nod_adapter_transport
    COMMAND libdxfrw_dwg2dxf_adapter_tests --rastervariables-dwg-adapter-transport-ac1018-direct-nod
    LABELS "fast;dwg;dxf;raster;adapter;generated;transaction;AC1018"
    TIMEOUT 30)


# Exercise the same bounded direct-owner path against a locally authored
# AC1021 source and same-revision output; the physical AC1021 witness is a
# separate manual selector and is not committed as a fixture.
libdxfrw_add_test(NAME dwg2dxf_rastervariables_ac1021_direct_nod_adapter_transport
    COMMAND libdxfrw_dwg2dxf_adapter_tests --rastervariables-dwg-adapter-transport-ac1021-direct-nod
    LABELS "fast;dwg;dxf;raster;adapter;generated;transaction;AC1021"
    TIMEOUT 30)


# AC1024 keeps the exact independently observed direct-NOD scalar/common-link
# profile; this generated control is not a whole-source qualification.
libdxfrw_add_test(NAME dwg2dxf_rastervariables_ac1024_direct_nod_adapter_transport
    COMMAND libdxfrw_dwg2dxf_adapter_tests --rastervariables-dwg-adapter-transport-ac1024-direct-nod
    LABELS "fast;dwg;dxf;raster;adapter;generated;transaction;AC1024"
    TIMEOUT 30)


libdxfrw_add_test(NAME dwg2dxf_rastervariables_ac1018_frame1_adapter_transport
    COMMAND libdxfrw_dwg2dxf_adapter_tests --rastervariables-dwg-adapter-transport-ac1018-frame1
    LABELS "dwg;dxf;adapter;fast;AC1018;transaction"
    TIMEOUT 30)


libdxfrw_add_test(NAME dwg2dxf_rastervariables_ac1032_frame1_adapter_transport
    COMMAND libdxfrw_dwg2dxf_adapter_tests --rastervariables-dwg-adapter-transport-ac1032-frame1
    LABELS "dwg;dxf;adapter;fast;AC1032;transaction"
    TIMEOUT 30)


libdxfrw_add_test(NAME dwg2dxf_rastervariables_ac1024_frame1_adapter_transport
    COMMAND libdxfrw_dwg2dxf_adapter_tests --rastervariables-dwg-adapter-transport-ac1024-frame1
    LABELS "fast;dwg;dxf;raster;adapter;generated;transaction;AC1024"
    TIMEOUT 30)


libdxfrw_add_test(NAME dwg2dxf_rastervariables_ac1032_direct_nod_adapter_transport
    COMMAND libdxfrw_dwg2dxf_adapter_tests --rastervariables-dwg-adapter-transport-ac1032-direct-nod
    LABELS "fast;dwg;dxf;raster;adapter;generated;transaction;AC1032"
    TIMEOUT 30)


libdxfrw_add_test(NAME dwg2dxf_wipeoutvariables_dwg_adapter_transport
    COMMAND libdxfrw_dwg2dxf_adapter_tests --wipeoutvariables-dwg-adapter-transport
    LABELS "fast;dwg;dxf;wipeout;adapter;generated;transaction"
    TIMEOUT 30)


libdxfrw_add_test(NAME dwg2dxf_wipeoutvariables_empty_class_gate
    COMMAND libdxfrw_dwg2dxf_adapter_tests --wipeoutvariables-empty-class-gate
    LABELS "fast;dwg;adapter;wipeout;generated"
    TIMEOUT 30)


libdxfrw_add_test(NAME dwg2dxf_wipeoutvariables_ac1027_direct_nod
    COMMAND libdxfrw_dwg2dxf_adapter_tests --wipeoutvariables-dwg-direct-nod
    LABELS "fast;dwg;dxf;wipeout;adapter;generated;transaction;AC1027"
    TIMEOUT 30)


libdxfrw_add_test(NAME dwg2dxf_wipeoutvariables_ac1024_direct_nod
    COMMAND libdxfrw_dwg2dxf_adapter_tests --wipeoutvariables-dwg-ac1024-direct-nod
    LABELS "fast;dwg;dxf;wipeout;adapter;generated;transaction;AC1024"
    TIMEOUT 30)
libdxfrw_add_test(NAME dwg2dxf_wipeoutvariables_ac1021_direct_nod
    COMMAND libdxfrw_dwg2dxf_adapter_tests --wipeoutvariables-dwg-ac1021-direct-nod
    LABELS "fast;dwg;dxf;wipeout;adapter;generated;transaction;AC1021"
    TIMEOUT 30)

libdxfrw_add_test(NAME dwg2dxf_wipeoutvariables_ac1024_frame1
    COMMAND libdxfrw_dwg2dxf_adapter_tests --wipeoutvariables-dwg-ac1024-frame1
    LABELS "fast;dwg;dxf;wipeout;adapter;generated;transaction;AC1024"
    TIMEOUT 30)
libdxfrw_add_test(NAME dwg2dxf_wipeoutvariables_ac1027_frame1
    COMMAND libdxfrw_dwg2dxf_adapter_tests --wipeoutvariables-dwg-ac1027-frame1
    LABELS "fast;dwg;dxf;wipeout;adapter;generated;transaction;AC1027;AC1032"
    TIMEOUT 30)
libdxfrw_add_test(NAME dwg2dxf_wipeoutvariables_ac1032_frame1
    COMMAND libdxfrw_dwg2dxf_adapter_tests --wipeoutvariables-dwg-ac1032-frame1
    LABELS "fast;dwg;dxf;wipeout;adapter;generated;transaction;AC1027;AC1032"
    TIMEOUT 30)


libdxfrw_add_test(NAME dwg2dxf_wipeoutvariables_ac1018_direct_nod
    COMMAND libdxfrw_dwg2dxf_adapter_tests --wipeoutvariables-dwg-ac1018-direct-nod
    LABELS "fast;dwg;dxf;graph;adapter;wipeout;transaction"
    TIMEOUT 30)
libdxfrw_add_test(NAME dwg2dxf_wipeoutvariables_ac1018_frame1
    COMMAND libdxfrw_dwg2dxf_adapter_tests --wipeoutvariables-dwg-ac1018-frame1
    LABELS "fast;dwg;dxf;wipeout;adapter;generated;transaction;AC1018"
    TIMEOUT 30)



libdxfrw_add_test(NAME dwg2dxf_wipeoutvariables_ac1024_nested_refusal
    COMMAND libdxfrw_dwg2dxf_adapter_tests --wipeoutvariables-dwg-ac1024-nested-refusal
    LABELS "fast;dwg;dxf;wipeout;adapter;generated;transaction;AC1024"
    TIMEOUT 30)


libdxfrw_add_test(NAME dwg2dxf_wipeoutvariables_ac1032_direct_nod
    COMMAND libdxfrw_dwg2dxf_adapter_tests --wipeoutvariables-dwg-ac1032-direct-nod
    LABELS "fast;dwg;dxf;wipeout;adapter;generated;transaction;AC1032"
    TIMEOUT 30)

libdxfrw_add_test(NAME dwg2dxf_wipeoutvariables_ac1032_nested_refusal
    COMMAND libdxfrw_dwg2dxf_adapter_tests --wipeoutvariables-dwg-ac1032-nested-refusal
    LABELS "fast;dwg;dxf;wipeout;adapter;generated;transaction;AC1032"
    TIMEOUT 30)


libdxfrw_add_test(NAME dwg2dxf_standard_dwg_object_source_capture
    COMMAND libdxfrw_dwg2dxf_adapter_tests --standard-dwg-object-source-capture
    LABELS "fast;dwg;adapter;objects"
    TIMEOUT 10)

libdxfrw_add_test(NAME dwg2dxf_dwg_block_record_control_membership
    COMMAND libdxfrw_dwg2dxf_adapter_tests --dwg-block-record-control-membership
    LABELS "fast;dwg;adapter;tables;ownership;generated"
    TIMEOUT 15)

libdxfrw_add_test(NAME dwg2dxf_dwg_ltype_table_control_membership
    COMMAND libdxfrw_dwg2dxf_adapter_tests --dwg-ltype-table-control-membership
    LABELS "fast;dwg;adapter;tables;ownership;generated"
    TIMEOUT 15)

libdxfrw_add_test(NAME dwg2dxf_dwg_layer_table_control_dictionary
    COMMAND libdxfrw_dwg2dxf_adapter_tests --dwg-layer-table-control-dictionary
    LABELS "fast;dwg;adapter;tables;ownership;generated"
    TIMEOUT 15)

libdxfrw_add_test(NAME dwg2dxf_standard_dwg_object_payload_correlation
    COMMAND libdxfrw_dwg2dxf_adapter_tests --standard-dwg-object-payload-correlation
    LABELS "fast;dwg;adapter;objects;generated"
    TIMEOUT 10)

libdxfrw_add_test(NAME dwg2dxf_standard_dwg_source_text_observations
    COMMAND libdxfrw_dwg2dxf_adapter_tests --standard-dwg-source-text-observations
    LABELS "fast;dwg;adapter;objects;codepage;generated"
    TIMEOUT 10)

libdxfrw_add_test(NAME dwg2dxf_standard_dwg_source_eed_text_observations
    COMMAND libdxfrw_dwg2dxf_adapter_tests --standard-dwg-source-eed-text-observations
    LABELS "fast;dwg;adapter;objects;codepage;xdata;generated"
    TIMEOUT 10)

libdxfrw_add_test(NAME dwg2dxf_standard_dwg_appid_dependencies
    COMMAND libdxfrw_dwg2dxf_adapter_tests --standard-dwg-appid-dependencies
    LABELS "fast;dwg;adapter;objects;codepage;appid;generated"
    TIMEOUT 10)

libdxfrw_add_test(NAME dwg2dxf_standard_dwg_layer_dependencies
    COMMAND libdxfrw_dwg2dxf_adapter_tests --standard-dwg-layer-dependencies
    LABELS "fast;dwg;adapter;objects;codepage;layer;generated"
    TIMEOUT 10)

libdxfrw_add_test(NAME dwg2dxf_xrecord_group_reference_admission
    COMMAND libdxfrw_dwg2dxf_adapter_tests --xrecord-group-reference-admission
    LABELS "fast;adapter;objects;graph;generated"
    TIMEOUT 10)

libdxfrw_add_test(NAME dwg2dxf_material_ac1024_typed_graph_output
    COMMAND libdxfrw_dwg2dxf_adapter_tests --material-ac1024-typed-graph-output
    LABELS "fast;dwg;dxf;adapter;objects;graph;material;generated;transaction"
    TIMEOUT 30)

libdxfrw_add_test(NAME dwg2dxf_generated_image_dictionary_source_identity
    COMMAND libdxfrw_dwg2dxf_adapter_tests --generated-image-dictionary-source-identity
    LABELS "fast;dwg;dxf;image;adapter;objects;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME dwg2dxf_imagedef_common_hard_owner_import
    COMMAND libdxfrw_dwg2dxf_adapter_tests --imagedef-common-hard-owner-import
    LABELS "fast;dwg;image;adapter;objects;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME dwg2dxf_image_common_handle_role_controls
    COMMAND libdxfrw_dwg2dxf_adapter_tests --image-common-handle-role-controls
    LABELS "fast;dwg;image;objects;generated"
    TIMEOUT 10)

libdxfrw_add_test(NAME dwg2dxf_raster_dwg_source_profile_eed
    COMMAND libdxfrw_dwg2dxf_adapter_tests --raster-dwg-source-profile-eed
    LABELS "fast;dwg;dxf;image;eed;adapter;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME dwg2dxf_raster_class_history
    COMMAND libdxfrw_dwg2dxf_adapter_tests --raster-class-history
    LABELS "fast;dwg;dxf;image;classes;history;adapter;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME dwg2dxf_rooted_custom_imagedef
    COMMAND libdxfrw_dwg2dxf_adapter_tests --rooted-custom-imagedef
    LABELS "fast;dwg;dxf;image;classes;graph;adapter;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME dwg2dxf_rooted_image_dictionary_closure
    COMMAND libdxfrw_dwg2dxf_adapter_tests --rooted-imagedef-entry-closure
    LABELS "fast;dwg;dxf;image;graph;adapter;generated"
    TIMEOUT 45)

libdxfrw_add_test(NAME dwg2dxf_generated_root_common_closure
    COMMAND libdxfrw_dwg2dxf_adapter_tests --generated-root-common-closure
    LABELS "fast;dxf;dictionary;graph;adapter;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME dwg2dxf_generated_dictionary_binary_chunks
    COMMAND libdxfrw_dwg2dxf_adapter_tests --generated-dictionary-binary-chunks
    LABELS "fast;dxf;dictionary;xdata;adapter;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME dwg2dxf_generated_dictionary_chunk_faults
    COMMAND libdxfrw_dwg2dxf_adapter_tests --generated-dictionary-chunk-faults
    LABELS "fast;dxf;dictionary;xdata;transaction;adapter;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME dwg2dxf_standard_dwg_binary_transport
    COMMAND libdxfrw_dwg2dxf_adapter_tests --standard-dwg-binary-transport
    LABELS "fast;dwg;dxf;objects;xdata;adapter;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME dwg2dxf_native_xrecord_binary_transport
    COMMAND libdxfrw_dwg2dxf_adapter_tests --native-xrecord-binary-transport
    LABELS "fast;dwg;dxf;objects;xrecord;adapter;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME dwg2dxf_native_xrecord_binary_faults
    COMMAND libdxfrw_dwg2dxf_adapter_tests --native-xrecord-binary-faults
    LABELS "fast;dwg;dxf;objects;xrecord;transaction;adapter;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME dwg2dxf_xrecord_application_chunk_controls
    COMMAND libdxfrw_dwg2dxf_adapter_tests --xrecord-application-chunk-controls
    LABELS "fast;dxf;objects;xrecord;adapter;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME dwg2dxf_xrecord_dwg_compatibility_codes
    COMMAND libdxfrw_dwg2dxf_adapter_tests --xrecord-dwg-compatibility-codes
    LABELS "fast;dxf;objects;xrecord;compatibility;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME dwg2dxf_native_xrecord_coordinates
    COMMAND libdxfrw_dwg2dxf_adapter_tests --native-xrecord-coordinates
    LABELS "fast;dwg;dxf;objects;xrecord;adapter;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME dwg2dxf_multiple_selected_xrecords
    COMMAND libdxfrw_dwg2dxf_adapter_tests --multiple-selected-xrecords
    LABELS "fast;dwg;dxf;objects;xrecord;adapter;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME dwg2dxf_branched_xrecord_common
    COMMAND libdxfrw_dwg2dxf_adapter_tests --branched-xrecord-common
    LABELS "fast;dwg;dxf;objects;xrecord;adapter;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME dwg2dxf_xrecord_owned_extension
    COMMAND libdxfrw_dwg2dxf_adapter_tests --xrecord-owned-extension
    LABELS "fast;dwg;dxf;objects;xrecord;adapter;generated"
    TIMEOUT 60)
libdxfrw_add_test(NAME dwg2dxf_xrecord_owned_defaultplot_source_probe
    COMMAND libdxfrw_dwg2dxf_adapter_tests --xrecord-owned-defaultplot-source-probe
    LABELS "fast;generated;adapter;dxf;xrecord")


libdxfrw_add_test(NAME dwg2dxf_xrecord_owned_extension_faults
    COMMAND libdxfrw_dwg2dxf_adapter_tests --xrecord-owned-extension-faults
    LABELS "fast;dwg;dxf;objects;xrecord;transaction;adapter;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME dwg2dxf_branched_xrecord_common_faults
    COMMAND libdxfrw_dwg2dxf_adapter_tests --branched-xrecord-common-faults
    LABELS "fast;dwg;dxf;objects;xrecord;transaction;adapter;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME dwg2dxf_multiple_selected_xrecord_faults
    COMMAND libdxfrw_dwg2dxf_adapter_tests --multiple-selected-xrecord-faults
    LABELS "fast;dwg;dxf;objects;xrecord;transaction;adapter;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME dwg2dxf_native_xrecord_coordinate_faults
    COMMAND libdxfrw_dwg2dxf_adapter_tests --native-xrecord-coordinate-faults
    LABELS "fast;dwg;dxf;objects;xrecord;transaction;adapter;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_xrecord_point18
    COMMAND libdxfrw_dxf_fixture_tests --xrecord-point18
    LABELS "fast;dxf;objects;xrecord;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_table_entry_datastorage_refusal
    COMMAND libdxfrw_dxf_fixture_tests --table-entry-datastorage-refusal
    LABELS "fast;dxf;objects;tables;acds;transaction;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_xrecord_coordinate_writer_domain
    COMMAND libdxfrw_dxf_fixture_tests --xrecord-coordinate-writer-domain
    LABELS "fast;dxf;objects;xrecord;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME dwg2dxf_raster_finite_real_controls
    COMMAND libdxfrw_dwg2dxf_adapter_tests --raster-finite-real-controls
    LABELS "fast;dxf;objects;reader;adapter;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME dwg2dxf_standard_dwg_profile_isolation
    COMMAND libdxfrw_dwg2dxf_adapter_tests --standard-dwg-profile-isolation
    LABELS "fast;dwg;dxf;objects;material;adapter;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME dwg2dxf_native_xrecord_application_scope
    COMMAND libdxfrw_dwg2dxf_adapter_tests --native-xrecord-application-scope
    LABELS "fast;dwg;dxf;objects;xrecord;adapter;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME dwg2dxf_native_xrecord_scope_faults
    COMMAND libdxfrw_dwg2dxf_adapter_tests --native-xrecord-scope-faults
    LABELS "fast;dwg;dxf;objects;xrecord;transaction;adapter;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME dwg2dxf_raster_xrecord_scope_framing
    COMMAND libdxfrw_dwg2dxf_adapter_tests --raster-xrecord-scope-framing
    LABELS "fast;dxf;objects;xrecord;adapter;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME dwg2dxf_rooted_xrecord_string_widths
    COMMAND libdxfrw_dwg2dxf_adapter_tests --rooted-xrecord-string-widths
    LABELS "fast;dxf;objects;xrecord;adapter;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME dwg2dxf_rooted_xrecord_string_width_faults
    COMMAND libdxfrw_dwg2dxf_adapter_tests --rooted-xrecord-string-width-faults
    LABELS "fast;dxf;objects;xrecord;transaction;adapter;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME dwg2dxf_raster_token_width_controls
    COMMAND libdxfrw_dwg2dxf_adapter_tests --raster-token-width-controls
    LABELS "fast;dxf;objects;reader;adapter;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME dwg2dxf_raster_observer_profiles
    COMMAND libdxfrw_dwg2dxf_adapter_tests --raster-observer-profiles
    LABELS "fast;dxf;objects;image;compatibility;adapter;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME dwg2dxf_raster_observer_profile_faults
    COMMAND libdxfrw_dwg2dxf_adapter_tests --raster-observer-profile-faults
    LABELS "fast;dxf;objects;image;compatibility;transaction;adapter;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME dwg2dxf_raster_profile_token_controls
    COMMAND libdxfrw_dwg2dxf_adapter_tests --raster-profile-token-controls
    LABELS "fast;dxf;objects;reader;compatibility;adapter;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME dwg2dxf_standard_output_framing_controls
    COMMAND libdxfrw_dwg2dxf_adapter_tests --standard-output-framing-controls
    LABELS "fast;dxf;objects;compatibility;adapter;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME dwg2dxf_image_dictionary_imported_common
    COMMAND libdxfrw_dwg2dxf_adapter_tests --image-dictionary-imported-common
    LABELS "fast;dwg;dxf;image;dictionary;adapter;generated"
    TIMEOUT 45)

libdxfrw_add_test(NAME dwg2dxf_image_dictionary_legacy_two_layers
    COMMAND libdxfrw_dwg2dxf_adapter_tests --image-dictionary-legacy-two-layers
    LABELS "fast;dwg;dxf;image;dictionary;adapter;generated;transaction"
    TIMEOUT 45)

libdxfrw_add_test(NAME dwg2dxf_generated_dictionary_scalar_transport
    COMMAND libdxfrw_dwg2dxf_adapter_tests --generated-dictionary-scalar-transport
    LABELS "fast;dxf;dictionary;xdata;adapter;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME dwg2dxf_generated_dictionary_scalar_faults
    COMMAND libdxfrw_dwg2dxf_adapter_tests --generated-dictionary-scalar-faults
    LABELS "fast;dxf;dictionary;xdata;transaction;adapter;generated"
    TIMEOUT 60)

libdxfrw_add_test(NAME dwg2dxf_selected_raster_reactor_metadata
    COMMAND libdxfrw_dwg2dxf_adapter_tests --selected-raster-reactor-metadata
    LABELS "fast;dwg;dxf;image;eed;adapter;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME dwg2dxf_underlay_definition_graph
    COMMAND libdxfrw_dwg2dxf_adapter_tests --underlay-definition-graph
    LABELS "fast;dxf;underlay;dictionary;graph;adapter;generated;transaction"
    TIMEOUT 30)

libdxfrw_add_test(NAME dwg2dxf_acds_raw_dxf_source_baseline
    COMMAND libdxfrw_dwg2dxf_adapter_tests --acds-raw-dxf-source-baseline
    LABELS "fast;dxf;adapter;acds;retention;generated"
    TIMEOUT 10)


libdxfrw_add_test(NAME dwg2dxf_raw_dxf_entity_capture_limits
    COMMAND libdxfrw_dwg2dxf_adapter_tests --raw-dxf-entity-capture-limits
    LABELS "fast;dxf;adapter;raw-entity"
    TIMEOUT 10)


libdxfrw_add_test(NAME dwg2dxf_raw_dxf_entity_table_name_references
    COMMAND libdxfrw_dwg2dxf_adapter_tests --raw-dxf-entity-table-name-references
    LABELS "fast;dxf;adapter;raw-entity;table-reference;transaction;generated"
    TIMEOUT 30)


libdxfrw_add_test(NAME dxf_raw_entity_material_visualstyle_bindings
    COMMAND libdxfrw_dxf_fixture_tests --material-consumer-bindings
    LABELS "fast;dxf;adapter;raw-entity;material;visual-style;reference;transaction;generated"
    TIMEOUT 30)


libdxfrw_add_test(NAME dxf_header_material_bindings
    COMMAND libdxfrw_dxf_fixture_tests --header-material-bindings
    LABELS "fast;dxf;adapter;header;material;reference;transaction;generated"
    TIMEOUT 30)


libdxfrw_add_test(NAME dxf_layer_material_bindings
    COMMAND libdxfrw_dxf_fixture_tests --layer-material-bindings
    LABELS "fast;dxf;adapter;layer;material;reference;transaction;generated"
    TIMEOUT 30)


libdxfrw_add_test(NAME dwg2dxf_raw_dxf_section_capture_limits
    COMMAND libdxfrw_dwg2dxf_adapter_tests --raw-dxf-section-capture-limits
    LABELS "fast;dxf;adapter;raw-section"
    TIMEOUT 10)


libdxfrw_add_test(NAME dwg2dxf_plotsettings_capture_limits
    COMMAND libdxfrw_dwg2dxf_adapter_tests --plotsettings-capture-limits
    LABELS "fast;dxf;adapter;plotsettings"
    TIMEOUT 10)


libdxfrw_add_test(NAME libdxfrw_plotsettings_visualstyle_shade_reference
    COMMAND libdxfrw_dwg2dxf_adapter_tests --plotsettings-visualstyle-shade-reference
    LABELS "fast;dxf;graph;adapter;plotsettings"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_render_settings_owner_order
    COMMAND libdxfrw_dwg2dxf_adapter_tests --retain-render-settings-callback-and-fail-closed
    LABELS "fast;dxf;graph;adapter;render;plotsettings"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_rendering_dxf_projections
    COMMAND libdxfrw_dxf_fixture_tests --rendering-projections
    LABELS "fast;dxf;render;parser"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_rendering_original_publications
    COMMAND libdxfrw_dxf_fixture_tests --rendering-publications
    LABELS "fast;dxf;render;parser;source"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_rendering_input_failures
    COMMAND libdxfrw_table_content_dxf_tests --rendering-input-failures
    LABELS "fast;dxf;render;source;failure"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_rendering_model_replay
    COMMAND libdxfrw_dxf_fixture_tests --rendering-model-replay
    LABELS "fast;dxf;render;model;source"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_view_live_section_reference_closure
    COMMAND libdxfrw_dxf_fixture_tests --view-live-section-reference-closure
    LABELS "fast;dxf;view;section;graph;transaction"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_section_objects_allocation_retry
    COMMAND libdxfrw_dxf_fixture_tests --section-objects-allocation-retry
    LABELS "fast;dxf;section;graph;allocation;transaction"
    TIMEOUT 120)

libdxfrw_add_test(NAME libdxfrw_xrecord_objects_allocation_retry
    COMMAND libdxfrw_dxf_fixture_tests --xrecord-objects-allocation-retry
    LABELS "fast;dxf;xrecord;graph;allocation;transaction"
    TIMEOUT 120)

libdxfrw_add_test(NAME libdxfrw_dictionaryvar_objects_allocation_retry
    COMMAND libdxfrw_dxf_fixture_tests --dictionaryvar-objects-allocation-retry
    LABELS "fast;dxf;dictionaryvar;graph;allocation;transaction"
    TIMEOUT 120)

libdxfrw_add_test(NAME libdxfrw_dictionaryvar_ac1024_mixed_graph
    COMMAND libdxfrw_dwg2dxf_adapter_tests --dictionaryvar-ac1024-mixed-generated ${CMAKE_CURRENT_BINARY_DIR}/dictionaryvar-mixed-generated
    LABELS "fast;dxf;dictionaryvar;graph;generated;transaction"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_pointcloud_objects_allocation_retry
    COMMAND libdxfrw_dxf_fixture_tests --pointcloud-objects-allocation-retry
    LABELS "fast;dxf;pointcloud;graph;allocation;transaction"
    TIMEOUT 120)

libdxfrw_add_test(NAME libdxfrw_rendering_model_failures
    COMMAND libdxfrw_table_content_dxf_tests --rendering-model-failures
    LABELS "fast;dxf;render;model;failure"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_visual_style_primary_properties
    COMMAND libdxfrw_dxf_fixture_tests --visual-style-properties
    LABELS "fast;dxf;render;model;parser;source"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_rendering_original_sources
    COMMAND libdxfrw_table_content_dxf_tests --rendering-sources
    LABELS "fast;dxf;render;source;graph"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_objects_physical_sources
    COMMAND libdxfrw_table_content_dxf_tests --object-physical
    LABELS "fast;dxf;render;source;graph;physical"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_render_preset_sources
    COMMAND libdxfrw_table_content_dxf_tests --render-presets
    LABELS "fast;dxf;render;source;graph;writer"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_render_preset_output
    COMMAND libdxfrw_table_content_dxf_tests --render-preset-output
    LABELS "fast;dxf;render;writer;physical"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_render_preset_graph_output
    COMMAND libdxfrw_table_content_dxf_tests --render-preset-graph-output
    LABELS "fast;dxf;render;writer;graph;physical"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_render_preset_transactions
    COMMAND libdxfrw_table_content_dxf_tests --render-preset-transactions
    LABELS "fast;dxf;render;writer;graph;physical"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_render_preset_edits
    COMMAND libdxfrw_table_content_dxf_tests --render-preset-edits
    LABELS "fast;dxf;render;writer;graph;physical"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_full_style_carriers
    COMMAND libdxfrw_table_content_dxf_tests --full-style-carriers
    LABELS "fast;dxf;render;writer;graph;physical"
    TIMEOUT 120)

libdxfrw_add_test(NAME libdxfrw_shade_consumer_output
    COMMAND libdxfrw_table_content_dxf_tests --shade-consumer-output
    LABELS "fast;dxf;render;writer;graph;physical"
    TIMEOUT 30)


libdxfrw_add_test(NAME dwg2dxf_evaluation_graph_capture_limits
    COMMAND libdxfrw_dwg2dxf_adapter_tests --evaluation-graph-capture-limits
    LABELS "fast;dxf;adapter;acds"
    TIMEOUT 10)


libdxfrw_add_test(NAME dwg2dxf_dynamic_block_capture_limits
    COMMAND libdxfrw_dwg2dxf_adapter_tests --dynamic-block-capture-limits
    LABELS "fast;dxf;adapter;dynamic-block"
    TIMEOUT 10)


libdxfrw_add_test(NAME dwg2dxf_dynamic_block_visibility_composed_graph
    COMMAND libdxfrw_dwg2dxf_adapter_tests --dynamic-block-visibility-composed-graph
    LABELS "fast;dxf;adapter;dynamic-block"
    TIMEOUT 30)


# Exercise the exact AC1024 parameter-dependency body DXF fields, typed/raw
# readback, refusal, and transactional retry using runtime-authored records.
libdxfrw_add_test(NAME dwg2dxf_dynamic_block_parameter_dependency_body_writer
    COMMAND libdxfrw_dwg2dxf_adapter_tests --dynamic-block-parameter-dependency-body-dxf-writer
    LABELS "fast;dxf;adapter;dynamic-block"
    TIMEOUT 30)


# Exercise the exact AC1024 base-point parameter fields in both output
# encodings, including invalid-coordinate rollback and a same-writer retry.
libdxfrw_add_test(NAME dwg2dxf_dynamic_block_basepoint_parameter_writer
    COMMAND libdxfrw_dwg2dxf_adapter_tests --dynamic-block-basepoint-parameter-dxf-writer
    LABELS "fast;dxf;adapter;dynamic-block"
    TIMEOUT 30)


# Exercise the AC1024 two-point alignment profile, including all four
# connection code/name lists, raw-only unknown tails, rollback, and retry.
libdxfrw_add_test(NAME dwg2dxf_dynamic_block_alignment_parameter_writer
    COMMAND libdxfrw_dwg2dxf_adapter_tests --dynamic-block-alignment-parameter-dxf-writer
    LABELS "fast;dxf;adapter;dynamic-block"
    TIMEOUT 30)


# Exercise AC1024 BLOCKFLIPACTION action indexes, dependency handles, and
# connection-point fields in both DXF output encodings.
libdxfrw_add_test(NAME dwg2dxf_dynamic_block_flip_action_writer
    COMMAND libdxfrw_dwg2dxf_adapter_tests --dynamic-block-flip-action-dxf-writer
    LABELS "fast;dxf;adapter;dynamic-block"
    TIMEOUT 30)


# Exercise AC1024 BLOCKMOVEACTION, BLOCKSCALEACTION and BLOCKSTRETCHACTION
# fields in both output encodings, including nested stretch references,
# unknown-tail raw-only fallback, transactional rollback and retry.
libdxfrw_add_test(NAME dwg2dxf_dynamic_block_actions_writer
    COMMAND libdxfrw_dwg2dxf_adapter_tests --dynamic-block-actions-dxf-writer
    LABELS "fast;dxf;adapter;dynamic-block"
    TIMEOUT 30)


# Exercise the source-qualified AC1024 BLOCKLOOKUPACTION grid and per-column
# metadata in both encodings, including output rollback and retry.
libdxfrw_add_test(NAME dwg2dxf_dynamic_block_lookup_action_writer
    COMMAND libdxfrw_dwg2dxf_adapter_tests --dynamic-block-lookup-action-dxf-writer
    LABELS "fast;dxf;adapter;dynamic-block"
    TIMEOUT 30)


# The physical sample is supplied locally and intentionally is not vendored.
set(_lookup_action_ac1024_sample
    "${CMAKE_CURRENT_SOURCE_DIR}/samples/AC1024/visualization_-_sun_and_sky_demo.dwg")
if(EXISTS "${_lookup_action_ac1024_sample}")
libdxfrw_add_test(NAME dwg2dxf_dynamic_block_lookup_action_physical_writer
    COMMAND libdxfrw_dwg2dxf_adapter_tests --dynamic-block-lookup-action-dxf-writer "${_lookup_action_ac1024_sample}"
    LABELS "fast;dxf;adapter;dynamic-block;sample;AC1024"
    TIMEOUT 60)

endif()

# Exercise the four AC1024 AcDbBlock2PtParameter subclasses with exact
# ASCII/Binary field order, typed readback, and atomic rollback/retry.
libdxfrw_add_test(NAME dwg2dxf_dynamic_block_two_point_parameter_writer
    COMMAND libdxfrw_dwg2dxf_adapter_tests --dynamic-block-two-point-parameter-dxf-writer
    LABELS "fast;dxf;adapter;dynamic-block"
    TIMEOUT 30)


libdxfrw_add_test(NAME dwg2dxf_proxy_object_capture_limits
    COMMAND libdxfrw_dwg2dxf_adapter_tests --proxy-object-capture-limits
    LABELS "fast;dxf;adapter;proxy"
    TIMEOUT 10)


# Exercise the integrated CLASS table and opaque ACAD_PROXY_OBJECT writer,
# then verify typed and raw readback in both DXF encodings.
libdxfrw_add_test(NAME dwg2dxf_acds_opaque_proxy_codec_readback
    COMMAND libdxfrw_dwg2dxf_adapter_tests --acds-opaque-proxy-codec-readback
    LABELS "fast;dxf;adapter;proxy;acds"
    TIMEOUT 30)


libdxfrw_add_test(NAME dwg2dxf_raw_dxf_object_list_node_accounting
    COMMAND libdxfrw_dwg2dxf_adapter_tests --raw-dxf-object-list-node-accounting
    LABELS "fast;dxf;adapter;retention"
    TIMEOUT 10)


# DXF associative records publish one typed shell and one complete raw
# companion; malformed or truncated records must not publish later callbacks.
libdxfrw_add_test(NAME dwg2dxf_associative_callback_contract
    COMMAND libdxfrw_dwg2dxf_adapter_tests --associative-dxf-callback-contract
    LABELS "fast;dxf;adapter;objects;associative"
    TIMEOUT 15)


# Strict complete-output conversion must fail closed for associative DXF
# callbacks that the concrete adapter does not retain, preserving the existing
# destination and allowing a corrected same-adapter retry.
libdxfrw_add_test(NAME dwg2dxf_associative_strict_loss_gate
    COMMAND libdxfrw_dwg2dxf_adapter_tests --associative-dxf-strict-loss-gate
    LABELS "fast;dxf;adapter;objects;associative;strict"
    TIMEOUT 15)


# Associative source handles share the document identity namespace with all
# other captured object families; duplicate or cross-family aliases fail graph
# preflight before any writer state is published.
libdxfrw_add_test(NAME dwg2dxf_associative_source_handle_inventory
    COMMAND libdxfrw_dwg2dxf_adapter_tests --associative-source-handle-inventory
    LABELS "fast;dxf;adapter;objects;associative;identity"
    TIMEOUT 15)


libdxfrw_add_test(NAME dwg2dxf_associative_source_handle_reservation
    COMMAND libdxfrw_dwg2dxf_adapter_tests --associative-source-handle-reservation
    LABELS "fast;dxf;adapter;objects;associative;identity;writer"
    TIMEOUT 15)


# Exercise the admitted AC1024 DWG-root network + fully consumed variable and
# value-dependency graph through strict document output, remapped identities,
# exact wire inspection, readback, atomic refusal, and corrected retry.
libdxfrw_add_test(NAME dwg2dxf_associative_dwg_root_network_value_dependency_export
    COMMAND libdxfrw_dwg2dxf_adapter_tests --associative-dwg-root-network-value-dependency-export
    LABELS "fast;dxf;adapter;objects;associative;strict;writer"
    TIMEOUT 30)


# Exercise the AC1024 network -> inline constraint group -> SingleEdge geometry
# dependency route through strict output, readback, atomic refusal, and retry.
libdxfrw_add_test(NAME dwg2dxf_associative_geometry_dependency_graph_export
    COMMAND libdxfrw_dwg2dxf_adapter_tests --associative-geometry-dependency-graph-export
    LABELS "fast;dxf;adapter;objects;associative;strict;writer"
    TIMEOUT 30)


# Exercise a source-bound non-owned root-network edge to a nested network
# stored under a SORTENTSTABLE extension dictionary, including output readback,
# atomic refusal, and corrected retry for both DXF encodings.
libdxfrw_add_test(NAME dwg2dxf_associative_dwg_nested_network_sortents_output
    COMMAND libdxfrw_dwg2dxf_adapter_tests --associative-dwg-nested-network-sortents-output
    LABELS "fast;dxf;adapter;objects;associative;strict;writer;sortents"
    TIMEOUT 30)


# Exercise the selected-network projection with a locally authored AC1024
# source graph, including exclusion through a SORTENTS-owning dictionary.
libdxfrw_add_test(NAME dwg2dxf_generated_selected_associative_networks_output
    COMMAND libdxfrw_dwg2dxf_adapter_tests --generated-selected-associative-networks-output
    LABELS "fast;dxf;adapter;objects;associative;strict;writer;sortents"
    TIMEOUT 30)


if(TARGET dwg2dxf)
    # Keep the concrete adapter's modern custom-class 3DLINE subtype and payload
    # through generated DXF, two exact FreeCAD-argv CLI passes, and public readback.
libdxfrw_add_test(NAME dwg2dxf_3dline_adapter_cli
    COMMAND ${CMAKE_COMMAND} "-DADAPTER_TEST=$<TARGET_FILE:libdxfrw_dwg2dxf_adapter_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" "-DCASE_NAME=3dline-adapter" "-DGENERATE_MODE=--generate-3dline" "-DVERIFY_MODE=--verify-3dline" "-DNEGATIVE_MODE=--reject-3dline-ac1014" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_dwg2dxf_image_path_test.cmake
    LABELS "cli;fast;dxf;adapter;3d"
    TIMEOUT 30)


    # Exercise the same generated adapter subtype through binary-DXF input and
    # output, with public readback after two exact CLI conversion passes.
libdxfrw_add_test(NAME dwg2dxf_3dline_binary_adapter_cli
    COMMAND ${CMAKE_COMMAND} "-DADAPTER_TEST=$<TARGET_FILE:libdxfrw_dwg2dxf_adapter_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" "-DCASE_NAME=3dline-binary-adapter" "-DGENERATE_MODE=--generate-3dline-binary" "-DVERIFY_MODE=--verify-3dline" "-DCONVERSION_OPTIONS=-b" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_dwg2dxf_image_path_test.cmake
    LABELS "cli;fast;dxf;adapter;3d;binary"
    TIMEOUT 30)


    # Retain zero-fit HATCH tangent metadata through two exact-argv CLI passes.
    # The local-roundtrip executable authors both encodings at runtime.
    foreach(_hatch_encoding IN ITEMS ascii binary)
        set(_hatch_generate_mode "--generate-hatch-tangents")
        set(_hatch_conversion_options "")
        if(_hatch_encoding STREQUAL "binary")
            set(_hatch_generate_mode "--generate-hatch-tangents-binary")
            set(_hatch_conversion_options "-b")
        endif()
libdxfrw_add_test(NAME dwg2dxf_hatch_tangents_${_hatch_encoding}_cli
    COMMAND ${CMAKE_COMMAND} "-DADAPTER_TEST=$<TARGET_FILE:libdxfrw_dwg_local_roundtrip>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" "-DCASE_NAME=hatch-tangents-${_hatch_encoding}" "-DGENERATE_MODE=${_hatch_generate_mode}" "-DVERIFY_MODE=--verify-hatch-tangents" "-DCONVERSION_OPTIONS=${_hatch_conversion_options}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_dwg2dxf_image_path_test.cmake
    LABELS "cli;fast;dxf;adapter;hatch"
    TIMEOUT 30)

    endforeach()

    # LEADER group76 is advisory on OPEN; literal source counts differ from the
    # actual arrays and must canonicalize through two real CLI passes.
    foreach(_leader_encoding IN ITEMS ascii binary)
        set(_leader_generate_mode --generate-leader-advisory-counts)
        set(_leader_options "")
        if(_leader_encoding STREQUAL "binary")
            set(_leader_generate_mode --generate-leader-advisory-counts-binary)
            set(_leader_options -b)
        endif()
libdxfrw_add_test(NAME dwg2dxf_leader_advisory_count_${_leader_encoding}_cli
    COMMAND ${CMAKE_COMMAND} -DADAPTER_TEST=$<TARGET_FILE:libdxfrw_dxf_fixture_tests> -DDWG2DXF=$<TARGET_FILE:dwg2dxf> -DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR} -DCASE_NAME=leader-advisory-count-${_leader_encoding} -DGENERATE_MODE=${_leader_generate_mode} -DVERIFY_MODE=--verify-leader-advisory-counts -DCONVERSION_OPTIONS=${_leader_options} -P ${CMAKE_CURRENT_SOURCE_DIR}/run_dwg2dxf_image_path_test.cmake
    LABELS "cli;fast;dxf;adapter;leader"
    TIMEOUT 30)

    endforeach()

    # Independently authored version/fill pairs with polyline/bulge boundaries.
    # Read back after both exact-argv CLI passes; no drawing payload is vendored.
    foreach(_mpolygon_encoding IN ITEMS ascii binary)
        set(_mpolygon_generate_mode "--generate-mpolygon-header")
        set(_mpolygon_conversion_options "")
        if(_mpolygon_encoding STREQUAL "binary")
            set(_mpolygon_generate_mode "--generate-mpolygon-header-binary")
            set(_mpolygon_conversion_options "-b")
        endif()
libdxfrw_add_test(NAME dwg2dxf_mpolygon_header_${_mpolygon_encoding}_cli
    COMMAND ${CMAKE_COMMAND} "-DADAPTER_TEST=$<TARGET_FILE:libdxfrw_dwg_local_roundtrip>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" "-DCASE_NAME=mpolygon-header-${_mpolygon_encoding}" "-DGENERATE_MODE=${_mpolygon_generate_mode}" "-DVERIFY_MODE=--verify-mpolygon-header" "-DCONVERSION_OPTIONS=${_mpolygon_conversion_options}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_dwg2dxf_image_path_test.cmake
    LABELS "cli;fast;dxf;adapter;mpolygon"
    TIMEOUT 30)

        string(REPLACE "header" "metadata" _mpolygon_metadata_mode "${_mpolygon_generate_mode}")
libdxfrw_add_test(NAME dwg2dxf_mpolygon_metadata_${_mpolygon_encoding}_cli
    COMMAND ${CMAKE_COMMAND} "-DADAPTER_TEST=$<TARGET_FILE:libdxfrw_dwg_local_roundtrip>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" "-DCASE_NAME=mpolygon-metadata-${_mpolygon_encoding}" "-DGENERATE_MODE=${_mpolygon_metadata_mode}" "-DVERIFY_MODE=--verify-mpolygon-metadata" "-DCONVERSION_OPTIONS=${_mpolygon_conversion_options}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_dwg2dxf_image_path_test.cmake
    LABELS "cli;fast;dxf;adapter;mpolygon"
    TIMEOUT 30)

    endforeach()
endif()

libdxfrw_add_test(NAME dwg_ellipse_wcs_extrusion
    COMMAND $<TARGET_FILE:libdxfrw_dwg_local_roundtrip> --dwg-ellipse-wcs-extrusion
    LABELS "fast;dwg;ellipse;extrusion"
    TIMEOUT 30)


libdxfrw_add_test(NAME dwg_r2007_polyline3d_closed_flag_roundtrip
    COMMAND $<TARGET_FILE:libdxfrw_dwg_local_roundtrip> --r2007-polyline3d-footer
    LABELS "fast;dwg;polyline;AC1021;wire-readback"
    TIMEOUT 30)


libdxfrw_add_test(NAME dwg_r2007_class_string_footer
    COMMAND $<TARGET_FILE:libdxfrw_dwg_reader_matrix_tests> --r2007-class-string-footer
    LABELS "fast;dwg;classes;AC1024;generated"
    TIMEOUT 30)


libdxfrw_add_test(NAME dxf_mpolygon_metadata_boundary_roundtrip
    COMMAND $<TARGET_FILE:libdxfrw_dwg_local_roundtrip> --mpolygon-metadata
    LABELS "fast;dxf;adapter;mpolygon"
    TIMEOUT 30)


libdxfrw_add_test(NAME dxf_viewport_undocumented_group46_isolation
    COMMAND $<TARGET_FILE:libdxfrw_dwg_local_roundtrip> --viewport-group46-isolation
    LABELS "fast;dxf;viewport;field-mapping"
    TIMEOUT 30)


# Typed ACSH BOX export may only project the indexed CMC forms established by
# its DXF mapping; unsupported method/flag/reserved-index metadata must refuse
# atomically before replacing an existing destination.
libdxfrw_add_test(NAME dxf_acsh_cmc_loss_guard
    COMMAND $<TARGET_FILE:libdxfrw_dwg_local_roundtrip> --acsh-cmc-loss-guard
    LABELS "fast;dxf;dwg;adapter;3d;loss-guard"
    TIMEOUT 30)


# The selected primitive writer supports the exact one-node ACAD_EVALUATION_GRAPH
# closure for a material-free TORUS, in addition to the existing BOX profile.
libdxfrw_add_test(NAME dxf_acsh_torus_typed_roundtrip
    COMMAND $<TARGET_FILE:libdxfrw_dwg_local_roundtrip> --acds-typed-torus
    LABELS "fast;dxf;dwg;adapter;3d;acds;generated"
    TIMEOUT 30)


# Decode the empirically observed ACIS 21200 SAB token forms and serialize a
# bounded SAT-v1 text stream, including the zero-count/explicit-terminator
# profile. The control is locally authored in memory and adds no fixture.
libdxfrw_add_test(NAME acis_sab21200_sat_v1_token_controls
    COMMAND $<TARGET_FILE:libdxfrw_dwg_local_roundtrip> --sab21200-sat-v1-controls
    LABELS "fast;dwg;dxf;3d;acis;generated"
    TIMEOUT 30)


# Keep the bounded DWG SAT-v1 extraction controls independently runnable for
# the AC1015 and AC1018 modeler-version-1 profiles.
libdxfrw_add_test(NAME dwg_sat_v1_bounded_extraction
    COMMAND $<TARGET_FILE:libdxfrw_dwg_local_roundtrip> --modeler-sat-v1-extraction
    LABELS "fast;dwg;3d;acis;generated"
    TIMEOUT 30)


libdxfrw_add_test(NAME dwg_modeler_relative_history_r2007
    COMMAND $<TARGET_FILE:libdxfrw_dwg_local_roundtrip> --modeler-relative-history-ac1021
    LABELS "fast;dwg;3d;modeler;generated;AC1021"
    TIMEOUT 30)


libdxfrw_add_test(NAME dwg_modeler_relative_history_r2010plus
    COMMAND $<TARGET_FILE:libdxfrw_dwg_reader_matrix_tests> --modeler-relative-history
    LABELS "fast;dwg;3d;modeler;generated;AC1024;AC1027;AC1032"
    TIMEOUT 30)


# The SAT-v1 body is an optional decoded view of an otherwise-valid DWG
# modeler frame. Verify that failure to allocate that view does not fail the
# enclosing record parse, and that a retry repopulates the exact carrier.
add_executable(libdxfrw_modeler_sat_v1_allocation_tests
    modeler_sat_v1_allocation_tests.cpp
)
target_link_libraries(libdxfrw_modeler_sat_v1_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME dwg_sat_v1_optional_extraction_allocation_retry
    COMMAND $<TARGET_FILE:libdxfrw_modeler_sat_v1_allocation_tests>
    LABELS "fast;dwg;3d;acis;generated;allocation"
    TIMEOUT 30)


# Exercise the source-bound AC1024 ACIS 700 to SAT 700 route without adding an
# external DWG/DXF/SAT fixture to the repository.
libdxfrw_add_test(NAME dwg_ac1024_acis700_sat_dxf_roundtrip
    COMMAND $<TARGET_FILE:libdxfrw_dwg_local_roundtrip> --modeler-ac1024-acis700-sat
    LABELS "fast;dwg;dxf;3d;acis;generated"
    TIMEOUT 30)


add_executable(libdxfrw_acis_sat_allocation_tests
    acis_sat_allocation_tests.cpp)
target_compile_features(libdxfrw_acis_sat_allocation_tests PRIVATE cxx_std_17)
target_include_directories(libdxfrw_acis_sat_allocation_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_acis_sat_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME acis_sat_allocation_rollback_retry
    COMMAND libdxfrw_acis_sat_allocation_tests
    LABELS "fast;dwg;dxf;3d;acis;allocation;transaction;generated"
    TIMEOUT 30)


# Preserve the PFACE record boundary and following entity through direct
# ASCII/Binary read and canonical write/readback without running the full suite.
libdxfrw_add_test(NAME dxf_polyface_completed_pool
    COMMAND $<TARGET_FILE:libdxfrw_dwg_local_roundtrip> --polyface-completed-pool
    LABELS "fast;dxf;adapter;polyface"
    TIMEOUT 30)


# Verify the BLOCK_RECORD-to-LAYOUT hard-pointer slot across the supported
# writer version families without running the full round-trip executable.
libdxfrw_add_test(NAME dwg_block_record_layout_association
    COMMAND $<TARGET_FILE:libdxfrw_dwg_local_roundtrip> --block-record-layout-association
    LABELS "fast;dwg;writer;layout"
    TIMEOUT 30)


# Verify BLOCK_HEADER INSERT reverse membership, refusal on mismatched source
# handles, and same-facade retry across generated writer version families.
libdxfrw_add_test(NAME dwg_block_record_xref_insert_membership
    COMMAND $<TARGET_FILE:libdxfrw_dwg_local_roundtrip> --block-record-xref-roundtrip
    LABELS "fast;dwg;writer;xref;transaction;generated"
    TIMEOUT 30)


# Unsupported DWG TABLE entities must not be serialized through the inherited
# INSERT encoder; ensure refusal is atomic across supported writer families.
libdxfrw_add_test(NAME dwg_table_writer_refusal
    COMMAND $<TARGET_FILE:libdxfrw_dwg_local_roundtrip> --dwg-table-writer-refusal
    LABELS "fast;dwg;writer;tables"
    TIMEOUT 30)


# Generated HATCH/MPOLYGON gradient CMC controls exercise direct reader
# alignment, DWG writer/readback, and opaque same-version preservation without
# running the broad local round-trip executable.
libdxfrw_add_test(NAME dwg_hatch_gradient_cmc
    COMMAND $<TARGET_FILE:libdxfrw_dwg_local_roundtrip> --hatch-gradient-cmc
    LABELS "fast;dwg;reader;writer;hatch"
    TIMEOUT 30)


libdxfrw_add_test(NAME dwg_hatch_circle_boundary_output
    COMMAND $<TARGET_FILE:libdxfrw_dwg_local_roundtrip> --hatch-circle-boundary-reference
    LABELS "fast;dwg;dxf;adapter;hatch;circle;generated;transaction"
    TIMEOUT 30)


libdxfrw_add_test(NAME dwg_spline_bitlong_boundary
    COMMAND $<TARGET_FILE:libdxfrw_dwg_local_roundtrip> --spline-bitlong-boundary
    LABELS "fast;dwg;reader;spline"
    TIMEOUT 30)


libdxfrw_add_test(NAME dwg_layout_compound_insert_owner_roundtrip
    COMMAND $<TARGET_FILE:libdxfrw_dwg_local_roundtrip> --layout-plot-dpi-read-controls
    LABELS "fast;dwg;writer;reader;layout;attrib"
    TIMEOUT 30)


# Exercise record-level read recovery without running the broad local
# round-trip executable. The generated non-finite LINE is rejected while the
# following valid LINE remains readable and produces finalized partial coverage.
libdxfrw_add_test(NAME libdxfrw_dwg_3dface_flag_domain
    COMMAND $<TARGET_FILE:libdxfrw_dwg_local_roundtrip> --dwg-3dface-flag-domain
    LABELS "fast;dwg;writer;reader;3dface;rollback"
    TIMEOUT 30)


# Invalid CIRCLE/ARC radii must not replace an existing DWG; correcting the
# same writer must succeed and read back in every supported output version.
libdxfrw_add_test(NAME libdxfrw_dwg_circle_arc_radius_domain
    COMMAND $<TARGET_FILE:libdxfrw_dwg_local_roundtrip> --dwg-circle-arc-radius-domain
    LABELS "fast;dwg;writer;reader;circle;arc;rollback;generated"
    TIMEOUT 30)


# Keep DWG ELLIPSE output within the AutoCAD ratio and axis-geometry domain;
# each refused profile must preserve output and allow corrected same-writer retry.
libdxfrw_add_test(NAME libdxfrw_dwg_ellipse_geometry_admission
    COMMAND $<TARGET_FILE:libdxfrw_dwg_local_roundtrip> --dwg-ellipse-geometry-admission
    LABELS "fast;dwg;writer;reader;ellipse;rollback;generated"
    TIMEOUT 30)


# ARC angles are encoded as BD values; reject non-finite values before DWG
# output publication and verify correction/retry for each writer version.
libdxfrw_add_test(NAME libdxfrw_dwg_arc_angle_domain
    COMMAND $<TARGET_FILE:libdxfrw_dwg_local_roundtrip> --dwg-arc-angle-domain
    LABELS "fast;dwg;writer;reader;arc;rollback;generated"
    TIMEOUT 30)


# CIRCLE/ARC centers, thickness and extrusion directions share a finite,
# nondegenerate geometry contract across DWG writer versions.
libdxfrw_add_test(NAME libdxfrw_dwg_circle_arc_geometry_domain
    COMMAND $<TARGET_FILE:libdxfrw_dwg_local_roundtrip> --dwg-circle-arc-geometry-domain
    LABELS "fast;dwg;writer;reader;circle;arc;rollback;generated"
    TIMEOUT 30)


# POINT and LINE writers must reject non-finite modeled fields that their DWG
# readers already refuse, preserving the destination for same-writer retry.
libdxfrw_add_test(NAME libdxfrw_dwg_point_line_finite_admission
    COMMAND $<TARGET_FILE:libdxfrw_dwg_local_roundtrip> --dwg-point-line-finite-admission
    LABELS "fast;dwg;writer;reader;point;line;rollback;generated"
    TIMEOUT 30)


# RAY and XLINE share bounded point/vector fields and must not emit non-finite
# coordinates that their readers cannot publish.
libdxfrw_add_test(NAME libdxfrw_dwg_ray_xline_finite_admission
    COMMAND $<TARGET_FILE:libdxfrw_dwg_local_roundtrip> --dwg-ray-xline-finite-admission
    LABELS "fast;dwg;writer;reader;ray;xline;rollback;generated"
    TIMEOUT 30)


# 3DLINE uses a separate custom-class body; ensure all raw-double fields are
# finite before output and that corrected same-writer output can be read back.
libdxfrw_add_test(NAME libdxfrw_dwg_3dline_finite_admission
    COMMAND $<TARGET_FILE:libdxfrw_dwg_local_roundtrip> --dwg-3dline-finite-admission
    LABELS "fast;dwg;writer;reader;3dline;rollback;generated"
    TIMEOUT 30)


# TRACE/SOLID require finite 2.5D fields. 3DFACE must preserve only its four
# WCS corners and edge flags, refusing inherited common fields absent on wire.
libdxfrw_add_test(NAME libdxfrw_dwg_trace_solid_3dface_geometry
    COMMAND $<TARGET_FILE:libdxfrw_dwg_local_roundtrip> --dwg-trace-solid-3dface-geometry
    LABELS "fast;dwg;writer;reader;trace;solid;3dface;rollback;generated"
    TIMEOUT 30)


libdxfrw_add_test(NAME libdxfrw_dwg_read_outcome_policy
    COMMAND $<TARGET_FILE:libdxfrw_dwg_local_roundtrip> --dwg-read-outcome
    LABELS "fast;dwg;reader;read-outcome"
    TIMEOUT 30)


if(TARGET dwg2dxf)
    foreach(_dimension_encoding IN ITEMS ascii binary)
        set(_dimension_generate_mode --generate-dimension-frames)
        set(_dimension_conversion_options "")
        if(_dimension_encoding STREQUAL "binary")
            set(_dimension_generate_mode --generate-dimension-frames-binary)
            set(_dimension_conversion_options -b)
        endif()
libdxfrw_add_test(NAME dwg2dxf_dimension_frames_${_dimension_encoding}_cli
    COMMAND ${CMAKE_COMMAND} "-DADAPTER_TEST=$<TARGET_FILE:libdxfrw_dwg_local_roundtrip>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" "-DCASE_NAME=dimension-frames-${_dimension_encoding}" "-DGENERATE_MODE=${_dimension_generate_mode}" "-DVERIFY_MODE=--verify-dimension-frames" "-DCONVERSION_OPTIONS=${_dimension_conversion_options}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_dwg2dxf_image_path_test.cmake
    LABELS "cli;fast;dxf;adapter;dimension"
    TIMEOUT 30)

    endforeach()

    foreach(_mtext_encoding IN ITEMS ascii binary)
        set(_mtext_generate_mode --generate-mtext-orientation)
        set(_mtext_conversion_options "")
        if(_mtext_encoding STREQUAL "binary")
            set(_mtext_generate_mode --generate-mtext-orientation-binary)
            set(_mtext_conversion_options -b)
        endif()
libdxfrw_add_test(NAME dwg2dxf_mtext_orientation_${_mtext_encoding}_cli
    COMMAND ${CMAKE_COMMAND} "-DADAPTER_TEST=$<TARGET_FILE:libdxfrw_dxf_fixture_tests>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" "-DCASE_NAME=mtext-orientation-${_mtext_encoding}" "-DGENERATE_MODE=${_mtext_generate_mode}" "-DVERIFY_MODE=--verify-mtext-orientation" "-DCONVERSION_OPTIONS=${_mtext_conversion_options}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_dwg2dxf_image_path_test.cmake
    LABELS "cli;fast;dxf;adapter;mtext"
    TIMEOUT 30)

    endforeach()

    foreach(_arc_encoding IN ITEMS ascii binary)
        set(_arc_generate_mode --generate-arc-dimension-flags)
        set(_arc_conversion_options "")
        if(_arc_encoding STREQUAL "binary")
            set(_arc_generate_mode --generate-arc-dimension-flags-binary)
            set(_arc_conversion_options -b)
        endif()
libdxfrw_add_test(NAME dwg2dxf_arc_dimension_flags_${_arc_encoding}_cli
    COMMAND ${CMAKE_COMMAND} "-DADAPTER_TEST=$<TARGET_FILE:libdxfrw_dwg_local_roundtrip>" "-DDWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" "-DCASE_NAME=arc-dimension-flags-${_arc_encoding}" "-DGENERATE_MODE=${_arc_generate_mode}" "-DVERIFY_MODE=--verify-arc-dimension-flags" "-DCONVERSION_OPTIONS=${_arc_conversion_options}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_dwg2dxf_image_path_test.cmake
    LABELS "cli;fast;dxf;adapter;dimension"
    TIMEOUT 30)

    endforeach()

    # Match FreeCAD's Draft/importDWG.py subprocess contract without requiring a
    # FreeCAD installation. Generate the positive drawing locally so a broken
    # or incomplete third-party fixture cannot invalidate the CLI contract.
    set(_freecad_cli_source_generator $<TARGET_FILE:libdxfrw_dwg_local_roundtrip>)
    set(_freecad_cli_rtext_sample
        ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dwg/rtext_arctext.dwg
    )
    set(_freecad_cli_mpolygon_sample
        ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dwg/mpolygon_solid.dwg
    )
    if(EXISTS "${_freecad_cli_rtext_sample}"
            AND EXISTS "${_freecad_cli_mpolygon_sample}")
libdxfrw_add_test(NAME dwg2dxf_freecad_cli_compat
    COMMAND ${CMAKE_COMMAND} -DDWG2DXF=$<TARGET_FILE:dwg2dxf> "-DDWG_SOURCE_GENERATOR=${_freecad_cli_source_generator}" -DRTEXT_SAMPLE=${_freecad_cli_rtext_sample} -DMPOLYGON_SAMPLE=${_freecad_cli_mpolygon_sample} "-DPYTHON=${LIBDXFRW_PYTHON_EXECUTABLE}" -DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/run_freecad_dwg2dxf_compat_test.cmake
    LABELS "dwg_read;freecad;cli;fast")


        # Exercise the artifact FreeCAD actually launches, not just the build-tree
        # executable. Keep this test inside the chosen install prefix and skip
        # non-relocatable GNUInstallDirs layouts rather than risking a host install.
        set(_freecad_install_dirs_safe TRUE)
        foreach(_install_dir IN ITEMS
                "${CMAKE_INSTALL_BINDIR}" "${CMAKE_INSTALL_LIBDIR}")
            if(IS_ABSOLUTE "${_install_dir}"
                    OR "${_install_dir}" MATCHES "(^|/)\\.\\.(/|$)")
                set(_freecad_install_dirs_safe FALSE)
            endif()
        endforeach()
        if(_freecad_install_dirs_safe)
libdxfrw_add_test(NAME dwg2dxf_freecad_installed_cli_compat
    COMMAND ${CMAKE_COMMAND} "-DBUILD_DIR=${CMAKE_BINARY_DIR}" "-DBUILD_DWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DINSTALL_BINDIR=${CMAKE_INSTALL_BINDIR}" "-DINSTALL_LIBDIR=${CMAKE_INSTALL_LIBDIR}" "-DEXECUTABLE_SUFFIX=${CMAKE_EXECUTABLE_SUFFIX}" "-DDWG_SOURCE_GENERATOR=${_freecad_cli_source_generator}" "-DRTEXT_SAMPLE=${_freecad_cli_rtext_sample}" "-DMPOLYGON_SAMPLE=${_freecad_cli_mpolygon_sample}" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" "-DCMAKE_CONFIG=$<CONFIG>" -P "${CMAKE_CURRENT_SOURCE_DIR}/run_freecad_installed_dwg2dxf_test.cmake"
    LABELS "freecad;cli;fast;installed"
    TIMEOUT 180)

        else()
            message(STATUS
                "Skipping installed FreeCAD CLI test: GNUInstallDirs destinations are absolute or escape the install prefix")
        endif()
    endif()

    # The core codec can replay raw sections, but dwg2dxf must also retain them
    # through its concrete DXF import/export adapter. Generate the tiny opaque
    # ACDSDATA-shaped control in the build tree; it is not a schema-validity oracle.
libdxfrw_add_test(NAME dwg2dxf_raw_dxf_section_passthrough
    COMMAND ${CMAKE_COMMAND} -DDWG2DXF=$<TARGET_FILE:dwg2dxf> -DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/run_dwg2dxf_raw_dxf_section_test.cmake
    LABELS "cli;fast;dxf"
    TIMEOUT 20)

endif()

libdxfrw_add_test(NAME libdxfrw_image_definition_plan_failure_retry
    COMMAND libdxfrw_dxf_fixture_tests --image-definition-plan-failure-retry
    LABELS "fast;dxf;image;writer"
    TIMEOUT 20)


libdxfrw_add_test(NAME libdxfrw_image_definition_plan_resource_bounds
    COMMAND libdxfrw_dxf_fixture_tests --image-definition-plan-resource-bounds
    LABELS "fast;dxf;image;resource"
    TIMEOUT 30)


libdxfrw_add_test(NAME libdxfrw_table_attribute_count_bound
    COMMAND libdxfrw_dxf_fixture_tests --table-attribute-count-bound
    LABELS "fast;dxf;table;writer;transaction"
    TIMEOUT 30)


libdxfrw_add_test(NAME libdxfrw_group_setter_bounds
    COMMAND libdxfrw_dxf_fixture_tests --group-setter-bounds
    LABELS "fast;dxf;group;adapter;resource"
    TIMEOUT 30)


libdxfrw_add_test(NAME libdxfrw_generated_group_dictionary_objects_allocation_retry
    COMMAND libdxfrw_dxf_fixture_tests --generated-group-dictionary-objects-allocation-retry
    LABELS "fast;dxf;writer;objects;group;dictionary;allocation;transaction"
    TIMEOUT 30)


libdxfrw_add_test(NAME libdxfrw_generated_image_dictionary_objects_allocation_retry
    COMMAND libdxfrw_dxf_fixture_tests --generated-image-dictionary-objects-allocation-retry
    LABELS "fast;dxf;writer;objects;image;dictionary;allocation;transaction"
    TIMEOUT 30)


libdxfrw_add_test(NAME libdxfrw_generated_dictionary_source_allocation_failure
    COMMAND libdxfrw_dxf_fixture_tests --generated-dictionary-source-allocation-failure
    LABELS "fast;dxf;writer;objects;dictionary;allocation;transaction"
    TIMEOUT 30)


libdxfrw_add_test(NAME libdxfrw_root_dict_entry_count_bound
    COMMAND libdxfrw_dxf_fixture_tests --root-dict-entry-count-bound
    LABELS "fast;dxf;dictionary;resource"
    TIMEOUT 30)


libdxfrw_add_test(NAME libdxfrw_named_dict_object_count_bound
    COMMAND libdxfrw_dxf_fixture_tests --named-dict-object-count-bound
    LABELS "fast;dxf;dictionary;resource"
    TIMEOUT 30)


libdxfrw_add_test(NAME libdxfrw_dxf_class_count_bound
    COMMAND libdxfrw_dxf_fixture_tests --dxf-class-count-bound
    LABELS "fast;dxf;classes;resource"
    TIMEOUT 30)


libdxfrw_add_test(NAME libdxfrw_raw_dxf_section_setter_bound
    COMMAND libdxfrw_dxf_fixture_tests --raw-dxf-section-setter-bound
    LABELS "fast;dxf;raw-section;resource;transaction"
    TIMEOUT 30)


libdxfrw_add_test(NAME libdxfrw_resolved_write_reference_setter_bounds
    COMMAND libdxfrw_dxf_fixture_tests --resolved-write-reference-setter-bounds
    LABELS "fast;dxf;reference;resource;transaction"
    TIMEOUT 30)


libdxfrw_add_test(NAME libdxfrw_dxf_handle_remap_setter_bound
    COMMAND libdxfrw_dxf_fixture_tests --dxf-handle-remap-setter-bound
    LABELS "fast;dxf;handle-remap;resource;transaction"
    TIMEOUT 30)


libdxfrw_add_test(NAME libdxfrw_dxf_source_table_metadata_setter_bounds
    COMMAND libdxfrw_dxf_fixture_tests --dxf-source-table-metadata-setter-bounds
    LABELS "fast;dxf;table;resource;transaction"
    TIMEOUT 30)


libdxfrw_add_test(NAME libdxfrw_tablecontent_multicell_field_reference
    COMMAND libdxfrw_dxf_fixture_tests --tablecontent-multicell-field
    LABELS "fast;dxf;adapter;table;field;generated;transaction"
    TIMEOUT 30)


libdxfrw_add_test(NAME libdxfrw_tablecontent_multicell_block_reference
    COMMAND libdxfrw_dxf_fixture_tests --tablecontent-multicell-block
    LABELS "fast;dxf;adapter;table;block;generated;transaction"
    TIMEOUT 30)


# Optional test of the installed converter from FreeCAD's actual desktop
# process. Generate its AC1021 LINE source locally with the existing writer
# control, then require strict installed-converter preflight before launching
# FreeCAD. Keep generated DWG/DXF files under the isolated test root.
option(LIBDXFRW_ENABLE_FREECAD_DESKTOP_CONTROL
    "Enable the opt-in FreeCAD GUI dwg2dxf generated-source open/insert control" OFF)
set(LIBDXFRW_FREECAD_DWG2DXF_EXECUTABLE "" CACHE FILEPATH
    "Installed dwg2dxf executable to qualify inside FreeCAD")
set(LIBDXFRW_FREECAD_GUI_EXECUTABLE "" CACHE FILEPATH
    "FreeCAD GUI executable (required outside macOS)")
set(LIBDXFRW_FREECAD_APP_BUNDLE "" CACHE PATH
    "FreeCAD .app bundle path (required on macOS)")
if(LIBDXFRW_ENABLE_FREECAD_DESKTOP_CONTROL)
    libdxfrw_require_test_cli(LIBDXFRW_ENABLE_FREECAD_DESKTOP_CONTROL)
    if(NOT EXISTS "${LIBDXFRW_FREECAD_DWG2DXF_EXECUTABLE}")
        message(FATAL_ERROR
            "LIBDXFRW_ENABLE_FREECAD_DESKTOP_CONTROL requires the installed "
            "LIBDXFRW_FREECAD_DWG2DXF_EXECUTABLE path")
    endif()
    if(APPLE)
        if(NOT IS_DIRECTORY "${LIBDXFRW_FREECAD_APP_BUNDLE}")
            message(FATAL_ERROR
                "On macOS, set LIBDXFRW_FREECAD_APP_BUNDLE to FreeCAD.app")
        endif()
    elseif(NOT EXISTS "${LIBDXFRW_FREECAD_GUI_EXECUTABLE}")
        message(FATAL_ERROR
            "Set LIBDXFRW_FREECAD_GUI_EXECUTABLE to FreeCAD's desktop executable")
    endif()
libdxfrw_add_test(NAME dwg2dxf_freecad_desktop_open_insert
    COMMAND ${CMAKE_COMMAND} -DFREECAD_DWG2DXF_EXECUTABLE=${LIBDXFRW_FREECAD_DWG2DXF_EXECUTABLE} -DBUILD_DWG2DXF_EXECUTABLE=$<TARGET_FILE:dwg2dxf> "-DDWG_SOURCE_GENERATOR=$<TARGET_FILE:libdxfrw_dwg_local_roundtrip>" -DIMPORT_CHECK_MACRO=${CMAKE_CURRENT_SOURCE_DIR}/freecad_dwg2dxf_import_check.FCMacro -DDESKTOP_CHECK_MACRO=${CMAKE_CURRENT_SOURCE_DIR}/freecad_dwg2dxf_desktop_check.FCMacro -DFREECAD_GUI_EXECUTABLE=${LIBDXFRW_FREECAD_GUI_EXECUTABLE} -DFREECAD_APP_BUNDLE=${LIBDXFRW_FREECAD_APP_BUNDLE} -P ${CMAKE_CURRENT_SOURCE_DIR}/run_freecad_desktop_dwg_import_check.cmake
    LABELS "freecad;desktop;external;integration"
    TIMEOUT 240)

endif()

# Optional pinned FreeCAD runtime for the external AC1015 SAT-v1 witness.
# Reuses the external sample/reference configured for the CLI comparison and
# the existing import macro; never downloads or vendors a DWG/DXF fixture.
option(LIBDXFRW_ENABLE_FREECAD_SAT_V1_RUNTIME_CONTROL
    "Enable the opt-in FreeCAD SAT-v1 open/insert handoff check" OFF)
set(LIBDXFRW_FREECADCMD_EXECUTABLE "" CACHE FILEPATH
    "FreeCAD freecadcmd executable for the SAT-v1 runtime control")
if(LIBDXFRW_ENABLE_FREECAD_SAT_V1_RUNTIME_CONTROL)
    libdxfrw_require_test_cli(LIBDXFRW_ENABLE_FREECAD_SAT_V1_RUNTIME_CONTROL)
    if(NOT LIBDXFRW_ENABLE_EXTERNAL_SAT_V1_CLI_CONTROL)
        message(FATAL_ERROR
            "The FreeCAD SAT-v1 runtime control also requires "
            "LIBDXFRW_ENABLE_EXTERNAL_SAT_V1_CLI_CONTROL=ON and its external "
            "DWG/reference paths")
    endif()
    if(NOT EXISTS "${LIBDXFRW_FREECADCMD_EXECUTABLE}")
        message(FATAL_ERROR
            "Set LIBDXFRW_FREECADCMD_EXECUTABLE to FreeCAD's freecadcmd")
    endif()
    if(NOT EXISTS "${LIBDXFRW_FREECAD_DWG2DXF_EXECUTABLE}")
        message(FATAL_ERROR
            "Set LIBDXFRW_FREECAD_DWG2DXF_EXECUTABLE to the installed "
            "libdxfrw dwg2dxf binary, not the build-tree target")
    endif()
    foreach(_operation IN ITEMS open insert)
libdxfrw_add_test(NAME dwg2dxf_freecad_sat_v1_${_operation}
    COMMAND ${CMAKE_COMMAND} "-DFREECADCMD=${LIBDXFRW_FREECADCMD_EXECUTABLE}" "-DDWG2DXF=${LIBDXFRW_FREECAD_DWG2DXF_EXECUTABLE}" "-DBUILD_DWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DSAMPLE=${LIBDXFRW_SAT_V1_DWG}" "-DREFERENCE_DXF=${LIBDXFRW_SAT_V1_REFERENCE_DXF}" "-DCOMPARATOR=$<TARGET_FILE:libdxfrw_modeler_sat_dxf_compare>" "-DIMPORT_CHECK_MACRO=${CMAKE_CURRENT_SOURCE_DIR}/freecad_dwg2dxf_import_check.FCMacro" "-DOPERATION=${_operation}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_freecad_sat_v1_runtime_test.cmake.in
    LABELS "freecad;modeler;external;integration"
    TIMEOUT 240)

    endforeach()
endif()

# External AC1027 ACDSDATA handoff qualification. The caller supplies the DWG,
# installed converter, its expected digest, and a pinned FreeCAD 1.1.3 runtime.
# No drawing or generated output is added to the source tree. This deliberately
# checks converter handoff plus FreeCAD's current unsupported-3DSOLID outcome,
# not FreeCAD B-rep support. An optional libdxfrw DXF baseline enables the
# stricter, separately maintained ACDSDATA/proxy/SAB round-trip checker.
option(LIBDXFRW_ENABLE_FREECAD_ACDS_RUNTIME_CONTROL
    "Enable the opt-in external AC1027 ACDSDATA FreeCAD open/insert handoff check" OFF)
set(LIBDXFRW_ACDS_DWG "" CACHE FILEPATH
    "Caller-supplied AC1027 DWG with one 3DSOLID and ACDSDATA")
set(LIBDXFRW_ACDS_INSTALLED_DWG2DXF "" CACHE FILEPATH
    "Installed libdxfrw dwg2dxf executable to qualify in FreeCAD")
set(LIBDXFRW_ACDS_INSTALLED_SHA256 "" CACHE STRING
    "Expected SHA-256 of the installed ACDSDATA dwg2dxf executable")
set(LIBDXFRW_ACDS_FREECAD_REVISION "" CACHE STRING
    "Exact FreeCAD 1.1.3 App.Version()[7] revision to qualify")
set(LIBDXFRW_ACDS_BASELINE_DXF "" CACHE FILEPATH
    "Optional caller-supplied libdxfrw AC1027 DXF for strict ACDSDATA comparison")
if(LIBDXFRW_ENABLE_FREECAD_ACDS_RUNTIME_CONTROL)
    libdxfrw_require_test_cli(LIBDXFRW_ENABLE_FREECAD_ACDS_RUNTIME_CONTROL)
    foreach(_acds_path IN ITEMS LIBDXFRW_ACDS_DWG
            LIBDXFRW_ACDS_INSTALLED_DWG2DXF LIBDXFRW_FREECADCMD_EXECUTABLE)
        if(NOT EXISTS "${${_acds_path}}")
            message(FATAL_ERROR
                "FreeCAD ACDSDATA control requires existing ${_acds_path}")
        endif()
    endforeach()
    string(LENGTH "${LIBDXFRW_ACDS_INSTALLED_SHA256}" _acds_sha_length)
    if(NOT _acds_sha_length EQUAL 64
            OR NOT LIBDXFRW_ACDS_INSTALLED_SHA256 MATCHES "^[0-9a-fA-F]+$")
        message(FATAL_ERROR
            "Set LIBDXFRW_ACDS_INSTALLED_SHA256 to the installed binary's exact SHA-256")
    endif()
    string(LENGTH "${LIBDXFRW_ACDS_FREECAD_REVISION}" _acds_revision_length)
    if(NOT _acds_revision_length EQUAL 40
            OR NOT LIBDXFRW_ACDS_FREECAD_REVISION MATCHES "^[0-9a-fA-F]+$")
        message(FATAL_ERROR
            "Set LIBDXFRW_ACDS_FREECAD_REVISION to the pinned FreeCAD 1.1.3 Git revision")
    endif()
    if(LIBDXFRW_ACDS_BASELINE_DXF)
        if(NOT EXISTS "${LIBDXFRW_ACDS_BASELINE_DXF}")
            message(FATAL_ERROR
                "LIBDXFRW_ACDS_BASELINE_DXF must name an existing external DXF")
        endif()
        find_package(Python3 COMPONENTS Interpreter REQUIRED)
    endif()
    foreach(_operation IN ITEMS open insert)
libdxfrw_add_test(NAME dwg2dxf_freecad_acds_${_operation}_handoff
    COMMAND ${CMAKE_COMMAND} "-DFREECADCMD=${LIBDXFRW_FREECADCMD_EXECUTABLE}" "-DDWG2DXF=${LIBDXFRW_ACDS_INSTALLED_DWG2DXF}" "-DBUILD_DWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DSAMPLE=${LIBDXFRW_ACDS_DWG}" "-DEXPECTED_SHA256=${LIBDXFRW_ACDS_INSTALLED_SHA256}" "-DFREECAD_REVISION=${LIBDXFRW_ACDS_FREECAD_REVISION}" "-DBASELINE_DXF=${LIBDXFRW_ACDS_BASELINE_DXF}" "-DPYTHON=${Python3_EXECUTABLE}" "-DACDS_CHECKER=${CMAKE_CURRENT_SOURCE_DIR}/check_acds_roundtrip.py" "-DIMPORT_MACRO=${CMAKE_CURRENT_SOURCE_DIR}/freecad_dwg2dxf_acds_check.FCMacro" "-DOPERATION=${_operation}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_freecad_acds_runtime_test.cmake
    LABELS "freecad;acds;AC1027;external;integration"
    TIMEOUT 240)

    endforeach()
endif()

# Optional failure-path qualification through FreeCAD's real Draft wrapper.
# FreeCAD currently treats output-file existence as conversion success, so this
# confirms that a failing installed converter cannot hand off a partial DXF.
# The malformed DWG is created locally beneath system temp; FreeCAD stays out
# of default CI.
option(LIBDXFRW_ENABLE_FREECAD_FAILURE_CONTROL
    "Enable the opt-in FreeCAD DWG conversion failure-path check" OFF)
if(LIBDXFRW_ENABLE_FREECAD_FAILURE_CONTROL)
    libdxfrw_require_test_cli(LIBDXFRW_ENABLE_FREECAD_FAILURE_CONTROL)
    if(NOT EXISTS "${LIBDXFRW_FREECADCMD_EXECUTABLE}")
        message(FATAL_ERROR
            "LIBDXFRW_ENABLE_FREECAD_FAILURE_CONTROL requires "
            "LIBDXFRW_FREECADCMD_EXECUTABLE")
    endif()
    if(NOT EXISTS "${LIBDXFRW_FREECAD_DWG2DXF_EXECUTABLE}")
        message(FATAL_ERROR
            "LIBDXFRW_ENABLE_FREECAD_FAILURE_CONTROL requires the installed "
            "LIBDXFRW_FREECAD_DWG2DXF_EXECUTABLE")
    endif()
libdxfrw_add_test(NAME dwg2dxf_freecad_failed_conversion
    COMMAND ${CMAKE_COMMAND} "-DFREECADCMD=${LIBDXFRW_FREECADCMD_EXECUTABLE}" "-DDWG2DXF=${LIBDXFRW_FREECAD_DWG2DXF_EXECUTABLE}" "-DBUILD_DWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DIMPORT_CHECK_MACRO=${CMAKE_CURRENT_SOURCE_DIR}/freecad_dwg2dxf_import_check.FCMacro" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_freecad_dwg2dxf_failure_test.cmake
    LABELS "freecad;external;integration"
    TIMEOUT 120)

endif()

# Bridge the positive nonzero-Z FreeCAD geometry control through the installed
# artifact. The ordinary fast CLI checks above remain dependency-free.
option(LIBDXFRW_ENABLE_FREECAD_INSTALLED_3D_LINE_CONTROL
    "Enable installed dwg2dxf FreeCAD 3D LINE open/insert checks" OFF)
if(LIBDXFRW_ENABLE_FREECAD_INSTALLED_3D_LINE_CONTROL)
    libdxfrw_require_test_cli(LIBDXFRW_ENABLE_FREECAD_INSTALLED_3D_LINE_CONTROL)
    find_program(LIBDXFRW_DWGADD_EXECUTABLE NAMES dwgadd)
    if(NOT LIBDXFRW_DWGADD_EXECUTABLE)
        message(FATAL_ERROR
            "LIBDXFRW_ENABLE_FREECAD_INSTALLED_3D_LINE_CONTROL requires LibreDWG dwgadd")
    endif()
    if(NOT EXISTS "${LIBDXFRW_FREECADCMD_EXECUTABLE}")
        message(FATAL_ERROR
            "Set LIBDXFRW_FREECADCMD_EXECUTABLE to FreeCAD's freecadcmd")
    endif()
    if(NOT EXISTS "${LIBDXFRW_FREECAD_DWG2DXF_EXECUTABLE}")
        message(FATAL_ERROR
            "Set LIBDXFRW_FREECAD_DWG2DXF_EXECUTABLE to the installed dwg2dxf")
    endif()

    foreach(_operation IN ITEMS open insert)
libdxfrw_add_test(NAME dwg2dxf_freecad_installed_3d_line_${_operation}
    COMMAND ${CMAKE_COMMAND} "-DFREECADCMD=${LIBDXFRW_FREECADCMD_EXECUTABLE}" "-DDWG2DXF=${LIBDXFRW_FREECAD_DWG2DXF_EXECUTABLE}" "-DBUILD_DWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DDWGADD=${LIBDXFRW_DWGADD_EXECUTABLE}" "-DRECIPE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dwg/ac1015_3d_line_control.dwgadd" "-DIMPORT_CHECK_MACRO=${CMAKE_CURRENT_SOURCE_DIR}/freecad_dwg2dxf_import_check.FCMacro" "-DOPERATION=${_operation}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_freecad_installed_3d_line_test.cmake
    LABELS "freecad;installed;generated;integration"
    TIMEOUT 180)

    endforeach()
endif()

# Native Linux/Windows qualification uses the same locally generated AC1021
# 3D LINE source and strict converter preflight as the desktop control above.
# Keep it opt-in: it launches the pinned FreeCAD consumer twice (open/insert)
# and is intended for manual platform qualification, not every fast CI run.
option(LIBDXFRW_ENABLE_FREECAD_GENERATED_AC1021_LINE_CONTROL
    "Enable pinned FreeCAD checks using the generated AC1021 3D LINE control" OFF)
set(LIBDXFRW_FREECAD_EXPECTED_REVISION
    "4fd3bf320d9566a27e60069fc8387448aaa3a094" CACHE STRING
    "Expected FreeCAD source revision for native integration checks")
if(LIBDXFRW_ENABLE_FREECAD_GENERATED_AC1021_LINE_CONTROL)
    libdxfrw_require_test_cli(LIBDXFRW_ENABLE_FREECAD_GENERATED_AC1021_LINE_CONTROL)
    if(NOT EXISTS "${LIBDXFRW_FREECADCMD_EXECUTABLE}")
        message(FATAL_ERROR
            "Set LIBDXFRW_FREECADCMD_EXECUTABLE to FreeCAD's FreeCADCmd/freecadcmd")
    endif()
    if(NOT EXISTS "${LIBDXFRW_FREECAD_DWG2DXF_EXECUTABLE}")
        message(FATAL_ERROR
            "Set LIBDXFRW_FREECAD_DWG2DXF_EXECUTABLE to the installed dwg2dxf")
    endif()
    foreach(_operation IN ITEMS open insert)
libdxfrw_add_test(NAME dwg2dxf_freecad_generated_ac1021_line_${_operation}
    COMMAND ${CMAKE_COMMAND} "-DFREECADCMD=${LIBDXFRW_FREECADCMD_EXECUTABLE}" "-DDWG2DXF=${LIBDXFRW_FREECAD_DWG2DXF_EXECUTABLE}" "-DBUILD_DWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DDWG_SOURCE_GENERATOR=$<TARGET_FILE:libdxfrw_dwg_local_roundtrip>" -DEXPECTED_MAGIC_HEX=414331303231 "-DIMPORT_CHECK_MACRO=${CMAKE_CURRENT_SOURCE_DIR}/freecad_dwg2dxf_import_check.FCMacro" "-DOPERATION=${_operation}" -DINPUT_PATH_UNICODE=ON "-DEXPECTED_FREECAD_REVISION=${LIBDXFRW_FREECAD_EXPECTED_REVISION}" -DEXPECTED_LINE_BOUNDS=[[1,2,3,4,5,6]] -DEXPECTED_LINE_ENDPOINTS=[[[1,2,3],[4,5,6]]] -P ${CMAKE_CURRENT_SOURCE_DIR}/run_freecad_installed_3d_line_test.cmake
    LABELS "freecad;installed;generated;integration;AC1021;platform"
    TIMEOUT 180)

    endforeach()
endif()

# A locally generated mixed 2D/3D primitive source broadens the native
# consumer check beyond a single LINE while keeping exact geometry assertions.
option(LIBDXFRW_ENABLE_FREECAD_GENERATED_AC1021_PRIMITIVE_CONTROL
    "Enable FreeCAD open/insert checks for generated AC1021, AC1024, and AC1032 2D/3D primitives" OFF)
if(LIBDXFRW_ENABLE_FREECAD_GENERATED_AC1021_PRIMITIVE_CONTROL)
    libdxfrw_require_test_cli(LIBDXFRW_ENABLE_FREECAD_GENERATED_AC1021_PRIMITIVE_CONTROL)
    if(NOT EXISTS "${LIBDXFRW_FREECADCMD_EXECUTABLE}")
        message(FATAL_ERROR
            "Set LIBDXFRW_FREECADCMD_EXECUTABLE to FreeCAD's FreeCADCmd/freecadcmd")
    endif()
    if(NOT EXISTS "${LIBDXFRW_FREECAD_DWG2DXF_EXECUTABLE}")
        message(FATAL_ERROR
            "Set LIBDXFRW_FREECAD_DWG2DXF_EXECUTABLE to the installed dwg2dxf")
    endif()
    foreach(_version IN ITEMS AC1021 AC1024 AC1032)
        if(_version STREQUAL "AC1021")
            set(_magic_hex 414331303231)
        elseif(_version STREQUAL "AC1024")
            set(_magic_hex 414331303234)
        else()
            set(_magic_hex 414331303332)
        endif()
        string(TOLOWER "${_version}" _version_lc)
        foreach(_operation IN ITEMS open insert)
libdxfrw_add_test(NAME dwg2dxf_freecad_generated_${_version_lc}_primitives_${_operation}
    COMMAND ${CMAKE_COMMAND} "-DFREECADCMD=${LIBDXFRW_FREECADCMD_EXECUTABLE}" "-DDWG2DXF=${LIBDXFRW_FREECAD_DWG2DXF_EXECUTABLE}" "-DBUILD_DWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DDWG_SOURCE_GENERATOR=$<TARGET_FILE:libdxfrw_dwg_local_roundtrip>" "-DDWG_SOURCE_VERSION=${_version}" "-DEXPECTED_MAGIC_HEX=${_magic_hex}" "-DEXPECTED_FREECAD_REVISION=${LIBDXFRW_FREECAD_EXPECTED_REVISION}" "-DEXPECT_3DFACE=unsupported" "-DEXPECT_SOLID=unsupported" "-DEXPECTED_PRIMITIVE_COUNTS=POINT:1,LINE:1,CIRCLE:1,ARC:1,ELLIPSE:1,LWPOLYLINE:1,POLYLINE:3,3DFACE:1,SOLID:1,SPLINE:1" "-DEXPECTED_PRIMITIVE_SHAPES=1,2,3,4,5,6,1,2,5.196152422706632,0|7.5,8.5,12,12.5,13.5,12,1,1,15.707963267948966,0|14.10362826838344,14.86591385739083,15,16.391193475987258,17.32144616774455,15,1,2,3.5,0|22,25,28,30,29,28,1,1,19.37689644109535,0|16,17,0,18,20,0,2,3,5,0|21,22,23,21,22,23,0,1,0,0|61,62,1,70,68,8,3,4,14.649695377207546,0|91,92,0,95,96,0,4,4,16,0|0,0,0,0,0,0,1,2,7.880049135263712,1" "-DEXPECTED_FREECAD_POLYFACE={\"triangles\":2,\"bounds\":[121,122,1,124,126,8],\"points\":[[121,122,1],[124,122,4],[124,126,8],[121,126,5]]}" "-DEXPECTED_SPLINE_SAMPLES=[[0,31,32,33],[0.5,33,34.5,35],[1,35,32,37]]" "-DEXPECTED_POLYLINE_POINTS=[[61,62,1],[64,62,4],[65,66,5],[70,68,8]]" "-DEXPECTED_CLOSED_2D_POLYLINE_POINTS=[[91,92,0],[95,92,0],[95,96,0],[91,96,0]]" "-DIMPORT_CHECK_MACRO=${CMAKE_CURRENT_SOURCE_DIR}/freecad_dwg2dxf_import_check.FCMacro" "-DOPERATION=${_operation}" -DINPUT_PATH_UNICODE=ON -P ${CMAKE_CURRENT_SOURCE_DIR}/run_freecad_installed_3d_line_test.cmake
    LABELS "freecad;installed;generated;integration;${_version};platform;primitives"
    TIMEOUT 180)

        endforeach()
    endforeach()
    add_test(
        NAME freecad_dxf_minsert_direct_import_diagnostic
        COMMAND "${LIBDXFRW_FREECADCMD_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/freecad_dxf_minsert_import_check.FCMacro"
    )
    set_tests_properties(freecad_dxf_minsert_direct_import_diagnostic PROPERTIES
        ENVIRONMENT
            "LIBDXFRW_FREECAD_DXF=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dxf/ac1015_minsert_freecad_control.dxf"
        LABELS "freecad;native;diagnostic;AC1015"
        TIMEOUT 120
    )
endif()

option(LIBDXFRW_ENABLE_FREECAD_LEGACY_POLYFACE_CONTROL
    "Enable FreeCAD legacy Python importer POLYFACE open/insert checks" OFF)
set(LIBDXFRW_FREECAD_LEGACY_DXF_ADDON_DIR "" CACHE PATH
    "Explicit local Draft-dxf-importer module directory (no automatic download)")
if(LIBDXFRW_ENABLE_FREECAD_LEGACY_POLYFACE_CONTROL)
    libdxfrw_require_test_cli(LIBDXFRW_ENABLE_FREECAD_LEGACY_POLYFACE_CONTROL)
    foreach(_required IN ITEMS
            LIBDXFRW_FREECADCMD_EXECUTABLE
            LIBDXFRW_FREECAD_DWG2DXF_EXECUTABLE
            LIBDXFRW_FREECAD_LEGACY_DXF_ADDON_DIR)
        if(NOT DEFINED ${_required} OR "${${_required}}" STREQUAL "")
            message(FATAL_ERROR "${_required} must be set for the legacy POLYFACE control")
        endif()
    endforeach()
    foreach(_module IN ITEMS
            dxfReader.py dxfLibrary.py dxfColorMap.py dxfImportObjects.py)
        if(NOT EXISTS "${LIBDXFRW_FREECAD_LEGACY_DXF_ADDON_DIR}/${_module}")
            message(FATAL_ERROR
                "Missing ${_module} under LIBDXFRW_FREECAD_LEGACY_DXF_ADDON_DIR")
        endif()
    endforeach()
    foreach(_required IN ITEMS
            LIBDXFRW_FREECADCMD_EXECUTABLE
            LIBDXFRW_FREECAD_DWG2DXF_EXECUTABLE)
        if(NOT EXISTS "${${_required}}")
            message(FATAL_ERROR "${_required} does not exist: ${${_required}}")
        endif()
    endforeach()
    foreach(_version IN ITEMS AC1021 AC1024 AC1032)
        string(HEX "${_version}" _magic)
        string(TOLOWER "${_version}" _version_lower)
        foreach(_operation IN ITEMS open insert)
            if(_version STREQUAL "AC1021")
                # Preserve the original names for existing callers.
                set(_test_name dwg2dxf_freecad_legacy_polyface_${_operation})
            else()
                set(_test_name dwg2dxf_freecad_legacy_polyface_${_version_lower}_${_operation})
            endif()
libdxfrw_add_test(NAME ${_test_name}
    COMMAND ${CMAKE_COMMAND} "-DFREECADCMD=${LIBDXFRW_FREECADCMD_EXECUTABLE}" "-DDWG2DXF=${LIBDXFRW_FREECAD_DWG2DXF_EXECUTABLE}" "-DBUILD_DWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DDWG_SOURCE_GENERATOR=$<TARGET_FILE:libdxfrw_dwg_local_roundtrip>" "-DDWG_SOURCE_VERSION=${_version}" "-DEXPECTED_MAGIC_HEX=${_magic}" "-DIMPORT_CHECK_MACRO=${CMAKE_CURRENT_SOURCE_DIR}/freecad_legacy_polyface_import_check.FCMacro" -DIMPORT_CHECK_MODE=legacy_polyface "-DFREECAD_LEGACY_DXF_ADDON_DIR=${LIBDXFRW_FREECAD_LEGACY_DXF_ADDON_DIR}" "-DOPERATION=${_operation}" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_freecad_installed_3d_line_test.cmake
    LABELS "freecad;installed;generated;integration;${_version};platform;legacy;polyface"
    TIMEOUT 180)

        endforeach()
    endforeach()
endif()

# Exercise the current shared build after CMake installs it into a relocatable
# prefix, then reuse the installed-artifact FreeCAD geometry harness. CMake's
# install step rewrites the executable RPATH, so this must be a distinct
# attribution path from the byte-identical static/install test above.
option(LIBDXFRW_ENABLE_FREECAD_SHARED_INSTALLED_3D_LINE_CONTROL
    "Enable FreeCAD open/insert checks against this shared build's isolated install" OFF)
if(LIBDXFRW_ENABLE_FREECAD_SHARED_INSTALLED_3D_LINE_CONTROL)
    libdxfrw_require_test_cli(LIBDXFRW_ENABLE_FREECAD_SHARED_INSTALLED_3D_LINE_CONTROL)
    if(NOT BUILD_SHARED_LIBS OR NOT UNIX)
        message(FATAL_ERROR
            "LIBDXFRW_ENABLE_FREECAD_SHARED_INSTALLED_3D_LINE_CONTROL requires a shared Unix build")
    endif()
    if(NOT EXISTS "${LIBDXFRW_FREECADCMD_EXECUTABLE}")
        message(FATAL_ERROR
            "Set LIBDXFRW_FREECADCMD_EXECUTABLE to FreeCAD's freecadcmd")
    endif()
    find_program(LIBDXFRW_DWGADD_EXECUTABLE NAMES dwgadd)
    if(NOT LIBDXFRW_DWGADD_EXECUTABLE)
        message(FATAL_ERROR
            "LIBDXFRW_ENABLE_FREECAD_SHARED_INSTALLED_3D_LINE_CONTROL requires LibreDWG dwgadd")
    endif()

    foreach(_operation IN ITEMS open insert)
libdxfrw_add_test(NAME dwg2dxf_freecad_shared_installed_3d_line_${_operation}
    COMMAND ${CMAKE_COMMAND} "-DBUILD_DIR=${CMAKE_BINARY_DIR}" "-DBUILD_DWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DFREECADCMD=${LIBDXFRW_FREECADCMD_EXECUTABLE}" "-DDWGADD=${LIBDXFRW_DWGADD_EXECUTABLE}" "-DRECIPE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dwg/ac1015_3d_line_control.dwgadd" "-DIMPORT_CHECK_MACRO=${CMAKE_CURRENT_SOURCE_DIR}/freecad_dwg2dxf_import_check.FCMacro" "-DOPERATION=${_operation}" "-DINSTALL_BINDIR=${CMAKE_INSTALL_BINDIR}" "-DINSTALL_LIBDIR=${CMAKE_INSTALL_LIBDIR}" "-DEXECUTABLE_SUFFIX=${CMAKE_EXECUTABLE_SUFFIX}" "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}" "-DCMAKE_CONFIG=$<CONFIG>" -DBUILD_SHARED_LIBS=ON -P "${CMAKE_CURRENT_SOURCE_DIR}/run_freecad_shared_installed_3d_line_test.cmake"
    LABELS "freecad;shared;installed;generated;integration"
    TIMEOUT 300)

    endforeach()
endif()

# Qualify the ordinary FreeCAD Automatic preference separately. Unlike the
# LibreDWG-only controls above, keep real ODA/QCAD resolvers enabled and assert
# that the installed dwg2dxf succeeds before either fallback is launched.
option(LIBDXFRW_ENABLE_FREECAD_AUTOMATIC_3D_LINE_CONTROL
    "Enable FreeCAD Automatic-mode dwg2dxf 3D LINE open/insert checks" OFF)
if(LIBDXFRW_ENABLE_FREECAD_AUTOMATIC_3D_LINE_CONTROL)
    libdxfrw_require_test_cli(LIBDXFRW_ENABLE_FREECAD_AUTOMATIC_3D_LINE_CONTROL)
    find_program(LIBDXFRW_DWGADD_EXECUTABLE NAMES dwgadd)
    if(NOT LIBDXFRW_DWGADD_EXECUTABLE)
        message(FATAL_ERROR
            "LIBDXFRW_ENABLE_FREECAD_AUTOMATIC_3D_LINE_CONTROL requires LibreDWG dwgadd")
    endif()
    if(NOT EXISTS "${LIBDXFRW_FREECADCMD_EXECUTABLE}")
        message(FATAL_ERROR
            "Set LIBDXFRW_FREECADCMD_EXECUTABLE to FreeCAD's freecadcmd")
    endif()
    if(NOT EXISTS "${LIBDXFRW_FREECAD_DWG2DXF_EXECUTABLE}")
        message(FATAL_ERROR
            "Set LIBDXFRW_FREECAD_DWG2DXF_EXECUTABLE to the installed dwg2dxf")
    endif()

    foreach(_operation IN ITEMS open insert)
libdxfrw_add_test(NAME dwg2dxf_freecad_automatic_3d_line_${_operation}
    COMMAND ${CMAKE_COMMAND} "-DFREECADCMD=${LIBDXFRW_FREECADCMD_EXECUTABLE}" "-DDWG2DXF=${LIBDXFRW_FREECAD_DWG2DXF_EXECUTABLE}" "-DBUILD_DWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DDWGADD=${LIBDXFRW_DWGADD_EXECUTABLE}" "-DRECIPE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dwg/ac1015_3d_line_control.dwgadd" "-DIMPORT_CHECK_MACRO=${CMAKE_CURRENT_SOURCE_DIR}/freecad_dwg2dxf_import_check.FCMacro" "-DOPERATION=${_operation}" "-DDWG_CONVERSION_MODE=0" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_freecad_installed_3d_line_test.cmake
    LABELS "freecad;automatic;installed;generated;integration"
    TIMEOUT 180)

    endforeach()
endif()

# Optional AC1027 POINT qualification using a caller-supplied AutoCAD 2016
# sample. The DWG stays outside this repository; only test code is committed.
option(LIBDXFRW_ENABLE_FREECAD_AUTOCAD_POINT3D_CONTROL
    "Enable the external AutoCAD AC1027 3D POINT FreeCAD control" OFF)
set(LIBDXFRW_AUTOCAD_POINT3D_DWG "" CACHE FILEPATH
    "External AutoCAD 2016 AC1027 DWG containing POINT (50,50,50)")
if(LIBDXFRW_ENABLE_FREECAD_AUTOCAD_POINT3D_CONTROL)
    libdxfrw_require_test_cli(LIBDXFRW_ENABLE_FREECAD_AUTOCAD_POINT3D_CONTROL)
    if(NOT EXISTS "${LIBDXFRW_AUTOCAD_POINT3D_DWG}")
        message(FATAL_ERROR
            "Set LIBDXFRW_AUTOCAD_POINT3D_DWG to the external point3d_2013.dwg")
    endif()
    if(NOT EXISTS "${LIBDXFRW_FREECADCMD_EXECUTABLE}")
        message(FATAL_ERROR
            "Set LIBDXFRW_FREECADCMD_EXECUTABLE to FreeCAD's freecadcmd")
    endif()
    if(NOT EXISTS "${LIBDXFRW_FREECAD_DWG2DXF_EXECUTABLE}")
        message(FATAL_ERROR
            "Set LIBDXFRW_FREECAD_DWG2DXF_EXECUTABLE to the installed dwg2dxf")
    endif()
libdxfrw_add_test(NAME dwg2dxf_freecad_autocad_ac1027_point3d
    COMMAND ${CMAKE_COMMAND} "-DFREECADCMD=${LIBDXFRW_FREECADCMD_EXECUTABLE}" "-DDWG2DXF=${LIBDXFRW_FREECAD_DWG2DXF_EXECUTABLE}" "-DBUILD_DWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DSAMPLE=${LIBDXFRW_AUTOCAD_POINT3D_DWG}" "-DEXPECTED_SHA256=839297daa100c318d5afbfa128145d2c4782300650c86b2ab58b34cf6fe1aba4" "-DIMPORT_CHECK_MACRO=${CMAKE_CURRENT_SOURCE_DIR}/freecad_dwg2dxf_3d_point_check.FCMacro" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_freecad_autocad_point3d_test.cmake
    LABELS "freecad;external;autocad;AC1027;integration"
    TIMEOUT 180)

endif()

# Optional locally generated DWG control for the FreeCAD nonzero-Z path.
# LibreDWG dwgadd and FreeCAD remain external integration tools, not required
# dependencies of the normal build/test configuration.
option(LIBDXFRW_ENABLE_DWGADD_FREECAD_CONTROL
    "Enable the LibreDWG-generated FreeCAD 3D LINE converter control" OFF)
if(LIBDXFRW_ENABLE_DWGADD_FREECAD_CONTROL)
    libdxfrw_require_test_cli(LIBDXFRW_ENABLE_DWGADD_FREECAD_CONTROL)
    find_program(LIBDXFRW_DWGADD_EXECUTABLE NAMES dwgadd)
    if(NOT LIBDXFRW_DWGADD_EXECUTABLE)
        message(FATAL_ERROR
            "LIBDXFRW_ENABLE_DWGADD_FREECAD_CONTROL requires LibreDWG dwgadd")
    endif()
libdxfrw_add_test(NAME dwg2dxf_freecad_3d_line_cli
    COMMAND ${CMAKE_COMMAND} -DDWGADD=${LIBDXFRW_DWGADD_EXECUTABLE} -DDWG2DXF=$<TARGET_FILE:dwg2dxf> -DRECIPE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dwg/ac1015_3d_line_control.dwgadd -DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/run_freecad_3d_line_cli_test.cmake
    LABELS "dwg_read;freecad;cli;fast;generated")

libdxfrw_add_test(NAME dwg2dxf_freecad_3d_point_cli
    COMMAND ${CMAKE_COMMAND} -DDWGADD=${LIBDXFRW_DWGADD_EXECUTABLE} -DDWG2DXF=$<TARGET_FILE:dwg2dxf> -DRECIPE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dwg/ac1015_3d_point_freecad_control.dwgadd -DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/run_freecad_3d_point_cli_test.cmake
    LABELS "dwg_read;freecad;cli;fast;generated")

libdxfrw_add_test(NAME dwg2dxf_freecad_3d_arc_circle_cli
    COMMAND ${CMAKE_COMMAND} -DDWGADD=${LIBDXFRW_DWGADD_EXECUTABLE} -DDWG2DXF=$<TARGET_FILE:dwg2dxf> -DRECIPE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dwg/ac1015_arc_circle_freecad_control.dwgadd -DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/run_freecad_3d_arc_circle_cli_test.cmake
    LABELS "dwg_read;freecad;cli;fast;generated")

libdxfrw_add_test(NAME dwg2dxf_freecad_3d_ellipse_cli
    COMMAND ${CMAKE_COMMAND} -DDWGADD=${LIBDXFRW_DWGADD_EXECUTABLE} -DDWG2DXF=$<TARGET_FILE:dwg2dxf> -DRECIPE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dwg/ac1015_ellipse_freecad_control.dwgadd -DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/run_freecad_3d_ellipse_dwggenerated_cli_test.cmake
    LABELS "dwg_read;freecad;cli;fast;generated")

libdxfrw_add_test(NAME dwg2dxf_freecad_3d_polyline_cli
    COMMAND ${CMAKE_COMMAND} -DDWGADD=${LIBDXFRW_DWGADD_EXECUTABLE} -DDWG2DXF=$<TARGET_FILE:dwg2dxf> -DRECIPE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dwg/ac1015_3d_polyline_freecad_control.dwgadd -DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/run_freecad_3d_polyline_cli_test.cmake
    LABELS "dwg_read;freecad;cli;fast;generated")

    foreach(_classic_family mesh pface pface_multiface)
libdxfrw_add_test(NAME dwg2dxf_freecad_3d_${_classic_family}_cli
    COMMAND ${CMAKE_COMMAND} -DDWGADD=${LIBDXFRW_DWGADD_EXECUTABLE} -DDWG2DXF=$<TARGET_FILE:dwg2dxf> -DRECIPE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dwg/ac1015_${_classic_family}_freecad_control.dwgadd -DFAMILY=${_classic_family} -DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/run_freecad_classic_polyline_cli_test.cmake
    LABELS "dwg_read;freecad;cli;fast;generated")

    endforeach()
endif()

# Optional independent-writer DWG controls for FreeCAD entity routes.
# DXF sources are locally authored; ODA and FreeCAD remain external tools and
# are not dependencies of the normal build/test configuration.
option(LIBDXFRW_ENABLE_ODAFILECONVERTER_FREECAD_CONTROL
    "Enable ODA-generated FreeCAD 3D converter controls" OFF)
if(LIBDXFRW_ENABLE_ODAFILECONVERTER_FREECAD_CONTROL)
    libdxfrw_require_test_cli(LIBDXFRW_ENABLE_ODAFILECONVERTER_FREECAD_CONTROL)
    find_program(LIBDXFRW_ODAFILECONVERTER_EXECUTABLE NAMES ODAFileConverter)
    find_program(LIBDXFRW_LIBREDWG_DWGREAD_EXECUTABLE NAMES dwgread)
    if(NOT LIBDXFRW_ODAFILECONVERTER_EXECUTABLE)
        message(FATAL_ERROR
            "LIBDXFRW_ENABLE_ODAFILECONVERTER_FREECAD_CONTROL requires ODAFileConverter; "
            "set LIBDXFRW_ODAFILECONVERTER_EXECUTABLE to its path")
    endif()
libdxfrw_add_test(NAME dwg2dxf_freecad_3d_insert_cli
    COMMAND ${CMAKE_COMMAND} -DODAFILECONVERTER=${LIBDXFRW_ODAFILECONVERTER_EXECUTABLE} -DDWG2DXF=$<TARGET_FILE:dwg2dxf> -DSOURCE_DXF=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dxf/ac1015_insert_freecad_control.dxf -DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/run_freecad_3d_insert_cli_test.cmake
    LABELS "dwg_read;freecad;cli;fast;generated;oda")

libdxfrw_add_test(NAME dwg2dxf_freecad_3d_minsert_cli
    COMMAND ${CMAKE_COMMAND} -DODAFILECONVERTER=${LIBDXFRW_ODAFILECONVERTER_EXECUTABLE} -DDWG2DXF=$<TARGET_FILE:dwg2dxf> "-DSOURCE_DXF=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dxf/ac1015_minsert_freecad_control.dxf" -DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/run_freecad_3d_minsert_cli_test.cmake
    LABELS "dwg_read;freecad;cli;fast;generated;oda")

libdxfrw_add_test(NAME dwg2dxf_freecad_3d_spline_cli
    COMMAND ${CMAKE_COMMAND} -DODAFILECONVERTER=${LIBDXFRW_ODAFILECONVERTER_EXECUTABLE} -DDWG2DXF=$<TARGET_FILE:dwg2dxf> "-DSOURCE_DXF=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dxf/ac1015_nonplanar_spline_freecad_control.dxf" -DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/run_freecad_3d_spline_cli_test.cmake
    LABELS "dwg_read;freecad;cli;fast;generated;oda")

libdxfrw_add_test(NAME dwg2dxf_freecad_3d_helix_cli
    COMMAND ${CMAKE_COMMAND} -DODAFILECONVERTER=${LIBDXFRW_ODAFILECONVERTER_EXECUTABLE} -DDWG2DXF=$<TARGET_FILE:dwg2dxf> "-DSOURCE_DXF=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dxf/ac1015_helix_freecad_control.dxf" -DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/run_freecad_3d_helix_cli_test.cmake
    LABELS "dwg_read;freecad;cli;fast;generated;oda")

libdxfrw_add_test(NAME dwg2dxf_freecad_3d_ellipse_oda_cli
    COMMAND ${CMAKE_COMMAND} -DODAFILECONVERTER=${LIBDXFRW_ODAFILECONVERTER_EXECUTABLE} -DDWG2DXF=$<TARGET_FILE:dwg2dxf> "-DSOURCE_DXF=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dxf/ac1015_ellipse_freecad_control.dxf" -DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/run_freecad_3d_ellipse_oda_cli_test.cmake
    LABELS "dwg_read;freecad;cli;fast;generated;oda")

libdxfrw_add_test(NAME dwg2dxf_freecad_3d_solid_oda_cli
    COMMAND ${CMAKE_COMMAND} -DODAFILECONVERTER=${LIBDXFRW_ODAFILECONVERTER_EXECUTABLE} -DDWG2DXF=$<TARGET_FILE:dwg2dxf> "-DSOURCE_DXF=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dxf/ac1015_solid_freecad_control.dxf" -DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/run_freecad_3d_solid_oda_cli_test.cmake
    LABELS "dwg_read;freecad;cli;fast;generated;oda")

libdxfrw_add_test(NAME dwg2dxf_freecad_3dface_oda_cli
    COMMAND ${CMAKE_COMMAND} -DODAFILECONVERTER=${LIBDXFRW_ODAFILECONVERTER_EXECUTABLE} -DDWG2DXF=$<TARGET_FILE:dwg2dxf> "-DSOURCE_DXF=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dxf/ac1015_3dface_freecad_control.dxf" "-DLIBREDWG_DWGREAD=${LIBDXFRW_LIBREDWG_DWGREAD_EXECUTABLE}" -DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/run_freecad_3dface_oda_cli_test.cmake
    LABELS "dwg_read;freecad;cli;fast;generated;oda")

    set(_freecad_3dface_oda_versions
        "ACAD2004|AC1018"
        "ACAD2007|AC1021"
        "ACAD2010|AC1024"
        "ACAD2013|AC1027"
        "ACAD2018|AC1032")
    foreach(_version_pair IN LISTS _freecad_3dface_oda_versions)
        string(REPLACE "|" ";" _version_fields "${_version_pair}")
        list(GET _version_fields 0 _oda_target_version)
        list(GET _version_fields 1 _expected_dwg_version)
libdxfrw_add_test(NAME dwg2dxf_freecad_3dface_${_expected_dwg_version}_oda_cli
    COMMAND ${CMAKE_COMMAND} -DODAFILECONVERTER=${LIBDXFRW_ODAFILECONVERTER_EXECUTABLE} -DDWG2DXF=$<TARGET_FILE:dwg2dxf> "-DSOURCE_DXF=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dxf/ac1015_3dface_freecad_control.dxf" -DODA_TARGET_VERSION=${_oda_target_version} -DEXPECTED_DWG_VERSION=${_expected_dwg_version} "-DLIBREDWG_DWGREAD=${LIBDXFRW_LIBREDWG_DWGREAD_EXECUTABLE}" -DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/run_freecad_3dface_oda_cli_test.cmake
    LABELS "dwg_read;freecad;cli;fast;generated;oda;${_expected_dwg_version}")

    endforeach()
libdxfrw_add_test(NAME dwg2dxf_freecad_2d_lwpolyline_oda_cli
    COMMAND ${CMAKE_COMMAND} -DODAFILECONVERTER=${LIBDXFRW_ODAFILECONVERTER_EXECUTABLE} -DDWG2DXF=$<TARGET_FILE:dwg2dxf> "-DSOURCE_DXF=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dxf/ac1015_lwpolyline_freecad_control.dxf" -DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/run_freecad_2d_lwpolyline_oda_cli_test.cmake
    LABELS "dwg_read;freecad;cli;fast;generated;oda")

libdxfrw_add_test(NAME dwg2dxf_freecad_3d_2d_polyline_ocs_oda_cli
    COMMAND ${CMAKE_COMMAND} -DODAFILECONVERTER=${LIBDXFRW_ODAFILECONVERTER_EXECUTABLE} -DDWG2DXF=$<TARGET_FILE:dwg2dxf> "-DSOURCE_DXF=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dxf/ac1015_2d_polyline_ocs_freecad_control.dxf" -DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/run_freecad_2d_polyline_ocs_oda_cli_test.cmake
    LABELS "dwg_read;freecad;cli;fast;generated;oda")

endif()

# Optional pinned FreeCAD importer-outcome check for one tilted WCS 3DFACE.
# It uses the independent ODA writer control and an installed build-identical
# converter, keeping FreeCAD out of default CI.
option(LIBDXFRW_ENABLE_FREECAD_3DFACE_RUNTIME_CONTROL
    "Enable the opt-in FreeCAD 3DFACE converter/importer outcome check" OFF)
if(LIBDXFRW_ENABLE_FREECAD_3DFACE_RUNTIME_CONTROL)
    libdxfrw_require_test_cli(LIBDXFRW_ENABLE_FREECAD_3DFACE_RUNTIME_CONTROL)
    find_program(LIBDXFRW_ODAFILECONVERTER_EXECUTABLE NAMES ODAFileConverter)
    if(NOT LIBDXFRW_ODAFILECONVERTER_EXECUTABLE)
        message(FATAL_ERROR
            "LIBDXFRW_ENABLE_FREECAD_3DFACE_RUNTIME_CONTROL requires ODAFileConverter")
    endif()
    if(NOT EXISTS "${LIBDXFRW_FREECADCMD_EXECUTABLE}")
        message(FATAL_ERROR
            "Set LIBDXFRW_FREECADCMD_EXECUTABLE to FreeCAD's freecadcmd")
    endif()
    if(NOT EXISTS "${LIBDXFRW_FREECAD_DWG2DXF_EXECUTABLE}")
        message(FATAL_ERROR
            "Set LIBDXFRW_FREECAD_DWG2DXF_EXECUTABLE to the installed dwg2dxf")
    endif()
    foreach(_operation IN ITEMS open insert)
libdxfrw_add_test(NAME dwg2dxf_freecad_3dface_${_operation}_handoff
    COMMAND ${CMAKE_COMMAND} "-DFREECADCMD=${LIBDXFRW_FREECADCMD_EXECUTABLE}" "-DDWG2DXF=${LIBDXFRW_FREECAD_DWG2DXF_EXECUTABLE}" "-DBUILD_DWG2DXF=$<TARGET_FILE:dwg2dxf>" "-DODAFILECONVERTER=${LIBDXFRW_ODAFILECONVERTER_EXECUTABLE}" "-DSOURCE_DXF=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dxf/ac1015_3dface_freecad_control.dxf" "-DIMPORT_CHECK_MACRO=${CMAKE_CURRENT_SOURCE_DIR}/freecad_dwg2dxf_import_check.FCMacro" "-DOPERATION=${_operation}" -DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/run_freecad_3dface_runtime_test.cmake
    LABELS "freecad;installed;generated;integration"
    TIMEOUT 180)

    endforeach()
endif()

# Optional locally-generated oblique OCS ARC/CIRCLE control. The public
# LibreDWG API is required because its dwgadd recipe cannot set point vectors.
option(LIBDXFRW_ENABLE_LIBREDWG_API_FREECAD_CONTROL
    "Enable the LibreDWG API-generated FreeCAD oblique OCS control" OFF)
if(LIBDXFRW_ENABLE_LIBREDWG_API_FREECAD_CONTROL)
    libdxfrw_require_test_cli(LIBDXFRW_ENABLE_LIBREDWG_API_FREECAD_CONTROL)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(LIBREDWG_API REQUIRED IMPORTED_TARGET libredwg)
    add_executable(libdxfrw_freecad_oblique_arc_circle_generator
        fixtures/dwg/create_oblique_arc_circle_freecad_control.c)
    target_link_libraries(libdxfrw_freecad_oblique_arc_circle_generator
        PRIVATE PkgConfig::LIBREDWG_API)
libdxfrw_add_test(NAME dwg2dxf_freecad_3d_oblique_arc_circle_cli
    COMMAND ${CMAKE_COMMAND} -DGENERATOR=$<TARGET_FILE:libdxfrw_freecad_oblique_arc_circle_generator> -DDWG2DXF=$<TARGET_FILE:dwg2dxf> -DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/run_freecad_3d_oblique_arc_circle_cli_test.cmake
    LABELS "dwg_read;freecad;cli;fast;generated;libredwg-api")

endif()

# LibreCAD_3 ABI compatibility check.
# Mirrors LibreCAD_3's DXFimpl override surface; fails to compile if upstream
# introduces a new pure virtual on DRW_Interface or removes/renames a public
# DRW_* field LibreCAD_3 reads. Built as an OBJECT library — no installed
# binary, no link-time impact, just a compile-only ABI gate. See the file
# header in lc3_compat_check.cpp for the sync procedure.
add_library(lc3_compat_check OBJECT
    ${CMAKE_CURRENT_SOURCE_DIR}/lc3_compat_check.cpp
)
target_include_directories(lc3_compat_check PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/src/intern
)
target_compile_features(lc3_compat_check PRIVATE cxx_std_17)

# The public target must carry the language level required by the installed
# headers. Model an older downstream's own requested standard and let dxfrw's
# PUBLIC cxx_std_17 usage requirement raise the effective compile mode. This
# catches regressions that the direct C++17 API facade check above cannot.
add_library(libdxfrw_consumer_cxx17_contract OBJECT
    ${CMAKE_CURRENT_SOURCE_DIR}/consumer_cxx17_contract.cpp
)
set_target_properties(libdxfrw_consumer_cxx17_contract PROPERTIES
    CXX_STANDARD 14
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)
target_link_libraries(libdxfrw_consumer_cxx17_contract PRIVATE dxfrw)

# Exercise a public DRW_Interface sink against locally generated 3D DXF
# records. The probe writes ASCII and binary DXFs at runtime, reads them back
# through dxfRW, and checks that native Z/topology/OCS values reach the sink.
# It deliberately compiles only against the standalone library API; the
# separate lc3_compat_check above remains the older 2D-consumer guard.
add_executable(libdxfrw_3d_consumer_probe
    ${CMAKE_CURRENT_SOURCE_DIR}/semantic_differential_adapter.cpp
)
target_compile_features(libdxfrw_3d_consumer_probe PRIVATE cxx_std_17)
target_compile_options(libdxfrw_3d_consumer_probe
    PRIVATE ${LIBDXFRW_ADAPTER_WARNING_FLAGS})
target_compile_definitions(libdxfrw_3d_consumer_probe PRIVATE
    LIBDXFRW_SEMANTIC_3D_CONSUMER_PROBE=1)
target_include_directories(libdxfrw_3d_consumer_probe PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/src/intern)
target_link_libraries(libdxfrw_3d_consumer_probe PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_3d_consumer_probe
    COMMAND libdxfrw_3d_consumer_probe --self-test
    LABELS "dxf;consumer;fast")


# DXF splinepoints round-trip regression test.
# Verifies Band BC: code 44 (tolfit) + fit points (11/21/31) survive a
# DWG -> DXF -> DXF round-trip. Picks a known-spline-bearing sample.
set(_dxf_roundtrip_spline_sample
    ${CMAKE_CURRENT_SOURCE_DIR}/samples/AC1024/visualization_-_conference_room.dwg
)
if(TARGET dwg2dxf AND EXISTS "${_dxf_roundtrip_spline_sample}")
libdxfrw_add_test(NAME dxf_roundtrip_splinepoints
    COMMAND ${CMAKE_COMMAND} -DDWG2DXF=$<TARGET_FILE:dwg2dxf> -DSPLINE_DWG=${_dxf_roundtrip_spline_sample} -DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/run_dxf_roundtrip_splinepoints_test.cmake
    LABELS "dxf_roundtrip;BC")

endif()

# Distinct diffuse and normal MATERIAL map fields without an explicit marker.
# The sources are authored in the test; no drawing fixture is committed.
add_executable(libdxfrw_material_normal_role_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/material_normal_role_tests.cpp
    ${_libdxfrw_test_adapter_source})
target_compile_features(libdxfrw_material_normal_role_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_material_normal_role_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_material_normal_role_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_material_normal_role_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_material_normal_roles
    COMMAND libdxfrw_material_normal_role_tests
    LABELS "dxf;fast;material;adapter;transaction"
    TIMEOUT 30)


# Text justification in pre-R2018 ATTRIB/ATTDEF subclass records.
add_executable(libdxfrw_attribute_subclass_alignment_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/attribute_subclass_alignment_tests.cpp
    ${_libdxfrw_test_adapter_source})
target_compile_features(libdxfrw_attribute_subclass_alignment_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_attribute_subclass_alignment_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_attribute_subclass_alignment_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_attribute_subclass_alignment_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_attribute_subclass_alignment
    COMMAND libdxfrw_attribute_subclass_alignment_tests
    LABELS "dxf;fast;attribute;adapter"
    TIMEOUT 30)


# Empty optional DIMSTYLE reference vars must not corrupt a repeated CLI pass.
# Explicit null/nonempty lexemes are checked directly, without claiming their
# target closure is qualified. All drawing controls are generated at runtime.
add_executable(libdxfrw_dimstyle_optional_handle_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dimstyle_optional_handle_tests.cpp
    ${_libdxfrw_test_adapter_source})
target_compile_features(libdxfrw_dimstyle_optional_handle_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dimstyle_optional_handle_tests
    PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dimstyle_optional_handle_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dimstyle_optional_handle_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dimstyle_optional_handles
    COMMAND libdxfrw_dimstyle_optional_handle_tests
    LABELS "dxf;fast;adapter")

libdxfrw_add_test(NAME libdxfrw_dimstyle_compatible_resource_remap
    COMMAND libdxfrw_dimstyle_optional_handle_tests --resource-remap
    LABELS "dxf;fast;adapter;resource;transaction"
    TIMEOUT 30)

if(TARGET dwg2dxf)
    foreach(_encoding IN ITEMS ascii binary)
        set(_dimstyle_generate --generate)
        set(_dimstyle_options "")
        if(_encoding STREQUAL "binary")
            set(_dimstyle_generate --generate-binary)
            set(_dimstyle_options -b)
        endif()
libdxfrw_add_test(NAME dwg2dxf_dimstyle_optional_handles_${_encoding}_cli
    COMMAND ${CMAKE_COMMAND} -DADAPTER_TEST=$<TARGET_FILE:libdxfrw_dimstyle_optional_handle_tests> -DDWG2DXF=$<TARGET_FILE:dwg2dxf> -DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR} -DCASE_NAME=dimstyle-optional-handles-${_encoding} -DGENERATE_MODE=${_dimstyle_generate} -DCONVERSION_OPTIONS=${_dimstyle_options} -P ${CMAKE_CURRENT_SOURCE_DIR}/run_dwg2dxf_image_path_test.cmake
    LABELS "dxf;fast;adapter;cli")

    endforeach()
endif()

add_executable(libdxfrw_numeric_locale_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/numeric_locale_tests.cpp
    ${_libdxfrw_test_adapter_source})
target_compile_features(libdxfrw_numeric_locale_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_numeric_locale_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_numeric_locale_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_numeric_locale_tests PRIVATE dxfrw)
add_test(NAME libdxfrw_numeric_locale COMMAND libdxfrw_numeric_locale_tests)
add_test(NAME libdxfrw_numeric_process_locale
    COMMAND libdxfrw_numeric_locale_tests --process-locale)
set_tests_properties(libdxfrw_numeric_locale libdxfrw_numeric_process_locale
    PROPERTIES LABELS "dxf;numeric;fast" TIMEOUT 30)
set_tests_properties(libdxfrw_numeric_process_locale PROPERTIES SKIP_RETURN_CODE 77)
if(TARGET dwg2dxf)
    foreach(_numeric_encoding IN ITEMS ascii binary)
        set(_numeric_generate --generate)
        set(_numeric_options "")
        if(_numeric_encoding STREQUAL "binary")
            set(_numeric_generate --generate-binary)
            set(_numeric_options -b)
        endif()
libdxfrw_add_test(NAME dwg2dxf_numeric_locale_${_numeric_encoding}_cli
    COMMAND ${CMAKE_COMMAND} -DADAPTER_TEST=$<TARGET_FILE:libdxfrw_numeric_locale_tests> -DDWG2DXF=$<TARGET_FILE:dwg2dxf> -DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR} -DCASE_NAME=numeric-locale-${_numeric_encoding} -DGENERATE_MODE=${_numeric_generate} -DCONVERSION_OPTIONS=${_numeric_options} -P ${CMAKE_CURRENT_SOURCE_DIR}/run_dwg2dxf_image_path_test.cmake
    LABELS "dxf;numeric;cli;fast"
    TIMEOUT 30)

    endforeach()
endif()

add_executable(libdxfrw_dwg_class_source_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_class_source_tests.cpp
    ${_libdxfrw_test_adapter_source})
target_compile_features(libdxfrw_dwg_class_source_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_class_source_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_class_source_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_class_source_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_class_source
    COMMAND libdxfrw_dwg_class_source_tests ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dwg ${CMAKE_CURRENT_BINARY_DIR}/class-source
    LABELS "dwg;classes;source;fast"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_dwg_class_source_tail
    COMMAND libdxfrw_dwg_class_source_tests --classes-tail-only
    LABELS "dwg;classes;source;fast"
    TIMEOUT 10)


# Keep this after every local target customization. A differing compile/link
# context must get its own adapter, not silently reuse these object files.
libdxfrw_check_test_adapter_context(
    libdxfrw_dwg2dxf_adapter_tests libdxfrw_block_owner_tests
    libdxfrw_dimstyle_optional_handle_tests libdxfrw_numeric_locale_tests
    libdxfrw_dwg_class_source_tests)
add_test(NAME libdxfrw_adapter_build_context
    COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
        ${CMAKE_CURRENT_SOURCE_DIR}/adapter_build_context_tests.py
        --cmake "${CMAKE_COMMAND}"
        --module "${CMAKE_SOURCE_DIR}/cmake/libdxfrwTestAdapter.cmake"
        --compiler "${CMAKE_CXX_COMPILER}"
        --generator "${CMAKE_GENERATOR}"
        --generator-platform "${CMAKE_GENERATOR_PLATFORM}"
        --generator-toolset "${CMAKE_GENERATOR_TOOLSET}"
        --toolchain "${CMAKE_TOOLCHAIN_FILE}")
set_tests_properties(libdxfrw_adapter_build_context PROPERTIES
    LABELS "fast;build;adapter" TIMEOUT 120)
add_test(NAME libdxfrw_root_adapter_build_context
    COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
        ${CMAKE_CURRENT_SOURCE_DIR}/root_adapter_build_context_tests.py
        --cmake "${CMAKE_COMMAND}"
        --ctest "${CMAKE_CTEST_COMMAND}"
        --module "${CMAKE_SOURCE_DIR}/cmake/libdxfrwRootTestAdapters.cmake"
        --build-dir "${CMAKE_BINARY_DIR}"
        --compiler "${CMAKE_CXX_COMPILER}"
        --generator "${CMAKE_GENERATOR}"
        --generator-platform "${CMAKE_GENERATOR_PLATFORM}"
        --generator-toolset "${CMAKE_GENERATOR_TOOLSET}"
        --generator-instance "${CMAKE_GENERATOR_INSTANCE}"
        --toolchain "${CMAKE_TOOLCHAIN_FILE}"
        --make-program "${CMAKE_MAKE_PROGRAM}"
        --compiler-target "${CMAKE_CXX_COMPILER_TARGET}"
        --sysroot "${CMAKE_SYSROOT}"
        --system-name "${CMAKE_SYSTEM_NAME}"
        --system-version "${CMAKE_SYSTEM_VERSION}"
        --system-processor "${CMAKE_SYSTEM_PROCESSOR}"
        --configuration "$<CONFIG>")
set_tests_properties(libdxfrw_root_adapter_build_context PROPERTIES
    LABELS "fast;build;adapter" TIMEOUT 120)
add_test(NAME libdxfrw_cli_optional_build
    COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
        ${CMAKE_CURRENT_SOURCE_DIR}/cli_optional_build_tests.py
        --source "${CMAKE_SOURCE_DIR}"
        --cmake "${CMAKE_COMMAND}"
        --ctest "${CMAKE_CTEST_COMMAND}"
        --compiler "${CMAKE_CXX_COMPILER}"
        --generator "${CMAKE_GENERATOR}"
        --generator-platform "${CMAKE_GENERATOR_PLATFORM}"
        --generator-toolset "${CMAKE_GENERATOR_TOOLSET}"
        --generator-instance "${CMAKE_GENERATOR_INSTANCE}"
        --toolchain "${CMAKE_TOOLCHAIN_FILE}"
        --make-program "${CMAKE_MAKE_PROGRAM}"
        --compiler-target "${CMAKE_CXX_COMPILER_TARGET}"
        --sysroot "${CMAKE_SYSROOT}"
        --system-name "${CMAKE_SYSTEM_NAME}"
        --system-version "${CMAKE_SYSTEM_VERSION}"
        --system-processor "${CMAKE_SYSTEM_PROCESSOR}"
        --configuration "$<CONFIG>")
set_tests_properties(libdxfrw_cli_optional_build PROPERTIES
    LABELS "fast;build;consumer;cli-optional" TIMEOUT 120)

set(_dwg_test_versions AC1021 AC1024 AC1027 AC1032)

set(_acsh_revolve_sample
    "${CMAKE_CURRENT_SOURCE_DIR}/samples/AC1024/visualization_-_conference_room.dwg")
if(EXISTS "${_acsh_revolve_sample}")
libdxfrw_add_test(NAME dwg_acsh_revolve_opaque_frame_capture
    COMMAND $<TARGET_FILE:libdxfrw_dwg_reader_matrix_tests> --acsh-opaque-frame-capture "${_acsh_revolve_sample}"
    LABELS "dwg_read;AC1024;sample;opaque;3d"
    TIMEOUT 60)

endif()

set(_acsh_failed_sample
    "${CMAKE_CURRENT_SOURCE_DIR}/samples/AC1024/visualization_-_condominium_with_skylight.dwg")
if(EXISTS "${_acsh_failed_sample}")
libdxfrw_add_test(NAME dwg_acsh_failed_frame_retention
    COMMAND $<TARGET_FILE:libdxfrw_dwg_reader_matrix_tests> --acsh-failed-frame-retention "${_acsh_failed_sample}"
    LABELS "dwg_read;AC1024;sample;opaque;3d"
    TIMEOUT 60)

endif()

libdxfrw_add_test(NAME libdxfrw_persistent_manager_prefix_dispatch
    COMMAND libdxfrw_dwg_reader_matrix_tests --persistent-manager-prefix-dispatch
    LABELS "fast;dwg;objects;associative;generated"
    TIMEOUT 15)


libdxfrw_add_test(NAME libdxfrw_persistent_manager_incomplete_body_tail
    COMMAND libdxfrw_dwg_reader_matrix_tests --persistent-manager-incomplete-body-tail
    LABELS "fast;dwg;objects;associative;generated"
    TIMEOUT 15)


libdxfrw_add_test(NAME libdxfrw_security_r2004_system_page_physical_extent
    COMMAND libdxfrw_dwg_reader_matrix_tests --r2004-system-page-physical-extent
    LABELS "fast;security;dwg;system-page;physical-range;AC1018;generated;retry;transaction"
    TIMEOUT 15)


libdxfrw_add_test(NAME libdxfrw_block_record_body_handle_roles
    COMMAND libdxfrw_dwg_reader_matrix_tests --block-record-body-handle-roles
    LABELS "fast;dwg;tables;handles;generated"
    TIMEOUT 15)


libdxfrw_add_test(NAME libdxfrw_ac1027_common_entity_handle_roles
    COMMAND libdxfrw_dwg_reader_matrix_tests --ac1027-common-entity-handle-roles
    LABELS "fast;dwg;entities;handles;generated"
    TIMEOUT 15)


libdxfrw_add_test(NAME libdxfrw_entity_space_from_block_record
    COMMAND libdxfrw_dwg_reader_matrix_tests --entity-space-from-block-record
    LABELS "fast;dwg;entities;ownership;space;generated"
    TIMEOUT 15)


libdxfrw_add_test(NAME libdxfrw_block_control_null_member_diagnostic
    COMMAND libdxfrw_dwg_reader_matrix_tests --control-handle-slots
    LABELS "fast;dwg;tables;integrity;generated"
    TIMEOUT 15)


libdxfrw_add_test(NAME libdxfrw_associative_constraint_group_generated
    COMMAND libdxfrw_dwg_reader_matrix_tests --associative-constraint-group-generated
    LABELS "fast;dwg;objects;associative;generated"
    TIMEOUT 15)


libdxfrw_add_test(NAME libdxfrw_associative_network_action_index_generated
    COMMAND libdxfrw_dwg_reader_matrix_tests --associative-network-action-index-generated
    LABELS "fast;dwg;objects;associative;generated"
    TIMEOUT 15)


add_executable(libdxfrw_assoc_group_registry_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/assoc_group_registry_allocation_tests.cpp)
target_compile_features(libdxfrw_assoc_group_registry_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_assoc_group_registry_allocation_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_assoc_group_registry_allocation_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_assoc_group_registry_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_assoc_group_registry_allocation
    COMMAND libdxfrw_assoc_group_registry_allocation_tests
    LABELS "fast;dwg;associative;constraint-group;transaction"
    TIMEOUT 30)

add_executable(libdxfrw_associative_constraint_group_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/associative_constraint_group_allocation_tests.cpp)
target_compile_features(libdxfrw_associative_constraint_group_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_associative_constraint_group_allocation_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_associative_constraint_group_allocation_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_associative_constraint_group_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_associative_constraint_group_allocation_retry
    COMMAND libdxfrw_associative_constraint_group_allocation_tests
    LABELS "fast;dxf;associative;constraint-group;allocation;transaction;generated"
    TIMEOUT 30)

add_executable(libdxfrw_constraint_group_candidate_api_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/constraint_group_candidate_api_tests.cpp)
target_compile_features(libdxfrw_constraint_group_candidate_api_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_constraint_group_candidate_api_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_constraint_group_candidate_api_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_constraint_group_candidate_api_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_constraint_group_candidate_api
    COMMAND libdxfrw_constraint_group_candidate_api_tests
    LABELS "fast;dwg;associative;constraint-group;generated"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_constraint_group_ac1032_candidate_generated
    COMMAND libdxfrw_dwg_reader_matrix_tests --constraint-group-ac1032-candidate-generated
    LABELS "fast;dwg;associative;constraint-group"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_assocnetwork_ac1032_candidate_generated
    COMMAND libdxfrw_dwg_reader_matrix_tests --assocnetwork-ac1032-candidate-generated
    LABELS "fast;dwg;objects;associative;generated;AC1032"
    TIMEOUT 15)


libdxfrw_add_test(NAME libdxfrw_assocnetwork_ac1032_multi_action_generated
    COMMAND libdxfrw_dwg_reader_matrix_tests --assocnetwork-ac1032-multi-action-generated
    LABELS "fast;dwg;objects;associative;generated;AC1032"
    TIMEOUT 15)


libdxfrw_add_test(NAME libdxfrw_associative_variable_generated
    COMMAND libdxfrw_dwg_reader_matrix_tests --associative-variable-generated
    LABELS "fast;dwg;objects;associative;generated"
    TIMEOUT 15)


set(_assoc_custom_sample
    "${CMAKE_CURRENT_SOURCE_DIR}/samples/AC1024/visualization_-_sun_and_sky_demo.dwg")
if(EXISTS "${_assoc_custom_sample}")
libdxfrw_add_test(NAME dwg_associative_custom_object_raw_retention
    COMMAND $<TARGET_FILE:libdxfrw_dwg_reader_matrix_tests> --associative-custom-object-raw-retention "${_assoc_custom_sample}"
    LABELS "dwg_read;AC1024;sample;opaque;associative;fast"
    TIMEOUT 60)

endif()

foreach(_ver IN LISTS _dwg_test_versions)
    file(GLOB _samples
        LIST_DIRECTORIES false
        "${CMAKE_CURRENT_SOURCE_DIR}/samples/${_ver}/*.dwg"
    )
    list(LENGTH _samples _n)
    if(_n EQUAL 0)
        message(STATUS "tests/: no ${_ver} samples in tests/samples/${_ver}/ — drop *.dwg files there to enable")
        continue()
    endif()
    message(STATUS "tests/: registering ${_n} ${_ver} reader sample test(s)")
    foreach(_sample IN LISTS _samples)
        get_filename_component(_name "${_sample}" NAME_WE)
        set(_expected_object_parse_failures 0)
        set(_expected_untyped_acsh_loft_frames 0)
        set(_expected_untyped_acsh_revolve_frames 0)
        if(_ver STREQUAL "AC1024"
                AND _name STREQUAL "visualization_-_condominium_with_skylight")
            # The three exact AC1024 AcSh failures have dedicated raw-frame
            # integrity controls below. The sample probe still requires each
            # failure to match one validated AC1024 AcSh frame and requires
            # complete source-frame disposition.
            set(_expected_object_parse_failures 3)
            set(_expected_untyped_acsh_loft_frames 2)
            set(_expected_untyped_acsh_revolve_frames 1)
        elseif(_ver STREQUAL "AC1024"
                AND _name STREQUAL "visualization_-_conference_room")
            set(_expected_object_parse_failures 3)
            set(_expected_untyped_acsh_revolve_frames 3)
        endif()
libdxfrw_add_test(NAME dwg_read_${_ver}_${_name}
    COMMAND ${CMAKE_COMMAND} -DREADER_TEST=$<TARGET_FILE:libdxfrw_dwg_reader_matrix_tests> -DSAMPLE=${_sample} -DEXPECTED_VERSION=${_ver} -DEXPECTED_OBJECT_PARSE_FAILURES=${_expected_object_parse_failures} -DEXPECTED_UNTYPED_ACSH_LOFT_FRAMES=${_expected_untyped_acsh_loft_frames} -DEXPECTED_UNTYPED_ACSH_REVOLVE_FRAMES=${_expected_untyped_acsh_revolve_frames} -P ${CMAKE_CURRENT_SOURCE_DIR}/run_dwg_read_test.cmake
    LABELS "dwg_read;${_ver};sample"
    TIMEOUT 60)

    endforeach()
endforeach()

# These bounded AC1024 custom-object profiles use a locally supplied sample;
# no external DWG is vendored. They validate the selected BLOCKLOOKUPACTION
# grid/column layout and the handle-363 PERSUBENTMGR partial prefix while
# retaining the latter as an unvalidated raw carrier.
set(_custom_objects_ac1024_sample
    "${CMAKE_CURRENT_SOURCE_DIR}/samples/AC1024/visualization_-_sun_and_sky_demo.dwg")
if(EXISTS "${_custom_objects_ac1024_sample}")
libdxfrw_add_test(NAME dwg_read_AC1024_selected_custom_object_profiles
    COMMAND $<TARGET_FILE:libdxfrw_dwg_reader_matrix_tests> --custom-objects-ac1024-sample "${_custom_objects_ac1024_sample}"
    LABELS "dwg_read;AC1024;sample;fast"
    TIMEOUT 60)

endif()

# AC1021 BLOCK_CONTROL common-handle reactor ordering and reset/retry.
add_executable(libdxfrw_block_control_reactor_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/block_control_reactor_tests.cpp)
target_compile_features(libdxfrw_block_control_reactor_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_block_control_reactor_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_block_control_reactor_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_block_control_reactor_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_block_control_reactors
    COMMAND libdxfrw_block_control_reactor_tests
    LABELS "fast;dwg;AC1021;transaction"
    TIMEOUT 15)


add_executable(libdxfrw_dwg_material_replay_refusal_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_material_replay_refusal_tests.cpp)
target_compile_features(libdxfrw_dwg_material_replay_refusal_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_material_replay_refusal_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_material_replay_refusal_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_material_replay_refusal_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_material_replay_refusal
    COMMAND libdxfrw_dwg_material_replay_refusal_tests
    LABELS "fast;dwg;material;transaction"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_ac1024_header_suffix_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1024_header_suffix_tests.cpp)
target_compile_features(libdxfrw_dwg_ac1024_header_suffix_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_ac1024_header_suffix_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_ac1024_header_suffix_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_ac1024_header_suffix_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_ac1024_header_suffix
    COMMAND libdxfrw_dwg_ac1024_header_suffix_tests
    LABELS "dwg;fast;header"
    TIMEOUT 30)

add_executable(libdxfrw_dxf_lightlist_reference_tests ${CMAKE_CURRENT_SOURCE_DIR}/dxf_lightlist_reference_tests.cpp)
target_compile_features(libdxfrw_dxf_lightlist_reference_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dxf_lightlist_reference_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dxf_lightlist_reference_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dxf_lightlist_reference_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dxf_lightlist_reference
    COMMAND libdxfrw_dxf_lightlist_reference_tests
    LABELS "dxf;fast;lightlist;reference"
    TIMEOUT 30)


add_executable(libdxfrw_dxf_datatable_read_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dxf_datatable_read_tests.cpp)
target_compile_features(libdxfrw_dxf_datatable_read_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dxf_datatable_read_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dxf_datatable_read_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dxf_datatable_read_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dxf_datatable_read
    COMMAND libdxfrw_dxf_datatable_read_tests
    LABELS "dxf;fast;table"
    TIMEOUT 30)


add_executable(libdxfrw_field_objects_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/field_objects_allocation_tests.cpp
    ${_libdxfrw_test_adapter_source})
target_compile_features(libdxfrw_field_objects_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_field_objects_allocation_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_field_objects_allocation_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_field_objects_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_field_objects_allocation
    COMMAND libdxfrw_field_objects_allocation_tests ${CMAKE_CURRENT_BINARY_DIR}/field-objects-allocation
    LABELS "dxf;fast;field;transaction"
    TIMEOUT 30)


add_executable(libdxfrw_evaluation_graph_objects_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/evaluation_graph_objects_allocation_tests.cpp
    ${_libdxfrw_test_adapter_source})
target_compile_features(libdxfrw_evaluation_graph_objects_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_evaluation_graph_objects_allocation_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_evaluation_graph_objects_allocation_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_evaluation_graph_objects_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_evaluation_graph_objects_allocation
    COMMAND libdxfrw_evaluation_graph_objects_allocation_tests ${CMAKE_CURRENT_BINARY_DIR}/evaluation-graph-objects-allocation
    LABELS "dxf;fast;objects;transaction"
    TIMEOUT 30)


add_executable(libdxfrw_proxy_entity_object_id_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/proxy_entity_object_id_allocation_tests.cpp
    ${_libdxfrw_test_adapter_source})
target_compile_features(libdxfrw_proxy_entity_object_id_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_proxy_entity_object_id_allocation_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_proxy_entity_object_id_allocation_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_proxy_entity_object_id_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_proxy_entity_object_id_allocation
    COMMAND libdxfrw_proxy_entity_object_id_allocation_tests ${CMAKE_CURRENT_BINARY_DIR}/proxy-entity-object-id-allocation
    LABELS "dxf;fast;entity;transaction;allocation;versions"
    TIMEOUT 120)


add_executable(libdxfrw_3d_entity_version_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dxf_3d_entity_version_allocation_tests.cpp
    ${_libdxfrw_test_adapter_source})
target_compile_features(libdxfrw_3d_entity_version_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_3d_entity_version_allocation_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_3d_entity_version_allocation_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_3d_entity_version_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_3d_entity_version_allocation
    COMMAND libdxfrw_3d_entity_version_allocation_tests ${CMAKE_CURRENT_BINARY_DIR}/3d-entity-version-allocation
    LABELS "dxf;fast;entity;3d;transaction;allocation;versions"
    TIMEOUT 120)

add_executable(libdxfrw_attrib_version_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dxf_attrib_version_allocation_tests.cpp
    ${_libdxfrw_test_adapter_source})
target_compile_features(libdxfrw_attrib_version_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_attrib_version_allocation_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_attrib_version_allocation_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_attrib_version_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_attrib_version_allocation
    COMMAND libdxfrw_attrib_version_allocation_tests ${CMAKE_CURRENT_BINARY_DIR}/attrib-version-allocation
    LABELS "dxf;fast;entity;attrib;transaction;allocation;versions"
    TIMEOUT 120)

libdxfrw_add_test(NAME libdxfrw_sectionobject_version_allocation
    COMMAND libdxfrw_3d_entity_version_allocation_tests ${CMAKE_CURRENT_BINARY_DIR}/sectionobject-version-allocation --sectionobject-versions
    LABELS "dxf;fast;entity;sectionobject;transaction;allocation;versions"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_pointcloud_version_allocation
    COMMAND libdxfrw_3d_entity_version_allocation_tests ${CMAKE_CURRENT_BINARY_DIR}/pointcloud-version-allocation --pointcloud-versions
    LABELS "dxf;fast;entity;pointcloud;transaction;allocation;versions"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_pointcloudex_version_allocation
    COMMAND libdxfrw_3d_entity_version_allocation_tests ${CMAKE_CURRENT_BINARY_DIR}/pointcloudex-version-allocation --pointcloudex-versions
    LABELS "dxf;fast;entity;pointcloudex;transaction;allocation;versions"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_navisworks_version_allocation
    COMMAND libdxfrw_3d_entity_version_allocation_tests ${CMAKE_CURRENT_BINARY_DIR}/navisworks-version-allocation --navisworks-versions
    LABELS "dxf;fast;entity;navisworks;transaction;allocation;versions"
    TIMEOUT 30)

add_executable(libdxfrw_navisworks_model_def_version_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dxf_navisworks_model_def_version_allocation_tests.cpp)
target_compile_features(libdxfrw_navisworks_model_def_version_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_navisworks_model_def_version_allocation_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_navisworks_model_def_version_allocation_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_navisworks_model_def_version_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_navisworks_model_def_version_allocation
    COMMAND libdxfrw_navisworks_model_def_version_allocation_tests ${CMAKE_CURRENT_BINARY_DIR}/navisworks-model-def-version-allocation
    LABELS "dxf;fast;objects;navisworks;transaction;allocation;versions"
    TIMEOUT 30)

add_executable(libdxfrw_pointcloud_def_version_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dxf_pointcloud_def_version_allocation_tests.cpp)
target_compile_features(libdxfrw_pointcloud_def_version_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_pointcloud_def_version_allocation_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_pointcloud_def_version_allocation_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_pointcloud_def_version_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_pointcloud_def_version_allocation
    COMMAND libdxfrw_pointcloud_def_version_allocation_tests ${CMAKE_CURRENT_BINARY_DIR}/pointcloud-def-version-allocation
    LABELS "dxf;fast;objects;pointcloud;transaction;allocation;versions"
    TIMEOUT 30)

add_executable(libdxfrw_pointcloud_colormap_version_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dxf_pointcloud_colormap_version_allocation_tests.cpp)
target_compile_features(libdxfrw_pointcloud_colormap_version_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_pointcloud_colormap_version_allocation_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_pointcloud_colormap_version_allocation_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_pointcloud_colormap_version_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_pointcloud_colormap_version_allocation
    COMMAND libdxfrw_pointcloud_colormap_version_allocation_tests ${CMAKE_CURRENT_BINARY_DIR}/pointcloud-colormap-version-allocation
    LABELS "dxf;fast;objects;pointcloud;transaction;allocation;versions"
    TIMEOUT 60)

add_executable(libdxfrw_wipeout_version_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dxf_wipeout_version_allocation_tests.cpp)
target_compile_features(libdxfrw_wipeout_version_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_wipeout_version_allocation_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_wipeout_version_allocation_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_wipeout_version_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_wipeout_version_allocation
    COMMAND libdxfrw_wipeout_version_allocation_tests ${CMAKE_CURRENT_BINARY_DIR}/wipeout-version-allocation
    LABELS "dxf;fast;entity;wipeout;transaction;allocation;versions"
    TIMEOUT 60)


add_executable(libdxfrw_sun_owner_override_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/sun_owner_override_allocation_tests.cpp
    ${_libdxfrw_test_adapter_source})
target_compile_features(libdxfrw_sun_owner_override_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_sun_owner_override_allocation_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_sun_owner_override_allocation_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_sun_owner_override_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_sun_owner_override_allocation
    COMMAND libdxfrw_sun_owner_override_allocation_tests ${CMAKE_CURRENT_BINARY_DIR}/sun-owner-override-allocation
    LABELS "dxf;fast;objects;transaction;allocation"
    TIMEOUT 30)


add_executable(libdxfrw_raw_object_string_override_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/raw_object_string_override_allocation_tests.cpp
    ${_libdxfrw_test_adapter_source})
target_compile_features(libdxfrw_raw_object_string_override_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_raw_object_string_override_allocation_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_raw_object_string_override_allocation_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_raw_object_string_override_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_raw_object_string_override_allocation
    COMMAND libdxfrw_raw_object_string_override_allocation_tests ${CMAKE_CURRENT_BINARY_DIR}/raw-object-string-override-allocation
    LABELS "dxf;fast;objects;transaction;allocation"
    TIMEOUT 30)


add_executable(libdxfrw_dxf_tablestyle_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dxf_tablestyle_allocation_tests.cpp
    ${_libdxfrw_test_adapter_source})
target_compile_features(libdxfrw_dxf_tablestyle_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dxf_tablestyle_allocation_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dxf_tablestyle_allocation_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dxf_tablestyle_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dxf_tablestyle_allocation
    COMMAND libdxfrw_dxf_tablestyle_allocation_tests ${CMAKE_CURRENT_BINARY_DIR}/dxf-tablestyle-allocation
    LABELS "dxf;fast;objects;tablestyle;transaction;allocation"
    TIMEOUT 30)


add_executable(libdxfrw_dxf_cellstylemap_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dxf_cellstylemap_allocation_tests.cpp
    ${_libdxfrw_test_adapter_source})
target_compile_features(libdxfrw_dxf_cellstylemap_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dxf_cellstylemap_allocation_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dxf_cellstylemap_allocation_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dxf_cellstylemap_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dxf_cellstylemap_allocation
    COMMAND libdxfrw_dxf_cellstylemap_allocation_tests ${CMAKE_CURRENT_BINARY_DIR}/dxf-cellstylemap-allocation
    LABELS "dxf;fast;objects;cellstylemap;transaction;allocation"
    TIMEOUT 30)


add_executable(libdxfrw_dxf_write_allocation_transaction_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dxf_write_allocation_transaction_tests.cpp
    ${_libdxfrw_test_adapter_source})
target_compile_features(libdxfrw_dxf_write_allocation_transaction_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dxf_write_allocation_transaction_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dxf_write_allocation_transaction_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dxf_write_allocation_transaction_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dxf_write_allocation_transaction
    COMMAND libdxfrw_dxf_write_allocation_transaction_tests ${CMAKE_CURRENT_BINARY_DIR}/dxf-write-allocation-transaction
    LABELS "dxf;fast;transaction;allocation"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_dxf_objectptr_allocation_transaction
    COMMAND libdxfrw_dxf_write_allocation_transaction_tests ${CMAKE_CURRENT_BINARY_DIR}/dxf-objectptr-allocation objectptr
    LABELS "dxf;fast;objects;transaction;allocation;objectptr;versions"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_dxf_r2018_embedded_attribute_allocation_transaction
    COMMAND libdxfrw_dxf_write_allocation_transaction_tests ${CMAKE_CURRENT_BINARY_DIR}/dxf-r2018-embedded-attribute-allocation r2018-embedded-attribute
    LABELS "dxf;fast;transaction;allocation"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_dxf_legacy_compound_entities_allocation_transaction
    COMMAND libdxfrw_dxf_write_allocation_transaction_tests ${CMAKE_CURRENT_BINARY_DIR}/dxf-legacy-compound-entities-allocation legacy-compound-entities
    LABELS "dxf;fast;transaction;allocation"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_dxf_polyline_topology_allocation_transaction
    COMMAND libdxfrw_dxf_write_allocation_transaction_tests ${CMAKE_CURRENT_BINARY_DIR}/dxf-polyline-topology-allocation polyline-topologies
    LABELS "dxf;fast;transaction;allocation;polyline"
    TIMEOUT 120)

libdxfrw_add_test(NAME libdxfrw_dxf_dimension_version_allocation_transaction
    COMMAND libdxfrw_dxf_write_allocation_transaction_tests ${CMAKE_CURRENT_BINARY_DIR}/dxf-dimension-version-allocation dimension-versions
    LABELS "dxf;fast;transaction;allocation;dimension;versions"
    TIMEOUT 120)

libdxfrw_add_test(NAME libdxfrw_dxf_hatch_mpolygon_version_allocation_transaction
    COMMAND libdxfrw_dxf_write_allocation_transaction_tests ${CMAKE_CURRENT_BINARY_DIR}/dxf-hatch-mpolygon-version-allocation hatch-mpolygon-versions
    LABELS "dxf;fast;transaction;allocation;hatch;mpolygon"
    TIMEOUT 120)

libdxfrw_add_test(NAME libdxfrw_dxf_long_mtext_allocation_transaction
    COMMAND libdxfrw_dxf_write_allocation_transaction_tests ${CMAKE_CURRENT_BINARY_DIR}/dxf-long-mtext-allocation long-mtext
    LABELS "dxf;fast;transaction;allocation"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_dxf_lightlist_allocation_transaction
    COMMAND libdxfrw_dxf_write_allocation_transaction_tests ${CMAKE_CURRENT_BINARY_DIR}/dxf-lightlist-allocation light-list
    LABELS "dxf;fast;objects;transaction;allocation"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_dxf_light_entity_allocation_transaction
    COMMAND libdxfrw_dxf_write_allocation_transaction_tests ${CMAKE_CURRENT_BINARY_DIR}/dxf-light-entity-allocation light-entity
    LABELS "dxf;fast;transaction;allocation;light"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_dxf_ole_frames_version_allocation_transaction
    COMMAND libdxfrw_dxf_write_allocation_transaction_tests ${CMAKE_CURRENT_BINARY_DIR}/dxf-ole-frames-version-allocation ole-frames
    LABELS "dxf;fast;transaction;allocation;ole;versions"
    TIMEOUT 120)

libdxfrw_add_test(NAME libdxfrw_dxf_ray_xline_version_allocation_transaction
    COMMAND libdxfrw_dxf_write_allocation_transaction_tests ${CMAKE_CURRENT_BINARY_DIR}/dxf-ray-xline-version-allocation ray-xline
    LABELS "dxf;fast;transaction;allocation;linear-entities;versions"
    TIMEOUT 120)

libdxfrw_add_test(NAME libdxfrw_dxf_tolerance_version_allocation_transaction
    COMMAND libdxfrw_dxf_write_allocation_transaction_tests ${CMAKE_CURRENT_BINARY_DIR}/dxf-tolerance-version-allocation tolerance
    LABELS "dxf;fast;transaction;allocation;dimensions;versions"
    TIMEOUT 120)

libdxfrw_add_test(NAME libdxfrw_dxf_helix_version_allocation_transaction
    COMMAND libdxfrw_dxf_write_allocation_transaction_tests ${CMAKE_CURRENT_BINARY_DIR}/dxf-helix-version-allocation helix
    LABELS "dxf;fast;transaction;allocation;spline;versions"
    TIMEOUT 120)

libdxfrw_add_test(NAME libdxfrw_dxf_spline_version_allocation_transaction
    COMMAND libdxfrw_dxf_write_allocation_transaction_tests ${CMAKE_CURRENT_BINARY_DIR}/dxf-spline-version-allocation spline
    LABELS "dxf;fast;transaction;allocation;spline;versions"
    TIMEOUT 120)

libdxfrw_add_test(NAME libdxfrw_dxf_camera_allocation_transaction
    COMMAND libdxfrw_dxf_write_allocation_transaction_tests ${CMAKE_CURRENT_BINARY_DIR}/dxf-camera-allocation camera
    LABELS "dxf;fast;transaction;allocation;camera"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_dxf_mesh_version_allocation_transaction
    COMMAND libdxfrw_dxf_write_allocation_transaction_tests ${CMAKE_CURRENT_BINARY_DIR}/dxf-mesh-version-allocation mesh-versions
    LABELS "dxf;fast;transaction;allocation;mesh;versions"
    TIMEOUT 180)

libdxfrw_add_test(NAME libdxfrw_dxf_viewport_version_allocation_transaction
    COMMAND libdxfrw_dxf_write_allocation_transaction_tests ${CMAKE_CURRENT_BINARY_DIR}/dxf-viewport-version-allocation viewport-versions
    LABELS "dxf;fast;transaction;allocation;viewport;versions"
    TIMEOUT 180)

libdxfrw_add_test(NAME libdxfrw_dxf_geo_marker_version_allocation_transaction
    COMMAND libdxfrw_dxf_write_allocation_transaction_tests ${CMAKE_CURRENT_BINARY_DIR}/dxf-geo-marker-version-allocation geo-marker-versions
    LABELS "dxf;fast;transaction;allocation;geopositionmarker;versions"
    TIMEOUT 120)

libdxfrw_add_test(NAME libdxfrw_dxf_mleader_version_allocation_transaction
    COMMAND libdxfrw_dxf_write_allocation_transaction_tests ${CMAKE_CURRENT_BINARY_DIR}/dxf-mleader-version-allocation mleader-versions
    LABELS "dxf;fast;transaction;allocation;mleader;versions"
    TIMEOUT 120)

libdxfrw_add_test(NAME libdxfrw_dxf_leader_version_allocation_transaction
    COMMAND libdxfrw_dxf_write_allocation_transaction_tests ${CMAKE_CURRENT_BINARY_DIR}/dxf-leader-version-allocation leader-versions
    LABELS "dxf;fast;transaction;allocation;leader;versions"
    TIMEOUT 120)

libdxfrw_add_test(NAME libdxfrw_dxf_sunstudy_allocation_transaction
    COMMAND libdxfrw_dxf_write_allocation_transaction_tests ${CMAKE_CURRENT_BINARY_DIR}/dxf-sunstudy-allocation sun-study
    LABELS "dxf;fast;objects;transaction;allocation"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_dxf_spatial_filter_allocation_transaction
    COMMAND libdxfrw_dxf_write_allocation_transaction_tests ${CMAKE_CURRENT_BINARY_DIR}/dxf-spatial-filter-allocation spatial-filter
    LABELS "dxf;fast;objects;transaction;allocation"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_dxf_section_manager_allocation_transaction
    COMMAND libdxfrw_dxf_write_allocation_transaction_tests ${CMAKE_CURRENT_BINARY_DIR}/dxf-section-manager-allocation section-manager
    LABELS "dxf;fast;objects;transaction;allocation"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_dxf_section_settings_allocation_transaction
    COMMAND libdxfrw_dxf_write_allocation_transaction_tests ${CMAKE_CURRENT_BINARY_DIR}/dxf-section-settings-allocation section-settings
    LABELS "dxf;fast;objects;transaction;allocation"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_dxf_block_record_allocation_transaction
    COMMAND libdxfrw_dxf_write_allocation_transaction_tests ${CMAKE_CURRENT_BINARY_DIR}/dxf-block-record-allocation block-record
    LABELS "dxf;fast;tables;transaction;allocation"
    TIMEOUT 180)

libdxfrw_add_test(NAME libdxfrw_dxf_background_allocation_transaction
    COMMAND libdxfrw_dxf_write_allocation_transaction_tests ${CMAKE_CURRENT_BINARY_DIR}/dxf-background-allocation background
    LABELS "dxf;fast;objects;transaction;allocation"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_dxf_render_settings_allocation_transaction
    COMMAND libdxfrw_dxf_write_allocation_transaction_tests ${CMAKE_CURRENT_BINARY_DIR}/dxf-render-settings-allocation render-settings
    LABELS "dxf;fast;objects;transaction;allocation"
    TIMEOUT 60)


add_executable(libdxfrw_tablegeometry_objects_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/tablegeometry_objects_allocation_tests.cpp
    ${_libdxfrw_test_adapter_source})
target_compile_features(libdxfrw_tablegeometry_objects_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_tablegeometry_objects_allocation_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_tablegeometry_objects_allocation_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_tablegeometry_objects_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_tablegeometry_objects_allocation
    COMMAND libdxfrw_tablegeometry_objects_allocation_tests ${CMAKE_CURRENT_BINARY_DIR}/tablegeometry-objects-allocation
    LABELS "dxf;fast;table;transaction"
    TIMEOUT 30)


add_executable(libdxfrw_mleaderstyle_objects_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/mleaderstyle_objects_allocation_tests.cpp)
target_compile_features(libdxfrw_mleaderstyle_objects_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_mleaderstyle_objects_allocation_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_mleaderstyle_objects_allocation_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_mleaderstyle_objects_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_mleaderstyle_objects_allocation
    COMMAND libdxfrw_mleaderstyle_objects_allocation_tests
    LABELS "dxf;fast;mleaderstyle;transaction"
    TIMEOUT 30)


add_executable(libdxfrw_sortents_objects_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/sortents_objects_allocation_tests.cpp)
target_compile_features(libdxfrw_sortents_objects_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_sortents_objects_allocation_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_sortents_objects_allocation_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_sortents_objects_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_sortents_objects_allocation
    COMMAND libdxfrw_sortents_objects_allocation_tests
    LABELS "dxf;fast;sortents;transaction"
    TIMEOUT 30)


add_executable(libdxfrw_dynamic_block_objects_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dynamic_block_objects_allocation_tests.cpp)
target_compile_features(libdxfrw_dynamic_block_objects_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dynamic_block_objects_allocation_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dynamic_block_objects_allocation_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dynamic_block_objects_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dynamic_block_objects_allocation
    COMMAND libdxfrw_dynamic_block_objects_allocation_tests
    LABELS "dxf;fast;dynamic-block;allocation;transaction;generated"
    TIMEOUT 60)


add_executable(libdxfrw_mline_style_objects_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/mline_style_objects_allocation_tests.cpp)
target_compile_features(libdxfrw_mline_style_objects_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_mline_style_objects_allocation_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_mline_style_objects_allocation_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_mline_style_objects_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_mline_style_objects_allocation
    COMMAND libdxfrw_mline_style_objects_allocation_tests
    LABELS "dxf;fast;mline-style;transaction"
    TIMEOUT 30)


add_executable(libdxfrw_ucs_table_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/ucs_table_allocation_tests.cpp)
target_compile_features(libdxfrw_ucs_table_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_ucs_table_allocation_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_ucs_table_allocation_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_ucs_table_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_ucs_table_allocation
    COMMAND libdxfrw_ucs_table_allocation_tests
    LABELS "dxf;fast;ucs;transaction;generated"
    TIMEOUT 30)


add_executable(libdxfrw_view_table_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/view_table_allocation_tests.cpp)
target_compile_features(libdxfrw_view_table_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_view_table_allocation_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_view_table_allocation_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_view_table_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_view_table_allocation
    COMMAND libdxfrw_view_table_allocation_tests
    LABELS "dxf;fast;view;transaction;generated"
    TIMEOUT 30)


add_executable(libdxfrw_layer_table_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/layer_table_allocation_tests.cpp)
target_compile_features(libdxfrw_layer_table_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_layer_table_allocation_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_layer_table_allocation_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_layer_table_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_layer_table_allocation
    COMMAND libdxfrw_layer_table_allocation_tests
    LABELS "dxf;fast;layer;transaction;generated"
    TIMEOUT 30)


add_executable(libdxfrw_ltype_table_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/ltype_table_allocation_tests.cpp)
target_compile_features(libdxfrw_ltype_table_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_ltype_table_allocation_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_ltype_table_allocation_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_ltype_table_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_ltype_table_allocation
    COMMAND libdxfrw_ltype_table_allocation_tests
    LABELS "dxf;fast;ltype;transaction;generated"
    TIMEOUT 30)


add_executable(libdxfrw_textstyle_table_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/textstyle_table_allocation_tests.cpp)
target_compile_features(libdxfrw_textstyle_table_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_textstyle_table_allocation_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_textstyle_table_allocation_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_textstyle_table_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_textstyle_table_allocation
    COMMAND libdxfrw_textstyle_table_allocation_tests
    LABELS "dxf;fast;textstyle;transaction;generated"
    TIMEOUT 30)


add_executable(libdxfrw_appid_table_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/appid_table_allocation_tests.cpp)
target_compile_features(libdxfrw_appid_table_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_appid_table_allocation_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_appid_table_allocation_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_appid_table_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_appid_table_allocation
    COMMAND libdxfrw_appid_table_allocation_tests
    LABELS "dxf;fast;appid;transaction;generated"
    TIMEOUT 30)


add_executable(libdxfrw_dimstyle_table_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dimstyle_table_allocation_tests.cpp)
target_compile_features(libdxfrw_dimstyle_table_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dimstyle_table_allocation_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dimstyle_table_allocation_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dimstyle_table_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dimstyle_table_allocation
    COMMAND libdxfrw_dimstyle_table_allocation_tests
    LABELS "dxf;fast;dimstyle;transaction;generated"
    TIMEOUT 60)


add_executable(libdxfrw_vport_table_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/vport_table_allocation_tests.cpp)
target_compile_features(libdxfrw_vport_table_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_vport_table_allocation_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_vport_table_allocation_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_vport_table_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_vport_table_allocation
    COMMAND libdxfrw_vport_table_allocation_tests
    LABELS "dxf;fast;vport;transaction;generated"
    TIMEOUT 30)


add_executable(libdxfrw_blockrepresentation_objects_allocation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/blockrepresentation_objects_allocation_tests.cpp
    ${_libdxfrw_test_adapter_source})
target_compile_features(libdxfrw_blockrepresentation_objects_allocation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_blockrepresentation_objects_allocation_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_blockrepresentation_objects_allocation_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/dwg2dxf ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_blockrepresentation_objects_allocation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_blockrepresentation_objects_allocation
    COMMAND libdxfrw_blockrepresentation_objects_allocation_tests ${CMAKE_CURRENT_BINARY_DIR}/blockrepresentation-objects-allocation
    LABELS "dxf;fast;blockrepresentation;allocation;transaction;generated"
    TIMEOUT 60)


add_executable(libdxfrw_dxf_light_rgb_421_tests ${CMAKE_CURRENT_SOURCE_DIR}/dxf_light_rgb_421_tests.cpp)
target_compile_features(libdxfrw_dxf_light_rgb_421_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dxf_light_rgb_421_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dxf_light_rgb_421_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dxf_light_rgb_421_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dxf_light_rgb_421
    COMMAND libdxfrw_dxf_light_rgb_421_tests
    LABELS "dxf;dwg;fast;light;transaction"
    TIMEOUT 30)

add_executable(libdxfrw_dxf_sparse_material_raw_tests ${CMAKE_CURRENT_SOURCE_DIR}/dxf_sparse_material_raw_tests.cpp)
target_compile_features(libdxfrw_dxf_sparse_material_raw_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dxf_sparse_material_raw_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dxf_sparse_material_raw_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dxf_sparse_material_raw_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dxf_sparse_material_raw
    COMMAND libdxfrw_dxf_sparse_material_raw_tests
    LABELS "dxf;dwg;fast;material;transaction"
    TIMEOUT 30)


add_executable(libdxfrw_dxf_staged_image_reference_tests ${CMAKE_CURRENT_SOURCE_DIR}/dxf_staged_image_reference_tests.cpp)
target_compile_features(libdxfrw_dxf_staged_image_reference_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dxf_staged_image_reference_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dxf_staged_image_reference_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dxf_staged_image_reference_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dxf_staged_image_reference
    COMMAND libdxfrw_dxf_staged_image_reference_tests
    LABELS "dxf;fast;image;transaction;generated"
    TIMEOUT 60)


add_executable(libdxfrw_light_dxf_proxy_replay_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/light_dxf_proxy_replay_tests.cpp)
target_compile_features(libdxfrw_light_dxf_proxy_replay_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_light_dxf_proxy_replay_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_light_dxf_proxy_replay_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_light_dxf_proxy_replay_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_light_dxf_proxy_replay
    COMMAND libdxfrw_light_dxf_proxy_replay_tests
    LABELS "fast;dxf;light;transaction"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_ac1027_block_control_boundary_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1027_block_control_boundary_tests.cpp)
target_compile_features(libdxfrw_dwg_ac1027_block_control_boundary_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_ac1027_block_control_boundary_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_ac1027_block_control_boundary_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_ac1027_block_control_boundary_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_ac1027_block_control_boundary
    COMMAND libdxfrw_dwg_ac1027_block_control_boundary_tests
    LABELS "dwg;fast;transaction;AC1027"
    TIMEOUT 30)


add_executable(libdxfrw_dxf_lightlist_resolver_snapshot_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dxf_lightlist_resolver_snapshot_tests.cpp)
target_compile_features(libdxfrw_dxf_lightlist_resolver_snapshot_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dxf_lightlist_resolver_snapshot_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dxf_lightlist_resolver_snapshot_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dxf_lightlist_resolver_snapshot_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dxf_lightlist_resolver_snapshot
    COMMAND libdxfrw_dxf_lightlist_resolver_snapshot_tests
    LABELS "fast;dxf;lightlist;transaction"
    TIMEOUT 30)


add_executable(libdxfrw_dxf_layer_color_order_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dxf_layer_color_order_tests.cpp)
target_compile_features(libdxfrw_dxf_layer_color_order_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dxf_layer_color_order_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dxf_layer_color_order_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dxf_layer_color_order_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dxf_layer_color_order
    COMMAND libdxfrw_dxf_layer_color_order_tests
    LABELS "fast;dxf;layer;color"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_vertex_tangent_units_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_vertex_tangent_units_tests.cpp)
target_compile_features(libdxfrw_dwg_vertex_tangent_units_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_vertex_tangent_units_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_vertex_tangent_units_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_vertex_tangent_units_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_vertex_tangent_units
    COMMAND libdxfrw_dwg_vertex_tangent_units_tests
    LABELS "fast;dwg;geometry;transaction"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_security_ac1021_vertex_truncation_corpus
    COMMAND libdxfrw_dwg_vertex_tangent_units_tests --security-truncation-corpus
    LABELS "security;dwg;fast;AC1021;generated;truncation;retry"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_ac1027_empty_view_ucs_controls_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1027_empty_view_ucs_controls_tests.cpp)
target_compile_features(libdxfrw_dwg_ac1027_empty_view_ucs_controls_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_ac1027_empty_view_ucs_controls_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_ac1027_empty_view_ucs_controls_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_ac1027_empty_view_ucs_controls_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_ac1027_empty_view_ucs_controls
    COMMAND libdxfrw_dwg_ac1027_empty_view_ucs_controls_tests
    LABELS "dwg;fast;transaction;AC1027"
    TIMEOUT 30)


add_executable(libdxfrw_dxf_viewport_ambient_color_order_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dxf_viewport_ambient_color_order_tests.cpp)
target_compile_features(libdxfrw_dxf_viewport_ambient_color_order_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dxf_viewport_ambient_color_order_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dxf_viewport_ambient_color_order_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dxf_viewport_ambient_color_order_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dxf_viewport_ambient_color_order
    COMMAND libdxfrw_dxf_viewport_ambient_color_order_tests
    LABELS "fast;dxf;viewport;color"
    TIMEOUT 30)


add_executable(libdxfrw_dxf_viewport_status_domain_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dxf_viewport_status_domain_tests.cpp)
target_compile_features(libdxfrw_dxf_viewport_status_domain_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dxf_viewport_status_domain_tests
    PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dxf_viewport_status_domain_tests
    PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dxf_viewport_status_domain_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dxf_viewport_status_domain
    COMMAND libdxfrw_dxf_viewport_status_domain_tests
    LABELS "fast;dxf;viewport;domain"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_hatch_pattern_angle_units_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_hatch_pattern_angle_units_tests.cpp)
target_compile_features(libdxfrw_dwg_hatch_pattern_angle_units_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_hatch_pattern_angle_units_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_hatch_pattern_angle_units_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_hatch_pattern_angle_units_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_hatch_pattern_angle_units
    COMMAND libdxfrw_dwg_hatch_pattern_angle_units_tests
    LABELS "fast;dwg;hatch;transaction"
    TIMEOUT 30)


add_executable(libdxfrw_dxf_hatch_pattern_angle_units_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dxf_hatch_pattern_angle_units_tests.cpp)
target_compile_features(libdxfrw_dxf_hatch_pattern_angle_units_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dxf_hatch_pattern_angle_units_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dxf_hatch_pattern_angle_units_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dxf_hatch_pattern_angle_units_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dxf_hatch_pattern_angle_units
    COMMAND libdxfrw_dxf_hatch_pattern_angle_units_tests
    LABELS "fast;dxf;hatch;units"
    TIMEOUT 30)


add_executable(libdxfrw_dxf_sun_color_order_tests ${CMAKE_CURRENT_SOURCE_DIR}/dxf_sun_color_order_tests.cpp)
target_compile_features(libdxfrw_dxf_sun_color_order_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dxf_sun_color_order_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dxf_sun_color_order_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dxf_sun_color_order_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dxf_sun_color_order
    COMMAND libdxfrw_dxf_sun_color_order_tests
    LABELS "fast;dxf;sun;color"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_vport_angle_units_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_vport_angle_units_tests.cpp)
target_compile_features(libdxfrw_dwg_vport_angle_units_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_vport_angle_units_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_vport_angle_units_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_vport_angle_units_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_vport_angle_units
    COMMAND libdxfrw_dwg_vport_angle_units_tests
    LABELS "fast;dwg;vport;transaction"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_view_angle_units_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_view_angle_units_tests.cpp)
target_compile_features(libdxfrw_dwg_view_angle_units_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_view_angle_units_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_view_angle_units_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_view_angle_units_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_view_angle_units
    COMMAND libdxfrw_dwg_view_angle_units_tests
    LABELS "fast;dwg;view;transaction"
    TIMEOUT 30)


add_executable(libdxfrw_dxf_sectionobject_411_tests ${CMAKE_CURRENT_SOURCE_DIR}/dxf_sectionobject_411_tests.cpp)
target_compile_features(libdxfrw_dxf_sectionobject_411_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dxf_sectionobject_411_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dxf_sectionobject_411_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dxf_sectionobject_411_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dxf_sectionobject_411
    COMMAND libdxfrw_dxf_sectionobject_411_tests
    LABELS "fast;dxf;section;raw"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_viewport_angle_units_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_viewport_angle_units_tests.cpp)
target_compile_features(libdxfrw_dwg_viewport_angle_units_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_viewport_angle_units_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_viewport_angle_units_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_viewport_angle_units_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_viewport_angle_units
    COMMAND libdxfrw_dwg_viewport_angle_units_tests
    LABELS "fast;dwg;viewport;transaction"
    TIMEOUT 30)


add_executable(libdxfrw_dxf_sectionobject_vertices_tests ${CMAKE_CURRENT_SOURCE_DIR}/dxf_sectionobject_vertices_tests.cpp)
target_compile_features(libdxfrw_dxf_sectionobject_vertices_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dxf_sectionobject_vertices_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dxf_sectionobject_vertices_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dxf_sectionobject_vertices_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dxf_sectionobject_vertices
    COMMAND libdxfrw_dxf_sectionobject_vertices_tests
    LABELS "fast;dxf;section;geometry"
    TIMEOUT 30)


add_executable(libdxfrw_dxf_dictionary_late_hardowner_tests ${CMAKE_CURRENT_SOURCE_DIR}/dxf_dictionary_late_hardowner_tests.cpp)
target_compile_features(libdxfrw_dxf_dictionary_late_hardowner_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dxf_dictionary_late_hardowner_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dxf_dictionary_late_hardowner_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dxf_dictionary_late_hardowner_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dxf_dictionary_late_hardowner
    COMMAND libdxfrw_dxf_dictionary_late_hardowner_tests
    LABELS "fast;dxf;dictionary"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_ac1027_maintenance_header_tests ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1027_maintenance_header_tests.cpp)
target_compile_features(libdxfrw_dwg_ac1027_maintenance_header_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_ac1027_maintenance_header_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_ac1027_maintenance_header_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_ac1027_maintenance_header_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_ac1027_maintenance_header
    COMMAND libdxfrw_dwg_ac1027_maintenance_header_tests
    LABELS "dwg;fast;AC1027;transaction"
    TIMEOUT 30)


add_executable(libdxfrw_dxf_compact_material_graph_tests ${CMAKE_CURRENT_SOURCE_DIR}/dxf_compact_material_graph_tests.cpp $<TARGET_OBJECTS:libdxfrw_test_adapter>)
target_compile_features(libdxfrw_dxf_compact_material_graph_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dxf_compact_material_graph_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dxf_compact_material_graph_tests PRIVATE ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/dwg2dxf)
target_link_libraries(libdxfrw_dxf_compact_material_graph_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dxf_compact_material_graph
    COMMAND libdxfrw_dxf_compact_material_graph_tests
    LABELS "fast;dxf;material;graph;transaction"
    TIMEOUT 60)


add_executable(libdxfrw_dxf_dimension_oblique_tests ${CMAKE_CURRENT_SOURCE_DIR}/dxf_dimension_oblique_tests.cpp)
target_compile_features(libdxfrw_dxf_dimension_oblique_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dxf_dimension_oblique_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dxf_dimension_oblique_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dxf_dimension_oblique_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dxf_dimension_oblique
    COMMAND libdxfrw_dxf_dimension_oblique_tests
    LABELS "fast;dxf;dimension;transaction"
    TIMEOUT 30)


add_executable(libdxfrw_dwg2dxf_dimension_angle_tests ${CMAKE_CURRENT_SOURCE_DIR}/dwg2dxf_dimension_angle_tests.cpp ${_libdxfrw_test_adapter_source})
target_compile_features(libdxfrw_dwg2dxf_dimension_angle_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg2dxf_dimension_angle_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg2dxf_dimension_angle_tests PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/dwg2dxf)
target_link_libraries(libdxfrw_dwg2dxf_dimension_angle_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg2dxf_dimension_angle
    COMMAND libdxfrw_dwg2dxf_dimension_angle_tests
    LABELS "fast;dwg;dxf;dimension;adapter;transaction"
    TIMEOUT 30)


add_executable(libdxfrw_dwg2dxf_light_angle_tests ${CMAKE_CURRENT_SOURCE_DIR}/dwg2dxf_light_angle_tests.cpp ${_libdxfrw_test_adapter_source})
target_compile_features(libdxfrw_dwg2dxf_light_angle_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg2dxf_light_angle_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg2dxf_light_angle_tests PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/dwg2dxf)
target_link_libraries(libdxfrw_dwg2dxf_light_angle_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg2dxf_light_angle
    COMMAND libdxfrw_dwg2dxf_light_angle_tests
    LABELS "fast;dwg;dxf;light;adapter;transaction"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_ac1027_default_graph_strict_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1027_default_graph_strict_tests.cpp
    $<TARGET_OBJECTS:libdxfrw_test_adapter>)
target_compile_features(libdxfrw_dwg_ac1027_default_graph_strict_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_ac1027_default_graph_strict_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_ac1027_default_graph_strict_tests PRIVATE
    ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/dwg2dxf ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(libdxfrw_dwg_ac1027_default_graph_strict_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_ac1027_default_graph_strict
    COMMAND libdxfrw_dwg_ac1027_default_graph_strict_tests
    LABELS "dwg;fast;AC1027;graph;transaction"
    TIMEOUT 120)

add_executable(libdxfrw_dwg_text_alignment_elevation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_text_alignment_elevation_tests.cpp)
target_compile_features(libdxfrw_dwg_text_alignment_elevation_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_text_alignment_elevation_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_text_alignment_elevation_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(libdxfrw_dwg_text_alignment_elevation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_text_alignment_elevation
    COMMAND libdxfrw_dwg_text_alignment_elevation_tests
    LABELS "dwg;fast;text;transaction"
    TIMEOUT 60)

add_executable(libdxfrw_dwg_entity_table_ref_diagnostic_tests ${CMAKE_CURRENT_SOURCE_DIR}/dwg_entity_table_ref_diagnostic_tests.cpp ${_libdxfrw_test_adapter_source})
target_compile_features(libdxfrw_dwg_entity_table_ref_diagnostic_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_entity_table_ref_diagnostic_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_entity_table_ref_diagnostic_tests PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/dwg2dxf)
target_link_libraries(libdxfrw_dwg_entity_table_ref_diagnostic_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_entity_table_ref_diagnostic
    COMMAND libdxfrw_dwg_entity_table_ref_diagnostic_tests
    LABELS "dwg;fast;diagnostics"
    TIMEOUT 120)


add_executable(libdxfrw_dwg_pointcloudex_cropped_fields_tests ${CMAKE_CURRENT_SOURCE_DIR}/dwg_pointcloudex_cropped_fields_tests.cpp)
target_compile_features(libdxfrw_dwg_pointcloudex_cropped_fields_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_pointcloudex_cropped_fields_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_pointcloudex_cropped_fields_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_pointcloudex_cropped_fields_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_pointcloudex_cropped_fields
    COMMAND libdxfrw_dwg_pointcloudex_cropped_fields_tests
    LABELS "dwg;fast;pointcloud;transaction"
    TIMEOUT 30)


add_executable(libdxfrw_dxf_pointcloud_omitted_fields_tests ${CMAKE_CURRENT_SOURCE_DIR}/dxf_pointcloud_omitted_fields_tests.cpp)
target_compile_features(libdxfrw_dxf_pointcloud_omitted_fields_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dxf_pointcloud_omitted_fields_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dxf_pointcloud_omitted_fields_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dxf_pointcloud_omitted_fields_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dxf_pointcloud_omitted_fields
    COMMAND libdxfrw_dxf_pointcloud_omitted_fields_tests
    LABELS "dxf;fast;pointcloud;transaction"
    TIMEOUT 30)


add_executable(libdxfrw_dxf_spline_helix_dispatch_tests ${CMAKE_CURRENT_SOURCE_DIR}/dxf_spline_helix_dispatch_tests.cpp)
target_compile_features(libdxfrw_dxf_spline_helix_dispatch_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dxf_spline_helix_dispatch_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dxf_spline_helix_dispatch_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dxf_spline_helix_dispatch_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dxf_spline_helix_dispatch
    COMMAND libdxfrw_dxf_spline_helix_dispatch_tests
    LABELS "dxf;fast;spline;helix;compatibility"
    TIMEOUT 30)


# Independent ODA-produced named-block witness, with LibreDWG graph inspection.
# External tools are deliberately optional and the drawing stays in the build tree.
option(LIBDXFRW_ENABLE_ODA_HELIX_BLOCK_CONTROL
    "Enable the ODA and LibreDWG AC1027/AC1032 HELIX block control" OFF)
if(LIBDXFRW_ENABLE_ODA_HELIX_BLOCK_CONTROL)
    find_package(Python3 COMPONENTS Interpreter REQUIRED)
    find_program(LIBDXFRW_HELIX_BLOCK_ODA NAMES ODAFileConverter REQUIRED)
    find_program(LIBDXFRW_HELIX_BLOCK_DWGREAD NAMES dwgread REQUIRED)
    add_executable(libdxfrw_dwg_helix_block_callback_tests
        ${CMAKE_CURRENT_SOURCE_DIR}/dwg_helix_block_callback_tests.cpp)
    target_compile_features(libdxfrw_dwg_helix_block_callback_tests PRIVATE cxx_std_17)
    target_compile_options(libdxfrw_dwg_helix_block_callback_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
    target_include_directories(libdxfrw_dwg_helix_block_callback_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
    target_link_libraries(libdxfrw_dwg_helix_block_callback_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_helix_block_oda
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/run_dwg_helix_block_control.py --source ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dxf/ac1015_helix_freecad_control.dxf --oda ${LIBDXFRW_HELIX_BLOCK_ODA} --dwgread ${LIBDXFRW_HELIX_BLOCK_DWGREAD} --probe $<TARGET_FILE:libdxfrw_dwg_helix_block_callback_tests> --workdir ${CMAKE_CURRENT_BINARY_DIR}
    LABELS "dwg_read;AC1027;AC1032;helix;generated;oda"
    TIMEOUT 300)

endif()

add_executable(libdxfrw_spline_rational_weight_precision_tests ${CMAKE_CURRENT_SOURCE_DIR}/spline_rational_weight_precision_tests.cpp)
target_compile_features(libdxfrw_spline_rational_weight_precision_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_spline_rational_weight_precision_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_spline_rational_weight_precision_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_spline_rational_weight_precision_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_spline_rational_weight_precision
    COMMAND libdxfrw_spline_rational_weight_precision_tests
    LABELS "fast;dxf;dwg;spline;helix;roundtrip"
    TIMEOUT 30)


add_executable(libdxfrw_dxf_primitive_subtype_dispatch_tests ${CMAKE_CURRENT_SOURCE_DIR}/dxf_primitive_subtype_dispatch_tests.cpp)
target_compile_features(libdxfrw_dxf_primitive_subtype_dispatch_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dxf_primitive_subtype_dispatch_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dxf_primitive_subtype_dispatch_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dxf_primitive_subtype_dispatch_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dxf_primitive_subtype_dispatch
    COMMAND libdxfrw_dxf_primitive_subtype_dispatch_tests
    LABELS "dxf;fast;entities;compatibility"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_table_child_xrecord_ac1018_candidate_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_table_child_xrecord_ac1018_candidate_tests.cpp)
target_compile_features(libdxfrw_dwg_table_child_xrecord_ac1018_candidate_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_table_child_xrecord_ac1018_candidate_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_table_child_xrecord_ac1018_candidate_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_table_child_xrecord_ac1018_candidate_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_table_child_xrecord_ac1018_candidate
    COMMAND libdxfrw_dwg_table_child_xrecord_ac1018_candidate_tests
    LABELS "dwg;fast;table"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_table_entity_xdictionary_ac1018_candidate_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_table_entity_xdictionary_ac1018_candidate_tests.cpp)
target_compile_features(libdxfrw_dwg_table_entity_xdictionary_ac1018_candidate_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_table_entity_xdictionary_ac1018_candidate_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_table_entity_xdictionary_ac1018_candidate_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_table_entity_xdictionary_ac1018_candidate_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_table_entity_xdictionary_ac1018_candidate
    COMMAND libdxfrw_dwg_table_entity_xdictionary_ac1018_candidate_tests
    LABELS "dwg;fast;table"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_table_entity_reader_lease_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_table_entity_reader_lease_tests.cpp ${_libdxfrw_test_adapter_source})
target_compile_features(libdxfrw_dwg_table_entity_reader_lease_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_table_entity_reader_lease_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_table_entity_reader_lease_tests PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/dwg2dxf)
target_link_libraries(libdxfrw_dwg_table_entity_reader_lease_tests PRIVATE dxfrw)
add_dependencies(libdxfrw_dwg_table_entity_reader_lease_tests libdxfrw_dwg_table_entity_xdictionary_ac1018_candidate_tests)
libdxfrw_add_test(NAME libdxfrw_dwg_table_entity_reader_lease
    COMMAND ${CMAKE_COMMAND} -DBODY_TEST=$<TARGET_FILE:libdxfrw_dwg_table_entity_xdictionary_ac1018_candidate_tests> -DLEASE_TEST=$<TARGET_FILE:libdxfrw_dwg_table_entity_reader_lease_tests> -DTEST_DIR=${CMAKE_CURRENT_BINARY_DIR}/generated-table-entity-lease -P ${CMAKE_CURRENT_SOURCE_DIR}/run_dwg_table_entity_reader_lease.cmake
    LABELS "dwg;fast;table"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_tablestyle_ac1018_candidate_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_tablestyle_ac1018_candidate_tests.cpp)
target_compile_features(libdxfrw_dwg_tablestyle_ac1018_candidate_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_tablestyle_ac1018_candidate_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_tablestyle_ac1018_candidate_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_tablestyle_ac1018_candidate_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_tablestyle_ac1018_candidate
    COMMAND libdxfrw_dwg_tablestyle_ac1018_candidate_tests
    LABELS "dwg;fast;table"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_table_model_ac1018_candidate_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_table_model_ac1018_candidate_tests.cpp ${_libdxfrw_test_adapter_source})
target_compile_features(libdxfrw_dwg_table_model_ac1018_candidate_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_table_model_ac1018_candidate_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_table_model_ac1018_candidate_tests PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/dwg2dxf)
target_link_libraries(libdxfrw_dwg_table_model_ac1018_candidate_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_table_model_ac1018_candidate
    COMMAND libdxfrw_dwg_table_model_ac1018_candidate_tests
    LABELS "dwg;fast;table"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_tablestyle_reader_source_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_tablestyle_reader_source_tests.cpp $<TARGET_OBJECTS:libdxfrw_test_adapter>)
target_compile_features(libdxfrw_dwg_tablestyle_reader_source_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_tablestyle_reader_source_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_tablestyle_reader_source_tests PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/dwg2dxf)
target_link_libraries(libdxfrw_dwg_tablestyle_reader_source_tests PRIVATE dxfrw)
add_dependencies(libdxfrw_dwg_tablestyle_reader_source_tests libdxfrw_dwg_tablestyle_ac1018_candidate_tests)
libdxfrw_add_test(NAME libdxfrw_dwg_tablestyle_reader_source
    COMMAND ${CMAKE_COMMAND} -DBODY_TEST=$<TARGET_FILE:libdxfrw_dwg_tablestyle_ac1018_candidate_tests> -DREADER_TEST=$<TARGET_FILE:libdxfrw_dwg_tablestyle_reader_source_tests> -DTEST_DIR=${CMAKE_CURRENT_BINARY_DIR}/tablestyle_reader_source -P ${CMAKE_CURRENT_SOURCE_DIR}/run_dwg_tablestyle_reader_source.cmake
    LABELS "dwg;fast;table"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_table_projection_ac1018_candidate_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_table_projection_ac1018_candidate_tests.cpp ${_libdxfrw_test_adapter_source})
target_compile_features(libdxfrw_dwg_table_projection_ac1018_candidate_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_table_projection_ac1018_candidate_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_table_projection_ac1018_candidate_tests PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/dwg2dxf)
target_link_libraries(libdxfrw_dwg_table_projection_ac1018_candidate_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_table_projection_ac1018_candidate
    COMMAND libdxfrw_dwg_table_projection_ac1018_candidate_tests
    LABELS "dwg;fast;table"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_tablestyle_extension_dictionary_ac1018_candidate_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_tablestyle_extension_dictionary_ac1018_candidate_tests.cpp)
target_compile_features(libdxfrw_dwg_tablestyle_extension_dictionary_ac1018_candidate_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_tablestyle_extension_dictionary_ac1018_candidate_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_tablestyle_extension_dictionary_ac1018_candidate_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_tablestyle_extension_dictionary_ac1018_candidate_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_tablestyle_extension_dictionary_ac1018_candidate
    COMMAND libdxfrw_dwg_tablestyle_extension_dictionary_ac1018_candidate_tests
    LABELS "dwg;fast;table"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_tablestyle_roundtrip_xrecord_ac1018_candidate_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_tablestyle_roundtrip_xrecord_ac1018_candidate_tests.cpp)
target_compile_features(libdxfrw_dwg_tablestyle_roundtrip_xrecord_ac1018_candidate_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_tablestyle_roundtrip_xrecord_ac1018_candidate_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_tablestyle_roundtrip_xrecord_ac1018_candidate_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_tablestyle_roundtrip_xrecord_ac1018_candidate_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_tablestyle_roundtrip_xrecord_ac1018_candidate
    COMMAND libdxfrw_dwg_tablestyle_roundtrip_xrecord_ac1018_candidate_tests
    LABELS "dwg;fast;table"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_tablestyle_xrecord_reader_binding_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_tablestyle_xrecord_reader_binding_tests.cpp ${_libdxfrw_test_adapter_source})
target_compile_features(libdxfrw_dwg_tablestyle_xrecord_reader_binding_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_tablestyle_xrecord_reader_binding_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_tablestyle_xrecord_reader_binding_tests PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/dwg2dxf)
target_link_libraries(libdxfrw_dwg_tablestyle_xrecord_reader_binding_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_tablestyle_xrecord_reader_binding
    COMMAND libdxfrw_dwg_tablestyle_xrecord_reader_binding_tests ${CMAKE_CURRENT_BINARY_DIR}/generated-tablestyle-xrecord-reader-binding.dwg
    LABELS "dwg;fast;table;xrecord"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_tablestyle_xrecord_full_bundle_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_tablestyle_xrecord_full_bundle_tests.cpp ${_libdxfrw_test_adapter_source})
target_compile_features(libdxfrw_dwg_tablestyle_xrecord_full_bundle_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_tablestyle_xrecord_full_bundle_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_tablestyle_xrecord_full_bundle_tests PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/dwg2dxf)
target_link_libraries(libdxfrw_dwg_tablestyle_xrecord_full_bundle_tests PRIVATE dxfrw)
add_dependencies(libdxfrw_dwg_tablestyle_xrecord_full_bundle_tests
    libdxfrw_dwg_tablecontent_ac1018_candidate_tests libdxfrw_dwg_datatable_ac1018_candidate_tests
    libdxfrw_dwg_tablegeometry_ac1018_candidate_tests libdxfrw_dwg_table_roundtrip_xrecord_ac1018_candidate_tests
    libdxfrw_dwg_tablestyle_ac1018_candidate_tests libdxfrw_dwg_tablestyle_extension_dictionary_ac1018_candidate_tests
    libdxfrw_dwg_cellstylemap_ac1018_candidate_tests)
libdxfrw_add_test(NAME libdxfrw_dwg_tablestyle_xrecord_full_bundle
    COMMAND ${CMAKE_COMMAND} -DCONTENT_TEST=$<TARGET_FILE:libdxfrw_dwg_tablecontent_ac1018_candidate_tests> -DDATA_TEST=$<TARGET_FILE:libdxfrw_dwg_datatable_ac1018_candidate_tests> -DGEOMETRY_TEST=$<TARGET_FILE:libdxfrw_dwg_tablegeometry_ac1018_candidate_tests> -DROOT_TEST=$<TARGET_FILE:libdxfrw_dwg_table_roundtrip_xrecord_ac1018_candidate_tests> -DSTYLE_TEST=$<TARGET_FILE:libdxfrw_dwg_tablestyle_ac1018_candidate_tests> -DDICTIONARY_TEST=$<TARGET_FILE:libdxfrw_dwg_tablestyle_extension_dictionary_ac1018_candidate_tests> -DMAP_TEST=$<TARGET_FILE:libdxfrw_dwg_cellstylemap_ac1018_candidate_tests> -DBIND_TEST=$<TARGET_FILE:libdxfrw_dwg_tablestyle_xrecord_full_bundle_tests> -DTEST_DIR=${CMAKE_CURRENT_BINARY_DIR}/generated-tablestyle-xrecord-full-bundle -P ${CMAKE_CURRENT_SOURCE_DIR}/run_dwg_tablestyle_xrecord_full_bundle.cmake
    LABELS "dwg;fast;table;xrecord"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_tablestyle_extension_dictionary_reader_lease_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_tablestyle_extension_dictionary_reader_lease_tests.cpp ${_libdxfrw_test_adapter_source})
target_compile_features(libdxfrw_dwg_tablestyle_extension_dictionary_reader_lease_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_tablestyle_extension_dictionary_reader_lease_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_tablestyle_extension_dictionary_reader_lease_tests PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/dwg2dxf)
target_link_libraries(libdxfrw_dwg_tablestyle_extension_dictionary_reader_lease_tests PRIVATE dxfrw)
add_dependencies(libdxfrw_dwg_tablestyle_extension_dictionary_reader_lease_tests libdxfrw_dwg_tablestyle_extension_dictionary_ac1018_candidate_tests)
libdxfrw_add_test(NAME libdxfrw_dwg_tablestyle_extension_dictionary_reader_lease
    COMMAND ${CMAKE_COMMAND} -DBODY_TEST=$<TARGET_FILE:libdxfrw_dwg_tablestyle_extension_dictionary_ac1018_candidate_tests> -DLEASE_TEST=$<TARGET_FILE:libdxfrw_dwg_tablestyle_extension_dictionary_reader_lease_tests> -DTEST_DIR=${CMAKE_CURRENT_BINARY_DIR}/generated-tablestyle-dictionary-lease -P ${CMAKE_CURRENT_SOURCE_DIR}/run_dwg_tablestyle_extension_dictionary_reader_lease.cmake
    LABELS "dwg;fast;table"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_cellstylemap_ac1018_candidate_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_cellstylemap_ac1018_candidate_tests.cpp)
target_compile_features(libdxfrw_dwg_cellstylemap_ac1018_candidate_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_cellstylemap_ac1018_candidate_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_cellstylemap_ac1018_candidate_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_cellstylemap_ac1018_candidate_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_cellstylemap_ac1018_candidate
    COMMAND libdxfrw_dwg_cellstylemap_ac1018_candidate_tests
    LABELS "dwg;fast;table"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_cellstylemap_reader_source_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_cellstylemap_reader_source_tests.cpp $<TARGET_OBJECTS:libdxfrw_test_adapter>)
target_compile_features(libdxfrw_dwg_cellstylemap_reader_source_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_cellstylemap_reader_source_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_cellstylemap_reader_source_tests PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/dwg2dxf)
target_link_libraries(libdxfrw_dwg_cellstylemap_reader_source_tests PRIVATE dxfrw)
add_dependencies(libdxfrw_dwg_cellstylemap_reader_source_tests libdxfrw_dwg_cellstylemap_ac1018_candidate_tests libdxfrw_dwg_tablestyle_extension_dictionary_ac1018_candidate_tests libdxfrw_dwg_tablestyle_ac1018_candidate_tests libdxfrw_dwg_tablestyle_roundtrip_xrecord_ac1018_candidate_tests)
libdxfrw_add_test(NAME libdxfrw_dwg_cellstylemap_reader_source
    COMMAND ${CMAKE_COMMAND} -DBODY_TEST=$<TARGET_FILE:libdxfrw_dwg_cellstylemap_ac1018_candidate_tests> -DDICT_BODY_TEST=$<TARGET_FILE:libdxfrw_dwg_tablestyle_extension_dictionary_ac1018_candidate_tests> -DSTYLE_BODY_TEST=$<TARGET_FILE:libdxfrw_dwg_tablestyle_ac1018_candidate_tests> -DXRECORD_BODY_TEST=$<TARGET_FILE:libdxfrw_dwg_tablestyle_roundtrip_xrecord_ac1018_candidate_tests> -DREADER_TEST=$<TARGET_FILE:libdxfrw_dwg_cellstylemap_reader_source_tests> -DTEST_DIR=${CMAKE_CURRENT_BINARY_DIR}/cellstylemap_reader_source -P ${CMAKE_CURRENT_SOURCE_DIR}/run_dwg_cellstylemap_reader_source.cmake
    LABELS "dwg;fast;table"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_ltype_control_byblock_ac1018_candidate_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ltype_control_byblock_ac1018_candidate_tests.cpp)
target_compile_features(libdxfrw_dwg_ltype_control_byblock_ac1018_candidate_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_ltype_control_byblock_ac1018_candidate_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_ltype_control_byblock_ac1018_candidate_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_ltype_control_byblock_ac1018_candidate_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_ltype_control_byblock_ac1018_candidate
    COMMAND libdxfrw_dwg_ltype_control_byblock_ac1018_candidate_tests
    LABELS "dwg;fast;table"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_ltype_table_ticket_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ltype_table_ticket_tests.cpp ${_libdxfrw_test_adapter_source})
target_compile_features(libdxfrw_dwg_ltype_table_ticket_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_ltype_table_ticket_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_ltype_table_ticket_tests PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/dwg2dxf)
target_link_libraries(libdxfrw_dwg_ltype_table_ticket_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_ltype_table_ticket
    COMMAND libdxfrw_dwg_ltype_table_ticket_tests
    LABELS "dwg;fast;table"
    TIMEOUT 30)


add_executable(p5_ac1018_ltype_pair_candidate_live_probe
    ${CMAKE_CURRENT_SOURCE_DIR}/p5_ac1018_ltype_pair_candidate_live_probe.cpp
    ${_libdxfrw_test_adapter_source})
target_compile_features(p5_ac1018_ltype_pair_candidate_live_probe PRIVATE cxx_std_17)
target_compile_options(p5_ac1018_ltype_pair_candidate_live_probe PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(p5_ac1018_ltype_pair_candidate_live_probe PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/dwg2dxf)
target_link_libraries(p5_ac1018_ltype_pair_candidate_live_probe PRIVATE dxfrw)
libdxfrw_add_test(NAME p5_ltype_generated_reader_ticket
    COMMAND p5_ac1018_ltype_pair_candidate_live_probe --self-test ${CMAKE_CURRENT_BINARY_DIR}/generated-p5-ltype-ticket.dwg
    LABELS "dwg;fast;table"
    TIMEOUT 30)


add_executable(p5_ac1018_style_resource_source_probe
    ${CMAKE_CURRENT_SOURCE_DIR}/p5_ac1018_style_resource_source_probe.cpp
    ${_libdxfrw_test_adapter_source})
target_compile_features(p5_ac1018_style_resource_source_probe PRIVATE cxx_std_17)
target_compile_options(p5_ac1018_style_resource_source_probe PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(p5_ac1018_style_resource_source_probe PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/dwg2dxf)
target_link_libraries(p5_ac1018_style_resource_source_probe PRIVATE dxfrw)
libdxfrw_add_test(NAME p5_style_resource_generated_source_binding
    COMMAND p5_ac1018_style_resource_source_probe ${CMAKE_CURRENT_BINARY_DIR}/generated-p5-style-resource-source.dwg
    LABELS "dwg;fast;table"
    TIMEOUT 30)


add_executable(libdxfrw_mpolygon_fill_default_tests mpolygon_fill_default_tests.cpp)
target_compile_features(libdxfrw_mpolygon_fill_default_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_mpolygon_fill_default_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_mpolygon_fill_default_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_mpolygon_fill_default_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_mpolygon_fill_default
    COMMAND libdxfrw_mpolygon_fill_default_tests
    LABELS "dxf;fast;mpolygon"
    TIMEOUT 30)


add_executable(libdxfrw_mpolygon_edge_projection_tests mpolygon_edge_projection_tests.cpp)
target_compile_features(libdxfrw_mpolygon_edge_projection_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_mpolygon_edge_projection_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_mpolygon_edge_projection_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_mpolygon_edge_projection_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_mpolygon_edge_projection
    COMMAND libdxfrw_mpolygon_edge_projection_tests
    LABELS "dxf;fast;mpolygon;geometry"
    TIMEOUT 30)


add_executable(libdxfrw_dimassoc_duplicate_dxf_tests dimassoc_duplicate_dxf_tests.cpp)
target_compile_features(libdxfrw_dimassoc_duplicate_dxf_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dimassoc_duplicate_dxf_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dimassoc_duplicate_dxf_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dimassoc_duplicate_dxf_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dimassoc_duplicate_dxf
    COMMAND libdxfrw_dimassoc_duplicate_dxf_tests
    LABELS "dxf;fast;dimassoc;generated"
    TIMEOUT 30)


find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
libdxfrw_add_test(NAME libdxfrw_dwg_physical_source_file_retry
    COMMAND ${CMAKE_COMMAND} "-DGENERATOR=$<TARGET_FILE:libdxfrw_dwg_ac1024_layer_binding_tests>" "-DRETRY=$<TARGET_FILE:libdxfrw_dwg_physical_source_file_retry>" "-DMUTATOR=${CMAKE_CURRENT_SOURCE_DIR}/mutate_ac1024_ltype_control_slots.py" "-DPYTHON=${Python3_EXECUTABLE}" "-DSCRATCH=${CMAKE_CURRENT_BINARY_DIR}/physical-source-file-retry-scratch" -P ${CMAKE_CURRENT_SOURCE_DIR}/dwg_physical_source_file_retry.cmake
    LABELS "dwg;fast;generated;source;transaction"
    TIMEOUT 30)


endif()

add_executable(libdxfrw_dxf_mtext_caret_tests dxf_mtext_caret_tests.cpp)
target_compile_features(libdxfrw_dxf_mtext_caret_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dxf_mtext_caret_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dxf_mtext_caret_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dxf_mtext_caret_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dxf_mtext_caret
    COMMAND libdxfrw_dxf_mtext_caret_tests
    LABELS "dxf;fast;mtext"
    TIMEOUT 30)


add_executable(libdxfrw_dxf_field_mtext_tests dxf_field_mtext_tests.cpp)
target_compile_features(libdxfrw_dxf_field_mtext_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dxf_field_mtext_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dxf_field_mtext_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dxf_field_mtext_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dxf_field_mtext
    COMMAND libdxfrw_dxf_field_mtext_tests
    LABELS "dxf;fast;field;mtext"
    TIMEOUT 30)


add_executable(libdxfrw_dxf_default_plotstyle_graph_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dxf_default_plotstyle_graph_tests.cpp)
target_compile_features(libdxfrw_dxf_default_plotstyle_graph_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dxf_default_plotstyle_graph_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dxf_default_plotstyle_graph_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dxf_default_plotstyle_graph_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dxf_default_plotstyle_graph
    COMMAND libdxfrw_dxf_default_plotstyle_graph_tests "${CMAKE_CURRENT_BINARY_DIR}/default-plotstyle-graph-scratch.dxf"
    LABELS "fast;dxf;plotstyle;generated"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_eed_layer_write_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_eed_layer_write_tests.cpp)
target_compile_features(libdxfrw_dwg_eed_layer_write_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_eed_layer_write_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_eed_layer_write_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_eed_layer_write_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_eed_layer_write
    COMMAND libdxfrw_dwg_eed_layer_write_tests
    LABELS "fast;dwg;xdata;transaction;generated"
    TIMEOUT 20)


add_executable(libdxfrw_dxf_staged_hatch_graph_tests ${CMAKE_CURRENT_SOURCE_DIR}/dxf_staged_hatch_graph_tests.cpp)
target_compile_features(libdxfrw_dxf_staged_hatch_graph_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dxf_staged_hatch_graph_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dxf_staged_hatch_graph_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dxf_staged_hatch_graph_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dxf_staged_hatch_graph
    COMMAND libdxfrw_dxf_staged_hatch_graph_tests
    LABELS "dxf;fast;hatch;transaction;generated"
    TIMEOUT 30)


# This private helper deliberately compiles without any C++17 dependency.
# The C++17 build additionally compares its token contract with from_chars.
foreach(_dxf_hex_standard IN ITEMS 14 17)
    add_executable(libdxfrw_dxf_hex_cxx${_dxf_hex_standard}_tests
        ${CMAKE_CURRENT_SOURCE_DIR}/dxf_hex_tests.cpp)
    set_target_properties(libdxfrw_dxf_hex_cxx${_dxf_hex_standard}_tests PROPERTIES
        CXX_STANDARD ${_dxf_hex_standard} CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
    target_include_directories(libdxfrw_dxf_hex_cxx${_dxf_hex_standard}_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
    target_compile_options(libdxfrw_dxf_hex_cxx${_dxf_hex_standard}_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
    if(_dxf_hex_standard EQUAL 17)
        target_link_libraries(libdxfrw_dxf_hex_cxx17_tests PRIVATE dxfrw)
    endif()
libdxfrw_add_test(NAME libdxfrw_dxf_hex_cxx${_dxf_hex_standard}
    COMMAND libdxfrw_dxf_hex_cxx${_dxf_hex_standard}_tests
    LABELS "fast;dxf;numeric;compatibility"
    TIMEOUT 15)

endforeach()

# Source-only provenance checks; these require no drawing fixtures.

# Independent-frame source edge observation; this is not an output admission gate.
add_executable(libdxfrw_dwg_ac1024_ltype_member_wire_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1024_ltype_member_wire_tests.cpp)
target_compile_features(libdxfrw_dwg_ac1024_ltype_member_wire_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_ac1024_ltype_member_wire_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_ac1024_ltype_member_wire_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_ac1024_ltype_member_wire_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_ac1024_ltype_member_wire
    COMMAND libdxfrw_dwg_ac1024_ltype_member_wire_tests
    LABELS "dwg;fast;table"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_object_staging_cxx14_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_object_staging_cxx14_tests.cpp)
target_compile_features(libdxfrw_dwg_object_staging_cxx14_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_object_staging_cxx14_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_object_staging_cxx14_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_object_staging_cxx14_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_object_staging_cxx14
    COMMAND libdxfrw_dwg_object_staging_cxx14_tests
    LABELS "dwg;fast;objects;generated;staging"
    TIMEOUT 30)


add_executable(libdxfrw_security_ac1024_viewport_frozen_layer_count_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1024_viewport_frozen_layer_count_security_tests.cpp)
target_compile_features(libdxfrw_security_ac1024_viewport_frozen_layer_count_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_security_ac1024_viewport_frozen_layer_count_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_security_ac1024_viewport_frozen_layer_count_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_security_ac1024_viewport_frozen_layer_count_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_security_ac1024_viewport_frozen_layer_count
    COMMAND libdxfrw_security_ac1024_viewport_frozen_layer_count_tests
    LABELS "security;dwg;fast;AC1024;generated;count;limit;retry"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_security_ac1024_viewport_handle_tail_truncation_corpus
    COMMAND libdxfrw_security_ac1024_viewport_frozen_layer_count_tests --truncation-corpus
    LABELS "security;dwg;fast;AC1024;generated;truncation;retry"
    TIMEOUT 60)

libdxfrw_add_test(NAME libdxfrw_security_ac1024_viewport_string_stream_truncation_corpus
    COMMAND libdxfrw_security_ac1024_viewport_frozen_layer_count_tests --string-stream-truncation
    LABELS "security;dwg;fast;AC1024;generated;strings;truncation;retry"
    TIMEOUT 60)


add_executable(libdxfrw_security_ac1021_polyline_owned_object_count_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1021_polyline_owned_object_count_security_tests.cpp)
target_compile_features(libdxfrw_security_ac1021_polyline_owned_object_count_tests PRIVATE cxx_std_14)
target_compile_options(libdxfrw_security_ac1021_polyline_owned_object_count_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_security_ac1021_polyline_owned_object_count_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_security_ac1021_polyline_owned_object_count_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_security_ac1021_polyline_owned_object_count_corpus
    COMMAND libdxfrw_security_ac1021_polyline_owned_object_count_tests --security-owned-count
    LABELS "security;dwg;fast;AC1021;generated;polyline;count;retry"
    TIMEOUT 180)


libdxfrw_add_test(NAME libdxfrw_security_ac1021_polyline_3d_owned_object_count_corpus
    COMMAND libdxfrw_security_ac1021_polyline_owned_object_count_tests --security-owned-count-3d
    LABELS "security;dwg;fast;AC1021;generated;polyline;3d;count;retry"
    TIMEOUT 180)


libdxfrw_add_test(NAME libdxfrw_security_ac1021_polyline_mesh_owned_object_count_corpus
    COMMAND libdxfrw_security_ac1021_polyline_owned_object_count_tests --security-owned-count-mesh
    LABELS "security;dwg;fast;AC1021;generated;polyline;mesh;count;retry"
    TIMEOUT 180)


libdxfrw_add_test(NAME libdxfrw_security_ac1021_polyline_mesh_dimension_truncation_corpus
    COMMAND libdxfrw_security_ac1021_polyline_owned_object_count_tests --security-mesh-dimension-truncation
    LABELS "security;dwg;fast;AC1021;generated;polyline;mesh;count;truncation;retry"
    TIMEOUT 60)


add_executable(libdxfrw_security_ac1024_polyline_mesh_dimension_truncation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1024_polyline_mesh_dimension_truncation_security_tests.cpp)
target_compile_features(libdxfrw_security_ac1024_polyline_mesh_dimension_truncation_tests PRIVATE cxx_std_14)
target_compile_options(libdxfrw_security_ac1024_polyline_mesh_dimension_truncation_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_security_ac1024_polyline_mesh_dimension_truncation_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_security_ac1024_polyline_mesh_dimension_truncation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_security_ac1024_polyline_mesh_dimension_truncation_corpus
    COMMAND libdxfrw_security_ac1024_polyline_mesh_dimension_truncation_tests
    LABELS "security;dwg;fast;AC1024;generated;polyline;mesh;count;truncation;retry"
    TIMEOUT 60)


libdxfrw_add_test(NAME libdxfrw_security_ac1021_polyline_pface_owned_object_count_corpus
    COMMAND libdxfrw_security_ac1021_polyline_owned_object_count_tests --security-owned-count-pface
    LABELS "security;dwg;fast;AC1021;generated;polyline;pface;count;retry"
    TIMEOUT 180)


add_executable(libdxfrw_security_ac1021_lwpolyline_vertex_count_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1021_lwpolyline_vertex_count_security_tests.cpp)
target_compile_features(libdxfrw_security_ac1021_lwpolyline_vertex_count_tests PRIVATE cxx_std_14)
target_compile_options(libdxfrw_security_ac1021_lwpolyline_vertex_count_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_security_ac1021_lwpolyline_vertex_count_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_security_ac1021_lwpolyline_vertex_count_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_security_ac1021_lwpolyline_vertex_count_corpus
    COMMAND libdxfrw_security_ac1021_lwpolyline_vertex_count_tests
    LABELS "security;dwg;fast;AC1021;generated;lwpolyline;count;retry"
    TIMEOUT 180)

libdxfrw_add_test(NAME libdxfrw_security_ac1021_lwpolyline_bulge_count_corpus
    COMMAND libdxfrw_security_ac1021_lwpolyline_vertex_count_tests --bulge-count
    LABELS "security;dwg;fast;AC1021;generated;lwpolyline;bulge;count;retry"
    TIMEOUT 180)

libdxfrw_add_test(NAME libdxfrw_security_ac1021_lwpolyline_width_count_corpus
    COMMAND libdxfrw_security_ac1021_lwpolyline_vertex_count_tests --width-count
    LABELS "security;dwg;fast;AC1021;generated;lwpolyline;width;count;retry"
    TIMEOUT 180)


add_executable(libdxfrw_security_ac1024_lwpolyline_vertex_id_count_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1024_lwpolyline_vertex_id_count_security_tests.cpp)
target_compile_features(libdxfrw_security_ac1024_lwpolyline_vertex_id_count_tests PRIVATE cxx_std_14)
target_compile_options(libdxfrw_security_ac1024_lwpolyline_vertex_id_count_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_security_ac1024_lwpolyline_vertex_id_count_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_security_ac1024_lwpolyline_vertex_id_count_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_security_ac1024_lwpolyline_vertex_id_count_corpus
    COMMAND libdxfrw_security_ac1024_lwpolyline_vertex_id_count_tests
    LABELS "security;dwg;fast;AC1024;generated;lwpolyline;vertex-id;count;retry"
    TIMEOUT 240)


add_executable(libdxfrw_security_ac1024_mesh_vertex_count_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1024_mesh_vertex_count_security_tests.cpp)
target_compile_features(libdxfrw_security_ac1024_mesh_vertex_count_tests PRIVATE cxx_std_14)
target_compile_options(libdxfrw_security_ac1024_mesh_vertex_count_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_security_ac1024_mesh_vertex_count_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_security_ac1024_mesh_vertex_count_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_security_ac1024_mesh_vertex_count_corpus
    COMMAND libdxfrw_security_ac1024_mesh_vertex_count_tests
    LABELS "security;dwg;fast;AC1024;generated;mesh;vertex;count;retry"
    TIMEOUT 180)


add_executable(libdxfrw_security_ac1024_mesh_face_stream_count_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1024_mesh_face_stream_count_security_tests.cpp)
target_compile_features(libdxfrw_security_ac1024_mesh_face_stream_count_tests PRIVATE cxx_std_14)
target_compile_options(libdxfrw_security_ac1024_mesh_face_stream_count_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_security_ac1024_mesh_face_stream_count_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_security_ac1024_mesh_face_stream_count_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_security_ac1024_mesh_face_stream_count_corpus
    COMMAND libdxfrw_security_ac1024_mesh_face_stream_count_tests
    LABELS "security;dwg;fast;AC1024;generated;mesh;face-stream;count;retry"
    TIMEOUT 180)


add_executable(libdxfrw_security_ac1024_mesh_edge_count_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1024_mesh_edge_count_security_tests.cpp)
target_compile_features(libdxfrw_security_ac1024_mesh_edge_count_tests PRIVATE cxx_std_14)
target_compile_options(libdxfrw_security_ac1024_mesh_edge_count_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_security_ac1024_mesh_edge_count_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_security_ac1024_mesh_edge_count_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_security_ac1024_mesh_edge_count_corpus
    COMMAND libdxfrw_security_ac1024_mesh_edge_count_tests
    LABELS "security;dwg;fast;AC1024;generated;mesh;edge;count;retry"
    TIMEOUT 180)


add_executable(libdxfrw_security_ac1024_mesh_crease_count_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1024_mesh_crease_count_security_tests.cpp)
target_compile_features(libdxfrw_security_ac1024_mesh_crease_count_tests PRIVATE cxx_std_14)
target_compile_options(libdxfrw_security_ac1024_mesh_crease_count_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_security_ac1024_mesh_crease_count_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_security_ac1024_mesh_crease_count_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_security_ac1024_mesh_crease_count_corpus
    COMMAND libdxfrw_security_ac1024_mesh_crease_count_tests
    LABELS "security;dwg;fast;AC1024;generated;mesh;crease;count;retry"
    TIMEOUT 240)


add_executable(libdxfrw_security_ac1024_image_clip_count_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1024_image_clip_count_security_tests.cpp)
target_compile_features(libdxfrw_security_ac1024_image_clip_count_tests PRIVATE cxx_std_14)
target_compile_options(libdxfrw_security_ac1024_image_clip_count_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_security_ac1024_image_clip_count_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_security_ac1024_image_clip_count_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_security_ac1024_image_clip_count_corpus
    COMMAND libdxfrw_security_ac1024_image_clip_count_tests
    LABELS "security;dwg;fast;AC1024;generated;image;clip;count;retry"
    TIMEOUT 180)


add_executable(libdxfrw_security_ac1024_mleader_root_break_count_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1024_mleader_root_break_count_security_tests.cpp)
target_compile_features(libdxfrw_security_ac1024_mleader_root_break_count_tests PRIVATE cxx_std_14)
target_compile_options(libdxfrw_security_ac1024_mleader_root_break_count_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_security_ac1024_mleader_root_break_count_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_security_ac1024_mleader_root_break_count_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_security_ac1024_mleader_root_break_count_corpus
    COMMAND libdxfrw_security_ac1024_mleader_root_break_count_tests
    LABELS "security;dwg;fast;AC1024;generated;mleader;break;count;retry"
    TIMEOUT 180)


add_executable(libdxfrw_security_ac1024_mleader_line_point_count_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1024_mleader_line_point_count_security_tests.cpp)
target_compile_features(libdxfrw_security_ac1024_mleader_line_point_count_tests PRIVATE cxx_std_14)
target_compile_options(libdxfrw_security_ac1024_mleader_line_point_count_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_security_ac1024_mleader_line_point_count_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_security_ac1024_mleader_line_point_count_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_security_ac1024_mleader_line_point_count_corpus
    COMMAND libdxfrw_security_ac1024_mleader_line_point_count_tests
    LABELS "security;dwg;fast;AC1024;generated;mleader;line;point;count;retry"
    TIMEOUT 180)


add_executable(libdxfrw_security_ac1024_mleader_leader_line_count_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1024_mleader_leader_line_count_security_tests.cpp)
target_compile_features(libdxfrw_security_ac1024_mleader_leader_line_count_tests PRIVATE cxx_std_14)
target_compile_options(libdxfrw_security_ac1024_mleader_leader_line_count_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_security_ac1024_mleader_leader_line_count_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_security_ac1024_mleader_leader_line_count_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_security_ac1024_mleader_leader_line_count_corpus
    COMMAND libdxfrw_security_ac1024_mleader_leader_line_count_tests
    LABELS "security;dwg;fast;AC1024;generated;mleader;leader-line;count;retry"
    TIMEOUT 240)


add_executable(libdxfrw_security_ac1024_mleader_root_count_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1024_mleader_root_count_security_tests.cpp)
target_compile_features(libdxfrw_security_ac1024_mleader_root_count_tests PRIVATE cxx_std_14)
target_compile_options(libdxfrw_security_ac1024_mleader_root_count_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_security_ac1024_mleader_root_count_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_security_ac1024_mleader_root_count_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_security_ac1024_mleader_root_count_corpus
    COMMAND libdxfrw_security_ac1024_mleader_root_count_tests
    LABELS "security;dwg;fast;AC1024;generated;mleader;root;count;retry"
    TIMEOUT 240)


add_executable(libdxfrw_security_ac1024_mleader_column_size_count_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1024_mleader_column_size_count_security_tests.cpp)
target_compile_features(libdxfrw_security_ac1024_mleader_column_size_count_tests PRIVATE cxx_std_14)
target_compile_options(libdxfrw_security_ac1024_mleader_column_size_count_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_security_ac1024_mleader_column_size_count_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_security_ac1024_mleader_column_size_count_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_security_ac1024_mleader_column_size_count_corpus
    COMMAND libdxfrw_security_ac1024_mleader_column_size_count_tests
    LABELS "security;dwg;fast;AC1024;generated;mleader;text;column;count;retry"
    TIMEOUT 240)


add_executable(libdxfrw_security_ac1021_insert_owned_attribute_count_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1021_insert_owned_attribute_count_security_tests.cpp)
target_compile_features(libdxfrw_security_ac1021_insert_owned_attribute_count_tests PRIVATE cxx_std_14)
target_compile_options(libdxfrw_security_ac1021_insert_owned_attribute_count_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_security_ac1021_insert_owned_attribute_count_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_security_ac1021_insert_owned_attribute_count_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_security_ac1021_insert_owned_attribute_count_corpus
    COMMAND libdxfrw_security_ac1021_insert_owned_attribute_count_tests --security-owned-count
    LABELS "security;dwg;fast;AC1021;generated;insert;count;retry"
    TIMEOUT 180)


libdxfrw_add_test(NAME libdxfrw_security_ac1021_minsert_owned_attribute_count_corpus
    COMMAND libdxfrw_security_ac1021_insert_owned_attribute_count_tests --security-minsert-owned-count
    LABELS "security;dwg;fast;AC1021;generated;minsert;count;retry"
    TIMEOUT 180)


add_executable(libdxfrw_security_ac1021_point_angle_truncation_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_ac1021_point_angle_truncation_security_tests.cpp)
target_compile_features(libdxfrw_security_ac1021_point_angle_truncation_tests PRIVATE cxx_std_14)
target_compile_options(libdxfrw_security_ac1021_point_angle_truncation_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_security_ac1021_point_angle_truncation_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_security_ac1021_point_angle_truncation_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_security_ac1021_point_angle_truncation_corpus
    COMMAND libdxfrw_security_ac1021_point_angle_truncation_tests
    LABELS "security;dwg;AC1021;generated;truncation;point;retry"
    TIMEOUT 30)


add_executable(libdxfrw_dwg_header_required_versions_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_header_required_versions_tests.cpp)
target_compile_features(libdxfrw_dwg_header_required_versions_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_header_required_versions_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_header_required_versions_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_header_required_versions_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_header_required_versions
    COMMAND libdxfrw_dwg_header_required_versions_tests
    LABELS "dwg;header;fast;transaction"
    TIMEOUT 30)

libdxfrw_add_test(NAME libdxfrw_coverage_v2_generated
    COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tools/coverage_v2.py --check
    LABELS "fast;coverage;inventory" TIMEOUT 30)
libdxfrw_add_test(NAME libdxfrw_coverage_v2_comparator
    COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/test_coverage_v2.py
    LABELS "fast;coverage;inventory" TIMEOUT 30)

add_executable(libdxfrw_dwg_mtext_r2018_extents_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_mtext_r2018_extents_tests.cpp)
target_compile_features(libdxfrw_dwg_mtext_r2018_extents_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_mtext_r2018_extents_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_mtext_r2018_extents_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dwg_mtext_r2018_extents_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dwg_mtext_r2018_extents
    COMMAND libdxfrw_dwg_mtext_r2018_extents_tests
    LABELS "fast;dwg;mtext;AC1032;generated;alignment" TIMEOUT 30)
if(LIBDXFRW_ENABLE_ODA_BASIC_GEOMETRY)
    libdxfrw_add_test(NAME libdxfrw_dwg_mtext_r2018_attribute_style_native
        COMMAND ${LIBDXFRW_PYTHON_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/dwg_mtext_r2018_style_native.py
            --fixture-writer $<TARGET_FILE:libdxfrw_dwg_mtext_r2018_extents_tests>
            --oda ${LIBDXFRW_BASIC_GEOMETRY_ODA}
        LABELS "dwg;mtext;AC1032;native;generated" TIMEOUT 450)
endif()

add_executable(libdxfrw_dxf_idbuffer_reference_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/dxf_idbuffer_reference_tests.cpp)
target_compile_features(libdxfrw_dxf_idbuffer_reference_tests PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dxf_idbuffer_reference_tests PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dxf_idbuffer_reference_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(libdxfrw_dxf_idbuffer_reference_tests PRIVATE dxfrw)
libdxfrw_add_test(NAME libdxfrw_dxf_idbuffer_reference_order
    COMMAND libdxfrw_dxf_idbuffer_reference_tests
    LABELS "dxf;fast;generated;idbuffer"
)

add_executable(libdxfrw_dwg_table_entity_witness
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_table_entity_witness.cpp)
target_compile_features(libdxfrw_dwg_table_entity_witness PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_table_entity_witness PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_table_entity_witness PRIVATE
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(libdxfrw_dwg_table_entity_witness PRIVATE dxfrw)
set(LIBDXFRW_LIBREDWG_TABLE_ENTITY_DIR "" CACHE PATH
    "Optional directory containing the pinned AC1021 table entity witnesses")
if(Python3_Interpreter_FOUND)
    libdxfrw_add_test(NAME libdxfrw_dwg_table_entity_comparator
        COMMAND ${Python3_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/dwg_table_entity_reference.py --self-test
        LABELS "dwg;table;fast" TIMEOUT 30)
    if(LIBDXFRW_DWGREAD_EXECUTABLE AND LIBDXFRW_LIBREDWG_TABLE_ENTITY_DIR)
        libdxfrw_add_test(NAME libdxfrw_dwg_table_entity_libredwg_reference
            COMMAND ${Python3_EXECUTABLE} -B
                ${CMAKE_CURRENT_SOURCE_DIR}/dwg_table_entity_reference.py
                --probe $<TARGET_FILE:libdxfrw_dwg_table_entity_witness>
                --dwgread ${LIBDXFRW_DWGREAD_EXECUTABLE}
                --dir ${LIBDXFRW_LIBREDWG_TABLE_ENTITY_DIR}
            LABELS "dwg;table;source;external" TIMEOUT 180)
    endif()
endif()

add_executable(libdxfrw_dwg_plotsettings_oracle_dump
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_plotsettings_oracle_dump.cpp)
target_compile_features(libdxfrw_dwg_plotsettings_oracle_dump PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_plotsettings_oracle_dump PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_plotsettings_oracle_dump PRIVATE
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(libdxfrw_dwg_plotsettings_oracle_dump PRIVATE dxfrw)
if(Python3_Interpreter_FOUND)
    libdxfrw_add_test(NAME libdxfrw_dwg_plotsettings_comparator
        COMMAND ${Python3_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/dwg_plotsettings_reference.py --self-test
        LABELS "dwg;plotsettings;fast" TIMEOUT 30)
    if(LIBDXFRW_DWGREAD_EXECUTABLE AND LIBDXFRW_DWG_SOURCE_FIXTURE_DIR)
        libdxfrw_add_test(NAME libdxfrw_dwg_plotsettings_libredwg_reference
            COMMAND ${Python3_EXECUTABLE} -B
                ${CMAKE_CURRENT_SOURCE_DIR}/dwg_plotsettings_reference.py
                --probe $<TARGET_FILE:libdxfrw_dwg_plotsettings_oracle_dump>
                --dwgread ${LIBDXFRW_DWGREAD_EXECUTABLE}
                --dir ${LIBDXFRW_DWG_SOURCE_FIXTURE_DIR}
            LABELS "dwg;plotsettings;external" TIMEOUT 120)
    endif()
endif()

add_executable(libdxfrw_dwg_layout_oracle_dump
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_layout_oracle_dump.cpp)
target_compile_features(libdxfrw_dwg_layout_oracle_dump PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_layout_oracle_dump PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_layout_oracle_dump PRIVATE
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(libdxfrw_dwg_layout_oracle_dump PRIVATE dxfrw)
if(Python3_Interpreter_FOUND)
    libdxfrw_add_test(NAME libdxfrw_dwg_layout_comparator
        COMMAND ${Python3_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/dwg_layout_reference.py --self-test
        LABELS "dwg;layout;fast" TIMEOUT 30)
    if(LIBDXFRW_DWGREAD_EXECUTABLE AND LIBDXFRW_DWG_SOURCE_FIXTURE_DIR)
        libdxfrw_add_test(NAME libdxfrw_dwg_layout_libredwg_reference
            COMMAND ${Python3_EXECUTABLE} -B
                ${CMAKE_CURRENT_SOURCE_DIR}/dwg_layout_reference.py
                --probe $<TARGET_FILE:libdxfrw_dwg_layout_oracle_dump>
                --dwgread ${LIBDXFRW_DWGREAD_EXECUTABLE}
                --dir ${LIBDXFRW_DWG_SOURCE_FIXTURE_DIR}
            LABELS "dwg;layout;external" TIMEOUT 120)
    endif()
endif()

add_executable(libdxfrw_dwg_mlinestyle_oracle_dump
    ${CMAKE_CURRENT_SOURCE_DIR}/dwg_mlinestyle_oracle_dump.cpp)
target_compile_features(libdxfrw_dwg_mlinestyle_oracle_dump PRIVATE cxx_std_17)
target_compile_options(libdxfrw_dwg_mlinestyle_oracle_dump PRIVATE ${LIBDXFRW_WARNING_FLAGS})
target_include_directories(libdxfrw_dwg_mlinestyle_oracle_dump PRIVATE
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(libdxfrw_dwg_mlinestyle_oracle_dump PRIVATE dxfrw)
if(Python3_Interpreter_FOUND)
    libdxfrw_add_test(NAME libdxfrw_dwg_mlinestyle_comparator
        COMMAND ${Python3_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/dwg_mlinestyle_reference.py --self-test
        LABELS "dwg;mlinestyle;fast" TIMEOUT 30)
    if(LIBDXFRW_DWGREAD_EXECUTABLE AND LIBDXFRW_DWG_SOURCE_FIXTURE_DIR)
        libdxfrw_add_test(NAME libdxfrw_dwg_mlinestyle_libredwg_reference
            COMMAND ${Python3_EXECUTABLE} -B
                ${CMAKE_CURRENT_SOURCE_DIR}/dwg_mlinestyle_reference.py
                --probe $<TARGET_FILE:libdxfrw_dwg_mlinestyle_oracle_dump>
                --dwgread ${LIBDXFRW_DWGREAD_EXECUTABLE}
                --dir ${LIBDXFRW_DWG_SOURCE_FIXTURE_DIR}
            LABELS "dwg;mlinestyle;external" TIMEOUT 120)
    endif()
endif()

set(LIBDXFRW_TIKA_DWG_DIR "" CACHE PATH
    "Optional directory containing the pinned Apache Tika DWG witnesses")
if(LIBDXFRW_TIKA_DWG_DIR)
    if(NOT Python3_Interpreter_FOUND OR NOT LIBDXFRW_DWGREAD_EXECUTABLE)
        message(FATAL_ERROR "Tika witnesses require Python and LIBDXFRW_DWGREAD_EXECUTABLE")
    endif()
    libdxfrw_add_test(NAME libdxfrw_dwg_tika_source_reference
        COMMAND ${Python3_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/dwg_tika_source_reference.py
            --probe-dir $<TARGET_FILE_DIR:libdxfrw_dwg_mlinestyle_oracle_dump>
            --dwgread ${LIBDXFRW_DWGREAD_EXECUTABLE} --dir ${LIBDXFRW_TIKA_DWG_DIR}
        LABELS "dwg;external;source;AC1024;AC1027;AC1032" TIMEOUT 600)
endif()

set(LIBDXFRW_NEXTGIS_DWG_DIR "" CACHE PATH
    "Optional directory containing pinned NextGIS AutoCAD 2016 geometry samples")
if(LIBDXFRW_NEXTGIS_DWG_DIR)
    if(NOT Python3_Interpreter_FOUND OR NOT LIBDXFRW_DWGREAD_EXECUTABLE)
        message(FATAL_ERROR "NextGIS witnesses require Python and LIBDXFRW_DWGREAD_EXECUTABLE")
    endif()
    libdxfrw_add_test(NAME libdxfrw_dwg_nextgis_geometry_reference
        COMMAND ${Python3_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/dwg_nextgis_geometry_reference.py
            --reader $<TARGET_FILE:libdxfrw_dwg_basic_geometry_witness>
            --dwgread ${LIBDXFRW_DWGREAD_EXECUTABLE} --dir ${LIBDXFRW_NEXTGIS_DWG_DIR}
        LABELS "dwg;external;source;basic-geometry" TIMEOUT 600)
endif()

set(LIBDXFRW_LIBREDWG_POLYLINE_DIR "" CACHE PATH
    "Optional LibreDWG test-data directory containing the pinned R2018 polyline and property dump")
if(LIBDXFRW_LIBREDWG_POLYLINE_DIR)
    if(NOT Python3_Interpreter_FOUND OR NOT LIBDXFRW_DWGREAD_EXECUTABLE)
        message(FATAL_ERROR "LibreDWG polyline witness requires Python and LIBDXFRW_DWGREAD_EXECUTABLE")
    endif()
    libdxfrw_add_test(NAME libdxfrw_dwg_libredwg_polyline_reference
        COMMAND ${Python3_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/dwg_libredwg_polyline_reference.py
            --reader $<TARGET_FILE:libdxfrw_dwg_basic_geometry_witness>
            --dwgread ${LIBDXFRW_DWGREAD_EXECUTABLE} --dir ${LIBDXFRW_LIBREDWG_POLYLINE_DIR}
        LABELS "dwg;external;source;AC1032" TIMEOUT 120)
endif()

set(LIBDXFRW_LIBREDWG_SPLINE_DIR "" CACHE PATH
    "Optional LibreDWG test-data directory containing pinned versioned Spline samples")
if(LIBDXFRW_LIBREDWG_SPLINE_DIR)
    if(NOT Python3_Interpreter_FOUND OR NOT LIBDXFRW_DWGREAD_EXECUTABLE)
        message(FATAL_ERROR "LibreDWG SPLINE witness requires Python and dwgread")
    endif()
    add_executable(libdxfrw_dwg_spline_witness
        ${CMAKE_CURRENT_SOURCE_DIR}/dwg_spline_witness.cpp)
    target_compile_features(libdxfrw_dwg_spline_witness PRIVATE cxx_std_17)
    target_compile_options(libdxfrw_dwg_spline_witness PRIVATE ${LIBDXFRW_WARNING_FLAGS})
    target_link_libraries(libdxfrw_dwg_spline_witness PRIVATE dxfrw)
    foreach(year IN ITEMS 2010 2013 2018)
        libdxfrw_add_test(NAME libdxfrw_dwg_libredwg_spline_${year}
            COMMAND ${Python3_EXECUTABLE} -B
                ${CMAKE_CURRENT_SOURCE_DIR}/dwg_libredwg_spline_reference.py
                --probe $<TARGET_FILE:libdxfrw_dwg_spline_witness>
                --dwgread ${LIBDXFRW_DWGREAD_EXECUTABLE}
                --dir ${LIBDXFRW_LIBREDWG_SPLINE_DIR} --year ${year}
            LABELS "dwg;external;source;spline" TIMEOUT 300)
    endforeach()
    foreach(corpus IN ITEMS dynamic-blocks gh44)
        libdxfrw_add_test(NAME libdxfrw_dwg_libredwg_spline_${corpus}
            COMMAND ${Python3_EXECUTABLE} -B
                ${CMAKE_CURRENT_SOURCE_DIR}/dwg_libredwg_spline_reference.py
                --probe $<TARGET_FILE:libdxfrw_dwg_spline_witness>
                --dwgread ${LIBDXFRW_DWGREAD_EXECUTABLE}
                --dir ${LIBDXFRW_LIBREDWG_SPLINE_DIR} --corpus ${corpus}
            LABELS "dwg;external;source;spline" TIMEOUT 300)
    endforeach()
endif()

set(LIBDXFRW_LIBREDWG_COMPOUND_DIR "" CACHE PATH
    "Optional LibreDWG test-data directory containing pinned compound ownership samples")
set(LIBDXFRW_COMPOUND_ODA "" CACHE FILEPATH
    "Optional ODA File Converter for compound ownership resave checks")
if(LIBDXFRW_LIBREDWG_COMPOUND_DIR)
    if(NOT Python3_Interpreter_FOUND OR NOT LIBDXFRW_DWGREAD_EXECUTABLE)
        message(FATAL_ERROR "LibreDWG compound ownership witness requires Python and dwgread")
    endif()
    add_executable(libdxfrw_dwg_compound_owner_witness
        ${CMAKE_CURRENT_SOURCE_DIR}/dwg_compound_owner_witness.cpp)
    target_compile_features(libdxfrw_dwg_compound_owner_witness PRIVATE cxx_std_17)
    target_compile_options(libdxfrw_dwg_compound_owner_witness PRIVATE ${LIBDXFRW_WARNING_FLAGS})
    target_link_libraries(libdxfrw_dwg_compound_owner_witness PRIVATE dxfrw)
    libdxfrw_add_test(NAME libdxfrw_dwg_libredwg_compound_owner_reference
        COMMAND ${Python3_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/dwg_libredwg_compound_owner_reference.py
            --dwgread ${LIBDXFRW_DWGREAD_EXECUTABLE} --dir ${LIBDXFRW_LIBREDWG_COMPOUND_DIR}
        LABELS "dwg;external;source;insert;attrib;ownership" TIMEOUT 300)
    libdxfrw_add_test(NAME libdxfrw_dwg_libredwg_compound_owner_output
        COMMAND ${Python3_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/dwg_libredwg_compound_owner_reference.py
            --dwgread ${LIBDXFRW_DWGREAD_EXECUTABLE}
            --writer $<TARGET_FILE:libdxfrw_dwg_compound_owner_witness>
        LABELS "dwg;external;insert;attrib;ownership;independent-output" TIMEOUT 300)
    if(LIBDXFRW_COMPOUND_ODA)
        libdxfrw_add_test(NAME libdxfrw_dwg_libredwg_compound_owner_native
            COMMAND ${Python3_EXECUTABLE} -B
                ${CMAKE_CURRENT_SOURCE_DIR}/dwg_libredwg_compound_owner_reference.py
                --dwgread ${LIBDXFRW_DWGREAD_EXECUTABLE} --oda ${LIBDXFRW_COMPOUND_ODA}
                --writer $<TARGET_FILE:libdxfrw_dwg_compound_owner_witness>
            LABELS "dwg;external;insert;attrib;ownership;native" TIMEOUT 300)
    endif()
endif()

set(LIBDXFRW_LIBREDWG_DYNAMIC_DIR "" CACHE PATH
    "Optional LibreDWG test-data directory containing 2018/Dynblocks.dwg")
if(LIBDXFRW_LIBREDWG_DYNAMIC_DIR)
    if(NOT Python3_Interpreter_FOUND OR NOT LIBDXFRW_DWGREAD_EXECUTABLE)
        message(FATAL_ERROR "LibreDWG dynamic-block witness requires Python and dwgread")
    endif()
    add_executable(libdxfrw_dwg_dynamic_block_witness
        ${CMAKE_CURRENT_SOURCE_DIR}/dwg_dynamic_block_witness.cpp)
    target_compile_features(libdxfrw_dwg_dynamic_block_witness PRIVATE cxx_std_17)
    target_compile_options(libdxfrw_dwg_dynamic_block_witness PRIVATE ${LIBDXFRW_WARNING_FLAGS})
    target_include_directories(libdxfrw_dwg_dynamic_block_witness PRIVATE ${CMAKE_SOURCE_DIR}/src)
    target_link_libraries(libdxfrw_dwg_dynamic_block_witness PRIVATE dxfrw)
    libdxfrw_add_test(NAME libdxfrw_dwg_libredwg_dynamic_reference
        COMMAND ${Python3_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/dwg_libredwg_dynamic_reference.py
            --probe $<TARGET_FILE:libdxfrw_dwg_dynamic_block_witness>
            --dwgread ${LIBDXFRW_DWGREAD_EXECUTABLE} --dir ${LIBDXFRW_LIBREDWG_DYNAMIC_DIR}
        LABELS "dwg;external;source;AC1032" TIMEOUT 300)
endif()

set(LIBDXFRW_LIBREDWG_TABLESTYLE_DIR "" CACHE PATH
    "Optional LibreDWG test-data directory containing pinned example_*.dwg files")
if(LIBDXFRW_LIBREDWG_TABLESTYLE_DIR)
    if(NOT Python3_Interpreter_FOUND OR NOT LIBDXFRW_DWGREAD_EXECUTABLE)
        message(FATAL_ERROR "LibreDWG TABLESTYLE witness requires Python and dwgread")
    endif()
    add_executable(libdxfrw_dwg_table_style_witness
        ${CMAKE_CURRENT_SOURCE_DIR}/dwg_table_style_witness.cpp)
    target_compile_features(libdxfrw_dwg_table_style_witness PRIVATE cxx_std_17)
    target_compile_options(libdxfrw_dwg_table_style_witness PRIVATE ${LIBDXFRW_WARNING_FLAGS})
    target_link_libraries(libdxfrw_dwg_table_style_witness PRIVATE dxfrw)
    libdxfrw_add_test(NAME libdxfrw_dwg_libredwg_table_style_reference
        COMMAND ${Python3_EXECUTABLE} -B
            ${CMAKE_CURRENT_SOURCE_DIR}/dwg_libredwg_table_style_reference.py
            --probe $<TARGET_FILE:libdxfrw_dwg_table_style_witness>
            --dwgread ${LIBDXFRW_DWGREAD_EXECUTABLE} --dir ${LIBDXFRW_LIBREDWG_TABLESTYLE_DIR}
        LABELS "dwg;external;source;tablestyle" TIMEOUT 300)
endif()
