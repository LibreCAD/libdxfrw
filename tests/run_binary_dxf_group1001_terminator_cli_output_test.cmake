if(NOT DEFINED GENERATOR OR NOT DEFINED DWG2DXF OR NOT DEFINED OUTPUT_DIR)
    message(FATAL_ERROR "GENERATOR, DWG2DXF, and OUTPUT_DIR are required")
endif()

set(case_dir "${OUTPUT_DIR}/binary-dxf-group1001-terminator-cli-output")
file(REMOVE_RECURSE "${case_dir}")
file(MAKE_DIRECTORY "${case_dir}")

execute_process(
    COMMAND "${GENERATOR}" --write-binary-dxf-group1001-terminator-cli-corpus "${case_dir}"
    RESULT_VARIABLE generator_result
)
if(NOT "${generator_result}" STREQUAL "0")
    message(FATAL_ERROR "could not generate the group 1001 XDATA terminator corpus")
endif()

set(sentinel "prior output sentinel\n")
set(malformed_input "${case_dir}/group1001-missing-terminator.dxf")
set(malformed_output "${case_dir}/destination-group1001-missing-terminator.dxf")
file(WRITE "${malformed_output}" "${sentinel}")
execute_process(
    COMMAND "${DWG2DXF}" "${malformed_input}" -y -v2010 "${malformed_output}"
    RESULT_VARIABLE malformed_result
    OUTPUT_VARIABLE malformed_stdout
    ERROR_VARIABLE malformed_stderr
)
if("${malformed_result}" STREQUAL "0")
    message(FATAL_ERROR "group 1001 XDATA without a NUL terminator was accepted")
endif()
if(NOT malformed_stdout MATCHES "Error reading file")
    message(FATAL_ERROR
        "group 1001 missing terminator did not fail during import: ${malformed_stdout}${malformed_stderr}")
endif()
file(READ "${malformed_output}" observed)
if(NOT observed STREQUAL sentinel)
    message(FATAL_ERROR "group 1001 missing terminator changed the existing destination")
endif()

set(complete_input "${case_dir}/group1001-complete.dxf")
set(complete_output "${case_dir}/destination-group1001-complete.dxf")
file(WRITE "${complete_output}" "${sentinel}")
execute_process(
    COMMAND "${DWG2DXF}" "${complete_input}" -y -v2010 "${complete_output}"
    RESULT_VARIABLE complete_result
    OUTPUT_VARIABLE complete_stdout
    ERROR_VARIABLE complete_stderr
)
if(NOT "${complete_result}" STREQUAL "0")
    message(FATAL_ERROR
        "complete group 1001 XDATA failed conversion: ${complete_stdout}${complete_stderr}")
endif()
file(READ "${complete_output}" converted)
if(converted STREQUAL sentinel OR NOT converted MATCHES "EOF")
    message(FATAL_ERROR "complete group 1001 XDATA did not replace the sentinel with output")
endif()

file(REMOVE_RECURSE "${case_dir}")
