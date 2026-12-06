# Tests of putting the body on the floor (src/floorfit.*): small clips made in
# the test from the program's own skeleton (bin/data/SLFemale.bvh), no motion
# from any model or library. It is added from tests/CMakeLists.txt.
FIND_PACKAGE (Qt6 REQUIRED COMPONENTS Test)

ADD_EXECUTABLE (pinglymotion_floorfit_tests tst_floorfit.cpp)
TARGET_INCLUDE_DIRECTORIES (pinglymotion_floorfit_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
TARGET_COMPILE_DEFINITIONS (pinglymotion_floorfit_tests PRIVATE
  PINGLYMOTION_LEGACY_DATA="${CMAKE_SOURCE_DIR}/bin/data")
TARGET_LINK_LIBRARIES (pinglymotion_floorfit_tests pinglymotion_shared pinglymotion_core Qt6::Core Qt6::Gui Qt6::Test)
ADD_TEST (NAME floorfit COMMAND pinglymotion_floorfit_tests)
SET_TESTS_PROPERTIES (floorfit PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
