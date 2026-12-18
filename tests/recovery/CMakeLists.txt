# Tests of keeping unsaved work in case the program stops (src/recovery.*): the copies and their
# index, a normal close, a program that still runs (never offered), and a program that really
# stopped: the test starts itself as a second process, lets it keep work, and kills it; and a
# program killed in the middle of a save, which must leave a whole file.
# It is added from tests/CMakeLists.txt.
FIND_PACKAGE (Qt6 REQUIRED COMPONENTS Test)

ADD_EXECUTABLE (pinglymotion_recovery_tests tst_recovery.cpp)
TARGET_INCLUDE_DIRECTORIES (pinglymotion_recovery_tests PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_BINARY_DIR}/src)
TARGET_COMPILE_DEFINITIONS (pinglymotion_recovery_tests PRIVATE PINGLYMOTION_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
TARGET_LINK_LIBRARIES (pinglymotion_recovery_tests pinglymotion_shared pinglymotion_core ${PINGLYMOTION_QT_LIBS} Qt6::Test)
IF (WIN32)
  TARGET_LINK_LIBRARIES (pinglymotion_recovery_tests ws2_32)
ENDIF ()
ADD_TEST (NAME recovery WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/bin COMMAND pinglymotion_recovery_tests)
SET_TESTS_PROPERTIES (recovery PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
