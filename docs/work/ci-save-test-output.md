Branch: ci/save-test-output
Status: active
Pull request: pending
Files:
- tools/ci/test_output.py
- tools/ci/rerun_failed_tests.py
- tests/test_test_output.py
- .github/workflows/build.yml

## What

Issue 580 follow-up 4: on Windows the output of a test that crashed or failed did not always reach
ctest, so the reason was lost. Every Windows test now runs through tools/ci/test_output.py (ctest's
test launcher), which keeps what it printed in build/test-output; the rerun script prints it and the
folder is uploaded when a test failed.
