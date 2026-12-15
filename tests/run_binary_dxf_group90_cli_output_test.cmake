if(NOT DEFINED GENERATOR OR NOT DEFINED DWG2DXF OR NOT DEFINED OUTPUT_DIR)
    message(FATAL_ERROR "GENERATOR, DWG2DXF, and OUTPUT_DIR are required")
endif()

set(case_dir "${OUTPUT_DIR}/binary-dxf-group90-cli-output")
file(REMOVE_RECURSE "${case_dir}")
file(MAKE_DIRECTORY "${case_dir}")

execute_process(
    COMMAND "${GENERATOR}" --write-binary-group90-cli-corpus "${case_dir}"
    RESULT_VARIABLE generator_result
)
if(NOT "${generator_result}" STREQUAL "0")
    message(FATAL_ERROR "could not generate the Binary DXF group 90 corpus")
endif()

set(sentinel "prior output sentinel\n")
foreach(value_bytes RANGE 0 3)
    set(input "${case_dir}/group90-truncated-${value_bytes}.dxf")
    set(output "${case_dir}/destination-${value_bytes}.dxf")
    file(WRITE "${output}" "${sentinel}")
    execute_process(
        COMMAND "${DWG2DXF}" "${input}" -y -v2010 "${output}"
        RESULT_VARIABLE conversion_result
        OUTPUT_VARIABLE conversion_stdout
        ERROR_VARIABLE conversion_stderr
    )
    if("${conversion_result}" STREQUAL "0")
        message(FATAL_ERROR "truncated group 90 value ${value_bytes} was accepted")
    endif()
    if(NOT conversion_stdout MATCHES "Error reading file")
        message(FATAL_ERROR
            "truncated group 90 value ${value_bytes} did not fail during import: ${conversion_stdout}${conversion_stderr}")
    endif()
    file(READ "${output}" observed)
    if(NOT observed STREQUAL sentinel)
        message(FATAL_ERROR
            "truncated group 90 value ${value_bytes} changed the existing destination")
    endif()
endforeach()

set(complete_input "${case_dir}/group90-complete.dxf")
set(retry_output "${case_dir}/destination-3.dxf")
execute_process(
    COMMAND "${DWG2DXF}" "${complete_input}" -y -v2010 "${retry_output}"
    RESULT_VARIABLE retry_result
    OUTPUT_VARIABLE retry_stdout
    ERROR_VARIABLE retry_stderr
)
if(NOT "${retry_result}" STREQUAL "0")
    message(FATAL_ERROR
        "complete corrected Binary DXF failed conversion: ${retry_stdout}${retry_stderr}")
endif()
file(READ "${retry_output}" converted)
if(converted STREQUAL sentinel OR NOT converted MATCHES "EOF")
    message(FATAL_ERROR "complete Binary DXF did not replace the sentinel with output")
endif()

file(REMOVE_RECURSE "${case_dir}")
