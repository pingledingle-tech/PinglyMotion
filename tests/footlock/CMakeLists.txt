# Tests of the foot lock for imported motion (src/footlock.*, issue #17).
# It is added from tests/CMakeLists.txt, when PINGLYMOTION_TESTS is on.
FIND_PACKAGE (Qt6 REQUIRED COMPONENTS Test)

ADD_EXECUTABLE (pinglymotion_footlock_tests tst_footlock.cpp)
TARGET_INCLUDE_DIRECTORIES (pinglymotion_footlock_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
TARGET_COMPILE_DEFINITIONS (pinglymotion_footlock_tests PRIVATE
  PINGLYMOTION_MOTIONS="${CMAKE_SOURCE_DIR}/tests/motions"
  PINGLYMOTION_DATA="${CMAKE_SOURCE_DIR}/bin/data")
TARGET_LINK_LIBRARIES (pinglymotion_footlock_tests pinglymotion_shared pinglymotion_core Qt6::Core Qt6::Gui Qt6::Test)
ADD_TEST (NAME footlock COMMAND pinglymotion_footlock_tests)
SET_TESTS_PROPERTIES (footlock PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

# Foot lock on the open animation (src/footlockopen.*, WP-12: Edit > Keep the feet still)
ADD_EXECUTABLE (pinglymotion_footlockopen_tests tst_footlockopen.cpp)
TARGET_INCLUDE_DIRECTORIES (pinglymotion_footlockopen_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
TARGET_COMPILE_DEFINITIONS (pinglymotion_footlockopen_tests PRIVATE
  PINGLYMOTION_MOTIONS="${CMAKE_SOURCE_DIR}/tests/motions"
  PINGLYMOTION_DATA="${CMAKE_SOURCE_DIR}/bin/data")
TARGET_LINK_LIBRARIES (pinglymotion_footlockopen_tests pinglymotion_shared pinglymotion_core ${PINGLYMOTION_QT_LIBS} Qt6::Test)
ADD_TEST (NAME footlockopen WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/bin COMMAND pinglymotion_footlockopen_tests)
SET_TESTS_PROPERTIES (footlockopen PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
