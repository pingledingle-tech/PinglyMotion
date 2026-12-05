# Tests of joints on and off for the live link to Aurora (src/aurorajoints.*, WP-21): what goes to
# Aurora leaves the chosen joints out (the "pose" message) or keeps them still (the pose BVH and the
# whole animation of "anim"), and "Only this limb" names the joint and the joints below it.
# It is added from tests/CMakeLists.txt, when PINGLYMOTION_TESTS is on.
FIND_PACKAGE (Qt6 REQUIRED COMPONENTS Test)

ADD_EXECUTABLE (pinglymotion_aurorajoints_tests tst_aurorajoints.cpp)
TARGET_INCLUDE_DIRECTORIES (pinglymotion_aurorajoints_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
TARGET_LINK_LIBRARIES (pinglymotion_aurorajoints_tests pinglymotion_shared pinglymotion_core ${PINGLYMOTION_QT_LIBS} Qt6::Test)
ADD_TEST (NAME aurorajoints WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/bin COMMAND pinglymotion_aurorajoints_tests)
SET_TESTS_PROPERTIES (aurorajoints PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
