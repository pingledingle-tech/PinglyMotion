# Tests of the hand hold of two figures (src/figurehold.*, src/figureholdopen.*, WP-19)
# and of the shared two-bone solve (src/twobone.*).
# It is added from tests/CMakeLists.txt, when PINGLYMOTION_TESTS is on.
FIND_PACKAGE (Qt6 REQUIRED COMPONENTS Test)

ADD_EXECUTABLE (pinglymotion_figurehold_tests tst_figurehold.cpp)
TARGET_INCLUDE_DIRECTORIES (pinglymotion_figurehold_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
TARGET_COMPILE_DEFINITIONS (pinglymotion_figurehold_tests PRIVATE
  PINGLYMOTION_MOTIONS="${CMAKE_SOURCE_DIR}/tests/motions"
  PINGLYMOTION_DATA="${CMAKE_SOURCE_DIR}/bin/data")
TARGET_LINK_LIBRARIES (pinglymotion_figurehold_tests pinglymotion_shared pinglymotion_core Qt6::Core Qt6::Gui Qt6::Test)
ADD_TEST (NAME figurehold COMMAND pinglymotion_figurehold_tests)
SET_TESTS_PROPERTIES (figurehold PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

# The hold on the two open figures of the scene (src/figureholdopen.*)
ADD_EXECUTABLE (pinglymotion_figureholdopen_tests tst_figureholdopen.cpp)
TARGET_INCLUDE_DIRECTORIES (pinglymotion_figureholdopen_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
TARGET_COMPILE_DEFINITIONS (pinglymotion_figureholdopen_tests PRIVATE
  PINGLYMOTION_MOTIONS="${CMAKE_SOURCE_DIR}/tests/motions"
  PINGLYMOTION_DATA="${CMAKE_SOURCE_DIR}/bin/data")
TARGET_LINK_LIBRARIES (pinglymotion_figureholdopen_tests pinglymotion_shared pinglymotion_core ${PINGLYMOTION_QT_LIBS} Qt6::Test)
ADD_TEST (NAME figureholdopen WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/bin COMMAND pinglymotion_figureholdopen_tests)
SET_TESTS_PROPERTIES (figureholdopen PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

# Edit > Hold a hand on the other figure...: texts, reasons and the window (src/figureholddialog.*)
ADD_EXECUTABLE (pinglymotion_figureholddialog_tests tst_figureholddialog.cpp)
TARGET_INCLUDE_DIRECTORIES (pinglymotion_figureholddialog_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
TARGET_COMPILE_DEFINITIONS (pinglymotion_figureholddialog_tests PRIVATE
  PINGLYMOTION_DATA="${CMAKE_SOURCE_DIR}/bin/data"
  PINGLYMOTION_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
TARGET_LINK_LIBRARIES (pinglymotion_figureholddialog_tests pinglymotion_shared pinglymotion_core ${PINGLYMOTION_QT_LIBS} Qt6::Test)
ADD_TEST (NAME figureholddialog WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/bin COMMAND pinglymotion_figureholddialog_tests)
SET_TESTS_PROPERTIES (figureholddialog PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
