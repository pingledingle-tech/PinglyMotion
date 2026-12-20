# The core of the program: model, file formats and settings. Built once as a static
# library that the program, the automatic tests and the tools link against.
SET (PINGLYMOTION_CORE_SRC animation.cpp
              aurorajoints.cpp
              undohistory.cpp
              applog.cpp
              animfile.cpp
              avatarskin.cpp
              bvh.cpp
              bvhnode.cpp
              constants.cpp
              dingle.cpp
              dinglesave.cpp
              iktree.cpp
              limbpull.cpp
              releaseinfo.cpp
              pmmesh.cpp
              jointgroups.cpp
              propfile.cpp
              textsize.cpp
              translation.cpp
              updateinstall.cpp
              updateverify.cpp
              usersettings.cpp
              versionnumber.cpp)
# Monocypher (thirdparty/monocypher, plain C, BSD-2-Clause or CC0): the Ed25519 check of signed updates
ADD_LIBRARY (pinglymotion_monocypher STATIC ${CMAKE_SOURCE_DIR}/thirdparty/monocypher/monocypher.c
                                            ${CMAKE_SOURCE_DIR}/thirdparty/monocypher/monocypher-ed25519.c)
TARGET_INCLUDE_DIRECTORIES (pinglymotion_monocypher PUBLIC ${CMAKE_SOURCE_DIR}/thirdparty/monocypher)
ADD_LIBRARY (pinglymotion_core STATIC ${PINGLYMOTION_CORE_SRC})
TARGET_LINK_LIBRARIES (pinglymotion_core PUBLIC ${PINGLYMOTION_QT_LIBS} pinglymotion_monocypher)
# The Script Lab core that needs only QtCore: the RLV table, the LSL interpreter and sandbox, the folder
# watch and the converter. Its own static library with its own moc file, so that pinglyscript links
# against QtCore alone (no Qt6Gui.dll on Windows) and the program and the tests get it through the core.
# Keep Gui, Widgets and Network out of these files and their headers: tests/test_pinglyscript.py checks
# the libraries pinglyscript loads.
ADD_LIBRARY (pinglymotion_script STATIC
             scriptlab/rlvbehaviours.cpp scriptlab/rlvcommand.cpp scriptlab/rlvstate.cpp scriptlab/rlvreference.cpp scriptlab/rlvgate.cpp
             # Script Lab Live (issue 292): the folder watch behind lab_watch and the panel
             scriptlab/labwatcher.cpp
             # Script Lab lane 1, job B: the folder is the object (one linkset per folder)
             scriptlab/labfolder.cpp scriptlab/labtint.cpp scriptlab/labrecipe.cpp scriptlab/labweight.cpp scriptlab/labimprove.cpp scriptlab/labcoverage.cpp
             # Script Lab job A4: the channel map (who talks to whom in a run)
             scriptlab/labchannelmap.cpp scriptlab/labchains.cpp
             scriptlab/labrestrictionchoice.cpp
             # Script Lab lane 1, job F2: the editor's suggestion engine and help texts
             scriptlab/labsuggest.cpp scriptlab/rlvsuggest.cpp
             # Script Lab step 7 (issue 293): what a run does to the avatar
             scriptlab/labeffects.cpp
             # the LSL interpreter (issue 289); the control commands lsl_check and lsl_run
             scriptlab/lsl/ast.cpp scriptlab/lsl/lexer.cpp scriptlab/lsl/parser.cpp scriptlab/lsl/parser_checker.cpp scriptlab/lsl/lint.cpp
             scriptlab/lsl/builtins.cpp scriptlab/lsl/interp.cpp scriptlab/lsl/interp_eval.cpp scriptlab/lsl/interp_events.cpp scriptlab/lsl/interp_damage.cpp scriptlab/lsl/memmodel.cpp scriptlab/lsl/sltiming.cpp scriptlab/lsl/parcels.cpp scriptlab/lsl/world.cpp scriptlab/lsl/rlvworld.cpp scriptlab/lsl/control.cpp scriptlab/lsl/control_read.cpp scriptlab/lsl/control_read_world.cpp
             scriptlab/lsl/sandbox.cpp scriptlab/lsl/sandbox_input.cpp scriptlab/lsl/sandbox_scripts.cpp scriptlab/lsl/sandbox_objects.cpp scriptlab/lsl/sandbox_rez.cpp scriptlab/lsl/sandbox_damage.cpp scriptlab/lsl/sandbox_snapshot.cpp scriptlab/lsl/session.cpp scriptlab/lsl/relay.cpp
             scriptlab/lsl/builtins_comm.cpp scriptlab/lsl/builtins_region.cpp scriptlab/lsl/builtins_physics.cpp scriptlab/lsl/builtins_media.cpp scriptlab/lsl/builtins_object.cpp scriptlab/lsl/builtins_gap.cpp scriptlab/lsl/builtins_pathfinding.cpp scriptlab/lsl/pathfinding.cpp scriptlab/lsl/rsa.cpp
             scriptlab/lsl/builtins_lists.cpp scriptlab/lsl/builtins_strings.cpp scriptlab/lsl/builtins_math.cpp scriptlab/lsl/builtins_prims.cpp
             # the expectations of a script test (pinglyscript test files, the expect option of lsl_run and lab_watch)
             scriptlab/lsl/expect.cpp
             # the menu crawler (WP-29): lsl_crawl and pinglyscript crawl
             scriptlab/lsl/crawl.cpp
             # code coverage, mutants and the state graph (WP-08 item 31): pinglyscript cover, mutate and states
             scriptlab/lsl/coverage.cpp scriptlab/lsl/mutate.cpp scriptlab/lsl/stategraph.cpp
             # wave 2 of the test platform (WP-08 tasks 36 to 38): repeat inputs and chaos, contracts, the memory curve, relay and stranger checks
             scriptlab/lsl/generate.cpp scriptlab/lsl/contract.cpp scriptlab/lsl/soak.cpp scriptlab/lsl/relaycheck.cpp
             # Script Lab lane 1, job G: the LSL-to-SLua converter, level 1 "LSL style" (docs/SLUA_RULES.md)
             scriptlab/lsl/luair.cpp scriptlab/lsl/luaprinter.cpp scriptlab/lsl/sluadata.cpp
             scriptlab/lsl/slualevel1.cpp scriptlab/lsl/lsl2slua.cpp
             # WP-20: SLua scripts checked and run (Linden Lab's engine, linked only with PINGLYMOTION_LUA; see the top CMakeLists.txt)
             scriptlab/lua/sluascript.cpp scriptlab/lua/sluahost.cpp)
TARGET_LINK_LIBRARIES (pinglymotion_script PUBLIC Qt6::Core)
TARGET_LINK_LIBRARIES (pinglymotion_core PUBLIC pinglymotion_script)
# Script Lab parts that need more than QtCore (the 3D view's camera, the panel's prim properties)
TARGET_SOURCES (pinglymotion_core PRIVATE scriptlab/labprimprops.cpp scriptlab/effectspreview.cpp)
# Script Lab job 7b: the RLV camera limits the 3D view can keep to (uses only the CameraConstraint struct of camera.h)
TARGET_SOURCES (pinglymotion_core PRIVATE scriptlab/cameraoverride.cpp scriptlab/environmentoverride.cpp
                scriptlab/viewmodesoverride.cpp)

# Files that several automatic tests need besides the core: built once as a second static library
# (before this, each test compiled its own copy: about 170 repeated compiles, most of the
# Windows build time). The program links it too. Add a file here when two or more tests list it.
SET (PINGLYMOTION_SHARED_SRC
              aiassistant.cpp
              aiconnectdialog.cpp
              animcheck.cpp
              animexport.cpp
              animlayer.cpp
              animexportdialog.cpp
              animimport.cpp
              camera.cpp
              controlapi.cpp
              controlapimotion.cpp
              controlapilibrary.cpp
              controlapiscriptlab.cpp
              controlindicator.cpp
              dialogfit.cpp
              controlserver.cpp
              easing.cpp
              easingtiles.cpp
              figures.cpp
              gltfimport.cpp
              gltfimportmesh.cpp
              gltfmeshopt.cpp
              gltfsource.cpp
              meshfile.cpp
              propmeshes.cpp
              wornmesh.cpp
              wornmeshes.cpp
              handpose.cpp
              handmotion.cpp
              facepose.cpp
              handstab.cpp
              handspanel.cpp
              facetab.cpp
              importoptions.cpp
              jointinfo.cpp
              librarycard.cpp
              libraryindex.cpp
              librarypanel.cpp
              librarypreview.cpp
              lucideicons.cpp
              mesh.cpp
              motioncleanup.cpp
              motionimport.cpp
              motioncombine.cpp
              motionsearch.cpp
              footlock.cpp
              floorfit.cpp
              handplant.cpp
              footlockopen.cpp
              flooropen.cpp
              twobone.cpp
              figurehold.cpp
              figureholdopen.cpp
              figureholddialog.cpp
              beatgrid.cpp
              beatgriddialog.cpp
              aurorapose.cpp
              motiondescribe.cpp
              motionscript.cpp
              bodydescribe.cpp
              paneltitlebar.cpp
              posedescribe.cpp
              jointpositions.cpp
              animcompare.cpp
              avatarprofile.cpp
              bodyshape.cpp
              bodylist.cpp
              recovery.cpp
              bodylistdialog.cpp
              bodymeasure.cpp
              controlapibody.cpp
              controlapihand.cpp
              controlapiface.cpp
              controlapiimport.cpp
              controlapicombine.cpp
              handaxes.cpp
              retarget.cpp
              retargetmotion.cpp
              retargetdialog.cpp
              retargetmapping.cpp
              screenshotsheet.cpp
              scriptlab/channelmapview.cpp
              scriptlab/labbeginner.cpp
              scriptlab/labeditor.cpp scriptlab/labcodeedit.cpp
              scriptlab/labguideview.cpp
              scriptlab/labhelpview.cpp
              scriptlab/labtree.cpp
              scriptlab/lslhighlighter.cpp
              scriptlab/objectsview.cpp
              scriptlab/labdialogbox.cpp
              scriptlab/labplayer.cpp
              scriptlab/labimproveview.cpp
              scriptlab/labtabs.cpp
              scriptlab/labsubtabs.cpp
              scriptlab/scriptlabpanel.cpp
              scriptlab/scriptlabpanelbeginner.cpp
              scriptlab/scriptlabpanelinput.cpp
              scriptlab/scriptlabpanellive.cpp scriptlab/scriptlabpanelwatch.cpp
              scriptlab/scriptlabpanelview.cpp
              scriptlab/scriptlabpanelwindow.cpp
              scriptlab/scriptlabsection.cpp
              scriptlab/spherecontrols.cpp
              selectedjointpanel.cpp
              theme.cpp
              timeline.cpp
              timelineclip.cpp
              timelinenotes.cpp
              timelinerows.cpp
              timelineview.cpp
              transportbar.cpp
              transportlook.cpp
              viewgizmo.cpp
              viewtoolbar.cpp
)
ADD_LIBRARY (pinglymotion_shared STATIC ${PINGLYMOTION_SHARED_SRC})
TARGET_LINK_LIBRARIES (pinglymotion_shared PUBLIC pinglymotion_core ${PINGLYMOTION_QT_LIBS})
# editing a picked prop as in Second Life (Mockup 2): the handles' arithmetic, the Edit prop card and the Selected prop page
TARGET_SOURCES (pinglymotion_shared PRIVATE propedit.cpp propeditcard.cpp selectedproppanel.cpp propdelete.cpp)
# files in and out of the browser (WP-05 part 3, src/webfiles.h); built on the desktop too, for its test
TARGET_SOURCES (pinglymotion_shared PRIVATE webfiles.cpp)

# Sources
SET (PINGLYMOTION_SRC aboutcredits.cpp
              aboutdialog.cpp
              animimportconvert.cpp
              animationmanager.cpp
              animationview.cpp
              animationviewinput.cpp
              animationviewdraw.cpp
              animationviewselect.cpp
              glsurfacewidget.cpp
              auroralink.cpp
              floor.cpp
              gltfimportdialog.cpp
              jointlist.cpp
              main.cpp
              meshmodel.cpp
              prop.cpp
              propmanager.cpp
              propsinscene.cpp
              pinglymotion.cpp
              pinglymotionwindow.cpp
              pinglymotionwindowbuild.cpp
              pinglymotionwindowview.cpp
              pinglymotionwindowjoints.cpp
              pinglymotionwindowfields.cpp
              pinglymotionwindowscene.cpp
              pinglymotionwindowfile.cpp
              pinglymotionwindowimport.cpp
              pinglymotionwindowprops.cpp
              pinglymotionwindowplayback.cpp
              pinglymotionwindowundo.cpp
              pinglymotionwindowlayer.cpp
              pinglymotionwindowfootlock.cpp
              pinglymotionwindowhold.cpp
              pinglymotionwindowbeat.cpp
              pinglymotionwindowaurora.cpp
              pinglymotionwindowbodies.cpp
              pinglymotionwindowrecovery.cpp
              scriptlabcontroller.cpp
              scriptlabcontrollerview.cpp
              emptystate.cpp
              topbar.cpp
              reasonline.cpp
              setupdialog.cpp
              welcomedialog.cpp
              hintcard.cpp
              helpermode.cpp
              camerakeysdialog.cpp
              keysmousedialog.cpp
              scene.cpp
              skinrenderer.cpp
              updatechecker.cpp
              updateinstaller.cpp
              updatenotificationdialog.cpp
              updatersettings.cpp
              usersettingsdialog.cpp
              whatsnewdialog.cpp)

# Interfaces
SET (PINGLYMOTION_UI  aboutdialog.ui
              pinglymotionwindow.ui
              updatenotificationdialog.ui
              usersettingsdialog.ui
              whatsnewdialog.ui)

# Resources
SET (PINGLYMOTION_RSC icons.qrc)

# Add the Windows resource file if applicable
IF (WIN32)
  SET (PINGLYMOTION_SRC ${PINGLYMOTION_SRC} pinglymotion.rc)
ENDIF (WIN32)

# The main window and everything only it uses, as a static library: the program links it, and so do
# the tests that build the real window (tests/mainwindow), so they test the window the user gets and
# not a copy. main.cpp (and the Windows resource file) stay in the program; the icons (icons.qrc) are
# added by each program that shows the window, because a resource in a static library needs extra code.
SET (PINGLYMOTION_MAIN_SRC main.cpp)
SET (PINGLYMOTION_APP_SRC ${PINGLYMOTION_SRC})
LIST (REMOVE_ITEM PINGLYMOTION_APP_SRC main.cpp pinglymotion.rc)
IF (WIN32)
  LIST (APPEND PINGLYMOTION_MAIN_SRC pinglymotion.rc)
ENDIF (WIN32)
ADD_LIBRARY (pinglymotion_app STATIC ${PINGLYMOTION_APP_SRC} ${PINGLYMOTION_UI})
TARGET_LINK_LIBRARIES (pinglymotion_app PUBLIC pinglymotion_shared pinglymotion_core ${PINGLYMOTION_QT_LIBS})
IF (NOT PINGLYMOTION_WEB)
  TARGET_LINK_LIBRARIES (pinglymotion_app PUBLIC OpenGL::GL)
ENDIF ()
IF (WIN32)
  TARGET_LINK_LIBRARIES (pinglymotion_app PUBLIC ws2_32)
ENDIF (WIN32)
# the generated ui_*.h headers, for the tests that include the window's headers
TARGET_INCLUDE_DIRECTORIES (pinglymotion_app PUBLIC ${CMAKE_CURRENT_BINARY_DIR}/pinglymotion_app_autogen/include)

# Compile and link (ui files and resources are handled by AUTOUIC/AUTORCC)
IF (PINGLYMOTION_WEB)
  # web trial build: Qt's own command also writes the page (PinglyMotion.html) and qtloader.js
  QT_ADD_EXECUTABLE (pinglymotion ${PINGLYMOTION_MAIN_SRC} ${PINGLYMOTION_RSC})
  TARGET_LINK_LIBRARIES (pinglymotion PRIVATE pinglymotion_app pinglymotion_shared pinglymotion_core ${PINGLYMOTION_QT_LIBS})
  # the data folder (poses, skeletons, body meshes) goes into PinglyMotion.data, read at /data
  TARGET_LINK_OPTIONS (pinglymotion PRIVATE "SHELL:--preload-file ${CMAKE_SOURCE_DIR}/bin/data@/data")
  # dialogs and message boxes wait with exec(): a browser needs Asyncify for that (doc.qt.io, Qt for WebAssembly)
  TARGET_LINK_OPTIONS (pinglymotion PRIVATE -sASYNCIFY -Os)
ELSE ()
  ADD_EXECUTABLE (pinglymotion ${PINGLYMOTION_MAIN_SRC} ${PINGLYMOTION_RSC})
  TARGET_LINK_LIBRARIES (pinglymotion pinglymotion_app pinglymotion_shared pinglymotion_core ${PINGLYMOTION_QT_LIBS} OpenGL::GL)
ENDIF ()
# the control server shuts down a socket's sending side itself (controlserver.cpp, endAfterAnswer)
IF (WIN32)
  TARGET_LINK_LIBRARIES (pinglymotion ws2_32)
ENDIF (WIN32)
# Translations (docs/TRANSLATION.md): the English source file is made by lupdate from the code
# (cmake --build <dir> --target update_translations); the program carries the compiled files
# (:/i18n/pinglymotion_<language>.qm). Add a language by adding its .ts file to the list.
IF (Qt6LinguistTools_FOUND)
  SET (PINGLYMOTION_TS_FILES ${CMAKE_SOURCE_DIR}/translations/pinglymotion_en.ts
                            ${CMAKE_SOURCE_DIR}/translations/pinglymotion_ja.ts
                            ${CMAKE_SOURCE_DIR}/translations/pinglymotion_zh_CN.ts)
  # lupdate reads every source and .ui file of the program, the core library included
  FILE (GLOB_RECURSE PINGLYMOTION_TR_SOURCES CONFIGURE_DEPENDS
        ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp ${CMAKE_CURRENT_SOURCE_DIR}/*.h ${CMAKE_CURRENT_SOURCE_DIR}/*.ui)
  QT_ADD_TRANSLATIONS (pinglymotion
                       TS_FILES ${PINGLYMOTION_TS_FILES}
                       SOURCES ${PINGLYMOTION_TR_SOURCES}
                       RESOURCE_PREFIX /i18n
                       LUPDATE_OPTIONS -locations none -no-obsolete)
ENDIF ()
# The program file keeps its old name for now (a later rename job changes it)
SET_TARGET_PROPERTIES (pinglymotion PROPERTIES OUTPUT_NAME PinglyMotion)

# Install pinglymotion
INSTALL (TARGETS pinglymotion DESTINATION ${INSTALL_BIN})

# The web 3D trial (WP-05 part 1, docs/DEV.md "The web 3D trial"): one avatar and one animation drawn by
# SkinRenderer in a QOpenGLWindow or offscreen, so the browser can be tried before the main window changes
IF (PINGLYMOTION_WEB OR PINGLYMOTION_WEB3D_TRIAL)
  SET (PINGLYMOTION_TRIAL_SRC webtrial/trialmain.cpp webtrial/trialscene.cpp skinrenderer.cpp)
  IF (PINGLYMOTION_WEB)
    QT_ADD_EXECUTABLE (pinglymotion_web3d ${PINGLYMOTION_TRIAL_SRC})
    TARGET_LINK_LIBRARIES (pinglymotion_web3d PRIVATE pinglymotion_shared pinglymotion_core ${PINGLYMOTION_QT_LIBS})
    # the data folder at /data (as the program) and the one animation it plays
    TARGET_LINK_OPTIONS (pinglymotion_web3d PRIVATE "SHELL:--preload-file ${CMAKE_SOURCE_DIR}/bin/data@/data"
                         "SHELL:--preload-file ${CMAKE_SOURCE_DIR}/examples/wave.dingle@/examples/wave.dingle")
    TARGET_LINK_OPTIONS (pinglymotion_web3d PRIVATE -Os)
  ELSE ()
    ADD_EXECUTABLE (pinglymotion_web3d ${PINGLYMOTION_TRIAL_SRC})
    TARGET_LINK_LIBRARIES (pinglymotion_web3d pinglymotion_shared pinglymotion_core ${PINGLYMOTION_QT_LIBS} OpenGL::GL)
    TARGET_COMPILE_DEFINITIONS (pinglymotion_web3d PRIVATE PINGLYMOTION_TRIAL_EXAMPLES="${CMAKE_SOURCE_DIR}/examples")
  ENDIF ()
  TARGET_INCLUDE_DIRECTORIES (pinglymotion_web3d PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/webtrial)
  SET_TARGET_PROPERTIES (pinglymotion_web3d PROPERTIES OUTPUT_NAME PinglyMotionWeb3D)
ENDIF ()

# pinglyscript: the command-line tool without a window that checks and runs LSL scripts and RLV lines
# with the Script Lab core above (docs/SCRIPT_CLI.md). QtCore only; not for the web build.
IF (NOT PINGLYMOTION_WEB)
  # a console program on Windows too (the program above is a window program in Release), so its answers reach the terminal
  ADD_EXECUTABLE (pinglyscript cli/pinglyscript.cpp cli/pinglyscript_commands.cpp cli/suite.cpp cli/report_junit.cpp cli/cover_cmd.cpp cli/protocol_cmd.cpp)
  SET_TARGET_PROPERTIES (pinglyscript PROPERTIES WIN32_EXECUTABLE FALSE)
  # its version, commit and build time come from the generated header buildinfo.h (PINGLYMOTION_FULL_VERSION)
  TARGET_INCLUDE_DIRECTORIES (pinglyscript PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/scriptlab)
  # only the QtCore part (F1 of the Script Lab test report: the .exe asked for Qt6Gui.dll)
  TARGET_LINK_LIBRARIES (pinglyscript pinglymotion_script Qt6::Core)
ENDIF ()

# Script Lab on the web (WP-15, docs/SCRIPT_LAB_WEB.md): one JSON entry over pinglyscript's own commands
# (cli/pinglyscript.cpp, without its main) plus the editor's suggestions and help. QtCore only. Built for
# the web page and for its desktop test (tests/scriptweb); the desktop program does not use it.
IF (PINGLYMOTION_WEB OR PINGLYMOTION_TESTS)
  ADD_LIBRARY (pinglyscript_webapi STATIC scriptweb/scriptwebapi.cpp cli/pinglyscript.cpp cli/pinglyscript_commands.cpp cli/suite.cpp cli/report_junit.cpp cli/cover_cmd.cpp cli/protocol_cmd.cpp)
  TARGET_COMPILE_DEFINITIONS (pinglyscript_webapi PRIVATE PINGLYSCRIPT_NO_MAIN)
  TARGET_INCLUDE_DIRECTORIES (pinglyscript_webapi PUBLIC ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/scriptweb
                              PRIVATE ${CMAKE_SOURCE_DIR}/src/scriptlab)
  TARGET_LINK_LIBRARIES (pinglyscript_webapi PUBLIC pinglymotion_script Qt6::Core)
ENDIF ()
IF (PINGLYMOTION_WEB)
  # the page's program: pinglyscript.js and pinglyscript.wasm, plus pinglyscript.data with the example
  # scripts at /examples. A plain executable (not QT_ADD_EXECUTABLE): the page is our own, not Qt's.
  ADD_EXECUTABLE (pinglyscript_web scriptweb/scriptwebmain.cpp)
  FILE (GLOB PINGLYSCRIPT_WEB_EXAMPLES ${CMAKE_SOURCE_DIR}/examples/scriptlab/*.lsl)
  FOREACH (EXAMPLE ${PINGLYSCRIPT_WEB_EXAMPLES})
    GET_FILENAME_COMPONENT (EXAMPLE_NAME ${EXAMPLE} NAME)
    TARGET_LINK_OPTIONS (pinglyscript_web PRIVATE "SHELL:--preload-file ${EXAMPLE}@/examples/${EXAMPLE_NAME}")
  ENDFOREACH ()
  # These settings come after the libraries on the link line (Emscripten keeps the last value of a
  # setting), so Qt's own loader settings do not replace them: a module the page makes with
  # createPinglyScript(), and the two C functions it calls. QtCore needs embind (its time zones and settings).
  TARGET_LINK_LIBRARIES (pinglyscript_web PRIVATE pinglyscript_webapi Qt6::Core
                         -lembind -Os -sMODULARIZE=1 -sEXPORT_NAME=createPinglyScript -sALLOW_MEMORY_GROWTH=1 -sEXIT_RUNTIME=0
                         -sEXPORTED_FUNCTIONS=_main,_pinglyscript_call,_malloc,_free
                         -sEXPORTED_RUNTIME_METHODS=ccall,UTF8ToString,stringToUTF8,lengthBytesUTF8)
  SET_TARGET_PROPERTIES (pinglyscript_web PROPERTIES OUTPUT_NAME pinglyscript SUFFIX ".js")
ENDIF ()
