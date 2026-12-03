# Tests of meshes that bend with the skeleton (GltfImport::readRiggedMesh, src/wornmesh.*,
# src/wornmeshes.*, AvatarSkin::addMesh; WP-10 A2).
# It is added from the top CMakeLists.txt, when PINGLYMOTION_TESTS is on.
FIND_PACKAGE (Qt6 REQUIRED COMPONENTS Test)

ADD_EXECUTABLE (pinglymotion_wornmesh_tests tst_wornmesh.cpp)
TARGET_INCLUDE_DIRECTORIES (pinglymotion_wornmesh_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
TARGET_COMPILE_DEFINITIONS (pinglymotion_wornmesh_tests PRIVATE PINGLYMOTION_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
TARGET_LINK_LIBRARIES (pinglymotion_wornmesh_tests pinglymotion_shared pinglymotion_core Qt6::Core Qt6::Gui Qt6::Test)
ADD_TEST (NAME wornmesh COMMAND pinglymotion_wornmesh_tests)
SET_TESTS_PROPERTIES (wornmesh PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
