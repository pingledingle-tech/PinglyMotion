Branch: claude/project-thread-801jo5
Status: done
Pull request: pending
Files:
- tests/texttomotion/tst_texttomotion.cpp

## What

Audit 18 Dec, test quality: the text-to-motion test checked all 40 drafts in one test function.
Under the sanitizers that took about 195 of the 300 seconds Qt Test allows one function, and it
timed out twice in the `asan-ubsan` check (5 and 8 Dec). The drafts are now checked one sentence
per data row, and the choice of clips (two different variants per sentence, most of them combined)
in its own quick function. Same checks, nothing removed.
