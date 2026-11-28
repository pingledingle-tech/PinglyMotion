# The check of signed updates (src/updateverify.*, WP-03): the Ed25519 signature over the
# update manifest, the SHA-256 and size of the downloaded file, and no downgrade.
# The test keys are made inside the test; no key is stored in the repository.
FIND_PACKAGE (Qt6 REQUIRED COMPONENTS Test)

ADD_EXECUTABLE (pinglymotion_updateverify_tests tst_updateverify.cpp)
TARGET_INCLUDE_DIRECTORIES (pinglymotion_updateverify_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
TARGET_LINK_LIBRARIES (pinglymotion_updateverify_tests pinglymotion_core ${PINGLYMOTION_QT_LIBS} Qt6::Test)
ADD_TEST (NAME updateverify COMMAND pinglymotion_updateverify_tests)
SET_TESTS_PROPERTIES (updateverify PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
