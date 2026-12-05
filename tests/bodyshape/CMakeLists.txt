# Tests of the body shape on the figure (WP-26: src/bodyshape.*, AvatarSkin::setBodyShape).
# It is added from tests/CMakeLists.txt, when PINGLYMOTION_TESTS is on.
FIND_PACKAGE (Qt6 REQUIRED COMPONENTS Test)

ADD_EXECUTABLE (pinglymotion_bodyshape_tests tst_bodyshape.cpp)
TARGET_INCLUDE_DIRECTORIES (pinglymotion_bodyshape_tests PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_BINARY_DIR}/src)
TARGET_COMPILE_DEFINITIONS (pinglymotion_bodyshape_tests PRIVATE PINGLYMOTION_SHAPES="${CMAKE_SOURCE_DIR}/tests/data/shapes")
TARGET_LINK_LIBRARIES (pinglymotion_bodyshape_tests pinglymotion_shared pinglymotion_core ${PINGLYMOTION_QT_LIBS} Qt6::Test)
IF (WIN32)
  TARGET_LINK_LIBRARIES (pinglymotion_bodyshape_tests ws2_32)
ENDIF (WIN32)
ADD_TEST (NAME bodyshape WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/bin COMMAND pinglymotion_bodyshape_tests)
SET_TESTS_PROPERTIES (bodyshape PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
