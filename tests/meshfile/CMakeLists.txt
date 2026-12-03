# Tests of the mesh file reader (src/meshfile.*, GltfImport::readMesh; WP-10 A1).
# It is added from the top CMakeLists.txt, when PINGLYMOTION_TESTS is on.
FIND_PACKAGE (Qt6 REQUIRED COMPONENTS Test)

ADD_EXECUTABLE (pinglymotion_meshfile_tests tst_meshfile.cpp)
TARGET_INCLUDE_DIRECTORIES (pinglymotion_meshfile_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
TARGET_COMPILE_DEFINITIONS (pinglymotion_meshfile_tests PRIVATE PINGLYMOTION_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
TARGET_LINK_LIBRARIES (pinglymotion_meshfile_tests pinglymotion_shared pinglymotion_core Qt6::Core Qt6::Gui Qt6::Test)
ADD_TEST (NAME meshfile COMMAND pinglymotion_meshfile_tests)
SET_TESTS_PROPERTIES (meshfile PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
