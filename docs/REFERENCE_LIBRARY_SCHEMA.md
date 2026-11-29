# Reference library index: format (issue 19)

The reference library has two parts, read together by the control commands `find_reference` and `load_reference` (and later by a browser panel):

1. **Bundled:** `library/index.json` and its clips, in the repository. In the Windows zip the folder is `library/` next to the program (not inside `examples/`, so the smoke run does not open every clip).
2. **Downloaded:** a folder on the user's machine, filled by `tools/fetch_reference.py` (the full sets, unchanged) and `tools/convert_reference.py` (the same clips on the Second Life skeleton), with its own `downloaded_index.json`. See "The download folder" below.

Plan: `docs/REFERENCE_LIBRARY_PLAN.md`. `tools/build_reference_index.py` made the bundled files and the index; `tests/test_reference_library.py` checks them.

## Top level

| Field | Meaning |
|---|---|
| `schema_version` | `1` |
| `tag_vocabulary` | The only words a clip may use as tags (lowercase). A tag outside this list fails the test: tags are text that assistants read, so new words are reviewed by the project owner. |
| `sources` | Object: source id to `{name, url, licence, credit, about_name, origin}`. `about_name` must appear in the Help > About credits text (`src/aboutcredits.cpp`). |
| `clips` | List of clip entries. |

## Clip entry

All fields are required unless marked.

| Field | Meaning |
|---|---|
| `id` | Unique, lowercase letters, digits and `-`. Pattern `<source prefix>-<name>`. |
| `name` | Short title, at most 60 characters. |
| `description` | One plain sentence, at most 140 characters. |
| `tags` | 1 to 8 words from `tag_vocabulary`. |
| `source` | A key of `sources`. |
| `licence` | Licence text for this clip (copied from the source; never empty). |
| `credit` | Credit line to show with the clip (never empty). |
| `origin` | Where the clip comes from (trial, file name, time range, commit). |
| `skeleton` | `sl-classic`: the classic Second Life skeleton, 19 joints. |
| `joints` | `19`. |
| `frames` | Number of frames in the file (frame 0 is the SL rest pose, which Second Life does not play). |
| `fps` | Frames per second. |
| `duration_s` | `(frames - 1) / fps`. At most 60 (the Second Life limit). |
| `file` | Path relative to `index.json`, for a bundled clip. |
| `bytes`, `sha256` | Size and SHA-256 of `file`, with LF line ends as in the repository (`.gitattributes` keeps `library/` unconverted; `load_reference` also accepts a CRLF copy that matches once turned back into LF). |
| `tags_reviewed` | Optional. `false` on the clips of the second batch: their tags and descriptions were written from the source's clip names and index text, and checked by numbers only, not yet reviewed by the project owner. Absent on the first batch. |

A clip that is not bundled has `download` instead of `file`: `{"url": ..., "sha256": ..., "conversion": ...}` (written by `tools/fetch_reference.py`; `bytes` and `sha256` of the converted file may be added once it exists). The bundled-file tests apply only to entries with `file`; every entry needs the licence and credit fields.

## Bundled content (November 2026)

576 clips, about 38 MB (about 15 MB packed in a zip), 11.3 s at most:

- `library/cmu/`: 299 clips from the CMU Graphics Lab Motion Capture Database, converted with `tools/cmu_to_sl.py`.
- `library/mesh2motion/`: 233 CC0 clips from Mesh2Motion, converted with `glb2sl_bvh`: every animation of the source except `rest-pose.glb`, a single rest pose.
- `library/quaternius/`: 45 CC0 clips from the Universal Animation Library by Quaternius (free standard tier), converted with `glb2sl_bvh`: every animation except `A_TPose`, the rest pose. Mesh2Motion's clips of the same names are retimed copies of these; both are kept, and the source field tells them apart.

Batches: the first 55 (3.8 MB) have reviewed tags; the second batch (51 clips, about 3.0 MB, 21 November 2026) and the third (470 clips, WP-02 part E, 29 November 2026: the rest of Mesh2Motion, Quaternius, and CMU floor and transition clips, crawling and creeping, and funny clips) have `tags_reviewed: false`. Third-batch CMU trials are cut to their first 10 s (floor, crawling and creeping) or 6 s (funny clips); the cut is in each clip's `origin`. Not bundled: the clips already in `tests/motions/` (they stay there).

Limits: no source has fingers; CMU has no formal licence text (UNCERTAIN, see `docs/REFERENCE_LIBRARY_PLAN.md`); the CMU floor clips are mostly transitions, not poses that can be held; Mesh2Motion and Quaternius clips stay in place unless the name says "moving" (their `-rm` files); the quality of the CC0 game clips varies.

## Text cards (`library/cards.json`, WP-02 task E1)

`library/cards.json` holds one text card per bundled clip, made by the program from the clip itself (`src/librarycard.*`, written by `tools/library_cards.cpp`; nothing is written by hand per clip):

```
{"schema_version": 1, "cards": {"<clip id>": {"from_sha256": "...", "steps": [...], "poses": [..3..], "use": "...", "limits": "..."}}}
```

| Field | Meaning |
|---|---|
| `from_sha256` | SHA-256 of the clip file the card was made from. `find_reference` and `load_reference` use a card only when it equals the clip's `sha256` in `index.json`. |
| `steps` | What happens, step by step: an extract of `describe_motion` (summary, hip, feet, biggest joint moves, hands, rhythm, loop seam) and the postures in order. |
| `poses` | Three key poses (start, middle, end; frame 2 is the first played frame): the posture in words, hip and head height above the clip's lowest ankle, feet, knees and hands near the floor, and every joint turned by 1 degree or more (x/y/z in degrees). |
| `use` | How the clip can be used, by fixed rules: a transition between two postures ("not a pose that can be held and not made to loop"), a whole action that returns to its start, a held pose, a loop, a one-off motion; and whether it stays in place or travels. |
| `limits` | What the card cannot say: no fingers, reference proportions, the source's own limits (CMU: free to use with credit, no formal licence text, UNCERTAIN, floor clips are mostly transitions; Mesh2Motion: the figure does not walk away, quality varies). |

The postures (standing, crouched, sitting or squatting, kneeling, bent over, on hands and knees, lying on the back, front or side) come from the hip's height, how upright the torso is and how vertical the thighs are, compared with the clip's own rest pose; every threshold is named at the top of `src/librarycard.cpp`. The cards say "measured by the program's rules", not "true": check a clip in PinglyMotion before building on it.

After every change to a clip or to `src/librarycard.cpp`, make the cards again (the checks fail until you do):

```
cmake --build build --target pinglymotion_library_cards
cd bin && ../build/tests/librarycards/pinglymotion_library_cards ../library
```

`--check` writes nothing and exits with 1 when the file differs from what the program makes now. Tests: `tests/librarycards` (every clip has its card, about 16 clips spread over the library give the stored card again, the exact text of several cards) and `tests/test_reference_library.py` (complete, matches the clips' SHA-256).

## Make the files again

```
cmake --build build --target glb2sl_bvh
python3 tools/build_reference_index.py --cmu <cmu-mocap>/data --m2m <mesh2motion-app>/static/assets/human/animations --quaternius <gltf-universal-animation-library>/glTF/AnimationLibrary_Godot_Standard.gltf --glb2sl build/tests/gltfimport/glb2sl_bvh
```

`tools/fetch_reference.py --source mesh2motion --source quaternius` downloads the two CC0 sources; the CMU trials are in the same download (`--source cmu`, large). A clip file that is already in `library/` is kept as it is; `--rebuild` converts every clip again (the converters have changed a little since the first batches, so this changes old clips and their text cards). The lists of the third batch are in `tools/reference_library_more.py`. Source commits are in `tools/build_reference_index.py` and in each source's `origin` field.

## The download folder

Default `PinglyMotion-reference` in the user's home folder (`%USERPROFILE%\PinglyMotion-reference` on Windows); the program reads it from there, or from the folder in the environment setting `PINGLYMOTION_REFERENCE_FOLDER`. Both tools take `--dest` for another folder.

```
PinglyMotion-reference/
  downloaded_index.json            the index of everything below (both tools write it)
  cmu/<subject>/<trial>.bvh        originals, unchanged (fetch_reference.py)
  cmu/ATTRIBUTION.txt              licence and credit of the source
  cmu/source-docs/...              the source's own readme and licence files
  mesh2motion/<clip>.glb
  quaternius/AnimationLibrary_Godot_Standard.gltf  (+ .bin next to it)
  sl/cmu/<subject>/<trial>.bvh     converted to the Second Life skeleton (convert_reference.py)
  sl/mesh2motion/<clip>.bvh
  sl/quaternius/AnimationLibrary_Godot_Standard/<animation>.bvh   one file per animation
  sl/<source>/ATTRIBUTION.txt      copied from the source folder
```

### downloaded_index.json

`{"version": 1, "entries": [...]}`, entries sorted by `id`. Every entry has:

| Field | Meaning |
|---|---|
| `id` | `<source>/<path without extension>` for an original, `sl/<source>/<path without extension>` for a converted clip. Unique. |
| `name`, `description` | Short title; description may be empty. |
| `tags`, `tags_reviewed` | Tag words (from the bundled `tag_vocabulary`) and `false` until the project owner has reviewed them. Downloaded clips mostly have no tags; the converter tags the Quaternius animations from a fixed table in the tool. |
| `source`, `licence`, `credit` | Source name, licence text and credit line, copied from `tools/reference_manifest.json`. Never empty. |
| `format` | `bvh`, `glb` or `gltf`. |
| `skeleton` | `sl-classic` for clips PinglyMotion can open; otherwise the original skeleton (`cmu-bvh`, `mesh2motion-humanoid`, `quaternius-rigify`), which `find_reference` lists as not loadable. |
| `path` | The file, relative to the folder; never absolute, never `..`. |
| `sha256`, `size` | Of that file. `load_reference` refuses a file that does not match, and opens the clip from the same bytes it checked. The download folder is user-writable like the index, so this finds damage, not tampering: downloaded clips are trusted like any file the user opens. |
| `length_s`, `fps` | Length in seconds (`(frames - 1) / fps`) and frame rate; `null` for originals. |
| `downloaded` | `true`. |
| `url` | Originals only: where the file came from. |

A converted entry has also `joints` (19), `frames` and `converted_from`: `{"id", "sha256", "skeleton"}` of the original, and `animation` and `animation_index` when the original file holds more than one animation.

The two tools keep out of each other's entries: `fetch_reference.py` replaces only entries below the folders of the sources it fetches, `convert_reference.py` only entries it converted (`converted_from`). Running either twice changes nothing.

### Converting

```
python3 tools/fetch_reference.py --source quaternius          # or cmu, mesh2motion; no --source = all
cmake --build build --target glb2sl_bvh                        # needed for glTF/GLB sources
python3 tools/convert_reference.py --glb2sl build/tests/gltfimport/glb2sl_bvh
```

- CMU BVH: `tools/cmu_to_sl.py` (in the same process), 30 fps, cut at 60 seconds (`--max-seconds`), the Second Life limit.
- Mesh2Motion GLB and Quaternius glTF: `glb2sl_bvh` (the program's own glTF reader and retargeting). A `.gltf` is first packed into a GLB with its `.bin` (only a `.bin` in the same folder is read; web addresses, other paths and image files are refused). A file with several animations gives one BVH each; a T-pose animation is left out.
- Every result is checked (the 19 classic joints in order, frame 0, frame values, length) before it is listed. A clip that fails is reported and left out; the run goes on and ends with exit code 2.
- `--source` limits the run to one source, `--limit N` to the first N downloaded files (a quick try).

The full CMU set (2548 trials) takes a while in pure Python; the Quaternius file (45 animations) and the Mesh2Motion clips take seconds. The converted clips are reference material: proportions and rest poses differ from Second Life's, so feet may slide; check a clip in PinglyMotion before building on it.
