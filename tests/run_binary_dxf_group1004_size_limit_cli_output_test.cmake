if(NOT DEFINED GENERATOR OR NOT DEFINED DWG2DXF OR NOT DEFINED OUTPUT_DIR)
    message(FATAL_ERROR "GENERATOR, DWG2DXF, and OUTPUT_DIR are required")
endif()

set(case_dir "${OUTPUT_DIR}/binary-dxf-group1004-size-limit-cli-output")
file(REMOVE_RECURSE "${case_dir}")
file(MAKE_DIRECTORY "${case_dir}")

execute_process(
    COMMAND "${GENERATOR}" --write-binary-dxf-group1004-limit-cli-corpus "${case_dir}"
    RESULT_VARIABLE generator_result
)
if(NOT "${generator_result}" STREQUAL "0")
    message(FATAL_ERROR "could not generate the group 1004 XDATA size-limit corpus")
endif()

set(sentinel "prior output sentinel\n")
set(oversized_input "${case_dir}/group1004-length-128-complete.dxf")
set(oversized_output "${case_dir}/destination-group1004-length-128.dxf")
file(WRITE "${oversized_output}" "${sentinel}")
execute_process(
    COMMAND "${DWG2DXF}" "${oversized_input}" -y -v2010 "${oversized_output}"
    RESULT_VARIABLE oversized_result
    OUTPUT_VARIABLE oversized_stdout
    ERROR_VARIABLE oversized_stderr
)
if("${oversized_result}" STREQUAL "0")
    message(FATAL_ERROR "a complete 128-byte group 1004 chunk was accepted")
endif()
if(NOT oversized_stdout MATCHES "Error reading file")
    message(FATAL_ERROR
        "128-byte group 1004 chunk did not fail during import: ${oversized_stdout}${oversized_stderr}")
endif()
file(READ "${oversized_output}" observed)
if(NOT observed STREQUAL sentinel)
    message(FATAL_ERROR "128-byte group 1004 chunk changed the existing destination")
endif()

set(valid_input "${case_dir}/group1004-length-127-complete.dxf")
set(valid_output "${case_dir}/destination-group1004-length-127.dxf")
file(WRITE "${valid_output}" "${sentinel}")
execute_process(
    COMMAND "${DWG2DXF}" "${valid_input}" -y -v2010 "${valid_output}"
    RESULT_VARIABLE valid_result
    OUTPUT_VARIABLE valid_stdout
    ERROR_VARIABLE valid_stderr
)
if(NOT "${valid_result}" STREQUAL "0")
    message(FATAL_ERROR
        "127-byte group 1004 chunk failed conversion: ${valid_stdout}${valid_stderr}")
endif()
file(READ "${valid_output}" converted)
if(converted STREQUAL sentinel OR NOT converted MATCHES "EOF")
    message(FATAL_ERROR "127-byte group 1004 chunk did not replace the sentinel with output")
endif()

file(REMOVE_RECURSE "${case_dir}")
