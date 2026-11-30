# RLV commands: checklist against rezless's list (from rezless, not checked by us)

Thank you to the rezless project for this list, which it published openly. Source: the RLV/RLVa coverage matrix of the rezless project (<https://github.com/i-doll/rezless>, MIT licence,
Copyright (c) 2026 Five, file `docs/rlv-coverage.md`, commit 710d56e). It has 886 command forms for two viewer profiles:
Kokua RLV 2.09.35.00 (445 forms) and Firestorm RLVa 2.4.2 (441 forms). The "support depth" column of that matrix
(`enforced`, `state-only`, `unsupported`) is rezless's own statement about its test fixture, not a measurement by us.
This page only compares the behaviour **names** with what `pinglyscript rlv` knows (checked 30 Nov 2026 with
`pinglyscript rlv` on one line `@name=n` per name; an `rlv-unknown` finding means the name is missing). It does not
compare options, parameters or what a command does.

**Correction, 30 Nov 2026 (WP-08 part 5c).** The Kokua section below counts names that `--mode rlv` does not know. That
is by design, not a gap: plain RLV mode follows the RLV wiki specification (`docs/DECISIONS.md`, 22 Nov 2026), and 49 of
the 57 names are in RLVa's own dictionary, so the default mode (`--mode rlva`) knows them and marks them `RLVa only`
(`tests/tst_rlvsources.cpp` checks this against RLVa's source). Only 8 of the 57 are unknown in both modes: `addoutfitalloverorreplace`,
`addoutfitallthisoverorreplace`, `addoutfitthisoverorreplace`, `edit_sec`, `touchhud_sec`, `touchworld_sec`, `getcam_zoom`
and `getcam_zoommax`; RLVa's dictionary does not list them, and the wiki does not either. Whether Kokua
really runs the 25 names rezless calls `enforced` is not known: rezless says it did not probe Kokua and Kokua's source
could not be read, so no name was moved into plain RLV mode on rezless's word alone (the decision of 22 Nov 2026 keeps
this question open for the project owner).

## Firestorm RLVa (our default, `--mode rlva`)

rezless lists 427 behaviour names for RLVa 2.4.2. We know 422 of them. Missing (5):

| name | rezless support depth for RLVa |
| --- | --- |
| `getblacklist` | unsupported |
| `getcam_zoom` | unsupported |
| `getcam_zoommax` | unsupported |
| `getcam_zoommin` | unsupported |
| `versionnumbl` | unsupported |

All five are `unsupported` in RLVa according to rezless as well, so every name that rezless lists as enforced for
Firestorm RLVa is known to us.

## Kokua (plain RLV specification, `--mode rlv`)

rezless lists 426 behaviour names for Kokua. We know 369 of them in `--mode rlv`. Missing (57); of these
rezless marks 25 as `enforced` in Kokua and the rest as `unsupported` there (so Kokua does not run them either).
`--mode rlv` follows the RLV wiki specification page; we have not checked why each of the 25 names is not on it.

| name | rezless support depth for Kokua |
| --- | --- |
| `addoutfitall` | enforced |
| `addoutfitallover` | enforced |
| `addoutfitalloverorreplace` | enforced |
| `addoutfitallthis` | enforced |
| `addoutfitallthisover` | enforced |
| `addoutfitallthisoverorreplace` | enforced |
| `addoutfitthis` | enforced |
| `addoutfitthisover` | enforced |
| `addoutfitthisoverorreplace` | enforced |
| `allowidle` | unsupported |
| `buy` | unsupported |
| `edit_sec` | enforced |
| `getaddattachnames` | unsupported |
| `getaddoutfitnames` | unsupported |
| `getattachnames` | unsupported |
| `getcam_avdist` | unsupported |
| `getcam_zoom` | enforced |
| `getcam_zoommax` | enforced |
| `getcommand` | unsupported |
| `getoutfitnames` | unsupported |
| `getremattachnames` | unsupported |
| `getremoutfitnames` | unsupported |
| `pay` | unsupported |
| `recvchatfrom_sec` | unsupported |
| `recvemotefrom_sec` | unsupported |
| `recvimfrom_sec` | unsupported |
| `sendimto_sec` | unsupported |
| `setcam` | unsupported |
| `setcam_avdist` | unsupported |
| `setcam_eyeoffset` | unsupported |
| `setcam_eyeoffsetscale` | unsupported |
| `setcam_focusoffset` | unsupported |
| `setcam_mouselook` | unsupported |
| `setcam_origindistmax` | unsupported |
| `setcam_origindistmin` | unsupported |
| `setoverlay` | unsupported |
| `setoverlay_touch` | unsupported |
| `setsphere` | enforced |
| `setsphere_color` | unsupported |
| `setsphere_distextend` | enforced |
| `setsphere_distmax` | enforced |
| `setsphere_distmin` | enforced |
| `setsphere_mode` | enforced |
| `setsphere_origin` | enforced |
| `setsphere_param` | enforced |
| `setsphere_tween` | enforced |
| `setsphere_valuemax` | enforced |
| `setsphere_valuemin` | enforced |
| `shownametags_sec` | unsupported |
| `showself` | unsupported |
| `showselfhead` | unsupported |
| `startim_sec` | enforced |
| `startimto_sec` | unsupported |
| `touchhud_sec` | enforced |
| `touchworld_sec` | enforced |
| `viewtransparent` | unsupported |
| `viewwireframe` | unsupported |

## Reading it

- Most missing names belong to families (`setcam_*`, `setsphere_*`, `setoverlay_*`, `addoutfit*`, `getcommand`) that
  Firestorm RLVa and Kokua dispatch themselves; they matter only if a script uses them.
- Nothing was added to the PinglyMotion table for this list. Adding a name means a parameter type, an option rule and a
  test in `tests/tst_rlvsources.cpp` data, so each one is a small job of its own (WP-04 and WP-08 do not cover it).
