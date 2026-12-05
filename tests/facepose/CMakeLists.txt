# Tests of the ready-made face expressions (WP-27 part 1: src/facepose.*): the table (joints, limits,
# mirror images), strength and reading back, and what each expression does to the skin of the
# program's own Ruth2 and Max bodies. Added from tests/CMakeLists.txt when PINGLYMOTION_TESTS is on.
FIND_PACKAGE (Qt6 REQUIRED COMPONENTS Test)

ADD_EXECUTABLE (pinglymotion_facepose_tests tst_facepose.cpp)
TARGET_INCLUDE_DIRECTORIES (pinglymotion_facepose_tests PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_BINARY_DIR}/src)
TARGET_LINK_LIBRARIES (pinglymotion_facepose_tests pinglymotion_shared pinglymotion_core ${PINGLYMOTION_QT_LIBS} Qt6::Test)
IF (WIN32)
  TARGET_LINK_LIBRARIES (pinglymotion_facepose_tests ws2_32)
ENDIF (WIN32)
# run from bin/ so ./data is found, like the program itself
ADD_TEST (NAME facepose WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/bin COMMAND pinglymotion_facepose_tests)
SET_TESTS_PROPERTIES (facepose PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
