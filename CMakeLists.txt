CMAKE_MINIMUM_REQUIRED (VERSION 3.16)

# Qt code generators: moc, ui files and resources
SET (CMAKE_AUTOMOC ON)
SET (CMAKE_AUTOUIC ON)
SET (CMAKE_AUTORCC ON)

# Qt 6 needs C++17
SET (CMAKE_CXX_STANDARD 17)
SET (CMAKE_CXX_STANDARD_REQUIRED ON)
IF (NOT MSVC)
  SET (CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra")
ENDIF (NOT MSVC)

# Release mode build should not generate debug messages
IF ("${CMAKE_BUILD_TYPE}" MATCHES "Release")
  ADD_DEFINITIONS (-DQT_NO_DEBUG_OUTPUT)
  SET (CMAKE_WIN32_EXECUTABLE TRUE)
ENDIF ("${CMAKE_BUILD_TYPE}" MATCHES "Release")

# The version number. Also change it in src/pinglymotion.rc and bin/NEWS.
PROJECT (pinglymotion VERSION 0.9.0)

# Web trial build (Qt for WebAssembly; docs/DEV.md, "The web trial build"): configure with the
# qt-cmake of a WebAssembly Qt and -DPINGLYMOTION_WEB=ON. Off by default, so the desktop build is
# unchanged; .github/workflows/web.yml builds it by hand (never a required check).
OPTION (PINGLYMOTION_WEB "Build the program for the browser (Qt for WebAssembly), trial" OFF)
IF (PINGLYMOTION_WEB AND NOT EMSCRIPTEN)
  MESSAGE (FATAL_ERROR "PINGLYMOTION_WEB=ON needs the Qt for WebAssembly toolchain: configure with the qt-cmake of a WebAssembly Qt")
ENDIF ()
IF (PINGLYMOTION_WEB AND PINGLYMOTION_TESTS)
  MESSAGE (FATAL_ERROR "PINGLYMOTION_WEB=ON builds only the program: leave PINGLYMOTION_TESTS off")
ENDIF ()
# The web 3D trial (WP-05 part 1, docs/DEV.md "The web 3D trial"): a small program of its own that
# draws one avatar and one animation with the program's renderer. Built with PINGLYMOTION_WEB; on the
# desktop only with this option (off by default), to try it there.
OPTION (PINGLYMOTION_WEB3D_TRIAL "Also build the web 3D trial program on the desktop" OFF)
# The 3D view as a plain widget that paints pictures drawn offscreen (src/glsurfacewidget.h), as the
# web build has it (WP-05 part 2): on the desktop only with this option (off by default), to try it there.
OPTION (PINGLYMOTION_GL_IMAGE "Draw the 3D view offscreen and paint the picture, as the web build does" OFF)
IF (PINGLYMOTION_GL_IMAGE)
  ADD_DEFINITIONS (-DPINGLYMOTION_GL_IMAGE)
ENDIF ()
IF (PINGLYMOTION_WEB)
  # the LSL interpreter and parser throw and catch C++ exceptions; Emscripten's default would end the program.
  # JavaScript-based exceptions (-fexceptions), not -fwasm-exceptions: Qt's WebAssembly libraries use the
  # JavaScript setjmp/longjmp, and wasm exceptions would not link with them
  SET (CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fexceptions")
  SET (CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -fexceptions")
ENDIF ()

# Timestamp when program was built. Like the build number and the build source below it goes
# into the generated header buildinfo.h (only constants.cpp includes it), not onto the compiler
# command line of every file: a changing option would make every compiler-cache lookup miss.
STRING (TIMESTAMP BUILD_TIMESTAMP_Z "%Y-%m-%d %H:%M:%S UTC" UTC)

# Get the build number and pass to the compiler
# (CI passes the run number; a local build uses the number of commits)
IF (NOT DEFINED BUILD_NUMBER)
  EXECUTE_PROCESS (COMMAND git rev-list --count HEAD
                   WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
                   OUTPUT_VARIABLE BUILD_NUMBER
                   ERROR_QUIET)
  STRING (STRIP "${BUILD_NUMBER}" BUILD_NUMBER)
  IF ("${BUILD_NUMBER}" STREQUAL "")
    SET (BUILD_NUMBER "0")
  ENDIF ()
ENDIF (NOT DEFINED BUILD_NUMBER)

# Where a build comes from, shown in the window title and in Help > About:
# CI passes PINGLYMOTION_BUILD_SOURCE ("PR #12" or a branch name); a local build says "dev".
# PINGLYMOTION_COMMIT is the short commit (CI passes the full one; a local build asks git).
IF (NOT DEFINED PINGLYMOTION_BUILD_SOURCE OR "${PINGLYMOTION_BUILD_SOURCE}" STREQUAL "")
  SET (PINGLYMOTION_BUILD_SOURCE "dev")
ENDIF ()
IF (NOT DEFINED PINGLYMOTION_COMMIT OR "${PINGLYMOTION_COMMIT}" STREQUAL "")
  EXECUTE_PROCESS (COMMAND git rev-parse HEAD
                   WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
                   OUTPUT_VARIABLE PINGLYMOTION_COMMIT
                   ERROR_QUIET)
  STRING (STRIP "${PINGLYMOTION_COMMIT}" PINGLYMOTION_COMMIT)
ENDIF ()
IF ("${PINGLYMOTION_COMMIT}" STREQUAL "")
  SET (PINGLYMOTION_COMMIT "unknown")
ELSE ()
  STRING (SUBSTRING "${PINGLYMOTION_COMMIT}" 0 7 PINGLYMOTION_COMMIT)
ENDIF ()
# Written to a generated header, not passed as compiler options: CMake drops a compiler
# option that contains "#" (so "PR #12" never arrived), and a header that changes with
# every commit only rebuilds constants.cpp. Quotes and backslashes would break the C string.
STRING (REPLACE "\\" "/" PINGLYMOTION_BUILD_SOURCE "${PINGLYMOTION_BUILD_SOURCE}")
STRING (REPLACE "\"" "'" PINGLYMOTION_BUILD_SOURCE "${PINGLYMOTION_BUILD_SOURCE}")
# The full release version, with its -beta part ("0.3.0-beta.2"), so the update check knows which
# beta it is (CMakeLists.txt holds only "0.3.0"). Passed with -DPINGLYMOTION_RELEASE_VERSION, or
# read from the tag when GitHub Actions builds a release tag (v0.3.0 or v0.3.0-beta.2) of this
# version. Empty for every other build: then the update check counts it as the plain version.
IF (NOT DEFINED PINGLYMOTION_RELEASE_VERSION)
  SET (PINGLYMOTION_RELEASE_VERSION "")
  IF ("$ENV{GITHUB_REF_TYPE}" STREQUAL "tag" AND "$ENV{GITHUB_REF_NAME}" MATCHES "^v([0-9]+\\.[0-9]+\\.[0-9]+)(-beta\\.[0-9]+)?$")
    IF ("${CMAKE_MATCH_1}" STREQUAL "${PROJECT_VERSION}")
      SET (PINGLYMOTION_RELEASE_VERSION "${CMAKE_MATCH_1}${CMAKE_MATCH_2}")
    ENDIF ()
  ENDIF ()
ENDIF ()
IF (NOT "${PINGLYMOTION_RELEASE_VERSION}" MATCHES "^([0-9]+\\.[0-9]+\\.[0-9]+(-beta\\.[0-9]+)?)?$")
  MESSAGE (FATAL_ERROR "PINGLYMOTION_RELEASE_VERSION must look like 0.3.0 or 0.3.0-beta.2, not ${PINGLYMOTION_RELEASE_VERSION}")
ENDIF ()
# The full version that names one build, the same in pinglyscript --version, in file names and in the tag
# (docs/SCRIPT_CLI.md, "Which version is this?"): a release build is its release version ("0.3.0-beta.3");
# every other build is the newest release tag before it, how many commits came after that tag, and the
# commit ("0.3.0-beta.3-12-e92f9e2": 12 commits after beta.3). Without tags in the clone (a shallow clone
# or a source zip) it is the plain version with "dev" and the commit ("0.3.0-dev-e92f9e2").
IF (NOT DEFINED PINGLYMOTION_FULL_VERSION OR "${PINGLYMOTION_FULL_VERSION}" STREQUAL "")
  IF (NOT "${PINGLYMOTION_RELEASE_VERSION}" STREQUAL "")
    SET (PINGLYMOTION_FULL_VERSION "${PINGLYMOTION_RELEASE_VERSION}")
  ELSE ()
    SET (PINGLYMOTION_DESCRIBE "")
    EXECUTE_PROCESS (COMMAND git describe --tags --long --abbrev=7 --match "v[0-9]*.[0-9]*.[0-9]*" HEAD
                     WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
                     OUTPUT_VARIABLE PINGLYMOTION_DESCRIBE
                     ERROR_QUIET)
    STRING (STRIP "${PINGLYMOTION_DESCRIBE}" PINGLYMOTION_DESCRIBE)
    IF ("${PINGLYMOTION_DESCRIBE}" MATCHES "^v([0-9]+\\.[0-9]+\\.[0-9]+(-beta\\.[0-9]+)?)-([0-9]+)-g[0-9a-f]+$")
      SET (PINGLYMOTION_FULL_VERSION "${CMAKE_MATCH_1}-${CMAKE_MATCH_3}-${PINGLYMOTION_COMMIT}")
    ELSE ()
      SET (PINGLYMOTION_FULL_VERSION "${PROJECT_VERSION}-dev-${PINGLYMOTION_COMMIT}")
    ENDIF ()
  ENDIF ()
ENDIF ()
IF (NOT "${PINGLYMOTION_FULL_VERSION}" MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+[-.0-9a-z]*$")
  MESSAGE (FATAL_ERROR "PINGLYMOTION_FULL_VERSION must look like 0.3.0-beta.3 or 0.3.0-beta.3-12-e92f9e2, not ${PINGLYMOTION_FULL_VERSION}")
ENDIF ()
MESSAGE (STATUS "Full version: ${PINGLYMOTION_FULL_VERSION}")
CONFIGURE_FILE (${CMAKE_SOURCE_DIR}/src/buildinfo.h.in ${CMAKE_BINARY_DIR}/generated/buildinfo.h @ONLY)
INCLUDE_DIRECTORIES (${CMAKE_BINARY_DIR}/generated)

# Version number shown in the program and used by the update check
IF (NOT DEFINED VERSION_NUMBER)
  SET (VERSION_NUMBER "${PROJECT_VERSION}")
ENDIF (NOT DEFINED VERSION_NUMBER)
ADD_DEFINITIONS (-DVERSION_NUMBER="${VERSION_NUMBER}")

# Data files of a program that runs from its build folder (see Constants::pinglyMotionDataPath)
IF (PINGLYMOTION_WEB)
  # the web build carries bin/data inside its .data file, at /data in the browser's file system
  ADD_DEFINITIONS (-DPINGLYMOTION_SOURCE_DATAPATH="/data")
ELSE ()
  ADD_DEFINITIONS (-DPINGLYMOTION_SOURCE_DATAPATH="${CMAKE_SOURCE_DIR}/bin/data")
ENDIF ()

# Update channel: 2 = release, 1 = beta, anything else = development build
IF (DEFINED UPDATE_CHANNEL)
  ADD_DEFINITIONS (-DUPDATE_CHANNEL=${UPDATE_CHANNEL})
ENDIF (DEFINED UPDATE_CHANNEL)

# Configurable install variables, use CMAKE_INSTALL_PREFIX to install into target directory
SET (INSTALL_BIN "." CACHE PATH "Executable install path")
SET (INSTALL_DATA "." CACHE PATH "Data install path")

# Qt 6
FIND_PACKAGE (Qt6 REQUIRED COMPONENTS Core Gui Widgets OpenGL OpenGLWidgets Network)
SET (PINGLYMOTION_QT_LIBS Qt6::Core Qt6::Gui Qt6::Widgets Qt6::OpenGL Qt6::OpenGLWidgets Qt6::Network)
# Translations (docs/TRANSLATION.md): lupdate and lrelease. Without them the program still builds,
# English only, and the translation test is not built (CI installs them).
FIND_PACKAGE (Qt6 QUIET OPTIONAL_COMPONENTS LinguistTools)
IF (Qt6LinguistTools_FOUND)
  MESSAGE (STATUS "Translations: lupdate and lrelease found")
ELSE ()
  MESSAGE (WARNING "Qt6 LinguistTools not found: building without translation files (see docs/TRANSLATION.md)")
ENDIF ()
MESSAGE (STATUS "Building with Qt ${Qt6_VERSION}")

# Search for OpenGL (the web build gets WebGL 2 through Qt and Emscripten)
IF (NOT PINGLYMOTION_WEB)
  FIND_PACKAGE (OpenGL REQUIRED)
ENDIF ()

INCLUDE_DIRECTORIES (src ${OPENGL_INCLUDE_DIR})

ADD_SUBDIRECTORY (src)

# The Lua engine (Linden Lab's SLua): cmake -DPINGLYMOTION_LUA=ON. Off by default (cmake/slua.cmake).
# With it the Script Lab core checks and runs SLua scripts (WP-20, src/scriptlab/lua/: pinglyscript
# check and run take .luau files); without it they answer that SLua is not in the build.
OPTION (PINGLYMOTION_LUA "Fetch and build the Lua engine (SLua): SLua scripts are checked and run" OFF)
IF (PINGLYMOTION_LUA)
  INCLUDE (${CMAKE_SOURCE_DIR}/cmake/slua.cmake)
  TARGET_LINK_LIBRARIES (pinglymotion_script PUBLIC Luau.Compiler Luau.VM Luau.Ast)
  # The SLua type check (src/scriptlab/lua/sluatypes.cpp, Luau.Analysis) is an object library that registers itself with
  # Slua::check when it is linked: only the programs below get it, not every test program that links the Script Lab core
  # (Luau.Analysis is large; in all ~300 test programs it filled the disk of the sanitizer build).
  # Linden Lab's type definitions of SLua (tests/data/lsl-definitions, the one copy in the repository) go in as bytes,
  # written again when the copy changes.
  SET (_slua_defs "${CMAKE_SOURCE_DIR}/tests/data/lsl-definitions/generated/secondlife.d.luau")
  SET_PROPERTY (DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_slua_defs}")
  FILE (READ "${_slua_defs}" _slua_defs_hex HEX)
  STRING (REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," _slua_defs_hex "${_slua_defs_hex}")
  FILE (WRITE "${CMAKE_BINARY_DIR}/generated/slua_definitions.inc.tmp" "${_slua_defs_hex}\n")
  CONFIGURE_FILE ("${CMAKE_BINARY_DIR}/generated/slua_definitions.inc.tmp" "${CMAKE_BINARY_DIR}/generated/slua_definitions.inc" COPYONLY)
  ADD_LIBRARY (pinglymotion_sluatypes OBJECT src/scriptlab/lua/sluatypes.cpp)
  TARGET_INCLUDE_DIRECTORIES (pinglymotion_sluatypes PRIVATE "${CMAKE_BINARY_DIR}/generated" ${CMAKE_SOURCE_DIR}/src)
  TARGET_COMPILE_DEFINITIONS (pinglymotion_sluatypes PRIVATE PINGLYMOTION_HAVE_SLUA)
  TARGET_LINK_LIBRARIES (pinglymotion_sluatypes PUBLIC pinglymotion_script Luau.Analysis Qt6::Core)
  FOREACH (_slua_types_user pinglymotion pinglyscript pinglyscript_web)
    IF (TARGET ${_slua_types_user})
      # the property, not TARGET_LINK_LIBRARIES: the targets use both of its signatures
      SET_PROPERTY (TARGET ${_slua_types_user} APPEND PROPERTY LINK_LIBRARIES pinglymotion_sluatypes)
    ENDIF ()
  ENDFOREACH ()
  TARGET_COMPILE_DEFINITIONS (pinglymotion_script PRIVATE PINGLYMOTION_HAVE_SLUA "PINGLYMOTION_SLUA_COMMIT=\"${PINGLYMOTION_SLUA_COMMIT}\"")
ENDIF (PINGLYMOTION_LUA)

# Automatic tests: cmake -DPINGLYMOTION_TESTS=ON, then ctest
OPTION (PINGLYMOTION_TESTS "Build the automatic tests" OFF)
IF (PINGLYMOTION_TESTS)
  ENABLE_TESTING ()
  # the tests are console programs on Windows too, not window programs (the program above stays
  # a window program in Release; this only affects the test folders added below)
  SET (CMAKE_WIN32_EXECUTABLE FALSE)
  ADD_SUBDIRECTORY (tests)
  # the command-line tool pinglyscript (src/cli, docs/SCRIPT_CLI.md): exact answers and exit codes
  ADD_SUBDIRECTORY (tests/pinglyscript)
  # the new BVH/AVM parser (#62), not used by the program yet
  ADD_SUBDIRECTORY (tests/animfile)
  # the .dingle reader and writer (#26), not used by the program yet
  ADD_SUBDIRECTORY (tests/dingle)
  # the BVH retargeting core (#16), not used by the program yet
  ADD_SUBDIRECTORY (tests/retarget)
  # the glTF import (#12), not used by the program yet
  ADD_SUBDIRECTORY (tests/gltfimport)
  # the .anim export dialog helpers (#10 menu step)
  ADD_SUBDIRECTORY (tests/animexportdialog)
  # file name rules for saving .dingle (#26 jobs 5 and 6)
  ADD_SUBDIRECTORY (tests/dinglesave)
  # the glTF import dialog helpers (#12 menu step)
  ADD_SUBDIRECTORY (tests/gltfimportdialog)
  # the BVH retargeting dialog helpers (#16 menu step)
  ADD_SUBDIRECTORY (tests/retargetdialog)
  # the hand-made joint mapping for retargeting, not used by the program yet (#16 step 4)
  # the clean-up choices of the import dialog (#17)
  ADD_SUBDIRECTORY (tests/importoptions)
  ADD_SUBDIRECTORY (tests/retargetmapping)
  # the ready joint mapping for Kimodo's SOMA 77-joint skeleton (#18)
  ADD_SUBDIRECTORY (tests/retargetsoma)
  # the body put on the floor of frame 1 after an import and for a converted library (src/floorfit.*)
  ADD_SUBDIRECTORY (tests/floorfit)
  # the hands of a crawl put on the floor (src/handplant.*)
  ADD_SUBDIRECTORY (tests/handplant)
  # the ready joint mapping for the HumanML3D / SMPL 22-joint skeleton (MoMask, #18)
  ADD_SUBDIRECTORY (tests/retargetsmpl)
  # the .anim import conversion (#22 menu step)
  ADD_SUBDIRECTORY (tests/animimportconvert)
  # status bar items and the "Tips on" setting (#88 step 8)
  ADD_SUBDIRECTORY (tests/statusbar)
  ADD_SUBDIRECTORY (tests/bodysetting)
  # Beginner/Expert mode, camera habit and text size settings (UX phase 0b)
  ADD_SUBDIRECTORY (tests/usersettings)
  # loading of translation files (docs/TRANSLATION.md)
  ADD_SUBDIRECTORY (tests/translation)
  ADD_SUBDIRECTORY (tests/buildinfo)
  # Script Lab on the web: the JSON entry of the page (WP-15)
  ADD_SUBDIRECTORY (tests/scriptweb)
  # the shared maths helpers (src/mathutil.h): angle between rotations, rounding, finite
  ADD_SUBDIRECTORY (tests/mathutil)
  # the real main window and its 3D view (the library pinglymotion_app, src/CMakeLists.txt)
  ADD_SUBDIRECTORY (tests/mainwindow)
  # the mouse in the real 3D view: click picks a joint, drag pulls the limb (needs OpenGL: xvfb-run)
  ADD_SUBDIRECTORY (tests/viewmouse)
  # every control of the main window has a plain tip (WP-33)
  ADD_SUBDIRECTORY (tests/tooltips)
  # the check of signed updates: signature, checksum, no downgrade (WP-03)
  ADD_SUBDIRECTORY (tests/updateverify)
  # installing a signed update: plan, swap, Windows helper, download, the update window (WP-03)
  ADD_SUBDIRECTORY (tests/updateinstall)
  # the Timeline panel at start and when the window closes
  ADD_SUBDIRECTORY (tests/panelvisibility)
  # wheel over sliders in the Properties panel (#82)
  ADD_SUBDIRECTORY (tests/wheelguard)
  # Start, Stop, Replay from start and Loop under the timeline (#14, UX step 1)
  ADD_SUBDIRECTORY (tests/transportbar)
  # top bar and empty state (UX phase 1b)
  ADD_SUBDIRECTORY (tests/emptystate)
  # the welcome card and the hint cards (UX phase 6a)
  ADD_SUBDIRECTORY (tests/guidance)
  # helper mode: the Helper switch, the helper panel, the ring and the lessons (job UX-C)
  ADD_SUBDIRECTORY (tests/helpermode)
  # the reason line in the status bar (UX phase 1c)
  ADD_SUBDIRECTORY (tests/reasonline)
  # the Selected joint panel (UX phase 2b)
  ADD_SUBDIRECTORY (tests/selectedjoint)
  # the Hands tab: finger poses, finger sliders and the joint grid (UX phase 2c)
  ADD_SUBDIRECTORY (tests/handstab)
  # the timeline: rows for changed joints, area colours, Set key, empty states (UX phase 3a)
  ADD_SUBDIRECTORY (tests/timelinerows)
  ADD_SUBDIRECTORY (tests/timelineclip)
  ADD_SUBDIRECTORY (tests/timelinenotes)
  # test helper that draws panels offscreen in the program's theme, at 100, 150 and 200 percent text
  ADD_SUBDIRECTORY (tests/uirender)
  # the text size, 100 to 200 percent, applied to the whole program (UX phase 0c)
  ADD_SUBDIRECTORY (tests/textsize)
  # colours of the timeline, window palette and 3D view drawing come from the design tokens (UX phase 0a)
  ADD_SUBDIRECTORY (tests/uxcolours)
  ADD_SUBDIRECTORY (tests/jointrings)
  ADD_SUBDIRECTORY (tests/linedraw)
  # the widget the web build's 3D view draws on: offscreen pictures, painted (WP-05 part 2)
  ADD_SUBDIRECTORY (tests/glsurface)
  # editing a picked prop as in Second Life: arrows, rings, size squares, keys, Undo (Mockup 2)
  ADD_SUBDIRECTORY (tests/propedit)
  # slider steps to values and back without losing the decimals (#192)
  ADD_SUBDIRECTORY (tests/sliderscale)
  # easing maths for the six easing choices (#53 step 1)
  ADD_SUBDIRECTORY (tests/easing)
  # playback through the easing module gives the old results bit for bit (#53 step 2)
  ADD_SUBDIRECTORY (tests/interpolation)
  # the easing tile row on the timeline (#53 step 5)
  ADD_SUBDIRECTORY (tests/easingtiles)
  # panel layout rules (panels job P1)
  ADD_SUBDIRECTORY (tests/panellayout)
  # what a screen reader hears about the current frame (audit 18 Dec 2026)
  ADD_SUBDIRECTORY (tests/framespeech)
  # round trip of the three-panel layout with real dock widgets (panels job P2)
  ADD_SUBDIRECTORY (tests/paneldocks)
  ADD_SUBDIRECTORY (tests/windowrules)
  # the Animate / Script switch at the top (UX-F)
  ADD_SUBDIRECTORY (tests/workmode)
  # start folder of the file dialogs (examples folder next to the program)
  ADD_SUBDIRECTORY (tests/startfolder)
  # the calibration table of the assistant guide (#129)
  ADD_SUBDIRECTORY (tests/calibration)
  # the approved wording of menus and labels (#54, texts step 1)
  ADD_SUBDIRECTORY (tests/menutexts)
  # the Script Lab panel: RLV commands, restrictions, allowed and blocked actions (#288)
  ADD_SUBDIRECTORY (tests/scriptlabpanel)
  # Script Lab for beginners (job U3): example project, steps, selection between tree and 3D view, tips
  ADD_SUBDIRECTORY (tests/scriptlabbeginner)
  # the guide page of the Help view (job UX-D)
  ADD_SUBDIRECTORY (tests/scriptlabguide)
  # the Script Lab player (job B3): a replay step by step, the props follow the chosen moment
  ADD_SUBDIRECTORY (tests/scriptlabplayer)
  # Script Lab as one window with its own tabs (job UX-B): pop out, put back, remembered, big by default
  ADD_SUBDIRECTORY (tests/scriptlabwindow)
  # the Script Lab controller (job R5): the Script Lab's wiring to the window, out of its constructor
  ADD_SUBDIRECTORY (tests/scriptlabcontroller)
  # the Library panel (roadmap item 6, issue 19)
  ADD_SUBDIRECTORY (tests/librarypanel)
  # the text cards of the library clips (WP-02 task E1)
  ADD_SUBDIRECTORY (tests/librarycards)
  # two figures in one scene, Expert mode only (docs/UX_DECISIONS.md 6m)
  ADD_SUBDIRECTORY (tests/twofigures)
  # Setup, Camera and keys, and Keys and mouse dialogs (UX phase 1d)
  ADD_SUBDIRECTORY (tests/setupdialog)
  # Undo and Redo for the animation editing (job B1, src/undohistory.*)
  ADD_SUBDIRECTORY (tests/undo)
  # View and timeline: the timeline's row filter, the view settings in View (UX job U2)
  ADD_SUBDIRECTORY (tests/viewtimeline)
  # The old Tools and Options menus and the old Settings menu entry are gone (6h)
  ADD_SUBDIRECTORY (tests/oldmenus)
  # props saved in the .dingle file, and the older .prp files that File > Open also reads
  ADD_SUBDIRECTORY (tests/propsinfile)
  # the Lua engine trial: a Lua state and its sandbox (only with PINGLYMOTION_LUA=ON)
  IF (PINGLYMOTION_LUA)
    ADD_SUBDIRECTORY (tests/luaengine)
  ENDIF (PINGLYMOTION_LUA)
ENDIF (PINGLYMOTION_TESTS)

# Fuzz targets (libFuzzer, clang only): cmake -DPINGLYMOTION_FUZZ=ON, see fuzz/README.md
OPTION (PINGLYMOTION_FUZZ "Build the fuzz targets (needs clang)" OFF)
IF (PINGLYMOTION_FUZZ)
  ADD_SUBDIRECTORY (fuzz)
ENDIF (PINGLYMOTION_FUZZ)

# Install data
INSTALL (DIRECTORY bin/data DESTINATION ${INSTALL_DATA})
INSTALL (FILES bin/NEWS DESTINATION ${INSTALL_DATA})

# tests that share a file in the user's folders never run at the same time under ctest -j
# (after every test folder above has been added; cmake/test_locks.cmake)
IF (PINGLYMOTION_TESTS)
  INCLUDE (${CMAKE_SOURCE_DIR}/cmake/test_locks.cmake)
ENDIF (PINGLYMOTION_TESTS)
