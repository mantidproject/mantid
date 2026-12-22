(ClangTidy)=

# Clang-tidy

[Clang-tidy](https://clang.llvm.org/extra/clang-tidy/) checks C++ code for style problems and likely bugs,
and can fix some of them automatically.
Mantid has two sets of checks, each in a configuration file at the root of the repository:

| Configuration        | Command                | Purpose                                                                                                                                                                        |
| -------------------- | ---------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| `.clang-tidy`        | `pixi run tidy`        | Modern C++ and the C++ Core Guidelines. These are also the checks shown by editors that use `clangd`.                                                                          |
| `.clang-tidy-static` | `pixi run tidy-static` | Finding likely bugs, such as null dereferences, use after move, unnecessary copies and uninitialized members. Slower, and meant to be run on demand rather than while editing. |

Neither runs during the build.
The commands are tested on Linux.
The environment is also defined for Windows and macOS, but has not been tested there.
The full list of checks is in the [clang-tidy documentation](https://clang.llvm.org/extra/clang-tidy/checks/list.html).

## Setting up

The `clang-tidy` pixi environment provides `clang-tidy`.
It is separate from the default environment,
and is installed the first time `pixi run tidy` or `pixi run tidy-static` is used.

Clang-tidy needs a configured build tree,
because it reads the compiler flags for each file from `compile_commands.json`.
CMake always writes this file in the build tree.
The commands look for it in this order:

1. the build tree given with `-p <dir>`
1. `compile_commands.json` in the source tree, which can be a link to the build tree (see below)
1. `build/` in the source tree, which is where the CMake presets put the build tree

Clang tools, such as `clang-tidy` and `clangd`,
look for `compile_commands.json` in the directories above the source file.
To link it into the source tree, configure with

```sh
cmake -DLINK_COMPILE_COMMANDS=ON .
```

An existing link to another build tree is left unchanged and a warning is printed.
Turning the option off does not remove the link;
delete `compile_commands.json` from the source tree if it is no longer wanted.
This option is not supported on Windows.

Some files can only be checked after the build has generated files they need,
such as `ui_*.h` headers for Qt code and the CxxTest runners for unit tests.
If these are missing or out of date, for example after pulling changes without rebuilding,
clang-tidy reports compile errors and the commands list the targets to build first.

## Running

The examples use `tidy-static`; `tidy` takes the same options.

```sh
# files changed on this branch, including uncommitted and untracked files
pixi run tidy-static --changed

# files changed since the branch point with another branch
pixi run tidy-static --changed --base ornl-next

# files or directories, relative to the current directory
pixi run tidy-static Framework/Kernel/src/Logger.cpp
pixi run tidy-static Framework/API/

# a library including its unit tests
pixi run tidy-static --tests Framework/Kernel/

# apply the suggested fixes
pixi run tidy-static --fix Framework/API/src/Run.cpp

# use a build tree other than the default
pixi run tidy-static -p ~/build/mantid --changed
```

Run `pixi run tidy-static --help` for all of the options.

Which files are checked depends on what is asked for:

- Without paths: the hand-written C++ sources, including `qt/`, except the unit tests.
- With paths: the files under those paths.
  Unit tests are included when the path includes a `test` directory, or names a test file.
- `--tests` includes the unit tests when checking paths or everything.
- With `--changed`: the files changed since the branch point, including unit tests.
  The branch point is with the branch that `main` tracks, unless `--base` is given.
- Generated files, such as those from moc, uic and sip, are never checked.
  Neither are the generated or third-party files committed to the repository:
  the gSOAP code in `Framework/ICat/`, the FlatBuffers schemas in `Framework/LiveData/`,
  and the Qt property browser and `pixmaps.cpp` in `qt/widgets/common/`.
  These are listed in `tools/clang_tidy/clang_tidy.py` and are also excluded in `.graphifyignore`.

A header is checked through the `.cpp` file with the same name in the same library.
A unit test header is checked through its CxxTest runner.
Headers without a matching `.cpp` file are listed as not checked.

Warnings are shown for the files that were checked,
and for the headers under the paths that were given or the headers that changed.
Warnings from other headers they include are hidden; `--all-headers` shows them.
Each warning is shown once, however many files include the header it is in.
Warnings have the same format as compiler warnings, so editors and terminals can link to the location.

Checking the changed files takes a few minutes at most, so `--changed` is the usual way to run the commands.
Checking the whole repository takes much longer.
Approximate times on a 20-core machine are:

| Files checked                                    | `tidy`         | `tidy-static`  |
| ------------------------------------------------ | -------------- | -------------- |
| `--changed` on a typical branch (10 to 30 files) | under a minute | under a minute |
| All files, without paths (about 2,500)           | about 15 min   | about 27 min   |
| All files, including unit tests (about 4,200)    | about 35 min   | about 1 hour   |

To run `clang-tidy` directly with other options, use `pixi run -e clang-tidy clang-tidy`,
or `pixi shell -e clang-tidy` to start a shell in the environment.

## Editors

Editors that use [clangd](https://clangd.llvm.org/) show the warnings from `.clang-tidy` while editing.
`clangd` needs to find `compile_commands.json`, for example through the link described above.
Other editor and IDE integrations are listed in the
[clang-tidy documentation](https://clang.llvm.org/extra/clang-tidy/Integrations.html).

## Visual Studio

On Windows, clang-tidy can also be run from Visual Studio with the
[Clang Power Tools extension](https://marketplace.visualstudio.com/items?itemName=caphyon.ClangPowerTools).
Once it is installed, Visual Studio will have additional options under `Tools -> Options -> Clang Power Tools`.
Here you can select which checks to run via a checkbox or by supplying a custom check string.
For example, `-*,cppcoreguidelines-*,modernize-*` disables the basic default checks (`-*`)
and runs all conversions to modern C++ (`modernize-*`),
such as converting to range-based for loops or using the auto keyword.
Other settings *should* not require alteration for clang-tidy to work.

To run clang-tidy, right click on a target and highlight `Clang Power Tools`.
`Tidy` highlights code which fails one of the checks, whereas `Tidy fix` automatically changes your code.
Clang-tidy does not work on **ALL BUILD**, so select a subtarget.

## Changing the checks

Checks are added or removed in the `Checks` list of `.clang-tidy` or `.clang-tidy-static`.
Changes to `.clang-tidy` also change what editors show.

Some clang-tidy checks have optional arguments.
For example, `modernize-loop-convert`, which changes loops to range-based,
assigns a riskiness to each loop and can accept a `MinConfidence` argument to determine which risk levels to address.
Optional arguments are set with `CheckOptions` in the configuration file.
For example, to convert all loops classified as *risky* or above:

```yaml
CheckOptions:
  modernize-loop-convert.MinConfidence: risky
```

## Comparison with Coverity

{ref}`Coverity <Coverity>` analyzes the whole of the C++ code every other day.
`pixi run tidy-static` finds some of the same kinds of defects before code is merged,
such as uninitialized members, parameters passed by value and ignored return values.
It misses many others that Coverity reports,
such as possible null pointers from `dynamic_cast` and copies that could be moves,
because Coverity analyzes across functions and files.
It complements Coverity, and cannot be used to confirm that a Coverity defect is fixed.
