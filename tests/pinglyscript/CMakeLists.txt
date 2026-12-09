# The command-line tool pinglyscript (docs/SCRIPT_CLI.md): tests/test_pinglyscript.py runs check, run (with the
# test files here), rlv and scenario and compares the exact lines and exit codes. pinglyscript_annotate runs the GitHub
# annotation helper (tools/ci/pinglyscript_annotate.py) on copies of the same files. Skipped without Python 3.
FIND_PACKAGE (Python3 COMPONENTS Interpreter QUIET)
IF (Python3_Interpreter_FOUND)
  ADD_TEST (NAME pinglyscript COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tests/test_pinglyscript.py $<TARGET_FILE:pinglyscript>)
  # WP-20: SLua scripts (.luau) checked and run; it says so and passes when the build has no SLua engine
  ADD_TEST (NAME pinglyscript_slua COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tests/test_pinglyscript_slua.py $<TARGET_FILE:pinglyscript>)
  # the Test Center core: pinglyscript suite on the folders in tests/pinglysuite/ and rlv-tools-template/ (WP-08 item 30)
  ADD_TEST (NAME pinglyscript_suite COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tests/test_pinglyscript_suite.py $<TARGET_FILE:pinglyscript>)
  # the AI agent kit in tools/agent/: the MCP server without a window, the test file schemas, codes.json, the Windows installer (WP-08 item 32)
  ADD_TEST (NAME pinglyscript_mcp COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tests/test_pinglyscript_mcp.py $<TARGET_FILE:pinglyscript>)
  ADD_TEST (NAME pinglyscript_annotate COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tests/test_pinglyscript_annotate.py $<TARGET_FILE:pinglyscript>)
  # the LSL questions for Second Life and their comparison with the sandbox (WP-08, part 5)
  ADD_TEST (NAME lslref COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tests/test_lslref.py $<TARGET_FILE:pinglyscript>)
  # measurements taken from the rezless project, run in the sandbox (WP-08, part 5)
  ADD_TEST (NAME rezlesscases COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tests/test_rezlesscases.py $<TARGET_FILE:pinglyscript>)
  # the VS Code tasks in docs/vscode/tasks.json and their problem matcher (docs/VSCODE.md)
  ADD_TEST (NAME vscode_tasks COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tests/test_vscode_tasks.py $<TARGET_FILE:pinglyscript>)
  # the LSL templates for pose balls and furniture in examples/sit/ (WP-17)
  ADD_TEST (NAME sit_templates COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tests/test_sit_templates.py $<TARGET_FILE:pinglyscript>)
  # the LSL template for Animesh objects in examples/animesh/ (WP-32)
  ADD_TEST (NAME animesh_template COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tests/test_animesh_template.py $<TARGET_FILE:pinglyscript>)
ENDIF ()
