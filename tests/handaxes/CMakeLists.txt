# Tests of the fingers in the hand's own words (WP-02 part C: src/handaxes.*): the calibration in
# the hand's axes (C1) and its table in docs/ASSISTANT_GUIDE.md, the hands set_hand makes (C2) and
# the hand numbers of describe_pose (C3). Added from tests/CMakeLists.txt when PINGLYMOTION_TESTS is on.
FIND_PACKAGE (Qt6 REQUIRED COMPONENTS Test)

ADD_EXECUTABLE (pinglymotion_handaxes_tests tst_handaxes.cpp)
TARGET_INCLUDE_DIRECTORIES (pinglymotion_handaxes_tests PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_BINARY_DIR}/src)
TARGET_COMPILE_DEFINITIONS (pinglymotion_handaxes_tests PRIVATE PINGLYMOTION_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
TARGET_LINK_LIBRARIES (pinglymotion_handaxes_tests pinglymotion_shared pinglymotion_core ${PINGLYMOTION_QT_LIBS} Qt6::Test)
IF (WIN32)
  TARGET_LINK_LIBRARIES (pinglymotion_handaxes_tests ws2_32)
ENDIF (WIN32)
ADD_TEST (NAME handaxes WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/bin COMMAND pinglymotion_handaxes_tests)
SET_TESTS_PROPERTIES (handaxes PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
