# Tests of the body measuring for the AI (WP-02 part B: src/avatarprofile.*, src/bodymeasure.*,
# src/controlapibody.cpp). It is added from tests/CMakeLists.txt, when PINGLYMOTION_TESTS is on.
FIND_PACKAGE (Qt6 REQUIRED COMPONENTS Test)

ADD_EXECUTABLE (pinglymotion_bodymeasure_tests tst_bodymeasure.cpp)
TARGET_INCLUDE_DIRECTORIES (pinglymotion_bodymeasure_tests PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_BINARY_DIR}/src)
TARGET_COMPILE_DEFINITIONS (pinglymotion_bodymeasure_tests PRIVATE PINGLYMOTION_SHAPES="${CMAKE_SOURCE_DIR}/tests/data/shapes")
TARGET_LINK_LIBRARIES (pinglymotion_bodymeasure_tests pinglymotion_shared pinglymotion_core ${PINGLYMOTION_QT_LIBS} Qt6::Test)
IF (WIN32)
  TARGET_LINK_LIBRARIES (pinglymotion_bodymeasure_tests ws2_32)
ENDIF (WIN32)
ADD_TEST (NAME bodymeasure WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/bin COMMAND pinglymotion_bodymeasure_tests)
SET_TESTS_PROPERTIES (bodymeasure PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
