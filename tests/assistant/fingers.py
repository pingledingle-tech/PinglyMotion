"""
The finger test set (WP-02 task D3): fixed sentences about hands, each with a reference solution
made with set_hand (and set_pose where set_hand has no word for it) and numeric expectations with
tolerances on the hand words of describe_pose (docs/CONTROL.md, "describe_pose" and "set_hand").

Measured before and after: run_reference.py checks that an untouched animation fails every case
(before) and that the reference solution, saved and opened again, passes (after), and prints the
measured bend per finger for both.

A case has
  id         short name, also the saved file (<id>.dingle)
  prompt     the sentence a user would type
  reference  the commands that solve it
  checks     lib.run_check checks; the finger ones have type "hand":
               hand            lHand or rHand
               frame           first, mid, last or a number (default last)
               bend            {finger: [low, high]}, 0 straight to 100 as Tight Grip
               spread          [low, high] in degrees
               spread_word     together, normal or spread
               nearest_preset  the name describe_pose gives
               min_similarity  0 to 100
               contacts        lines that must be in contacts
               no_contacts     lines that must not be
               points          {finger: word}, the direction from the wrist to the tip
                               (forward, back, in, out, up, down; docs/CONTROL.md)
               crossing        lines that must be in crossing; [] means none at all
Frame 1 is the reference pose; the hands are shaped on frame 31 of a one-second animation.
"""

FRAME = 31
FINGERS = ("thumb", "index", "middle", "ring", "pinky")


def start():
    return [("set_fps", {"fps": 30}), ("set_frame_count", {"frames": FRAME})]


def hand(side, **words):
    return ("set_hand", dict(words, hand=side, frame=FRAME))


def bends(low, high, *names):
    return {name: [low, high] for name in (names or FINGERS)}


def curled(*names):
    return bends(70, 100, *names)


def straight(*names):
    return bends(0, 15, *names)


def joined(*parts):
    out = {}
    for part in parts:
        out.update(part)
    return out


CASES = [
    {
        "id": "fist_right",
        "prompt": "Make a tight fist with the right hand.",
        "reference": start() + [hand("right", preset="Tight Grip")],
        "checks": [
            {"type": "hand", "hand": "rHand", "bend": bends(90, 100), "nearest_preset": "Tight Grip", "min_similarity": 90},
            {"type": "hand", "hand": "lHand", "bend": straight()},
        ],
    },
    {
        "id": "point_left",
        "prompt": "The left index finger points forward, the rest of the fingers are closed.",
        "reference": start() + [hand("left", bend={"thumb": 80, "index": 0, "middle": 90, "ring": 90, "pinky": 90})],
        "checks": [
            {"type": "hand", "hand": "lHand", "bend": joined(straight("index"), curled("middle", "ring", "pinky"))},
            {"type": "hand", "hand": "rHand", "bend": straight()},
        ],
    },
    {
        "id": "flat_together_both",
        "prompt": "Both hands flat and open, fingers pressed together.",
        "reference": start() + [hand("both", bend=0, spread=-12)],
        "checks": [
            {"type": "hand", "hand": "lHand", "bend": straight("index", "middle", "ring", "pinky"), "spread": [-15, -6], "spread_word": "together"},
            {"type": "hand", "hand": "rHand", "bend": straight("index", "middle", "ring", "pinky"), "spread": [-15, -6], "spread_word": "together"},
        ],
    },
    {
        "id": "spread_right",
        "prompt": "Spread the fingers of the right hand as wide as they go, all straight.",
        "reference": start() + [hand("right", bend=0, spread=22)],
        "checks": [
            {"type": "hand", "hand": "rHand", "bend": straight("index", "middle", "ring", "pinky"), "spread": [15, 25], "spread_word": "spread"},
        ],
    },
    {
        "id": "thumbs_up_right",
        "prompt": "Thumbs up with the right hand.",
        "reference": start() + [hand("right", preset="Thumbs Up")],
        "checks": [
            {"type": "hand", "hand": "rHand", "bend": curled("index", "middle", "ring", "pinky"), "nearest_preset": "Thumbs Up", "min_similarity": 90},
        ],
    },
    {
        "id": "okay_left",
        "prompt": "Make the okay sign with the left hand: thumb and index finger form a ring.",
        "reference": start() + [hand("left", preset="Okay")],
        "checks": [
            {"type": "hand", "hand": "lHand", "nearest_preset": "Okay", "min_similarity": 90, "contacts": ["thumb tip touches index tip"]},
        ],
    },
    {
        "id": "horns_right",
        "prompt": "Rock-on horns with the right hand: index and little finger up, the middle two closed.",
        "reference": start() + [hand("right", preset="Horns")],
        "checks": [
            {"type": "hand", "hand": "rHand", "bend": joined(straight("index", "pinky"), curled("middle", "ring")), "nearest_preset": "Horns"},
        ],
    },
    {
        "id": "victory_right",
        "prompt": "Victory sign with the right hand: index and middle finger straight and apart, the rest closed.",
        "reference": start() + [hand("right", bend={"index": 0, "middle": 0, "ring": 90, "pinky": 90}, thumb="across", spread=18)],
        "checks": [
            {"type": "hand", "hand": "rHand", "bend": joined(straight("index", "middle"), curled("ring", "pinky")), "spread": [10, 25]},
        ],
    },
    {
        "id": "cup_right",
        "prompt": "The right hand holds a cup: fingers half bent around it, the thumb on the other side.",
        "reference": start() + [hand("right", bend=45, thumb="close")],
        "checks": [
            {"type": "hand", "hand": "rHand", "bend": bends(30, 60, "index", "middle", "ring", "pinky"), "no_contacts": ["index tip on the palm", "middle tip on the palm"]},
        ],
    },
    {
        "id": "relaxed_both",
        "prompt": "Both hands relaxed, fingers a little curled, as when standing.",
        "reference": start() + [hand("both", preset="Relaxed")],
        "checks": [
            {"type": "hand", "hand": "lHand", "nearest_preset": "Relaxed", "min_similarity": 90, "bend": bends(5, 60, "index", "middle", "ring", "pinky")},
            {"type": "hand", "hand": "rHand", "nearest_preset": "Relaxed", "min_similarity": 90, "bend": bends(5, 60, "index", "middle", "ring", "pinky")},
        ],
    },
    {
        "id": "claw_left",
        "prompt": "Left hand like a claw: fingers spread and bent about halfway.",
        "reference": start() + [hand("left", bend=55, spread=18)],
        "checks": [
            {"type": "hand", "hand": "lHand", "bend": bends(40, 70, "index", "middle", "ring", "pinky"), "spread": [10, 25], "spread_word": "spread"},
        ],
    },
    {
        "id": "three_fingers_right",
        "prompt": "Show three fingers with the right hand: index, middle and ring straight, the little finger closed.",
        "reference": start() + [hand("right", bend={"index": 0, "middle": 0, "ring": 0, "pinky": 95}, thumb="across", spread=5)],
        "checks": [
            {"type": "hand", "hand": "rHand", "bend": joined(straight("index", "middle", "ring"), curled("pinky"))},
        ],
    },
    {
        "id": "pinky_left",
        "prompt": "Only the left little finger is straight, the others closed.",
        "reference": start() + [hand("left", bend={"thumb": 80, "index": 95, "middle": 95, "ring": 90, "pinky": 0})],
        "checks": [
            {"type": "hand", "hand": "lHand", "bend": joined(straight("pinky"), curled("index", "middle", "ring"))},
        ],
    },
    {
        "id": "half_right",
        "prompt": "Bend all the fingers of the right hand halfway.",
        "reference": start() + [hand("right", bend=50)],
        "checks": [
            {"type": "hand", "hand": "rHand", "bend": bends(40, 60)},
        ],
    },
    {
        "id": "thumb_out_left",
        "prompt": "Left hand open and flat, the thumb straight out to the side.",
        "reference": start() + [hand("left", bend=0, thumb="out")],
        "checks": [
            # arms out to the side, so the thumb side is forward
            {"type": "hand", "hand": "lHand", "bend": straight("index", "middle", "ring", "pinky"), "points": {"thumb": "forward"},
             "no_contacts": ["thumb tip touches index tip"]},
        ],
    },
    {
        "id": "grip_both",
        "prompt": "Both hands in a firm grip, as if holding a rope.",
        "reference": start() + [hand("both", preset="Grip")],
        "checks": [
            {"type": "hand", "hand": "lHand", "nearest_preset": "Grip", "min_similarity": 90},
            {"type": "hand", "hand": "rHand", "nearest_preset": "Grip", "min_similarity": 90},
        ],
    },
    {
        "id": "point_both",
        "prompt": "Both hands point with the index finger, mirrored, the rest closed.",
        "reference": start() + [hand("both", preset="Pointing")],
        "checks": [
            {"type": "hand", "hand": "lHand", "nearest_preset": "Pointing", "bend": joined(straight("index"), curled("middle", "ring", "pinky"))},
            {"type": "hand", "hand": "rHand", "nearest_preset": "Pointing", "bend": joined(straight("index"), curled("middle", "ring", "pinky"))},
            {"type": "hands_mirrored", "within": 2},
        ],
    },
    {
        "id": "salute_right",
        "prompt": "The two-finger salute with the right hand.",
        "reference": start() + [hand("right", preset="Two Finger Salute")],
        "checks": [
            {"type": "hand", "hand": "rHand", "nearest_preset": "Two Finger Salute", "min_similarity": 90, "bend": straight("index", "middle")},
        ],
    },
    {
        # set_hand has no word for crossing, so the base joints are set as in the "Hand axes" table:
        # on the right hand +Y spreads to the thumb side
        "id": "fingers_crossed_right",
        "prompt": "Cross the fingers for luck on the right hand: the middle finger over the index finger.",
        "reference": start() + [("set_pose", {"frame": FRAME, "joints": {"mHandMiddle1Right": [0, 22, 0], "mHandIndex1Right": [0, -22, 0]}})],
        "checks": [
            {"type": "hand", "hand": "rHand", "crossing": ["index crosses middle"], "bend": straight("index", "middle")},
            {"type": "hand", "hand": "lHand", "crossing": []},
        ],
    },
]
