# Pego for Q2 Pod

Experimental native C recreation of iPod click-wheel Peggle for Shanling Q2. **0.4.0-alpha: first five adventure boards.** Uses your own IPG at runtime. No original assets or executables are distributed or executed.

## Build and install

Ubuntu / WSL: install git, clang, lld, gcc, make, python3 and zip; run `make check && make`. The build fetches the pinned Q2-Zuma platform and its licenses. Extract `dist/q2-pego.zip` to the SD card root (including the hidden .pego directory). Place your own `Peggle (v1.1).ipg` or `Peggle.ipg` in .pego. Open Library > Games > Pego.

Wheel aims; Previous/Next fine aim; touch aims; Centre shoots; Play pauses; Return exits. Centre advances after clearing a board or retries after a loss.

## Implementation

- Original first five backgrounds and variable-length round peg / brick records from the IPG. Original RGBA4444 board atlas, used for circular peg sprites, rotating launcher, ball and moving bucket. Original fever atlas renders the five bonus bins and a timed celebration.
- 12 shots, fixed 120 Hz simulation with gravity and collisions, hit removal at shot end, moving free-ball bucket, score multiplier and simplified guide power.
- Seven original PCM sound effects decoded at runtime (shoot, hit, orange, free ball, guide, win and loss), using the Q2 ALSA mixer. Audio failure is nonfatal.
- Local best score; rotated framebuffer and datagram controls adapted from [Q2-Zuma](https://github.com/lampsonlnguyen/q2-zuma) and Challenger Deep. GPL-3.0 and upstream MIT notice retained.
- 52/40 px list icons and 96 px white alpha pane for Q2 Pod 1.9.6.
- Host engine tests, optional real archive test (`make check IPG="/path/to/Peggle (v1.1).ipg"`), MIPS packaging CI.

## Limitations

Alpha, not a complete remake. Physics, scoring, power, bucket timing and the reconstructed fever animation/bonus are approximations. The first five boards are supported; obstacle records are skipped, bricks use approximate capsule collisions, and original music, character menus and later stages are pending. Hardware compatibility and performance have not been verified. Report firmware version and pego.log with failures.

Next: original music streaming, implement scenery collision and remaining object formats, expand stage selection, character powers and scoring, validate on real Q2 hardware.
