if(NOT DEFINED GENERATOR OR NOT DEFINED DWG2DXF OR NOT DEFINED OUTPUT_DIR)
    message(FATAL_ERROR "GENERATOR, DWG2DXF, and OUTPUT_DIR are required")
endif()

set(case_dir "${OUTPUT_DIR}/binary-dxf-group319-cli-output")
file(REMOVE_RECURSE "${case_dir}")
file(MAKE_DIRECTORY "${case_dir}")

execute_process(
    COMMAND "${GENERATOR}" --write-binary-group319-cli-corpus "${case_dir}"
    RESULT_VARIABLE generator_result
)
if(NOT "${generator_result}" STREQUAL "0")
    message(FATAL_ERROR "could not generate the Binary DXF group 319 corpus")
endif()

set(sentinel "prior output sentinel\n")
foreach(case_name IN ITEMS
        group319-length-truncated
        group319-payload-truncated-0
        group319-payload-truncated-1
        group319-payload-truncated-2)
    set(input "${case_dir}/${case_name}.dxf")
    set(output "${case_dir}/destination-${case_name}.dxf")
    file(WRITE "${output}" "${sentinel}")
    execute_process(
        COMMAND "${DWG2DXF}" "${input}" -y -v2010 "${output}"
        RESULT_VARIABLE conversion_result
        OUTPUT_VARIABLE conversion_stdout
        ERROR_VARIABLE conversion_stderr
    )
    if("${conversion_result}" STREQUAL "0")
        message(FATAL_ERROR "${case_name} was accepted")
    endif()
    if(NOT conversion_stdout MATCHES "Error reading file")
        message(FATAL_ERROR
            "${case_name} did not fail during import: ${conversion_stdout}${conversion_stderr}")
    endif()
    file(READ "${output}" observed)
    if(NOT observed STREQUAL sentinel)
        message(FATAL_ERROR "${case_name} changed the existing destination")
    endif()
endforeach()

set(complete_input "${case_dir}/group319-complete.dxf")
execute_process(
    COMMAND "${DWG2DXF}" "${complete_input}" -y -v2010 "${case_dir}/destination-group319-payload-truncated-2.dxf"
    RESULT_VARIABLE retry_result
    OUTPUT_VARIABLE retry_stdout
    ERROR_VARIABLE retry_stderr
)
if(NOT "${retry_result}" STREQUAL "0")
    message(FATAL_ERROR
        "complete corrected Binary DXF failed conversion: ${retry_stdout}${retry_stderr}")
endif()
file(READ "${case_dir}/destination-group319-payload-truncated-2.dxf" converted)
if(converted STREQUAL sentinel OR NOT converted MATCHES "EOF")
    message(FATAL_ERROR "complete Binary DXF did not replace the sentinel with output")
endif()

file(REMOVE_RECURSE "${case_dir}")
