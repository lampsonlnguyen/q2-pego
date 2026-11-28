# Pego for Q2 Pod

Experimental native C recreation of iPod click-wheel Peggle for Shanling Q2. **0.5.0-alpha: first five adventure boards.** Uses your own IPG at runtime. No original assets or executables are distributed or executed.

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

- Original first five backgrounds and variable-length round peg / brick records from the IPG. Original RGBA4444 board atlas, used for circular peg sprites, rotating launcher, ball and moving bucket. Original fever atlas renders the five bonus bins and a timed celebration.
- 12 shots, fixed 120 Hz simulation with gravity and collisions, hit removal at shot end, moving free-ball bucket, score multiplier and simplified guide power.
- Seven original PCM sound effects decoded at runtime (shoot, hit, orange, free ball, guide, win and loss), using the Q2 ALSA mixer. Audio failure is nonfatal.
- Local best score; rotated framebuffer and datagram controls adapted from [Q2-Zuma](https://github.com/lampsonlnguyen/q2-zuma) and Challenger Deep. GPL-3.0 and upstream MIT notice retained.
- 52/40 px list icons and 96 px white alpha pane for Q2 Pod 1.9.6.
- Host engine tests, optional real archive test (`make check IPG="/path/to/Peggle (v1.1).ipg"`), MIPS packaging CI.

## Limitations

Alpha, not a complete remake. Physics, scoring, power, bucket timing and the reconstructed fever animation/bonus are approximations. The first five boards are supported; obstacle records are skipped, bricks use approximate capsule collisions, and character menus and later stages are pending. Music uses desktop preparation; original track mapping and actual device playback remain unverified. Hardware compatibility and performance have not been verified. Report firmware version and pego.log with failures.

Next: remaining board UI, scenery collision and additional object formats, expand the catalog, character powers and scoring, validate on real Q2 hardware.
