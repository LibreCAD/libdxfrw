if(NOT DEFINED GENERATOR OR NOT DEFINED DWG2DXF OR NOT DEFINED OUTPUT_DIR)
    message(FATAL_ERROR "GENERATOR, DWG2DXF, and OUTPUT_DIR are required")
endif()

set(case_dir "${OUTPUT_DIR}/binary-dxf-xdata-scalar-double-cli-output")
file(REMOVE_RECURSE "${case_dir}")
file(MAKE_DIRECTORY "${case_dir}")

execute_process(
    COMMAND "${GENERATOR}" --write-binary-dxf-xdata-scalar-double-cli-corpus "${case_dir}"
    RESULT_VARIABLE generator_result
)
if(NOT "${generator_result}" STREQUAL "0")
    message(FATAL_ERROR "could not generate the Binary DXF XDATA scalar-double corpus")
endif()

set(sentinel "prior output sentinel\n")
foreach(group_code IN ITEMS 1040 1041 1042)
    foreach(prefix IN ITEMS 0 1 2 3 4 5 6 7)
        set(case_name "group${group_code}-payload-prefix-${prefix}")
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
        if(NOT "${malformed_stdout}${malformed_stderr}" MATCHES "Error reading file")
            message(FATAL_ERROR
                "${case_name} did not fail during import: ${malformed_stdout}${malformed_stderr}")
        endif()
        file(READ "${output}" observed)
        if(NOT observed STREQUAL sentinel)
            message(FATAL_ERROR "${case_name} changed the existing destination")
        endif()
    endforeach()
endforeach()

set(complete_input "${case_dir}/xdata-scalar-double-complete.dxf")
set(complete_output "${case_dir}/destination-xdata-scalar-double-complete.dxf")
file(WRITE "${complete_output}" "${sentinel}")
execute_process(
    COMMAND "${DWG2DXF}" "${complete_input}" -y -v2010 "${complete_output}"
    RESULT_VARIABLE complete_result
    OUTPUT_VARIABLE complete_stdout
    ERROR_VARIABLE complete_stderr
)
if(NOT "${complete_result}" STREQUAL "0")
    message(FATAL_ERROR
        "complete XDATA scalar-double file failed conversion: ${complete_stdout}${complete_stderr}")
endif()
file(READ "${complete_output}" converted)
string(FIND "${converted}" "\nLINE\n" line_at)
foreach(group_code IN ITEMS 1040 1041 1042)
    string(FIND "${converted}" "${group_code}" group_at)
    if(group_at EQUAL -1)
        message(FATAL_ERROR "complete output omitted XDATA scalar code ${group_code}")
    endif()
endforeach()
foreach(expected_value IN ITEMS 1.125 -2.25 3.5)
    string(FIND "${converted}" "${expected_value}" value_at)
    if(value_at EQUAL -1)
        message(FATAL_ERROR "complete output omitted XDATA scalar value ${expected_value}")
    endif()
endforeach()
if(converted STREQUAL sentinel OR NOT converted MATCHES "EOF" OR line_at EQUAL -1)
    message(FATAL_ERROR "complete XDATA scalar-double file did not produce the expected DXF output")
endif()

file(REMOVE_RECURSE "${case_dir}")
