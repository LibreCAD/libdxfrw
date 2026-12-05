if(NOT DEFINED GENERATOR OR NOT DEFINED DWG2DXF OR NOT DEFINED OUTPUT_DIR)
    message(FATAL_ERROR "GENERATOR, DWG2DXF, and OUTPUT_DIR are required")
endif()

set(case_dir "${OUTPUT_DIR}/binary-dxf-group1004-cli-output")
file(REMOVE_RECURSE "${case_dir}")
file(MAKE_DIRECTORY "${case_dir}")

execute_process(
    COMMAND "${GENERATOR}" --write-binary-dxf-group1004-cli-corpus "${case_dir}"
    RESULT_VARIABLE generator_result
)
if(NOT "${generator_result}" STREQUAL "0")
    message(FATAL_ERROR "could not generate the Binary DXF group 1004 XDATA corpus")
endif()

set(sentinel "prior output sentinel\n")
foreach(suffix IN ITEMS
        length-truncated
        payload-truncated-0
        payload-truncated-1
        payload-truncated-2)
    set(case_name "group1004-${suffix}")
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

set(complete_input "${case_dir}/group1004-complete.dxf")
set(complete_output "${case_dir}/destination-group1004-complete.dxf")
file(WRITE "${complete_output}" "${sentinel}")
execute_process(
    COMMAND "${DWG2DXF}" "${complete_input}" -y -v2010 "${complete_output}"
    RESULT_VARIABLE conversion_result
    OUTPUT_VARIABLE conversion_stdout
    ERROR_VARIABLE conversion_stderr
)
if(NOT "${conversion_result}" STREQUAL "0")
    message(FATAL_ERROR
        "complete group 1004 XDATA failed conversion: ${conversion_stdout}${conversion_stderr}")
endif()
file(READ "${complete_output}" converted)
if(converted STREQUAL sentinel OR NOT converted MATCHES "EOF")
    message(FATAL_ERROR "complete group 1004 XDATA did not replace the sentinel with output")
endif()

file(REMOVE_RECURSE "${case_dir}")
