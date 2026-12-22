# Make the compile database usable by clang tools, such as clang-tidy (pixi run tidy) and clangd

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# GCC module-scanning flags (-fmodules-ts etc.) in compile_commands.json are rejected by clang tools and Mantid does not
# use C++ modules.
if(NOT DEFINED CMAKE_CXX_SCAN_FOR_MODULES)
  set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
endif()

option(LINK_COMPILE_COMMANDS "Link compile_commands.json into the source tree so clang tools find it" OFF)
if(LINK_COMPILE_COMMANDS AND NOT CMAKE_SOURCE_DIR STREQUAL CMAKE_BINARY_DIR)
  set(_link "${CMAKE_SOURCE_DIR}/compile_commands.json")
  set(_link_target "${CMAKE_BINARY_DIR}/compile_commands.json")
  if(WIN32)
    message(WARNING "LINK_COMPILE_COMMANDS is not supported on Windows")
  elseif(IS_SYMLINK "${_link}")
    file(READ_SYMLINK "${_link}" _current)
    if(NOT _current STREQUAL _link_target)
      get_filename_component(_current_dir "${_current}" DIRECTORY)
      if(IS_DIRECTORY "${_current_dir}")
        message(WARNING "${_link} points to another build tree (${_current}) and was left unchanged")
      else()
        file(CREATE_LINK "${_link_target}" "${_link}" SYMBOLIC)
      endif()
    endif()
  elseif(EXISTS "${_link}")
    message(WARNING "${_link} is not a symbolic link and was left unchanged")
  else()
    file(CREATE_LINK "${_link_target}" "${_link}" SYMBOLIC)
  endif()
endif()
