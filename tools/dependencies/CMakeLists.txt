set(TEST_PY_FILES test/CheckPixiBuildConfigPinsTest.py)

check_tests_valid(${CMAKE_CURRENT_SOURCE_DIR} ${TEST_PY_FILES})

# Prefix for test=tools.dependencies
pyunittest_add_test(${CMAKE_CURRENT_SOURCE_DIR} tools.dependencies ${TEST_PY_FILES})
