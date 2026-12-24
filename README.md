# Q2 Pego

Native, resource-based Peggle recreation for Q2 Pod. Supply your own original iPod `Peggle (v1.1).ipg`; the project does not include the original executable or proprietary artwork/audio. The current 1.0.3 enables **all 55 original adventure layouts**, in their original order, with saved progression.

## Install

Build with `make check && make`, or obtain the build artifact from GitHub Actions. Extract the app archive to the SD card root, including the hidden .pego directory. Put your original `Peggle (v1.1).ipg` or `Peggle.ipg` inside .pego, then open Library > Games > Pego.

Wheel aims; Previous/Next fine-adjusts aim; Centre shoots; Play pauses; Return goes back to level selection. Progress and best score persist on the card. The next board unlocks on completion.

## Languages

Pego shows the language Q2 Pod is set to (System settings → Language), in 33 languages besides English. Level names, tips and challenge texts come from your own game file and stay in English. [lang/README.md](lang/README.md) says how to correct a translation.

## Implementation

- Original 55-level catalog, backgrounds and stored peg layouts, read directly from the IPG.
- Version-aware parser for round pegs, curved/straight bricks, lines, polygons, nested portals and linked motion controllers. All 55 original level files decode; authored colors and positions are retained, with deterministic filling of missing target colors.
- Generic collision and movement simulation using the decoded original geometry and motion parameters. Portal destinations are resolved by original object reference.
- Original atlas art, background, character portraits, round pegs, launcher, ball, bucket, fever art and available named moving obstacles (pole, fishbumper, spinthing, cobratreats).
- All ten reconstructed powers, including Claude's Centre-button flippers, Warren's four Lucky Spin outcomes with original wheel artwork, and a bounded Zen Ball next-shot search. Final chapter allows selection from the ten original portraits; completing the final board persists completion. Original activation cues for every Master and Ode to Joy on the last orange target. Shot scoring multiplies hit values by the number of pegs hit; free-ball thresholds are 25,000, 75,000 and 125,000.
- Original PCM effects decoded at runtime. Optional prepared music is played through a bounded ALSA stream.
- Q2 framebuffer and controls adapted from [Q2-Zuma](https://github.com/lampsonlnguyen/q2-zuma) and Challenger Deep; GPL-3.0 and upstream notices retained.

## Optional music

Install ffmpeg on a desktop/WSL, then run:

```sh
python3 tools/prepare_music.py "/path/to/Peggle (v1.1).ipg" dist/.pego
```

Copy the generated music directory with the app. Prepared tracks cycle provisionally across the boards; the original mapping is not known.

## Verification

```sh
make check
make audit IPG="/path/to/Peggle (v1.1).ipg"
```

The format and gameplay loader were verified against all 55 original files (5,893 object definitions and 848 motion controllers). The local host audit exercised 60 seconds of motion per board and 660 shots across the complete catalog with no invalid positions or target-count mismatches. This is a simulation smoke test, not a proof that every board can be won. CI runs synthetic regression tests, game-loop smoke tests and the MIPS build without the proprietary IPG. See [level format notes](docs/LEVEL_FORMAT.md).

## Remaining fidelity work

This is a host-validated beta candidate, not a complete original-engine port. Original special logic, some named obstacle artwork, exact brick shape/physics, special bonus rules, UI and sound fidelity are unfinished. Physics, movement interpolation, portals and implemented powers are reconstructed; no encrypted iPod executable is run. The remaining mechanics and power timing are guided by the original IPG tutorials and the public [Peggle game specification](https://patents.google.com/patent/US8128476B1/en). Exact flipper shapes, Lucky Spin animation/probabilities, Magic Hat artwork and Zen search differ from the original. Real Q2 hardware compatibility and performance still require testing. Report pego.log and firmware version with failures.

Original English small-font and score atlases, UI frame and per-board tutorial text from stages_en.cfg are loaded at runtime. The tips are shown before each board; Centre continues. The original Ball-o-Tron/Fevermeter is approximated to fit the Q2 margins. Purple pegs move between shots. The original glyph mapping is limited to the English ASCII subset.

Common board devices now use `_base.lev` directly: original six-second bucket movement, catch width, five Fever scores/centers, and both Claude flipper vertex lists and lift angles. `movetoggle` fish obstacle can be started/stopped by contact; the exact original toggle phase behavior remains provisional. Collision response includes moving-object velocity. Original artwork still loads from the archive at runtime.

For a stronger private-corpus completion check, run `make solve IPG="/path/to/Peggle (v1.1).ipg" TRIES=2`. The host solver samples legal aim angles and release timing and drives the same engine to win/loss, without changing pegs or granting balls. It reports every completed board and any bounded-search failure. It is not a proof of impossibility when a level is unsolved. CI checks a synthetic completion fixture; the expanded validator has since completed the full original corpus; see the beta evidence below.

The 0.16 menu uses original 64x54 thumbnail cells (all 55 matched to their source level backgrounds), chapter illustrations, character portraits and lock art. The wheel/Previous/Next moves through the original catalog, touch selects a visible tile and Centre opens the unlocked board. The menu layout is adapted to the Q2, not a pixel-exact copy of the iPod interface. Rendering uses tight rotated sprite bounds to reduce per-frame pixel work. The smoke test exercises a locked board before starting level one. No proprietary assets are bundled.

Quick Play replays unlocked boards with an unlocked Master and does not advance adventure progress. Challenge Mode reads all 75 original challenge definitions across 15 groups from `trophy_en.cfg`. All 55 non-duel challenges are implemented: orange counts, limited balls, all-clear, score cups, cumulative score, random sequences and picked levels. Completion is stored separately in `challenges.txt`, only after the last successful round. The 20 duel challenges now use the shared-board Duel runtime (all 75 rule definitions enabled). Score cups evaluate points at the end of each round (including rounds with uncleared orange pegs); multilevel score cups sum points. Rand/Rand2 both sample unlocked boards without repeats until the pool is exhausted; the original distinction is not verified. Failed non-score sequences restart at round one. These semantics are reconstructed from original descriptions, not executable code. The unlock policy and adapted menu are provisional Q2 decisions rather than verified original behavior.

Host game-loop CI now checks Adventure, Quick Play and a synthetic 35-orange challenge through menu selection, shooting, pause/resume and exit. Quick Play and Challenge Mode do not write the Adventure best-score or progress files. The complete private-IPG completion solver and real-device testing are still outstanding.

Duel Mode supports CPU (Easy, Normal, Hard, Master) or local pass-and-play, unlocked after the first five Adventure boards. Each player has five balls and independent power state; both use the same pegs. Missing orange costs 25% of the active player's score. Bucket catches and thresholds give points rather than normal free balls. Fever bins and unused-ball bonuses are halved. CPU aims through bounded sampling of the same physics, with more candidates at higher difficulty. Named and random opponents and cumulative three-board duel results use original trophy definitions. Bucket escalation (+5,000 each catch), threshold awards (+2,500 each), AI search/aim timing and ties are reconstructed choices. See the public [game specification](https://patents.google.com/patent/US8128476B1/en), Duel Mode and Scoring. Real-device performance and full private-IPG challenge playthroughs remain unverified.

Duel smoke coverage drives the standalone menu, first player shot, pause/resume, automatic CPU turn, and exit using a synthetic board. Adventure progress must remain unchanged.

### Gameplay fidelity pass (0.19)
Style awards now use a separate ledger, with normal/duel values based on the published Peggle specification. Implemented catch, distance, consecutive catch, slide, orange attack, clear and power-dependent detectors, HUD recognition, and independent duel catch streaks. Ultra Extreme Fever uses 100,000 per landed ball outside Duel. The original bucket has moving rim collisions, and Space Blast counts a second green peg caught in the area. Distances, slide proximity, orange-attack fraction, rim geometry and timing are reconstructed heuristics; each ball has independent direct-contact history and portal cooldown; several power-dependent style flags remain shot-wide. Space Blast propagates through newly lit green pegs. This is not a byte-exact physics or style-shot implementation. Regression tests verify that style points cannot earn extra balls and that direct long shots award style separately.

### Graphics and audio pass (0.20)
Original lit round peg and brick cells replace the flat brick fill and incorrect ghost-shaped hit sprite. Bricks sample the source atlas over the existing collision centerline, with independent length/thickness and curved geometry. Added hit spark strips, Space Blast ring, Fireball animation, Magic Hat, power portrait pulse, Fever entrance art, and original trophy/ribbon assets. Nine additional original effects are synchronized to gameplay transitions; existing cues are rate-limited to avoid repeated mixing. Audio Settings in the Options submenu persist music/effect levels and music enable in audio.txt. Music conversion remains desktop-side and original track order and animation timings are not verified. Visual transforms and effect timing are Q2 adaptations; actual-device visual and audio validation is still required.

The host smoke test includes Audio Settings wheel navigation, volume changes and persisted values; the curved-brick texture sampler rejects pixels outside the radial band before angle calculation.

### Performance pass (0.21)
Moving-object pose reuse and conservative polygon broad-phase reduce repeated physics work. Sprite pixels blend directly with the same arithmetic as the platform; static bricks cache a bounded 1,024-byte UV mask each (about 164 KiB for 160 entries), with oversized/moving shapes falling back to live sampling. Aim previews refresh on input changes or at 10 Hz. CPU and Zen searches run in slices of at most 32 physics ticks per event loop, with the source board held at the shot pose until selection completes. Pause and Return remain available; host regression tests compare sliced and blocking results. Exit logs include measured draw/simulation/search time and cache sizes. These counters are not yet physical Q2 benchmarks.

Run `make bench` for a dense synthetic host benchmark, or `make bench IPG="/path/to/Peggle (v1.1).ipg"` for per-board host timing. CI measures physics ticks, idle movement, total Master AI search and maximum cooperative slice time. Host CPU times are not Q2 frame-rate or battery measurements. On device, exit to the library and inspect the Profile line in pego.log; the average draw time includes framebuffer presentation. Battery drain and resident memory must be measured on hardware.

### Final gameplay polish (0.22)
Adventure now tracks attempts, successful clears, perfect clears and best completed score per board in `levels.txt`. Older `progress.txt` and `best.txt` are unchanged; past per-board statistics cannot be reconstructed from the old global score. A Resume Adventure entry appears in the More submenu when a checkpoint exists. `resume.dat` stores only the last settled shot boundary (or the state before a shot), with a version/size header, checksum and original-level fingerprint; the board geometry is rebuilt from the IPG and validated before applying saved dynamic state. Writes use a temporary file and atomic rename. An interrupted shot is replayed, not restored mid-flight. Starting another Adventure board replaces the checkpoint; Quick Play, Challenges and Duels leave it untouched and do not have resume support. Completed/failed boards remove the checkpoint. Purple pegs no longer select the same previous peg when other blue pegs remain. Save tests cover corruption, incompatible boards and record round-tripping. Physical SD-card power-loss durability remains unverified.

The smoke suite now restarts the app, resumes Adventure from the persisted checkpoint, and verifies that the same attempt is retained. Subsequent Quick Play, Challenge, Duel and audio-menu sessions must preserve the checkpoint and level records byte-for-byte.

### Beta validation gate
Build host validators with `make check && make host-validation`. Run `build/validate-test "$IPG" adventure 2` and `build/validate-test "$IPG" challenge 2`; optional first and last indices select a subset. The legal-shot search uses the live physics, challenge progression and duel scoring. A PASS is a reproducible completed run; INCONCLUSIVE means the bounded heuristic did not find a win, not that the level is impossible. ERROR indicates loading or invariant failure. CI publishes host-only test executables, never proprietary resources. The original corpus has now passed the host completion gate (55/55 Adventure boards and 75/75 challenges). The stable release still requires physical Q2 validation.

**1.0.0-beta.1 host validation:** see [Beta validation evidence](docs/BETA_VALIDATION.md). All original boards and challenge definitions have at least one successful legal-input host run, using the user's private IPG. Hardware compatibility, exact original fidelity, audible playback, latency and battery consumption are not certified.

Startup errors use a self-contained Pego-themed board with gold rails, colored pegs, launcher and bucket. Missing IPG and unreadable/invalid archive screens show distinct messages and the expected `.pego` installation path; Centre or Return exits. No original resources are needed to render them. CI tests absent, malformed and unrelated ZIP cases.

Hit sparks and Space Blast now use additive light blending with source alpha instead of ordinary sprite compositing. Their original opaque-black matte adds no light, so it no longer hides the board. Ordinary sprite, font and UI alpha rendering is unchanged. The purple spark strip is limited to its eleven frames. Host framebuffer regression tests check black/transparent pixels, dim and saturated light, rotation and clipping.

The home screen now preserves the original IPG landscape, Bjorn on the left and the Peggle logo at the upper right. Five smaller original capsule button silhouettes sit below the logo, with blue and gold interior gradients and distinct selection/lock states. No duplicate logo, header or portrait overlay is drawn. Options contains Audio Settings and, when a checkpoint exists, Resume Adventure. Existing modes and save formats are unchanged; the exact historic iPod menu coordinates have not been independently verified.

### Official 1.0.0 release
Includes the original-style home menu, themed IPG startup errors and transparent additive hit effects. Published as a regular release by request; full hardware validation, exact source-engine fidelity and performance certification remain outstanding. See the beta validation evidence for the prior original-corpus completion tests.

Wheel navigation now reads Q2 Pod's `[Q2POD] WHEELSENSITIVITY` from `/mnt/data/config.ini` on startup (10–200%, default 50%). The fixed-point travel threshold matches upstream `patch/playback.c` at 6ce8575: 28 units at 50%, 14 at 100%, 7 at 200%. Short lists move one row per tick; longer lists use the native 300/200ms acceleration ramp. Reversal and menu changes reset carry; idle approximates finger lift because raw datagrams do not report lift. Continuous aiming retains the old default gain at 50% and scales proportionally to the user's setting. Physical buttons and touchscreen aiming remain unchanged.

### Display scaling
The 4:3 home and menu art is scaled uniformly to fill the Q2's 375x320 view, with the overflow cropped evenly from the sides, instead of being stretched wider than tall. The home buttons stay centred under the logo. All board artwork (ball, launcher, fever bins, Ball-o-Tron, moving obstacles, sparks, Fireball and Magic Hat) now uses one scale, the ratio of the Q2 playfield to the iPod's 278-pixel playfield, instead of separate hand-tuned sizes. The bucket matches its catch width, and poles and flippers match their collision length.
