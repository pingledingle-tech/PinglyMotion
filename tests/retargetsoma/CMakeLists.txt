# Tests of the ready joint mapping for NVIDIA Kimodo's SOMA 77-joint skeleton
# (src/retarget.*, issue #18). The test file is written by tools/gen_soma77_bvh.py.
# It is added from the top CMakeLists.txt after tests/, when PINGLYMOTION_TESTS is on.
FIND_PACKAGE (Qt6 REQUIRED COMPONENTS Test)

ADD_EXECUTABLE (pinglymotion_retargetsoma_tests tst_retargetsoma.cpp)
TARGET_INCLUDE_DIRECTORIES (pinglymotion_retargetsoma_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
TARGET_COMPILE_DEFINITIONS (pinglymotion_retargetsoma_tests PRIVATE
  PINGLYMOTION_LEGACY_DATA="${CMAKE_SOURCE_DIR}/bin/data"
  PINGLYMOTION_SOMA_FIXTURE="${CMAKE_CURRENT_SOURCE_DIR}/soma77_kimodo.bvh")
TARGET_LINK_LIBRARIES (pinglymotion_retargetsoma_tests pinglymotion_shared pinglymotion_core Qt6::Core Qt6::Gui Qt6::Test)
ADD_TEST (NAME retargetsoma COMMAND pinglymotion_retargetsoma_tests)
SET_TESTS_PROPERTIES (retargetsoma PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

# The folder converter (tools/motion2sl_bvh.cpp): every BVH file of a folder,
# for example Kimodo's SOMA 77 output, to Second Life BVH files.
ADD_EXECUTABLE (motion2sl_bvh ${CMAKE_SOURCE_DIR}/tools/motion2sl_bvh.cpp)
TARGET_INCLUDE_DIRECTORIES (motion2sl_bvh PRIVATE ${CMAKE_SOURCE_DIR}/src)
TARGET_COMPILE_DEFINITIONS (motion2sl_bvh PRIVATE
  PINGLYMOTION_DEFAULT_SKELETON="${CMAKE_SOURCE_DIR}/bin/data/SLFemale.bvh"
  PINGLYMOTION_DEFAULT_LIMITS="${CMAKE_SOURCE_DIR}/bin/data/SL.lim")
TARGET_LINK_LIBRARIES (motion2sl_bvh pinglymotion_shared pinglymotion_core Qt6::Core Qt6::Gui)

ADD_EXECUTABLE (pinglymotion_motion2sl_tests tst_motion2sl.cpp)
TARGET_INCLUDE_DIRECTORIES (pinglymotion_motion2sl_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
TARGET_COMPILE_DEFINITIONS (pinglymotion_motion2sl_tests PRIVATE
  PINGLYMOTION_SOMA_FIXTURE="${CMAKE_CURRENT_SOURCE_DIR}/soma77_kimodo.bvh"
  PINGLYMOTION_MOTION2SL_BVH="$<TARGET_FILE:motion2sl_bvh>")
TARGET_LINK_LIBRARIES (pinglymotion_motion2sl_tests pinglymotion_core Qt6::Core Qt6::Gui Qt6::Test)
ADD_DEPENDENCIES (pinglymotion_motion2sl_tests motion2sl_bvh)
ADD_TEST (NAME motion2sl COMMAND pinglymotion_motion2sl_tests)
SET_TESTS_PROPERTIES (motion2sl PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
