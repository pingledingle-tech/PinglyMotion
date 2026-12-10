ID: WP-30
Title: Shared Pose Library (poses from users, CC0)
Status: parked
Owner-approved: yes
Priority: 30
Reason: Parked by the project owner on 10 Dec 2026 01:36 Oslo: part 2 (the sharing form, pull request 846, a draft) is set aside, so parts 3 and 4 stay parked too; part 1 is merged. Do not start parts 2 to 4 unless the owner asks. Issue #20. The project owner started it on 5 Dec 2026 10:12 Oslo («Start 1, 2, 3, 4, 5»; item 5 was Animesh posing, video to animation and the shared pose library). Gain: Second Life animators can give a pose to everyone, and every user gets more ready-made poses to start from, on the library page and in the program, without paying or asking for permission. Chosen first of the three because the library page (WP-18) and the clip format already exist, so a small part gives value soon. Part 1 (the checker) is merged; parts 2 to 4 are parked (draft pull request 846 stays open as a record).

## Tasks

- [x] 1. The checker `tools/site/pose_submission.py`: reads a shared pose (a BVH file and the text from the sharing form), and says OK, NEEDS A LOOK or REFUSED, with plain reasons. It checks that Second Life's uploader would load the file (the rules of `tools/check_sl_bvh.py`), the size and length limits, that the CC0 box is ticked, that the name, text and tags are short and from the tag list, that the text holds no email address, web link or account name, and no text that tries to give an AI instructions, and that the pose is not already in the library. It prints the library entry the pose would get (source `community`), and never changes `library/index.json` by itself. Tests: `tests/test_site_pose_submission.py`.
- [ ] 2. The sharing form `.github/ISSUE_TEMPLATE/share_a_pose.yml` and a short guide `docs/POSE_SHARING.md` (how to share, what CC0 means, that everything in an issue is public). Visitor-facing text: the pull request stays a draft until the project owner has read it.
- [ ] 3. Accepted poses go into `library/community/` with source `community` (CC0 1.0) in `library/index.json`, and the library page (`tools/site/build_library.py`) allows that source. Every pose is added by hand after the project owner has read it; nothing is added automatically.
- [ ] 4. The program's library panel shows the community poses with the contributor's chosen credit line, and the text cards for text-to-motion include them.

## Estimate

4 or 5 small pull requests, about 6 to 8 hours of work. Standard model; part 2 needs the owner to read the form text.

## Risks

- **Hidden instructions to an AI (prompt injection):** pose names and texts end up in files that assistants read. The checker flags suspicious text, but the project owner reads every pose before it is added; nothing goes in unread.
- **Stolen poses:** someone could share a pose that is not theirs. The form asks the contributor to confirm the pose is their own work and given as CC0; a pose that looks copied from a sold product is refused.
- **Personal data:** an issue on GitHub is public. The form says so, asks for no account names or emails, and the checker flags them.
- **Few contributions:** the gain depends on people sharing. Spreading the word in Second Life groups is the owner's choice, not part of this package.

## Not built

- No upload to a server of ours: sharing goes through a public GitHub issue that the contributor writes.
- No automatic adding: a bot never puts a shared pose in the library.
- No poses under other licences than CC0, and no clips made with text-to-motion tools or from private training data.
