if(NOT DEFINED GENERATOR OR NOT DEFINED DWG2DXF OR NOT DEFINED OUTPUT_DIR)
    message(FATAL_ERROR "GENERATOR, DWG2DXF, and OUTPUT_DIR are required")
endif()

set(case_dir "${OUTPUT_DIR}/binary-dxf-xrecord-points-210-219-cli-output")
file(REMOVE_RECURSE "${case_dir}")
file(MAKE_DIRECTORY "${case_dir}")

execute_process(
    COMMAND "${GENERATOR}" --write-binary-dxf-xrecord-points-210-219-cli-corpus "${case_dir}"
    RESULT_VARIABLE generator_result
)
if(NOT "${generator_result}" STREQUAL "0")
    message(FATAL_ERROR "could not generate the Binary DXF XRECORD point corpus")
endif()

set(sentinel "prior output sentinel\n")
foreach(point_code RANGE 210 219)
    foreach(component RANGE 0 2)
        foreach(prefix RANGE 0 7)
            set(case_name "point${point_code}-component${component}-payload-prefix-${prefix}")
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
endforeach()

set(complete_input "${case_dir}/xrecord-points-groups-210-219-complete.dxf")
set(complete_output "${case_dir}/destination-xrecord-points-groups-210-219-complete.dxf")
file(WRITE "${complete_output}" "${sentinel}")
execute_process(
    COMMAND "${DWG2DXF}" "${complete_input}" -y -v2010 "${complete_output}"
    RESULT_VARIABLE complete_result
    OUTPUT_VARIABLE complete_stdout
    ERROR_VARIABLE complete_stderr
)
if(NOT "${complete_result}" STREQUAL "0")
    message(FATAL_ERROR
        "complete XRECORD point control failed conversion: ${complete_stdout}${complete_stderr}")
endif()
file(READ "${complete_output}" converted)
if(converted STREQUAL sentinel OR NOT converted MATCHES "EOF")
    message(FATAL_ERROR "complete XRECORD point control did not convert")
endif()

file(REMOVE_RECURSE "${case_dir}")
