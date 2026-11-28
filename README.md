# Pego for Q2 Pod

Experimental native C recreation of iPod click-wheel Peggle for Shanling Q2. **0.1.0-alpha: first board only.** Uses your own IPG at runtime. No original assets or executables are distributed or executed.

## Build and install

Ubuntu / WSL: install git, clang, lld, gcc, make, python3 and zip; run `make check && make`. The build fetches the pinned Q2-Zuma platform and its licenses. Extract `dist/q2-pego.zip` to the SD card root (including the hidden .pego directory). Place your own `Peggle (v1.1).ipg` or `Peggle.ipg` in .pego. Open Library > Games > Pego.

Wheel aims; Previous/Next fine aim; touch aims; Centre shoots; Play pauses; Return exits. Centre restarts at the result screen.

## Implementation

- Original Peggleland background (278x233 RGB565, 20-byte prefix) and 96 circular pegs including 25 orange, one green and one purple from level1.lev at runtime.
- 12 shots, fixed 120 Hz simulation with gravity and collisions, hit removal at shot end, moving free-ball bucket, score multiplier and simplified guide power.
- Local best score; rotated framebuffer and datagram controls adapted from [Q2-Zuma](https://github.com/lampsonlnguyen/q2-zuma) and Challenger Deep. GPL-3.0 and upstream MIT notice retained.
- 52/40 px list icons and 96 px white alpha pane for Q2 Pod 1.9.6.
- Host engine tests, optional real archive test (`make check IPG="/path/to/Peggle (v1.1).ipg"`), MIPS packaging CI.

## Limitations

Alpha, not a complete remake. Physics, scoring, power and bucket timing are approximations. Only Peggleland is supported. No original sprite atlas, audio, bricks, obstacles, character menus, fever bonus sequence, or adventure/challenge progression yet. Hardware compatibility and performance have not been verified. Report firmware version and pego.log with failures.

Next: decode texturebank_en.dat and soundbank.dat, implement variable-length level records and brick collisions, expand stage selection, character powers and scoring, validate on real Q2 hardware.
