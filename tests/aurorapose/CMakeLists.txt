# Tests of a pose taken back from Aurora (src/aurorapose.*, WP-13: Edit > Take the pose from Aurora).
# It is added from tests/CMakeLists.txt, when PINGLYMOTION_TESTS is on.
FIND_PACKAGE (Qt6 REQUIRED COMPONENTS Test)

ADD_EXECUTABLE (pinglymotion_aurorapose_tests tst_aurorapose.cpp)
TARGET_INCLUDE_DIRECTORIES (pinglymotion_aurorapose_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
TARGET_LINK_LIBRARIES (pinglymotion_aurorapose_tests pinglymotion_shared pinglymotion_core ${PINGLYMOTION_QT_LIBS} Qt6::Test)
ADD_TEST (NAME aurorapose WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/bin COMMAND pinglymotion_aurorapose_tests)
SET_TESTS_PROPERTIES (aurorapose PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
