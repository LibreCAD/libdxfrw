if(NOT DEFINED GENERATOR OR NOT DEFINED DWG2DXF OR NOT DEFINED OUTPUT_DIR)
    message(FATAL_ERROR "GENERATOR, DWG2DXF, and OUTPUT_DIR are required")
endif()

set(case_dir "${OUTPUT_DIR}/binary-dxf-xrecord-byte-280-289-cli-output")
file(REMOVE_RECURSE "${case_dir}")
file(MAKE_DIRECTORY "${case_dir}")

execute_process(
    COMMAND "${GENERATOR}" --write-binary-dxf-xrecord-byte-280-289-cli-corpus "${case_dir}"
    RESULT_VARIABLE generator_result
)
if(NOT "${generator_result}" STREQUAL "0")
    message(FATAL_ERROR "could not generate the Binary DXF XRECORD byte corpus")
endif()

set(sentinel "prior output sentinel\n")
set(malformed_cases)
foreach(group_code RANGE 280 289)
    list(APPEND malformed_cases "group${group_code}-byte-missing-payload")
endforeach()
list(APPEND malformed_cases
    "xrecord-byte-ascii-overflow-256"
    "xrecord-byte-ascii-negative")
foreach(case_name IN LISTS malformed_cases)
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

set(complete_input "${case_dir}/xrecord-byte-groups-280-289-complete.dxf")
set(complete_output "${case_dir}/destination-xrecord-byte-groups-280-289-complete.dxf")
file(WRITE "${complete_output}" "${sentinel}")
execute_process(
    COMMAND "${DWG2DXF}" "${complete_input}" -y -v2010 "${complete_output}"
    RESULT_VARIABLE complete_result
    OUTPUT_VARIABLE complete_stdout
    ERROR_VARIABLE complete_stderr
)
if(NOT "${complete_result}" STREQUAL "0")
    message(FATAL_ERROR
        "complete XRECORD byte control failed conversion: ${complete_stdout}${complete_stderr}")
endif()
file(READ "${complete_output}" converted)
if(converted STREQUAL sentinel OR NOT converted MATCHES "EOF")
    message(FATAL_ERROR "complete XRECORD byte control did not convert")
endif()

file(REMOVE_RECURSE "${case_dir}")
