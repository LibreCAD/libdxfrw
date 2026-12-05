if(NOT DEFINED GENERATOR OR NOT DEFINED DWG2DXF OR NOT DEFINED OUTPUT_DIR)
    message(FATAL_ERROR "GENERATOR, DWG2DXF, and OUTPUT_DIR are required")
endif()

set(case_dir "${OUTPUT_DIR}/binary-dxf-xdata-brace-output")
file(REMOVE_RECURSE "${case_dir}")
file(MAKE_DIRECTORY "${case_dir}")

execute_process(
    COMMAND "${GENERATOR}" --write-binary-dxf-xdata-brace-cli-corpus "${case_dir}"
    RESULT_VARIABLE generator_result
)
if(NOT "${generator_result}" STREQUAL "0")
    message(FATAL_ERROR "could not generate the Binary DXF XDATA brace corpus")
endif()

set(sentinel "prior output sentinel\n")
set(unclosed_input "${case_dir}/xdata-brace-unclosed.dxf")
set(destination "${case_dir}/destination.dxf")
file(WRITE "${destination}" "${sentinel}")
execute_process(
    COMMAND "${DWG2DXF}" "${unclosed_input}" -y -v2010 "${destination}"
    RESULT_VARIABLE unclosed_result
    OUTPUT_VARIABLE unclosed_stdout
    ERROR_VARIABLE unclosed_stderr
)
if("${unclosed_result}" STREQUAL "0")
    message(FATAL_ERROR "unclosed group 1002 XDATA was exported")
endif()
if(NOT "${unclosed_stdout}${unclosed_stderr}" MATCHES "xdata-group-structure")
    message(FATAL_ERROR
        "unclosed group 1002 did not fail the XDATA structure preflight: ${unclosed_stdout}${unclosed_stderr}")
endif()
file(READ "${destination}" observed)
if(NOT observed STREQUAL sentinel)
    message(FATAL_ERROR "unclosed group 1002 XDATA changed the existing destination")
endif()

set(balanced_input "${case_dir}/xdata-brace-balanced.dxf")
execute_process(
    COMMAND "${DWG2DXF}" "${balanced_input}" -y -v2010 "${destination}"
    RESULT_VARIABLE balanced_result
    OUTPUT_VARIABLE balanced_stdout
    ERROR_VARIABLE balanced_stderr
)
if(NOT "${balanced_result}" STREQUAL "0")
    message(FATAL_ERROR
        "balanced group 1002 XDATA failed conversion: ${balanced_stdout}${balanced_stderr}")
endif()
file(READ "${destination}" converted)
string(FIND "${converted}" "\nLINE\n" line_at)
string(FIND "${converted}" "nested xdata value" xdata_at)
if(converted STREQUAL sentinel OR NOT converted MATCHES "EOF"
        OR line_at EQUAL -1 OR xdata_at EQUAL -1)
    message(FATAL_ERROR "balanced group 1002 XDATA did not replace the sentinel with the expected entity and XDATA output")
endif()

file(REMOVE_RECURSE "${case_dir}")
