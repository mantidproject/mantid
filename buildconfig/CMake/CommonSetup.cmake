# Include useful utils
include(MantidUtils)
include(GenerateMantidExportHeader)
# Make the default build type Release
if(NOT CMAKE_CONFIGURATION_TYPES)
  if(NOT CMAKE_BUILD_TYPE)
    message(STATUS "No build type selected, default to Release.")
    set(CMAKE_BUILD_TYPE
        Release
        CACHE STRING "Choose the type of build." FORCE
    )
    # Set the possible values of build type for cmake-gui
    set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS "Debug" "Release" "MinSizeRel" "RelWithDebInfo")
  else()
    message(STATUS "Build type is " ${CMAKE_BUILD_TYPE})
  endif()
endif()

option(ENABLE_OPENGL "Enable OpenGLbased rendering" ON)
option(ENABLE_OPENCASCADE "Enable OpenCascade-based 3D visualisation" ON)
option(USE_PYTHON_DYNAMIC_LIB "Dynamic link python libs" ON)
# Build with MPI (Linux only)
option(MPI_BUILD "Enable MPI options (Linux / RedHat only)" OFF)

add_custom_target(check COMMAND ${CMAKE_CTEST_COMMAND})
file(MAKE_DIRECTORY "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/Testing")
message(STATUS "Added target ('check') for unit tests")

# Configure a variable to hold the required test timeout value for all tests
set(TESTING_TIMEOUT
    1200
    CACHE STRING "Timeout in seconds for each test (default 1200=20minutes)"
)

# ######################################################################################################################
# Calculate version number
# ######################################################################################################################
include(VersionNumber)

# if we are building the framework or mantidqt we need these
if(BUILD_MANTIDFRAMEWORK OR BUILD_MANTIDQT)
  find_package(CxxTest)
  if(NOT CXXTEST_FOUND)
    message(STATUS "Could NOT find CxxTest - unit testing not available")
  endif()

  # Avoid the linker failing by including GTest before marking all libs as shared and before we set our warning flags in
  # GNUSetup
  include(GoogleTest)
  include(PyUnitTest)
  enable_testing()

  # We want shared libraries everywhere
  set(BUILD_SHARED_LIBS On)

  # This allows us to group targets logically in Visual Studio
  set_property(GLOBAL PROPERTY USE_FOLDERS ON)

  # Look for stdint and add define if found
  include(CheckIncludeFiles)
  check_include_files(stdint.h stdint)
  if(stdint)
    add_definitions(-DHAVE_STDINT_H)
  endif(stdint)

  # ####################################################################################################################
  # Look for dependencies Do NOT add include_directories commands here. They will affect every target.
  # ####################################################################################################################
  set(Boost_NO_BOOST_CMAKE TRUE)
  # Unless specified see if the boost169 package is installed
  if(EXISTS /usr/lib64/boost169 AND NOT (BOOST_LIBRARYDIR OR BOOST_INCLUDEDIR))
    message(STATUS "Using boost169 package in /usr/lib64/boost169")
    set(BOOST_INCLUDEDIR /usr/include/boost169)
    set(BOOST_LIBRARYDIR /usr/lib64/boost169)
  endif()

  set(Boost_VERBOSE "ON")
  find_package(Boost CONFIG REQUIRED COMPONENTS date_time regex serialization)
  add_definitions(-DBOOST_ALL_DYN_LINK -DBOOST_ALL_NO_LIB -DBOOST_BIND_GLOBAL_PLACEHOLDERS)
  # Need this defined globally for our log time values
  add_definitions(-DBOOST_DATE_TIME_POSIX_TIME_STD_CONFIG)
  # Silence issues with deprecated allocator methods in boost regex
  add_definitions(-D_SILENCE_CXX17_OLD_ALLOCATOR_MEMBERS_DEPRECATION_WARNING)
  # The new interface is not available in Clang yet so we haven't migrated
  add_definitions(-D_SILENCE_CXX20_OLD_SHARED_PTR_ATOMIC_SUPPORT_DEPRECATION_WARNING)

  function(strip_unicode_definitions target_name)
    get_target_property(defs ${target_name} INTERFACE_COMPILE_DEFINITIONS)
    if(defs)
      list(REMOVE_ITEM defs UNICODE)
      list(REMOVE_ITEM defs _UNICODE)
      set_target_properties(${target_name} PROPERTIES INTERFACE_COMPILE_DEFINITIONS "${defs}")
    endif()
  endfunction()

  find_package(Poco REQUIRED COMPONENTS Foundation Util XML Net Crypto NetSSL)

  # Remove inherited UNICODE definitions
  strip_unicode_definitions(Poco::Foundation)
  strip_unicode_definitions(Poco::Util)
  strip_unicode_definitions(Poco::XML)
  strip_unicode_definitions(Poco::Net)
  strip_unicode_definitions(Poco::NetSSL)
  strip_unicode_definitions(Poco::Crypto)

  find_package(TBB REQUIRED)
  find_package(OpenSSL REQUIRED)
endif()

# if we are building the framework we will need these libraries.
if(BUILD_MANTIDFRAMEWORK)
  find_package(GSL REQUIRED)
  find_package(HDF4 REQUIRED)
  find_package(MuParser REQUIRED)
  find_package(JsonCPP 0.7.0 REQUIRED)
  find_package(Eigen3 REQUIRED NO_MODULE)

  if(ENABLE_OPENCASCADE)
    find_package(OpenCascade REQUIRED)
    add_definitions(-DENABLE_OPENCASCADE)
  endif()

  find_package(
    HDF5 MODULE
    COMPONENTS C CXX
    REQUIRED
  )
  set(HDF5_LIBRARIES hdf5::hdf5_cpp hdf5::hdf5)
endif()

if(ENABLE_WORKBENCH)
  include(PyUnitTest)
  enable_testing()
endif()

find_package(Doxygen) # optional

# ######################################################################################################################
# Look for OpenMP
# ######################################################################################################################
find_package(OpenMP COMPONENTS CXX)
if(OpenMP_CXX_FOUND)
  link_libraries(OpenMP::OpenMP_CXX)
endif()

# ######################################################################################################################
# Set the c++ standard to 23 - cmake should do the right thing with msvc
# ######################################################################################################################
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ######################################################################################################################
# Setup ccache
# ######################################################################################################################
include(CCacheSetup)

# ######################################################################################################################
# Add compiler options if using gcc
# ######################################################################################################################
if(CMAKE_COMPILER_IS_GNUCXX)
  include(GNUSetup)
elseif(${CMAKE_CXX_COMPILER_ID} MATCHES "Clang")
  include(GNUSetup)
endif()

# ######################################################################################################################
# Make compile_commands.json usable by clang tools such as clang-tidy
# ######################################################################################################################
include(CompileCommands)

# ######################################################################################################################
# Setup cppcheck
# ######################################################################################################################
include(CppCheckSetup)

# ######################################################################################################################
# Set up the unit tests target
# ######################################################################################################################

# ######################################################################################################################
# External Data for testing
# ######################################################################################################################
if(ENABLE_DOCS
   OR CXXTEST_FOUND
   OR PYUNITTEST_FOUND
)
  include(SetupDataTargets)
endif()

# ######################################################################################################################
# Visibility Setting
# ######################################################################################################################
set(CMAKE_CXX_VISIBILITY_PRESET
    hidden
    CACHE STRING ""
)

# ######################################################################################################################
# Bundles setting used for install commands if not set by something else e.g. Darwin
# ######################################################################################################################
if(NOT BUNDLES)
  set(BUNDLES "./")
endif()

# ######################################################################################################################
# Set an auto generate warning for .in files.
# ######################################################################################################################
set(AUTO_GENERATE_WARNING "/********** PLEASE NOTE! THIS FILE WAS AUTO-GENERATED FROM CMAKE.  ***********************/")

# ######################################################################################################################
# Enable CXX17_REMOVED_UNARY_BINARY_FUNCTION for boost on osx
# ######################################################################################################################
if(APPLE)
  add_definitions(-D_LIBCPP_ENABLE_CXX17_REMOVED_UNARY_BINARY_FUNCTION)
endif()

# ######################################################################################################################
# Setup pre-commit here as otherwise it will be overwritten by earlier pre-commit hooks being added
# ######################################################################################################################
option(ENABLE_PRECOMMIT "Enable pre-commit framework" ON)
if(ENABLE_PRECOMMIT)
  # pre-commit is provided by the pixi/conda developer environment on all platforms. prek is a drop-in replacement for
  # pre-commit and is used if pre-commit is not available or has been manually configured.
  find_program(
    PRE_COMMIT_EXE
    NAMES pre-commit
    HINTS ~/.local/bin/
  )
  find_program(
    PREK_EXE
    NAMES prek
    HINTS ~/.local/bin/
  )
  if(NOT PRE_COMMIT_EXE AND NOT PREK_EXE)
    message(FATAL_ERROR "Failed to find pre-commit or prek see https://developer.mantidproject.org/GettingStarted.html")
  endif()

  # Find out whether an existing git hook was installed by pre-commit or prek
  set(PRE_COMMIT_HOOK_OWNER "")
  execute_process(
    COMMAND ${GIT_EXECUTABLE} rev-parse --git-path hooks/pre-commit
    WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
    OUTPUT_VARIABLE PRE_COMMIT_HOOK_FILE
    OUTPUT_STRIP_TRAILING_WHITESPACE
    RESULT_VARIABLE GIT_HOOK_PATH_RESULT
  )
  if(GIT_HOOK_PATH_RESULT EQUAL 0)
    get_filename_component(PRE_COMMIT_HOOK_FILE "${PRE_COMMIT_HOOK_FILE}" ABSOLUTE BASE_DIR "${PROJECT_SOURCE_DIR}")
    if(EXISTS "${PRE_COMMIT_HOOK_FILE}")
      file(STRINGS "${PRE_COMMIT_HOOK_FILE}" PRE_COMMIT_HOOK_MARKER REGEX "File generated by (pre-commit|prek)")
      if(PRE_COMMIT_HOOK_MARKER MATCHES "File generated by (pre-commit|prek)")
        set(PRE_COMMIT_HOOK_OWNER "${CMAKE_MATCH_1}")
      endif()
    endif()
  endif()

  # Reinstall the hook with the tool that installed it, if that tool is available. Otherwise prefer pre-commit over
  # prek.
  if(PRE_COMMIT_HOOK_OWNER STREQUAL "prek" AND PREK_EXE)
    set(PRE_COMMIT_TOOL prek)
  elseif(PRE_COMMIT_HOOK_OWNER STREQUAL "pre-commit" AND PRE_COMMIT_EXE)
    set(PRE_COMMIT_TOOL pre-commit)
  elseif(PRE_COMMIT_EXE)
    set(PRE_COMMIT_TOOL pre-commit)
  else()
    set(PRE_COMMIT_TOOL prek)
  endif()

  if(PRE_COMMIT_TOOL STREQUAL "pre-commit")
    set(PRE_COMMIT_INSTALLER "${PRE_COMMIT_EXE}")
    set(PRE_COMMIT_OVERWRITE_FLAG --overwrite)
  else()
    set(PRE_COMMIT_INSTALLER "${PREK_EXE}")
    set(PRE_COMMIT_OVERWRITE_FLAG --force)
  endif()

  # Only overwrite a hook from the other tool, rather than keeping it as a legacy hook that would also run.
  set(PRE_COMMIT_INSTALL_ARGS install)
  if(PRE_COMMIT_HOOK_OWNER AND NOT PRE_COMMIT_HOOK_OWNER STREQUAL PRE_COMMIT_TOOL)
    list(APPEND PRE_COMMIT_INSTALL_ARGS ${PRE_COMMIT_OVERWRITE_FLAG})
  endif()

  if(PRE_COMMIT_HOOK_OWNER)
    message(
      STATUS "Git pre-commit hook was installed by ${PRE_COMMIT_HOOK_OWNER}, reinstalling using ${PRE_COMMIT_INSTALLER}"
    )
  else()
    message(STATUS "Installing git pre-commit hook using ${PRE_COMMIT_INSTALLER}")
  endif()

  execute_process(
    COMMAND "${PRE_COMMIT_INSTALLER}" ${PRE_COMMIT_INSTALL_ARGS}
    WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
    RESULT_VARIABLE PRE_COMMIT_RESULT
  )
  if(NOT PRE_COMMIT_RESULT EQUAL "0")
    message(FATAL_ERROR "${PRE_COMMIT_INSTALLER} install failed with ${PRE_COMMIT_RESULT}")
  endif()
endif()

# ######################################################################################################################
# Look for MPI
# ######################################################################################################################
if(MPI_BUILD AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
  set(MPI_ENABLED TRUE)
  find_package(MPI REQUIRED)
  find_package(Boost CONFIG REQUIRED COMPONENTS mpi)
endif()

# ######################################################################################################################
# Set a flag to indicate that this script has been called
# ######################################################################################################################

set(COMMONSETUP_DONE TRUE)
