Branch: ci/dependabot-group-signoff
Status: active
Pull request: pending
Files:
- .github/dependabot.yml
- tools/check_privacy.py
- tests/test_check_privacy.py

## What

Issue 580 follow-up: Dependabot puts one more line in its commit messages, and its separate pull requests for parts of one tool broke the security scan. Dependabot now groups action updates into one pull request, and the privacy check accepts exactly one line, only in a commit made by Dependabot.
