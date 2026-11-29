"""
The library test (WP-02 task D2): the assistant's working method of docs/ASSISTANT_GUIDE.md,
section 4c, run on a clip from the reference library, with the program doing every measurement.

  1. find_reference finds a looping walk; load_reference opens it with its licence and credit.
  2. The original is saved, and measure_clearance measures it on every frame: the passing frames,
     the knees at the passing and the support foot (found by the program, not guessed).
  3. Goal "more room between the knees at the first passing", guard "the support foot as calm as
     before". Two variants, one change each: the swing leg's thigh 6 degrees out, and 6 degrees in.
  4. compare (every frame, every joint, the hip position) proves each variant changed exactly that
     one joint on that one frame and that nothing on the support leg moved; measure_clearance
     measures the goal and the guard again on every frame.
  5. The variant that makes the goal worse is dropped; the other keeps the guard and is accepted.

Run by run_reference.py (CI); alone: tests/assistant/library_test.py path/to/PinglyMotion
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import lib  # noqa: E402

CLIP = "m2m-walk-relaxed"
KNEES = ["L_LOWER_LEG", "R_LOWER_LEG"]
STEP = 6            # degrees, the one change of each variant
GOAL_CM = 1.0       # the knees must get at least this much more room to count as better
GUARD_CM = 0.2      # the support foot may move this much more sideways and still be "as calm"
SIDE_JOINTS = {"left": ("lThigh", "lShin", "lFoot", "mHipLeft", "mKneeLeft", "mAnkleLeft", "mFootLeft", "mToeLeft"),
               "right": ("rThigh", "rShin", "rFoot", "mHipRight", "mKneeRight", "mAnkleRight", "mFootRight", "mToeRight")}


def walk_numbers(app):
    """measure_clearance on the open animation: the whole answer and the walk part."""
    answer = app.ask("measure_clearance", pairs=[KNEES])
    return answer, answer.get("walk")


def support_step(walk, frame):
    """The step (foot on the floor) that covers the frame: the support foot at the passing."""
    for step in walk["steps"]:
        if step["from"] <= frame <= step["to"]:
            return step
    return None


def make_variant(app, original, frame, thigh, change, name):
    """Open the original, turn the thigh's Z by `change` degrees on one frame, save as name."""
    app.ask("open_file", path=original)
    angles = app.ask("get_pose", frame=frame, all=True)["joints"][thigh]
    answer = app.ask("set_pose", frame=frame, joints={thigh: [angles[0], angles[1], angles[2] + change]})
    if answer.get("clamped"):
        raise AssertionError("set_pose was cut back: %s" % answer["clamped"])
    app.ask("save_file", path=name)


def check_variant(app, name, original, frame, thigh, side, base_walk, frames):
    """Returns (problems, row): what the program says is wrong with the variant beyond the one
    change, and its numbers for the table."""
    problems = []
    app.ask("open_file", path=name)
    compared = app.ask("compare", base=original)
    if compared["from"] != 1 or compared["to"] != frames:
        problems.append("compare covers frames %s to %s, not all %d" % (compared["from"], compared["to"], frames))
    turned = [(t["joint"], t["frames"]) for t in compared["turned"]]
    if turned != [(thigh, [frame, frame])]:
        problems.append("compare: more than the one change was made: %s" % turned)
    if compared["changed_frames"] != [[frame, frame]]:
        problems.append("compare: frames %s changed, wanted only %d" % (compared["changed_frames"], frame))
    if compared["hip_position"]["changed"]:
        problems.append("compare: the hip position changed")
    support = "left" if side == "right" else "right"
    moved_support = [m["joint"] for m in compared["moved"] if m["joint"] in SIDE_JOINTS[support]]
    if moved_support:
        problems.append("compare: the support leg moved: %s" % moved_support)

    answer, walk = walk_numbers(app)
    if answer["from"] != 2 or answer["to"] != frames:
        problems.append("measure_clearance covers frames %s to %s, not 2 to %d" % (answer["from"], answer["to"], frames))
    if not walk:
        return problems + ["measure_clearance no longer finds a walk"], None
    gap = walk["knees_at_passing"][0]["blue_gap_cm"]
    step = support_step(walk, frame)
    base_step = support_step(base_walk, frame)
    if step is None or base_step is None or step["foot"] != base_step["foot"]:
        return problems + ["the support foot at frame %d is no longer the same" % frame], None
    row = {"name": name, "knee_gap_cm": gap, "support_sideways_cm": step["sideways_cm"],
           "other_passing_cm": walk["knees_at_passing"][1]["blue_gap_cm"]}
    return problems, row


def run(app, report):
    """report(name, problems, skips) as in run_reference.py."""
    for needed in ("find_reference", "load_reference", "compare", "measure_clearance"):
        if needed not in app.commands:
            report("library test", [], ["command %s is not in this build" % needed])
            return

    # 1. find and open
    app.reset()
    hits = [hit["id"] for hit in app.ask("find_reference", text="walk", tags=["loop"])["hits"]]
    loaded = app.run("load_reference", id=CLIP)
    problems = []
    if CLIP not in hits:
        problems.append("find_reference does not list %s (hits: %s)" % (CLIP, hits))
    if not loaded.get("ok"):
        report("library test: finds and opens a walk", problems + ["load_reference failed: %s" % loaded.get("error")], [])
        return
    reference = loaded.get("reference", {})
    if not reference.get("credit") or not reference.get("licence"):
        problems.append("load_reference gave no credit or licence")
    report("library test: finds and opens a walk with its credit", problems, [])

    # 2. save the original and measure it on every frame
    original = "library_walk_original.dingle"
    app.ask("save_file", path=original)
    frames = app.ask("state")["frames"]
    answer, base_walk = walk_numbers(app)
    problems = []
    if answer["from"] != 2 or answer["to"] != frames:
        problems.append("measure_clearance covers frames %s to %s, not 2 to %d" % (answer["from"], answer["to"], frames))
    if not base_walk or len(base_walk["passing_frames"]) < 2:
        report("library test: the program finds the passing and the steps", problems + ["no walk found: %s" % base_walk], [])
        return
    passing = base_walk["passing_frames"][0]
    frame = int(round(passing))
    base_step = support_step(base_walk, frame)
    if base_step is None:
        problems.append("no foot is on the floor at the passing frame %d" % frame)
    report("library test: the program finds the passing (%s) and the support foot" % passing, problems, [])
    if problems:
        return

    # 3. two variants, one change each: the swing leg's thigh out and in (lThigh Z+ and rThigh Z-
    # are "out to the side" in the calibration table)
    side = "right" if base_step["foot"] == "left" else "left"
    thigh = "rThigh" if side == "right" else "lThigh"
    out = -STEP if side == "right" else STEP
    base_row = {"name": "original", "knee_gap_cm": base_walk["knees_at_passing"][0]["blue_gap_cm"],
                "support_sideways_cm": base_step["sideways_cm"],
                "other_passing_cm": base_walk["knees_at_passing"][1]["blue_gap_cm"]}
    rows = [base_row]
    accepted = []
    for label, change in (("swing thigh out", out), ("swing thigh in", -out)):
        name = "library_walk_%s.dingle" % label.replace(" ", "_")
        make_variant(app, original, frame, thigh, change, name)
        problems, row = check_variant(app, name, original, frame, thigh, side, base_walk, frames)
        report("library test: variant '%s' changes one joint on one frame, and the program checks every frame" % label, problems, [])
        if row is None:
            return
        row["name"] = label
        rows.append(row)
        better = row["knee_gap_cm"] >= base_row["knee_gap_cm"] + GOAL_CM
        calm = row["support_sideways_cm"] <= base_row["support_sideways_cm"] + GUARD_CM
        same_elsewhere = abs(row["other_passing_cm"] - base_row["other_passing_cm"]) < 0.05
        if better and calm and same_elsewhere:
            accepted.append(label)

    print("        %-16s %14s %20s %16s" % ("", "knees at %s" % passing, "support foot sideways", "other passing"))
    for row in rows:
        print("        %-16s %11.1f cm %17.1f cm %13.1f cm" % (row["name"], row["knee_gap_cm"], row["support_sideways_cm"], row["other_passing_cm"]))

    # 5. the method keeps the variant that reaches the goal within the guard and drops the other
    report("library test: the thigh out gives the knees more room and keeps the support foot calm; the thigh in is dropped",
           [] if accepted == ["swing thigh out"] else ["accepted %s, wanted only 'swing thigh out'" % accepted], [])

    app.ask("open_file", path="library_walk_swing_thigh_out.dingle")
    errors = lib.find_errors(app.ask("check_animation"))
    report("library test: the accepted variant has no errors for Second Life", ["check_animation: %s" % errors] if errors else [], [])


def main():
    import recipes
    recipes.library_environment()
    app = lib.App(sys.argv[1])
    failed = []

    def report(name, problems, skips):
        print(("OK    " if not problems else "FAIL  ") + name)
        for line in problems:
            print("        " + line)
        for line in skips:
            print("        skipped " + line)
        if problems:
            failed.append(name)

    try:
        run(app, report)
    finally:
        app.close()
    print("ALL OK" if not failed else "FAILED: " + ", ".join(failed))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
