#!/usr/bin/env python3
"""Make many Kimodo motions in one run (optional helper, issue 18).

`kimodo_gen` loads the motion model and the text encoder again for every
sentence, which costs about a minute each. This script loads them once and
then makes one BVH file per line of a list, so a list of a thousand sentences
takes hours instead of days on a rented graphics card.

Run it where Kimodo is installed (for example a rented Linux machine, see the
owner's recipe), with the Hugging Face login already done:

    python3 kimodo_batch.py sentences.txt --out /workspace/ut

The list has one motion per line: an English sentence, then "|" and the
length in seconds (1 to 10, default 5). Empty lines and lines starting with
"#" are skipped. An optional first field "name|" sets the file name:

    A person waves with the right hand.|4
    wave_right|A person waves with the right hand.|4

Each motion is written as <out>/<number>_<name>.bvh (with --samples above 1,
<number>_<name>_00.bvh, _01.bvh, ...), in Kimodo's SOMA 77 skeleton with the
standard T-pose as rest pose (the same as `kimodo_gen --bvh
--bvh_standard_tpose`), which PinglyMotion opens with File > Import BVH from
another skeleton. A file that already exists is not made again, so the run
can be stopped and started again and goes on where it stopped. Every finished
motion is added to <out>/made.tsv (file, seconds, sentence), and a motion that
fails is written to <out>/failed.tsv and skipped.

Nothing of Kimodo is bundled here; this file only calls the installed
`kimodo` package (Apache-2.0) and uses the model Kimodo downloads itself.
Standard library plus what Kimodo itself installs.
"""

import argparse
import os
import re
import sys
import time

MODEL = "Kimodo-SOMA-RP-v1.2"
MIN_SECONDS = 1.0
MAX_SECONDS = 10.0
DEFAULT_SECONDS = 5.0


def safe_name(text, limit=50):
    """A short file-name part made of letters, digits and "_"."""
    name = re.sub(r"[^A-Za-z0-9]+", "_", text).strip("_").lower()
    return name[:limit].rstrip("_") or "motion"


def clean_sentence(text):
    """One sentence for Kimodo: no line breaks, inner full stops turned into
    commas (Kimodo's own command line would split there into several
    prompts), ending with a full stop."""
    text = " ".join(text.split())
    text = text.rstrip(". ")
    text = text.replace(".", ",")
    return text + "." if text else ""


def parse_line(line):
    """Return (name, sentence, seconds) for one list line, or None to skip it.
    Raises ValueError for a line that cannot be read."""
    line = line.strip()
    if not line or line.startswith("#"):
        return None
    parts = [p.strip() for p in line.split("|")]
    name = None
    seconds = DEFAULT_SECONDS
    if len(parts) == 1:
        text = parts[0]
    elif len(parts) == 2:
        text, sec = parts
        seconds = float(sec) if sec else DEFAULT_SECONDS
    elif len(parts) == 3:
        name, text, sec = parts
        seconds = float(sec) if sec else DEFAULT_SECONDS
    else:
        raise ValueError("more than three fields")
    text = clean_sentence(text)
    if not text:
        raise ValueError("no sentence")
    seconds = min(MAX_SECONDS, max(MIN_SECONDS, seconds))
    return (safe_name(name) if name else safe_name(text)), text, seconds


def read_list(path):
    """All motions of the list as (number, name, sentence, seconds); the
    number counts readable lines from 1, so names stay the same between runs."""
    items = []
    with open(path, encoding="utf-8") as f:
        for lineno, line in enumerate(f, 1):
            try:
                parsed = parse_line(line)
            except ValueError as error:
                print("Line %d skipped: %s" % (lineno, error), file=sys.stderr)
                continue
            if parsed:
                name, text, seconds = parsed
                items.append((len(items) + 1, name, text, seconds))
    return items


def output_paths(out, number, name, samples):
    stem = os.path.join(out, "%04d_%s" % (number, name))
    if samples == 1:
        return [stem + ".bvh"]
    return ["%s_%02d.bvh" % (stem, i) for i in range(samples)]


def format_time(seconds):
    seconds = int(seconds)
    return "%d h %02d min" % (seconds // 3600, (seconds % 3600) // 60)


def main(argv=None):
    parser = argparse.ArgumentParser(description="Make many Kimodo motions in one run.")
    parser.add_argument("list", help="text file: one 'sentence|seconds' per line")
    parser.add_argument("--out", default="ut", help="folder for the BVH files (default: ut)")
    parser.add_argument("--samples", type=int, default=1, help="variants per sentence (default: 1)")
    parser.add_argument("--seed", type=int, default=1, help="first seed; line N uses seed+N (default: 1)")
    parser.add_argument("--steps", type=int, default=100, help="diffusion steps (Kimodo default: 100)")
    parser.add_argument("--model", default=MODEL, help="Kimodo model (default: %s)" % MODEL)
    parser.add_argument("--dry-run", action="store_true", help="only read the list and print what would be made")
    args = parser.parse_args(argv)

    items = read_list(args.list)
    todo = [it for it in items
            if not all(os.path.exists(p) for p in output_paths(args.out, it[0], it[1], args.samples))]
    print("%d motions in the list, %d already made, %d to make." % (len(items), len(items) - len(todo), len(todo)))
    if args.dry_run or not todo:
        for number, name, text, seconds in todo[:10]:
            print("  %04d_%s  %gs  %s" % (number, name, seconds, text))
        return 0

    import torch  # only here, so --dry-run and the tests need no Kimodo
    from kimodo import load_model
    from kimodo.exports.bvh import save_motion_bvh
    from kimodo.skeleton import SOMASkeleton30, global_rots_to_local_rots
    from kimodo.tools import seed_everything

    os.makedirs(args.out, exist_ok=True)
    device = "cuda:0" if torch.cuda.is_available() else "cpu"
    print("Using device: %s" % device)
    model = load_model(args.model, device=device, default_family="Kimodo")
    skeleton = model.skeleton
    if isinstance(skeleton, SOMASkeleton30):
        skeleton = skeleton.somaskel77.to(device)
    if "somaskel" not in skeleton.name:
        print("This model has no SOMA skeleton; BVH needs a Kimodo-SOMA model.", file=sys.stderr)
        return 2

    started = time.time()
    done = 0
    for number, name, text, seconds in todo:
        paths = output_paths(args.out, number, name, args.samples)
        try:
            seed_everything(args.seed + number)
            output = model([text], [int(seconds * model.fps)], constraint_lst=[],
                           num_denoising_steps=args.steps, num_samples=args.samples,
                           multi_prompt=True, num_transition_frames=5,
                           post_processing=True, return_numpy=True)
            for i, path in enumerate(paths):
                joints_pos = torch.from_numpy(output["posed_joints"][i]).to(device)
                joints_rot = torch.from_numpy(output["global_rot_mats"][i]).to(device)
                local_rot_mats = global_rots_to_local_rots(joints_rot, skeleton)
                root_positions = joints_pos[:, skeleton.root_idx, :]
                save_motion_bvh(path + ".part", local_rot_mats, root_positions, skeleton=skeleton,
                                fps=model.fps, standard_tpose=True)
                os.replace(path + ".part", path)
                with open(os.path.join(args.out, "made.tsv"), "a", encoding="utf-8") as f:
                    f.write("%s\t%g\t%s\n" % (os.path.basename(path), seconds, text))
        except Exception as error:  # one bad line must not stop a run of hours
            print("FAILED %04d_%s: %s" % (number, name, error), file=sys.stderr)
            with open(os.path.join(args.out, "failed.tsv"), "a", encoding="utf-8") as f:
                f.write("%04d_%s\t%g\t%s\t%s\n" % (number, name, seconds, text, error))
            continue
        done += 1
        per = (time.time() - started) / done
        print("[%d/%d] %04d_%s done, about %s left" % (done, len(todo), number, name,
                                                         format_time(per * (len(todo) - done))), flush=True)
    print("Finished: %d made in %s. Files in %s" % (done, format_time(time.time() - started), args.out))
    return 0


if __name__ == "__main__":
    sys.exit(main())
