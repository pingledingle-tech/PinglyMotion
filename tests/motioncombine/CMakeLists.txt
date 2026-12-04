# Tests of putting two motions together by body part (src/motioncombine.*,
# text to motion part 1): which joints a part has, the length, repeat and hold,
# start poses, rotation orders and the clean-up steps. The clips are made in
# memory from the program's Second Life skeleton (bin/data/SLFemale.bvh), and
# two CC0 Mesh2Motion clips of the library are combined into "sits and waves".
# It is added from tests/CMakeLists.txt.
FIND_PACKAGE (Qt6 REQUIRED COMPONENTS Test)

ADD_EXECUTABLE (pinglymotion_motioncombine_tests tst_motioncombine.cpp)
TARGET_INCLUDE_DIRECTORIES (pinglymotion_motioncombine_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
TARGET_COMPILE_DEFINITIONS (pinglymotion_motioncombine_tests PRIVATE
  PINGLYMOTION_LEGACY_DATA="${CMAKE_SOURCE_DIR}/bin/data"
  PINGLYMOTION_LIBRARY="${CMAKE_SOURCE_DIR}/library")
TARGET_LINK_LIBRARIES (pinglymotion_motioncombine_tests pinglymotion_shared pinglymotion_core Qt6::Core Qt6::Gui Qt6::Test)
ADD_TEST (NAME motioncombine COMMAND pinglymotion_motioncombine_tests)
SET_TESTS_PROPERTIES (motioncombine PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
