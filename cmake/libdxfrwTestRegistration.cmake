# Keep CTest registration metadata next to its command and name.
function(libdxfrw_add_test)
    cmake_parse_arguments(PARSE_ARGV 0 TEST "" "NAME;TIMEOUT" "COMMAND;LABELS")
    if(NOT TEST_NAME)
        message(FATAL_ERROR "libdxfrw_add_test requires NAME")
    endif()
    if(NOT TEST_COMMAND)
        message(FATAL_ERROR "libdxfrw_add_test requires COMMAND")
    endif()

    add_test(NAME "${TEST_NAME}" COMMAND ${TEST_COMMAND})

    set(_libdxfrw_test_properties)
    if(DEFINED TEST_LABELS)
        list(APPEND _libdxfrw_test_properties LABELS "${TEST_LABELS}")
    endif()
    if(DEFINED TEST_TIMEOUT)
        list(APPEND _libdxfrw_test_properties TIMEOUT "${TEST_TIMEOUT}")
    endif()
    if(_libdxfrw_test_properties)
        set_tests_properties("${TEST_NAME}" PROPERTIES
            ${_libdxfrw_test_properties})
    endif()
endfunction()
