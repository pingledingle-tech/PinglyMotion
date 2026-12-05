# Tests of living hands (src/handmotion.*): finger motion made from the arms for clips without
# finger data, as load_reference, Use this and the Hands tab's "Make the fingers move" give it.
# Added from tests/CMakeLists.txt when PINGLYMOTION_TESTS is on.
FIND_PACKAGE (Qt6 REQUIRED COMPONENTS Test)

ADD_EXECUTABLE (pinglymotion_handmotion_tests tst_handmotion.cpp)
TARGET_INCLUDE_DIRECTORIES (pinglymotion_handmotion_tests PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_BINARY_DIR}/src)
TARGET_COMPILE_DEFINITIONS (pinglymotion_handmotion_tests PRIVATE PINGLYMOTION_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
TARGET_LINK_LIBRARIES (pinglymotion_handmotion_tests pinglymotion_shared pinglymotion_core ${PINGLYMOTION_QT_LIBS} Qt6::Test)
IF (WIN32)
  TARGET_LINK_LIBRARIES (pinglymotion_handmotion_tests ws2_32)
ENDIF (WIN32)
ADD_TEST (NAME handmotion WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/bin COMMAND pinglymotion_handmotion_tests)
SET_TESTS_PROPERTIES (handmotion PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
