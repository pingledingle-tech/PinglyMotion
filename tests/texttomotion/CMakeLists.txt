# Text to motion, part 3: the recipe of docs/ASSISTANT_GUIDE.md run on the fixed set of 20 sentences
# (tests/motionsearch/sentences.json): search (src/motionsearch.*), combine or load (src/motioncombine.*),
# then check_animation (src/animcheck.*) on two variants of every draft. Runs from bin/ like the control
# tests, so the program's data folder is found. It is added from tests/CMakeLists.txt.
FIND_PACKAGE (Qt6 REQUIRED COMPONENTS Test)

ADD_EXECUTABLE (pinglymotion_texttomotion_tests tst_texttomotion.cpp)
TARGET_INCLUDE_DIRECTORIES (pinglymotion_texttomotion_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
TARGET_COMPILE_DEFINITIONS (pinglymotion_texttomotion_tests PRIVATE
  PINGLYMOTION_LIBRARY="${CMAKE_SOURCE_DIR}/library"
  PINGLYMOTION_TEST_SOURCE="${CMAKE_SOURCE_DIR}/tests")
TARGET_LINK_LIBRARIES (pinglymotion_texttomotion_tests pinglymotion_shared pinglymotion_core ${PINGLYMOTION_QT_LIBS} Qt6::Test)
ADD_TEST (NAME texttomotion WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/bin COMMAND pinglymotion_texttomotion_tests)
SET_TESTS_PROPERTIES (texttomotion PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
