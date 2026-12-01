# The selected source edge is diagnostic only. These ODA-converted inputs
# retain existing strict output refusals and are supplied outside the tree.
file(MAKE_DIRECTORY "${OUTPUT_DIR}")
foreach(_kind IN ITEMS SOURCE ROLE TARGET)
    set(_output "${OUTPUT_DIR}/${_kind}.dxf")
    file(WRITE "${_output}" "unchanged destination")
    execute_process(COMMAND "${DWG2DXF}" "${${_kind}}" -y -d -v2010 "${_output}"
        RESULT_VARIABLE _status OUTPUT_VARIABLE _stdout ERROR_VARIABLE _stderr)
    if(_kind STREQUAL "SOURCE")
        set(_expected "sourceDwgFirstLineLayer=verified")
    else()
        set(_expected "sourceDwgFirstLineLayer=unverified")
    endif()
    string(FIND "${_stderr}" "${_expected}" _found)
    file(READ "${_output}" _destination)
    if(_found EQUAL -1 OR _status EQUAL 0 OR NOT _destination STREQUAL "unchanged destination")
        message(FATAL_ERROR "${_kind}: diagnostic or strict-output preservation failed (status ${_status})")
    endif()
endforeach()
