if(NOT DEFINED GENERATOR OR NOT DEFINED DWG2DXF OR NOT DEFINED OUTPUT_DIR)
    message(FATAL_ERROR "GENERATOR, DWG2DXF, and OUTPUT_DIR are required")
endif()

set(case_dir "${OUTPUT_DIR}/binary-dxf-dictionary-byte-280-281-cli-output")
file(REMOVE_RECURSE "${case_dir}")
file(MAKE_DIRECTORY "${case_dir}")

execute_process(
    COMMAND "${GENERATOR}" --write-binary-dxf-dictionary-byte-280-281-cli-corpus "${case_dir}"
    RESULT_VARIABLE generator_result
)
if(NOT "${generator_result}" STREQUAL "0")
    message(FATAL_ERROR "could not generate the Binary DXF DICTIONARY byte corpus")
endif()

set(sentinel "prior output sentinel\n")
set(malformed_cases
    "group280-dictionary-byte-missing-payload"
    "group281-dictionary-byte-missing-payload"
    "dictionary-byte-ascii-overflow-256"
    "dictionary-byte-ascii-negative"
    "dictionary-byte-ascii-invalid-cloning-6")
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

set(complete_input "${case_dir}/dictionary-byte-groups-280-281-complete.dxf")
set(complete_output "${case_dir}/destination-dictionary-byte-groups-280-281-complete.dxf")
file(WRITE "${complete_output}" "${sentinel}")
execute_process(
    COMMAND "${DWG2DXF}" "${complete_input}" -y -v2010 "${complete_output}"
    RESULT_VARIABLE complete_result
    OUTPUT_VARIABLE complete_stdout
    ERROR_VARIABLE complete_stderr
)
if(NOT "${complete_result}" STREQUAL "0")
    message(FATAL_ERROR
        "complete DICTIONARY byte control failed conversion: ${complete_stdout}${complete_stderr}")
endif()
file(READ "${complete_output}" converted)
set(expected_dictionary_fields [=[AcDbDictionary
280
    1
281
    5]=])
string(FIND "${converted}" "${expected_dictionary_fields}" dictionary_fields)
if(converted STREQUAL sentinel OR NOT converted MATCHES "EOF"
        OR dictionary_fields EQUAL -1)
    message(FATAL_ERROR "complete DICTIONARY byte control did not convert")
endif()

file(REMOVE_RECURSE "${case_dir}")
