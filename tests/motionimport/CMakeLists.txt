# Tests of the import of motion made by another program (src/motionimport.*,
# WP-02 task F1, issue #18): parse, retarget and clean up in one call. The test
# files are the generated fixtures of tests/retargetsmpl and tests/retargetsoma
# (tools/gen_smpl22_bvh.py, tools/gen_soma77_bvh.py: our own data), changed in
# memory by the test. It is added from tests/CMakeLists.txt.
FIND_PACKAGE (Qt6 REQUIRED COMPONENTS Test)

ADD_EXECUTABLE (pinglymotion_motionimport_tests tst_motionimport.cpp)
TARGET_INCLUDE_DIRECTORIES (pinglymotion_motionimport_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
TARGET_COMPILE_DEFINITIONS (pinglymotion_motionimport_tests PRIVATE
  PINGLYMOTION_LEGACY_DATA="${CMAKE_SOURCE_DIR}/bin/data"
  PINGLYMOTION_TEST_SOURCE="${CMAKE_SOURCE_DIR}/tests")
TARGET_LINK_LIBRARIES (pinglymotion_motionimport_tests pinglymotion_shared pinglymotion_core Qt6::Core Qt6::Gui Qt6::Test)
ADD_TEST (NAME motionimport COMMAND pinglymotion_motionimport_tests)
SET_TESTS_PROPERTIES (motionimport PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
