# Generate a local scratch drawing, swap its special control slots with valid
# frame/page checksums, and verify that ordinary reading and retry still work.
file(REMOVE_RECURSE "${SCRATCH}")
file(MAKE_DIRECTORY "${SCRATCH}")
execute_process(COMMAND "${GENERATOR}" --keep "${SCRATCH}"
  RESULT_VARIABLE gen_result OUTPUT_FILE "${SCRATCH}/generate.log"
  ERROR_FILE "${SCRATCH}/generate-error.log")
if(NOT gen_result EQUAL 0)
  message(FATAL_ERROR "Local AC1024 generator failed (${gen_result})")
endif()
file(STRINGS "${SCRATCH}/generate.log" output_line REGEX "^AC1024_OUTPUT ")
list(LENGTH output_line output_count)
if(NOT output_count EQUAL 1)
  message(FATAL_ERROR "Generator did not identify one output directory")
endif()
list(GET output_line 0 output_path)
string(REGEX REPLACE "^AC1024_OUTPUT " "" output_path "${output_path}")
set(original "${output_path}/selected-block-record.dwg")
set(mutated "${SCRATCH}/mutated.dwg")
file(SHA256 "${original}" source_hash)
execute_process(COMMAND "${PYTHON}" -B "${MUTATOR}"
  --source "${original}" --sha256 "${source_hash}" --output "${mutated}"
  RESULT_VARIABLE mutate_result OUTPUT_VARIABLE mutate_output ERROR_VARIABLE mutate_error)
if(NOT mutate_result EQUAL 0)
  message(FATAL_ERROR "Control mutation failed: ${mutate_error}${mutate_output}")
endif()
execute_process(COMMAND "${RETRY}" "${original}" "${mutated}"
  RESULT_VARIABLE retry_result OUTPUT_FILE "${SCRATCH}/retry.log"
  ERROR_FILE "${SCRATCH}/retry-error.log")
if(NOT retry_result EQUAL 0)
  message(FATAL_ERROR "Whole-file source-proof mutation/retry failed (${retry_result}); see ${SCRATCH}/retry-error.log")
endif()
file(REMOVE_RECURSE "${SCRATCH}")
