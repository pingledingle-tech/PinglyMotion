#!/usr/bin/env bash
# One command after cloning, so every session starts the same way:
#   tools/setup_clone.sh
# - sets the commit author to the project's GitHub noreply identity
# - installs a pre-push hook that runs the fast checks (tools/prepush.py: privacy, old name,
#   CI rules, website tests, ...) on what is about to be pushed, in a few seconds
# - registers the line-by-line merge driver for the shared list files (.gitattributes,
#   tools/merge_lines.py), so updating a branch from main does not stop on them
# Run it from anywhere inside the clone.
set -euo pipefail

root="$(git rev-parse --show-toplevel)"
cd "$root"

git config user.name "pingledingle-tech"
git config user.email "351915610+pingledingle-tech@users.noreply.github.com"
git config merge.pinglylines.name "line-by-line merge of the shared list files"
git config merge.pinglylines.driver "python3 tools/merge_lines.py %O %A %B %P"

# git rev-parse finds the hooks folder also in a worktree, where .git is a file
hook="$(git rev-parse --path-format=absolute --git-path hooks)/pre-push"
cat > "$hook" <<'HOOK'
#!/usr/bin/env bash
# installed by tools/setup_clone.sh: stop a push that holds personal data or fails a fast check
# that the pull request checks would fail anyway (tools/prepush.py; git push --no-verify skips it)
root="$(git rev-parse --show-toplevel)"
zero="0000000000000000000000000000000000000000"
status=0
while read -r local_ref local_sha remote_ref remote_sha; do
  [ "$local_sha" = "$zero" ] && continue          # deleting a branch
  base="$remote_sha"
  if [ "$base" = "$zero" ]; then                  # a new branch: compare with main when we have it
    base="$(git merge-base origin/main "$local_sha" 2>/dev/null || true)"
  fi
  if [ -f "$root/tools/prepush.py" ]; then
    python3 "$root/tools/prepush.py" "$base" "$local_sha" || status=1
  else                                            # a branch from before tools/prepush.py (the hook is shared by worktrees)
    python3 "$root/tools/check_privacy.py" "$base" "$local_sha" || status=1
  fi
done
exit $status
HOOK
chmod +x "$hook"

echo "Author:  $(git config user.name) <$(git config user.email)>"
echo "Hook:    $hook"
echo "Merge:   shared list files merged line by line (update from main: python3 tools/merge_lines.py sync)"
