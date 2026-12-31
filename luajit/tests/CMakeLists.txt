macro(LUA_CHECK_MODULE desc mod have)
    execute_process(
        COMMAND ${LUAJIT_INTERPRETER} -l ${mod} -e ""
        RESULT_VARIABLE ${have}
        OUTPUT_QUIET
        ERROR_QUIET
    )
    if(${have} EQUAL 0)
        message(STATUS "Checking for Lua module ${desc} - found")
        set(${have} TRUE)
    else()
        message(STATUS "Checking for Lua module ${desc} - failed")
        set(${have} FALSE)
    endif(${have} EQUAL 0)
ENDMACRO(LUA_CHECK_MODULE)

# Check for unit test framework
LUA_CHECK_MODULE("LuaUnit" "luaunit" LUAUNIT_FOUND)

########################################################################
## Feature registration
########################################################################
include(FeatureSummary)
include(CMakeDependentOption)
cmake_dependent_option(ENABLE_LUAJIT_TESTING "Enable LuaJIT unit tests" ON "ENABLE_LUAJIT;LUAUNIT_FOUND" OFF)
add_feature_info("LuaJIT tests" ENABLE_LUAJIT_TESTING "LuaJIT unit tests")

if (NOT ENABLE_LUAJIT_TESTING)
    return()
endif()

########################################################################
## Tests
########################################################################
set(tests
    TestArgInfo
    TestConvertTypes
    TestDeviceAPI
    TestEnumerateDevices
    TestErrorCodes
    TestFormats
    TestLogger
    TestStringLists
    TestTimeConversion
    TestUtility)

foreach(test ${tests})
    add_test(
        NAME LuaJIT_${test}
        COMMAND ${LUAJIT_INTERPRETER} ${CMAKE_CURRENT_SOURCE_DIR}/${test}.lua)
endforeach()

# TestArgInfo hands SoapySDR memory to free(), so it must allocate with the same
# C runtime as SoapySDR. With MSVC that depends on the build configuration.
if (MSVC)
    set_tests_properties(LuaJIT_TestArgInfo PROPERTIES
        ENVIRONMENT "SOAPY_SDR_TEST_C_RUNTIME=$<IF:$<CONFIG:Debug>,ucrtbased,ucrtbase>")
endif()

# TestGlobals lists bytecode with LuaJIT's jit.bc module, which some LuaJIT
# installs (such as the Windows CI builds) do not ship.
LUA_CHECK_MODULE("jit.bc" "jit.bc" LUAJIT_BC_FOUND)
if (NOT LUAJIT_BC_FOUND)
    return()
endif()

add_test(
    NAME LuaJIT_TestGlobals
    COMMAND ${LUAJIT_INTERPRETER} ${CMAKE_CURRENT_SOURCE_DIR}/TestGlobals.lua
        ${CMAKE_CURRENT_SOURCE_DIR}/../Device.lua
        ${CMAKE_CURRENT_BINARY_DIR}/../init.lua
        ${CMAKE_CURRENT_SOURCE_DIR}/../Lib.lua
        ${CMAKE_CURRENT_SOURCE_DIR}/../Logger.lua
        ${CMAKE_CURRENT_SOURCE_DIR}/../Time.lua
        ${CMAKE_CURRENT_SOURCE_DIR}/../Utility.lua)
