if(NOT DEFINED GENERATOR OR NOT DEFINED DWG2DXF OR NOT DEFINED OUTPUT_DIR)
    message(FATAL_ERROR "GENERATOR, DWG2DXF, and OUTPUT_DIR are required")
endif()

set(case_dir "${OUTPUT_DIR}/binary-dxf-xdata-string-family-cli-output")
file(REMOVE_RECURSE "${case_dir}")
file(MAKE_DIRECTORY "${case_dir}")

execute_process(
    COMMAND "${GENERATOR}" --write-binary-dxf-xdata-string-family-cli-corpus "${case_dir}"
    RESULT_VARIABLE generator_result
)
if(NOT "${generator_result}" STREQUAL "0")
    message(FATAL_ERROR "could not generate the Binary DXF XDATA string-family corpus")
endif()

set(sentinel "prior output sentinel\n")
foreach(group_code IN ITEMS 1000 1003 1005)
    set(case_name "group${group_code}-missing-terminator")
    set(input "${case_dir}/${case_name}.dxf")
    set(output "${case_dir}/destination-${case_name}.dxf")
    file(WRITE "${output}" "${sentinel}")
    execute_process(
        COMMAND "${DWG2DXF}" "${input}" -y -v2010 "${output}"
        RESULT_VARIABLE malformed_result
        OUTPUT_VARIABLE malformed_stdout
        ERROR_VARIABLE malformed_stderr
    )
    if("${malformed_result}" STREQUAL "0")
        message(FATAL_ERROR "${case_name} was accepted")
    endif()
    if(NOT malformed_stdout MATCHES "Error reading file")
        message(FATAL_ERROR
            "${case_name} did not fail during import: ${malformed_stdout}${malformed_stderr}")
    endif()
    file(READ "${output}" observed)
    if(NOT observed STREQUAL sentinel)
        message(FATAL_ERROR "${case_name} changed the existing destination")
    endif()
endforeach()

set(complete_input "${case_dir}/xdata-string-family-complete.dxf")
set(complete_output "${case_dir}/destination-xdata-string-family-complete.dxf")
file(WRITE "${complete_output}" "${sentinel}")
execute_process(
    COMMAND "${DWG2DXF}" "${complete_input}" -y -v2010 "${complete_output}"
    RESULT_VARIABLE complete_result
    OUTPUT_VARIABLE complete_stdout
    ERROR_VARIABLE complete_stderr
)
if(NOT "${complete_result}" STREQUAL "0")
    message(FATAL_ERROR
        "complete XDATA string-family file failed conversion: ${complete_stdout}${complete_stderr}")
endif()
file(READ "${complete_output}" converted)
if(converted STREQUAL sentinel OR NOT converted MATCHES "EOF")
    message(FATAL_ERROR "complete XDATA string-family file did not replace the sentinel with output")
endif()

file(REMOVE_RECURSE "${case_dir}")
