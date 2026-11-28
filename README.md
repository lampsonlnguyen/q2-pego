# Pego for Q2 Pod

Experimental native C recreation of iPod click-wheel Peggle for Shanling Q2. **0.13.0-alpha: all 55 original adventure layouts (alpha mechanics), full original catalog.** Uses your own IPG at runtime. No original assets or executables are distributed or executed.

## Porting principles — Challenger Deep architecture

Follow [Q2-ChallengerDeep](https://github.com/Carbon-66/Q2-ChallengerDeep): compile a native Q2 C engine, read authentic assets directly from the player's IPG, and adapt only the platform and unavailable game code. Do not execute the encrypted iPod binary or distribute original game files.

- Decode original textures, sprites, fonts, animation tables, level geometry, stage configuration, menu assets, sound cues and music before introducing any substitute.
- Reconstruct original physics, scoring, character powers, menus and progression from observed behavior and configuration; explicitly label approximations.
- Keep Q2-specific framebuffer, input, audio, filesystem and memory handling separate from game logic.
- Prefer original data-driven level and UI definitions to hard-coded replacement content. Temporary placeholders must remain identifiable and replaceable.
- Validate with the owner's original IPG and a host framebuffer/input test harness, then on Q2 hardware. CI compilation alone does not establish fidelity.
- Prioritize original resource coverage and behavior over additional clone features. Optional desktop music preparation is a Q2 compatibility workaround, not a replacement soundtrack.

## Build and install

Ubuntu / WSL: install git, clang, lld, gcc, make, python3 and zip; run `make check && make`. The build fetches the pinned Q2-Zuma platform and its licenses. Extract `dist/q2-pego.zip` to the SD card root (including the hidden .pego directory). Place your own `Peggle (v1.1).ipg` or `Peggle.ipg` in .pego. Open Library > Games > Pego.

At launch, select an unlocked level using the wheel or Previous/Next, Centre to start, Play to toggle optional music, Return to exit. During play: wheel aims, Previous/Next fine aim, touch aims, Centre shoots, Play pauses, Return returns to level selection. Centre advances after clearing a board or retries after a loss. Progress is saved in progress.txt; an unfinished board restarts.

## Optional original music

Install ffmpeg on your desktop/WSL, then run:

```sh
python3 tools/prepare_music.py "/path/to/Peggle (v1.1).ipg" dist/.pego
```

Copy the generated music/ directory along with the card app. Tracks are converted to unsigned mono 22050 Hz PCM and loop through the existing ALSA mixer with a 4 KiB stream buffer. Track numbers 01–05 are provisionally assigned to boards 1–5; missing files are silent. Original music is never committed or included in CI artifacts.

## Implementation

- All 55 original adventure entries are parsed at runtime from stages_en.cfg, excluding commented-out alternatives. Original menu background is decoded from the RGB565 texture bank. All original boards are enabled in sequence.

- Original 55 original backgrounds and variable-length round peg / brick records from the IPG. Original RGBA4444 board atlas, used for circular peg sprites, rotating launcher, ball and moving bucket. Original fever atlas renders the five bonus bins and a timed celebration.
- 12 shots, fixed 120 Hz simulation with gravity and collisions, hit removal at shot end, moving free-ball bucket, score multiplier and reconstructed Super Guide and Jimmy Lightning Multiball (up to three simultaneous balls).
- Seven original PCM sound effects decoded at runtime (shoot, hit, orange, free ball, guide, win and loss), using the Q2 ALSA mixer. Audio failure is nonfatal.
- Local best score; rotated framebuffer and datagram controls adapted from [Q2-Zuma](https://github.com/lampsonlnguyen/q2-zuma) and Challenger Deep. GPL-3.0 and upstream MIT notice retained.
- 52/40 px list icons and 96 px white alpha pane for Q2 Pod 1.9.6.
- Host engine tests, optional real archive test (`make check IPG="/path/to/Peggle (v1.1).ipg"`), MIPS packaging CI.

- Original level 7–9 static arc variants decoded from Ram, ThreeValleys and Spiral. Adventure setup preserves authored colors and fills absent orange targets to the normal minimum 25 specified by trophy_en.cfg; for Jimmy it fills to two green pegs. The original random assignment algorithm is unknown; the current selection is deterministic per stage.

- Owl (Mr. Peepers): original circular motion records, with 54 moving bricks; motion direction, phase and timing interpretation are provisional. Host game-loop smoke harness uses real gfx and ZIP with deterministic fake input/time/audio, and supports an optional private IPG.

- Kat Tut: source-defined five-turn Pyramid power with stacking, reconstructed sloped bucket collisions and original bumper/character strip artwork. Original distinct Multiball and Pyramid sound cues. Scarab Crunch (TotemPole) uses two compact straight-brick formats; additional motion and polygon records still block the rest of Kat Tut's chapter.

- Infinite Cheese and Ra Deal: decode original round-peg figure-eight and circular motion records with authored phase, period, radius and position. Motion equations reconstructed from saved positions; preserve all authored orange targets if a board has more than 25. Correct static-brick color extraction from the flag-dependent field and support 0x9b arc records.

- Croco-Gator Pit: four original named moving pole polygons, original pole texture, non-scoring rectangular collisions and reconstructed horizontal motion from the stored pivot, phase, period and amplitude. The direction and interpolation of the original motion are provisional.

- Generalized static brick geometry decoder, tested in isolation against 2,042 static records across the original adventure catalog. Compact straight/curved tags enable The Fever Level; grouped and linked behavior is not implied by geometry decoding. `make audit IPG="/path/to/Peggle (v1.1).ipg"` audits all 55 original boards with the actual parser and runs one simulated shot on each board that loads. It fails if an enabled board fails to load or a shot fails to terminate.

## Limitations

Alpha, not a complete remake. Physics, scoring, power, bucket timing and the reconstructed fever animation/bonus are approximations. All 55 layouts are enabled in alpha. Generic collision and motion, polygon/line obstacles and linked portal destinations are supported; special logic, exact collision behavior, named moving artwork, Claude/Warren/Master Hu and final chapter character selection are incomplete. Splork, Renfield, Tula and Cinderbottom have initial reconstructed power behavior. Music uses desktop preparation; original track mapping and actual device playback remain unverified. Hardware compatibility and performance have not been verified. Report firmware version and pego.log with failures.

Next: linked peg groups and Splork's Space Blast, original fonts and UI atlas, other powers and real Q2 testing.

### Full-catalog format reader

The versioned C reader in `src/level_data.c` was verified against all 55 original adventure files. It now drives the gameplay loader and replaces the earlier heuristic record scanner. See [level format notes](docs/LEVEL_FORMAT.md).

The source color enum is blue=1, orange=2, purple=3, green=4. The earlier heuristic incorrectly reported 28 orange pegs on Skate Park; the sequential reader confirms 25. Board layouts are original; motion interpolation, portals and scoring physics are reconstructed. The original music track assignment is unknown; prepared tracks are reused cyclically for the alpha.
