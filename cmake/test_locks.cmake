# Tests that may run at the same time (ctest -j) and the few that may not.
#
# CI runs ctest with -j (several tests at once). Most tests only touch their own temporary
# folders, but some share a file in the user's folders (with QStandardPaths' test mode that is
# ~/.qttest on Linux), so two of them at the same time could read each other's half-written
# file. Every test in one group below gets the same RESOURCE_LOCK, so ctest never starts two
# tests of one group together; all other tests run alongside them.
#
#   user_settings  the program's settings file (PinglyMotionWindow sets the organisation and
#                  application name to PinglyMotion), the program log and the Codex folder
#   control_file   the remote-control address file control.json (ControlServer)
#   aurora_tokens  the Aurora link token files (AuroraLink)
#   skeleton_maps  the saved skeleton maps (RetargetMapping)
#   scriptlab_data the Script Lab beginner folders (LabBeginner)
#
# tools/check_test_locks.py (run in the Linux job) fails when a test's source uses one of
# these and its test is missing from the group here, so a new test cannot forget its lock.
#
# Included at the end of the top CMakeLists.txt, after every test folder has been added.
# Setting a property of a test in another folder needs CMake 3.28; with an older CMake the
# locks are left out and the tests must run one at a time (plain ctest, without -j).

SET (PINGLYMOTION_LOCK_user_settings
     aiassistant applog bodysetting camerahabits control documentsafety guidance helpermode
     keyboardfocus mainpanels menutexts oldmenus paneldocks propedit scene scriptlabdesign
     selectedjoint setupdialog sliderscale statusbar timelineclip timelineview transportbar
     twofigures undo usersettings viewtimeline viewtools windowrules workmode)
SET (PINGLYMOTION_LOCK_control_file control documentsafety setupdialog)
SET (PINGLYMOTION_LOCK_aurora_tokens auroralink dialogfit keyboardfocus setupdialog)
SET (PINGLYMOTION_LOCK_skeleton_maps retargetdialog retargetmapping retargetxra)
SET (PINGLYMOTION_LOCK_scriptlab_data
     librarypanel scriptlabbeginner scriptlabcontroller scriptlabplayer scriptlabsubtabs scriptlabwindow)
SET (PINGLYMOTION_LOCK_GROUPS user_settings control_file aurora_tokens skeleton_maps scriptlab_data)

# tests with real-time limits (a script stopped after so many milliseconds, a server that closes
# a silent connection after 2 seconds) run alone: with other tests on the same CPUs a different
# limit is reached first and the test fails although the program is right (seen on the first
# parallel runs: control on Windows, lslinterp and labfolder under the sanitizers)
SET (PINGLYMOTION_SERIAL_TESTS control lslinterp labfolder)

# the slowest tests start first, so the others fill the remaining CPUs around them
# (ctest otherwise starts tests in the order they were added when it has no timings yet)
SET (PINGLYMOTION_SLOW_TESTS keyboardfocus librarycards roundtrip bento)

FUNCTION (pinglymotion_test_dirs dir out)
  SET (dirs ${dir})
  GET_PROPERTY (subs DIRECTORY ${dir} PROPERTY SUBDIRECTORIES)
  FOREACH (sub IN LISTS subs)
    pinglymotion_test_dirs (${sub} more)
    LIST (APPEND dirs ${more})
  ENDFOREACH ()
  SET (${out} ${dirs} PARENT_SCOPE)
ENDFUNCTION ()

IF (CMAKE_VERSION VERSION_LESS 3.28)
  MESSAGE (STATUS "CMake older than 3.28: tests have no resource locks, run ctest without -j")
ELSE ()
  pinglymotion_test_dirs (${CMAKE_SOURCE_DIR} _pm_dirs)
  FOREACH (_pm_dir IN LISTS _pm_dirs)
    GET_PROPERTY (_pm_tests DIRECTORY ${_pm_dir} PROPERTY TESTS)
    FOREACH (_pm_test IN LISTS _pm_tests)
      FOREACH (_pm_group IN LISTS PINGLYMOTION_LOCK_GROUPS)
        IF (_pm_test IN_LIST PINGLYMOTION_LOCK_${_pm_group})
          SET_PROPERTY (TEST ${_pm_test} DIRECTORY ${_pm_dir} APPEND PROPERTY RESOURCE_LOCK ${_pm_group})
        ENDIF ()
      ENDFOREACH ()
      IF (_pm_test IN_LIST PINGLYMOTION_SERIAL_TESTS)
        SET_PROPERTY (TEST ${_pm_test} DIRECTORY ${_pm_dir} PROPERTY RUN_SERIAL TRUE)
      ENDIF ()
      IF (_pm_test IN_LIST PINGLYMOTION_SLOW_TESTS)
        SET_PROPERTY (TEST ${_pm_test} DIRECTORY ${_pm_dir} PROPERTY COST 1000)
      ENDIF ()
    ENDFOREACH ()
  ENDFOREACH ()
ENDIF ()
