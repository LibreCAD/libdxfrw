if(NOT DEFINED GENERATOR OR NOT DEFINED DWG2DXF OR NOT DEFINED OUTPUT_DIR)
    message(FATAL_ERROR "GENERATOR, DWG2DXF, and OUTPUT_DIR are required")
endif()

set(case_dir "${OUTPUT_DIR}/binary-dxf-group310-size-limit")
file(REMOVE_RECURSE "${case_dir}")
file(MAKE_DIRECTORY "${case_dir}")

execute_process(
    COMMAND "${GENERATOR}" --write-binary-group310-limit-corpus "${case_dir}"
    RESULT_VARIABLE generator_result
)
if(NOT "${generator_result}" STREQUAL "0")
    message(FATAL_ERROR "could not generate the Binary DXF group 310 size-limit corpus")
endif()

set(sentinel "prior output sentinel\n")
set(output "${case_dir}/destination.dxf")
file(WRITE "${output}" "${sentinel}")
execute_process(
    COMMAND "${DWG2DXF}" "${case_dir}/group310-limit-malformed-128.dxf" -y -v2010 "${output}"
    RESULT_VARIABLE conversion_result
    OUTPUT_VARIABLE conversion_stdout
    ERROR_VARIABLE conversion_stderr
)
if("${conversion_result}" STREQUAL "0")
    message(FATAL_ERROR "a complete group 310 chunk of 128 bytes was accepted")
endif()
if(NOT conversion_stdout MATCHES "Error reading file")
    message(FATAL_ERROR
        "the over-limit group 310 chunk did not fail during import: ${conversion_stdout}${conversion_stderr}")
endif()
file(READ "${output}" observed)
if(NOT observed STREQUAL sentinel)
    message(FATAL_ERROR "the over-limit group 310 chunk changed the existing destination")
endif()

execute_process(
    COMMAND "${DWG2DXF}" "${case_dir}/group310-limit-valid-127.dxf" -y -v2010 "${output}"
    RESULT_VARIABLE retry_result
    OUTPUT_VARIABLE retry_stdout
    ERROR_VARIABLE retry_stderr
)
if(NOT "${retry_result}" STREQUAL "0")
    message(FATAL_ERROR
        "the valid 127-byte group 310 boundary failed conversion: ${retry_stdout}${retry_stderr}")
endif()
file(READ "${output}" converted)
if(converted STREQUAL sentinel OR NOT converted MATCHES "EOF")
    message(FATAL_ERROR "the 127-byte corrected file did not replace the sentinel with output")
endif()

file(REMOVE_RECURSE "${case_dir}")
