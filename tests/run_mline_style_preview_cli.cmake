# SPDX-License-Identifier: GPL-2.0-or-later
# Preserve existing partial behavior by default; explicit preview requirement
# refuses unavailable/raw-only styles before it can overwrite the destination.
if(NOT DEFINED AUTHOR OR NOT DEFINED CLI OR NOT DEFINED WORK
   OR NOT DEFINED ALLOCATION_INTERPOSITION_SUPPORTED)
    message(FATAL_ERROR "AUTHOR, CLI, WORK and ALLOCATION_INTERPOSITION_SUPPORTED are required")
endif()
if(ALLOCATION_INTERPOSITION_SUPPORTED AND (NOT DEFINED ALLOCATOR OR "${ALLOCATOR}" STREQUAL ""))
    message(FATAL_ERROR "ALLOCATOR is required when allocation interposition is enabled")
endif()
file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")
execute_process(COMMAND "${AUTHOR}" --mline-preview-create-fixtures "${WORK}"
    RESULT_VARIABLE _auth OUTPUT_VARIABLE _authout ERROR_VARIABLE _autherr)
if(NOT "${_auth}" STREQUAL "0")
    message(FATAL_ERROR "Could not create MLINE controls: ${_authout}\n${_autherr}")
endif()
if(ALLOCATION_INTERPOSITION_SUPPORTED)
    execute_process(COMMAND "${ALLOCATOR}" "${WORK}/0.dwg"
        RESULT_VARIABLE _allocation OUTPUT_VARIABLE _allocout ERROR_VARIABLE _allocerr)
    if(NOT "${_allocation}" STREQUAL "0")
        message(FATAL_ERROR "Cache allocation fallback failed: ${_allocout}\n${_allocerr}")
    endif()
    message(STATUS "${_allocout}")
    execute_process(COMMAND "${ALLOCATOR}" "${WORK}/elements-255-wide.dwg" wide
        RESULT_VARIABLE _wide_allocation OUTPUT_VARIABLE _wide_allocout ERROR_VARIABLE _wide_allocerr)
    if(NOT "${_wide_allocation}" STREQUAL "0")
        message(FATAL_ERROR "Wide-frame cache allocation fallback failed: ${_wide_allocout}\n${_wide_allocerr}")
    endif()
    message(STATUS "${_wide_allocout}")
else()
    message(STATUS "Skipping allocation fault injection: executable operator new cannot reliably interpose a Windows shared library; CLI checks still run")
endif()
set(_output "${WORK}/out.dxf")
file(WRITE "${_output}" "PRESERVE_DESTINATION")
execute_process(COMMAND "${CLI}" "${WORK}/0.dwg" -y -v2010
    --allow-partial-dwg-read --require-dwg-mline-style "${_output}"
    RESULT_VARIABLE _ok OUTPUT_VARIABLE _stdout ERROR_VARIABLE _stderr)
if(NOT "${_ok}" STREQUAL "0")
    message(FATAL_ERROR "Valid preview conversion failed: ${_stdout}\n${_stderr}")
endif()
file(READ "${_output}" _data)
if("${_data}" STREQUAL "PRESERVE_DESTINATION" OR NOT _data MATCHES "AcDbMline[\r\n]+  *2[\r\n]+STANDARD[\r\n]")
    message(FATAL_ERROR "Valid preview conversion did not publish MLINE with resolved style")
endif()
foreach(_wire 1 3 4)
    file(WRITE "${_output}" "PRESERVE_DESTINATION")
    execute_process(COMMAND "${CLI}" "${WORK}/${_wire}.dwg" -y -v2010
        --allow-partial-dwg-read --require-dwg-mline-style "${_output}"
        RESULT_VARIABLE _bad OUTPUT_VARIABLE _stdout ERROR_VARIABLE _stderr)
    file(READ "${_output}" _data)
    if("${_bad}" STREQUAL "0" OR NOT "${_data}" STREQUAL "PRESERVE_DESTINATION"
       OR NOT "${_stderr}" MATCHES "MLINE style")
        message(FATAL_ERROR "Invalid preview ${_wire} did not refuse atomically: ${_stdout}\n${_stderr}")
    endif()
endforeach()
# The selected MLINESTYLE frame has an invalid CRC while its enclosing page
# remains valid. The read itself may fail before the option-specific diagnostic.
file(WRITE "${_output}" "PRESERVE_DESTINATION")
execute_process(COMMAND "${CLI}" "${WORK}/5.dwg" -y -v2010
    --allow-partial-dwg-read --require-dwg-mline-style "${_output}"
    RESULT_VARIABLE _crc OUTPUT_VARIABLE _stdout ERROR_VARIABLE _stderr)
file(READ "${_output}" _data)
if("${_crc}" STREQUAL "0" OR NOT "${_data}" STREQUAL "PRESERVE_DESTINATION"
   OR NOT "${_stdout}" MATCHES "Error reading file")
    message(FATAL_ERROR "Corrupted style CRC did not refuse atomically: ${_stdout}\n${_stderr}")
endif()
# The generated bulk drawing contains 513 entities with the same valid style.
execute_process(COMMAND "${CLI}" "${WORK}/6.dwg" -y -v2010
    --allow-partial-dwg-read --require-dwg-mline-style "${_output}"
    RESULT_VARIABLE _bulk OUTPUT_VARIABLE _stdout ERROR_VARIABLE _stderr)
if(NOT "${_bulk}" STREQUAL "0")
    message(FATAL_ERROR "Repeated style preview conversion failed: ${_stdout}\n${_stderr}")
endif()
file(READ "${_output}" _data)
string(REGEX MATCHALL "AcDbMline[\r\n]+  *2[\r\n]+STANDARD[\r\n]" _bulk_mlines "${_data}")
list(LENGTH _bulk_mlines _bulk_count)
if(NOT _bulk_count EQUAL 513)
    message(FATAL_ERROR "Expected 513 MLINEs with resolved style, found ${_bulk_count}")
endif()

# Nonzero RC counts, including 255, are previewed when the style count
# matches; mismatched counts and damaged CRCs preserve the destination.
foreach(_shape 5-5 6-6 17-17 255-255 255-wide)
    execute_process(COMMAND "${CLI}" "${WORK}/elements-${_shape}.dwg" -y -v2010
        --allow-partial-dwg-read --require-dwg-mline-style "${_output}"
        RESULT_VARIABLE _good OUTPUT_VARIABLE _stdout ERROR_VARIABLE _stderr)
    if(NOT "${_good}" STREQUAL "0")
        message(FATAL_ERROR "Element-count ${_shape} conversion failed: ${_stdout}\n${_stderr}")
    endif()
    file(READ "${_output}" _data)
    if(NOT _data MATCHES "AcDbMline[\r\n]+  *2[\r\n]+STANDARD[\r\n]")
        message(FATAL_ERROR "Element-count ${_shape} MLINE style was not resolved")
    endif()
endforeach()
foreach(_shape 5-6 255-254 255-over-cap)
    file(WRITE "${_output}" "PRESERVE_DESTINATION")
    execute_process(COMMAND "${CLI}" "${WORK}/elements-${_shape}.dwg" -y -v2010
        --allow-partial-dwg-read --require-dwg-mline-style "${_output}"
        RESULT_VARIABLE _bad OUTPUT_VARIABLE _stdout ERROR_VARIABLE _stderr)
    file(READ "${_output}" _data)
    if("${_bad}" STREQUAL "0" OR NOT "${_data}" STREQUAL "PRESERVE_DESTINATION"
       OR NOT "${_stderr}" MATCHES "MLINE style")
        message(FATAL_ERROR "Invalid element count ${_shape} did not refuse atomically: ${_stdout}\n${_stderr}")
    endif()
endforeach()
foreach(_count 5 255)
    file(WRITE "${_output}" "PRESERVE_DESTINATION")
    execute_process(COMMAND "${CLI}" "${WORK}/elements-${_count}-bad-crc.dwg" -y -v2010
        --allow-partial-dwg-read --require-dwg-mline-style "${_output}"
        RESULT_VARIABLE _bad OUTPUT_VARIABLE _stdout ERROR_VARIABLE _stderr)
    file(READ "${_output}" _data)
    if("${_bad}" STREQUAL "0" OR NOT "${_data}" STREQUAL "PRESERVE_DESTINATION"
       OR NOT "${_stdout}" MATCHES "Error reading file")
        message(FATAL_ERROR "Element-count ${_count} CRC did not refuse atomically: ${_stdout}\n${_stderr}")
    endif()
endforeach()

# Raw-only MLINE remains eligible for the established explicit partial path
# when the new preview requirement is not selected.
file(WRITE "${_output}" "PRESERVE_DESTINATION")
execute_process(COMMAND "${CLI}" "${WORK}/1.dwg" -y -v2010
    --allow-partial-dwg-read "${_output}"
    RESULT_VARIABLE _old OUTPUT_VARIABLE _stdout ERROR_VARIABLE _stderr)
file(READ "${_output}" _data)
if(NOT "${_old}" STREQUAL "0" OR "${_data}" STREQUAL "PRESERVE_DESTINATION")
    message(FATAL_ERROR "Default partial behavior changed: ${_stdout}\n${_stderr}")
endif()
# AC1021: the new admitted source version must produce the resolved MLINE
# style and must still reject missing or wrong-role style references.
file(WRITE "${_output}" "PRESERVE_DESTINATION")
execute_process(COMMAND "${CLI}" "${WORK}/21-0.dwg" -y -v2007
    --allow-partial-dwg-read --require-dwg-mline-style "${_output}"
    RESULT_VARIABLE _good21 OUTPUT_VARIABLE _stdout ERROR_VARIABLE _stderr)
file(READ "${_output}" _data)
if(NOT "${_good21}" STREQUAL "0" OR NOT _data MATCHES "AcDbMline[\r\n]+  *2[\r\n]+STANDARD[\r\n]")
    message(FATAL_ERROR "Valid AC1021 style conversion failed: ${_stdout}\n${_stderr}")
endif()
foreach(_wire 1 4)
    file(WRITE "${_output}" "PRESERVE_DESTINATION")
    execute_process(COMMAND "${CLI}" "${WORK}/21-${_wire}.dwg" -y -v2007
        --allow-partial-dwg-read --require-dwg-mline-style "${_output}"
        RESULT_VARIABLE _bad21 OUTPUT_VARIABLE _stdout ERROR_VARIABLE _stderr)
    file(READ "${_output}" _data)
    if("${_bad21}" STREQUAL "0" OR NOT "${_data}" STREQUAL "PRESERVE_DESTINATION"
       OR NOT "${_stderr}" MATCHES "MLINE style")
        message(FATAL_ERROR "Invalid AC1021 style did not refuse atomically: ${_stdout}\n${_stderr}")
    endif()
endforeach()
# AC1027 preview retains explicit fail-closed conversion behavior.
file(WRITE "${_output}" "PRESERVE_DESTINATION")
execute_process(COMMAND "${CLI}" "${WORK}/27-0.dwg" -y -v2013
    --allow-partial-dwg-read --require-dwg-mline-style "${_output}"
    RESULT_VARIABLE _good27 OUTPUT_VARIABLE _stdout ERROR_VARIABLE _stderr)
file(READ "${_output}" _data)
if("${_good27}" STREQUAL "0" OR NOT "${_data}" STREQUAL "PRESERVE_DESTINATION"
   OR NOT "${_stderr}" MATCHES "AC1027 DWG source references are not fully qualified"
   OR "${_stderr}" MATCHES "DWG MLINE style unavailable")
    message(FATAL_ERROR "AC1027 source gate or preview outcome changed: ${_stdout}\n${_stderr}")
endif()
foreach(_wire 1 4 bad-crc)
    file(WRITE "${_output}" "PRESERVE_DESTINATION")
    execute_process(COMMAND "${CLI}" "${WORK}/27-${_wire}.dwg" -y -v2013
        --allow-partial-dwg-read --require-dwg-mline-style "${_output}"
        RESULT_VARIABLE _bad27 OUTPUT_VARIABLE _stdout ERROR_VARIABLE _stderr)
    file(READ "${_output}" _data)
    if("${_bad27}" STREQUAL "0" OR NOT "${_data}" STREQUAL "PRESERVE_DESTINATION")
        message(FATAL_ERROR "Invalid AC1027 style did not refuse atomically: ${_stdout}\n${_stderr}")
    endif()
    if(_wire STREQUAL "4" AND NOT "${_stderr}" MATCHES "DWG MLINE style unavailable")
        message(FATAL_ERROR "Missing AC1027 style did not report unavailable: ${_stderr}")
    elseif(_wire STREQUAL "1" AND NOT "${_stderr}" MATCHES "MLINE styles cannot be guaranteed")
        message(FATAL_ERROR "Raw-only AC1027 MLINE did not refuse: ${_stderr}")
    elseif(_wire STREQUAL "bad-crc" AND NOT "${_stdout}" MATCHES "Error reading file")
        message(FATAL_ERROR "Damaged AC1027 style did not fail the read: ${_stdout}")
    endif()
endforeach()
file(REMOVE_RECURSE "${WORK}")
