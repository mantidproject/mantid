# Defines functions to help deal with python packages

# Directory of this module, captured at file scope where CMAKE_CURRENT_LIST_DIR is this file's location (inside a
# function it would instead resolve to the caller's listfile). Used to locate helper scripts shipped alongside this
# module without relying on CMAKE_MODULE_PATH, which becomes a multi-element list once Qt6 / extra-cmake-modules append
# their own module dirs and so cannot be safely joined with a filename.
set(_python_package_functions_dir ${CMAKE_CURRENT_LIST_DIR})

# ~~~
# Function to create links to python packages from the source tree
# to the binary tree. It expects a setup.py to be found in
# ${CMAKE_CURRENT_SOURCE_DIR}/setup.py
# Optional keyword arguments:
#   - INSTALL_LIB_DIRS: A list of install directories.
#   - INSTALL_BIN_DIR: Destination for an executable to be installed
#   - EXCLUDE_ON_INSTALL: Specifies a regex of files to exclude from the install
#   -                     command
#   - GENERATE_SITECUSTOMIZE: If provided then generate a sitecustomize
#                             file in the egg link directory
# ~~~
function(add_python_package pkg_name)
  set(_setup_py ${CMAKE_CURRENT_SOURCE_DIR}/setup.py)
  set(_setup_py_build_root ${CMAKE_CURRENT_SOURCE_DIR}/build)
  set(_egg_link_dir ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/${CMAKE_CFG_INTDIR})

  cmake_parse_arguments(
    _parsed_arg "GENERATE_SITECUSTOMIZE" "EXCLUDE_FROM_INSTALL;INSTALL_BIN_DIR" "INSTALL_LIB_DIRS" ${ARGN}
  )

  # set empty variable to put dependencies into
  set(_pkg_depends)

  # create the developer setup which just creates a pth file rather than copying things over outputs a stamp file,
  # preventing subsequent installs of the same package unless dependencies change. pip writes the editable install into
  # the Python environment, not the build tree, so the stamp is the only output: listing files that pip does not create
  # as BYPRODUCTS would make Ninja rerun the install on every build.
  set(_stamp "${CMAKE_CURRENT_BINARY_DIR}/${pkg_name}.pip.stamp")
  set(_version_str ${VERSION_MAJOR}.${VERSION_MINOR}.${VERSION_PATCH}${VERSION_TWEAK})
  if(NOT CONDA_BUILD)
    add_custom_command(
      OUTPUT ${_stamp}
      COMMAND
        ${CMAKE_COMMAND} -E env PYTHONPATH=${_egg_link_dir} PYTHONUSERBASE=${_egg_link_dir} PATH=${_egg_link_dir}:$PATH
        MANTID_VERSION_STR=${_version_str} ${Python_EXECUTABLE} -m pip install --editable . --ignore-installed --no-deps
      COMMAND ${CMAKE_COMMAND} -E touch ${_stamp}
      WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
      DEPENDS ${_setup_py}
    )
    set(_pkg_depends ${_pkg_depends} ${_stamp})
  endif()

  # Generate a sitecustomize.py file in the egg link directory as setuptools no longer generates site.py for v>=49.0.0
  if(_parsed_arg_GENERATE_SITECUSTOMIZE)
    set(_write_sitecustomize ${_python_package_functions_dir}/WriteSiteCustomize.cmake)
    add_custom_command(
      OUTPUT ${_egg_link_dir}/sitecustomize.py
      COMMAND ${CMAKE_COMMAND} -DSITECUSTOMIZE_DIR=${_egg_link_dir} -P ${_write_sitecustomize}
      WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
      DEPENDS ${_setup_py} ${_write_sitecustomize}
    )
    set(_pkg_depends ${_pkg_depends} ${_egg_link_dir}/sitecustomize.py)
  endif()

  # add the pacakge to the ALL target
  add_custom_target(${pkg_name} ALL DEPENDS ${_pkg_depends})

  # When running the install target, run the following code instead that defers to the `pip install` command. It assumes
  # the `${CMAKE_CURRENT_SOURCE_DIR}`, the directory where `add_python_package` was called from, contains either a
  # `setup.py or `pyproject.toml` (there might be both) and avoids us having to add cmake install rules to install every
  # single .py file within the package.
  install(
    CODE "execute_process(COMMAND ${CMAKE_COMMAND} -E env MANTID_VERSION_STR=${_version_str}
  python -m pip install ${CMAKE_CURRENT_SOURCE_DIR} --disable-pip-version-check --upgrade --no-deps --ignore-installed --no-cache-dir -vvv)"
    COMPONENT Runtime
  )

endfunction()
