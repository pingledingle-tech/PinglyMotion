# Tests of the named body list (src/bodylist.*, src/bodylistdialog.*): names, keeping the list in
# bodies.json and reading it back, the hover table as notecard text, and the Bodies and hover window.
# It is added from tests/CMakeLists.txt.
FIND_PACKAGE (Qt6 REQUIRED COMPONENTS Test)

ADD_EXECUTABLE (pinglymotion_bodylist_tests tst_bodylist.cpp)
TARGET_INCLUDE_DIRECTORIES (pinglymotion_bodylist_tests PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_BINARY_DIR}/src)
TARGET_COMPILE_DEFINITIONS (pinglymotion_bodylist_tests PRIVATE PINGLYMOTION_SHAPES="${CMAKE_SOURCE_DIR}/tests/data/shapes")
TARGET_LINK_LIBRARIES (pinglymotion_bodylist_tests pinglymotion_shared pinglymotion_core ${PINGLYMOTION_QT_LIBS} Qt6::Test)
IF (WIN32)
  TARGET_LINK_LIBRARIES (pinglymotion_bodylist_tests ws2_32)
ENDIF ()
ADD_TEST (NAME bodylist WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/bin COMMAND pinglymotion_bodylist_tests)
SET_TESTS_PROPERTIES (bodylist PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
