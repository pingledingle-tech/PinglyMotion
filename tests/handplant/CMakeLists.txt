# Tests of hands on the floor for a crawl (src/handplant.*): a crawl made in the
# test from the program's own skeleton (bin/data/SLFemale.bvh), no motion from
# any model or library. It is added from CMakeLists.txt.
FIND_PACKAGE (Qt6 REQUIRED COMPONENTS Test)

ADD_EXECUTABLE (pinglymotion_handplant_tests tst_handplant.cpp)
TARGET_INCLUDE_DIRECTORIES (pinglymotion_handplant_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
TARGET_COMPILE_DEFINITIONS (pinglymotion_handplant_tests PRIVATE
  PINGLYMOTION_LEGACY_DATA="${CMAKE_SOURCE_DIR}/bin/data")
TARGET_LINK_LIBRARIES (pinglymotion_handplant_tests pinglymotion_shared pinglymotion_core Qt6::Core Qt6::Gui Qt6::Test)
ADD_TEST (NAME handplant COMMAND pinglymotion_handplant_tests)
SET_TESTS_PROPERTIES (handplant PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
