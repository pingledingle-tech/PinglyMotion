# PinglyMotion fuzz targets (libFuzzer). Needs clang:
#   CC=clang CXX=clang++ cmake -S . -B build-fuzz -DPINGLYMOTION_FUZZ=ON
#   cmake --build build-fuzz --target fuzz_prop fuzz_control fuzz_animfile fuzz_dingle fuzz_anim fuzz_gltf fuzz_retargetmapping \
#     fuzz_openfile fuzz_retargetbvh fuzz_controlserver fuzz_rlv fuzz_lsl fuzz_recipe fuzz_updatemanifest \
#     fuzz_slua fuzz_bodyshape fuzz_scripttest
# (add -DPINGLYMOTION_LUA=ON for SLua in fuzz_slua and fuzz_scripttest, as the Fuzz workflow does)
# See fuzz/README.md for how to run them.
#
# The targets link the same libraries as the program and the automatic tests (src/CMakeLists.txt:
# pinglymotion_core, pinglymotion_shared and pinglymotion_monocypher), so a file added to the program
# reaches the fuzz targets by itself. They used to list the program's files by hand, and a new helper
# file in a library broke the fuzz build while the normal build stayed green (5 times in two weeks,
# issue 580). In a build with PINGLYMOTION_FUZZ=ON those libraries are compiled with the fuzz flags
# below, so the fuzzer sees inside them; that build is only for the fuzz targets.

SET (FUZZ_FLAGS -fsanitize=fuzzer-no-link,address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer -g)
SET (FUZZ_LINK -fsanitize=fuzzer,address,undefined)

FOREACH (lib pinglymotion_monocypher pinglymotion_core pinglymotion_shared)
  TARGET_COMPILE_OPTIONS (${lib} PRIVATE ${FUZZ_FLAGS})
ENDFOREACH ()

# Linden Lab's SLua engine (a build with PINGLYMOTION_LUA=ON): its parser, compiler and VM get coverage and
# AddressSanitizer, so fuzz_slua can steer into them and a memory error behind our SLua host is caught where
# it happens; not UndefinedBehaviorSanitizer, as the engine is not our code to change
IF (PINGLYMOTION_LUA)
  FOREACH (lib Luau.Ast Luau.Compiler Luau.VM)
    IF (TARGET ${lib})
      TARGET_COMPILE_OPTIONS (${lib} PRIVATE -fsanitize=fuzzer-no-link,address -fno-omit-frame-pointer)
    ENDIF ()
  ENDFOREACH ()
ENDIF ()

# one fuzz target: fuzz_<name>.cpp on top of the program's libraries; more files after the name only
# for a file that is in the program itself and in no library
FUNCTION (pinglymotion_fuzz_target name)
  ADD_EXECUTABLE (fuzz_${name} fuzz_${name}.cpp ${ARGN})
  TARGET_INCLUDE_DIRECTORIES (fuzz_${name} PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/scriptlab
                              ${CMAKE_SOURCE_DIR}/thirdparty/monocypher ${CMAKE_BINARY_DIR}/src ${CMAKE_CURRENT_BINARY_DIR})
  TARGET_COMPILE_OPTIONS (fuzz_${name} PRIVATE ${FUZZ_FLAGS})
  TARGET_LINK_OPTIONS (fuzz_${name} PRIVATE ${FUZZ_LINK})
  TARGET_LINK_LIBRARIES (fuzz_${name} pinglymotion_shared pinglymotion_core pinglymotion_monocypher ${PINGLYMOTION_QT_LIBS})
ENDFUNCTION ()

# prop files; the control commands (#10); the BVH/AVM parser (#62); the .dingle reader and writer (#26);
# the .anim reader and its conversion onto the program's skeleton (#22); the glTF import (#12); the
# hand-made joint mapping files (#16 step 4); opening a file end to end and importing a BVH from another
# skeleton (issue 250); the control server's HTTP framing over a real local connection (issue 250); the
# RLV command parser and reference answer files (issue 287); the LSL interpreter (issue 289); Script Lab
# record and replay (job A3); the update manifest of signed updates (WP-03)
FOREACH (name prop control animfile dingle gltf retargetmapping openfile retargetbvh controlserver rlv lsl recipe updatemanifest)
  pinglymotion_fuzz_target (${name})
ENDFOREACH ()
# File > Import's conversion of an .anim is a file of the program only
pinglymotion_fuzz_target (anim ${CMAKE_SOURCE_DIR}/src/animimportconvert.cpp)
# audit 5 Dec finding 4: the readers that were not fuzzed yet. SLua scripts (WP-20; the SLua engine is only
# in a build with PINGLYMOTION_LUA=ON, which the Fuzz workflow uses); the body shape from a shape XML file,
# from Aurora and from body_shape.json (WP-26); pinglyscript's test files for run and crawl (WP-08, WP-29),
# through the tool's own commands (cli/pinglyscript.cpp is in no library)
FOREACH (name slua bodyshape)
  pinglymotion_fuzz_target (${name})
ENDFOREACH ()
# the SLua type check (Luau.Analysis) as in pinglyscript and the program: fuzz_slua feeds it too
IF (TARGET pinglymotion_sluatypes)
  SET_PROPERTY (TARGET fuzz_slua APPEND PROPERTY LINK_LIBRARIES pinglymotion_sluatypes)
ENDIF ()
pinglymotion_fuzz_target (scripttest ${CMAKE_SOURCE_DIR}/src/cli/pinglyscript.cpp ${CMAKE_SOURCE_DIR}/src/cli/pinglyscript_commands.cpp
                          ${CMAKE_SOURCE_DIR}/src/cli/suite.cpp ${CMAKE_SOURCE_DIR}/src/cli/report_junit.cpp ${CMAKE_SOURCE_DIR}/src/cli/cover_cmd.cpp ${CMAKE_SOURCE_DIR}/src/cli/protocol_cmd.cpp)
TARGET_COMPILE_DEFINITIONS (fuzz_scripttest PRIVATE PINGLYSCRIPT_NO_MAIN "FUZZ_SCRIPT_DIR=\"${CMAKE_SOURCE_DIR}/tests/pinglyscript\"")
