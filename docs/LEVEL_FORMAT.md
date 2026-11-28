# Original adventure data

The iPod wrapper adds 18 bytes before the versioned little-endian Peggle level stream. The stream contains a version, header byte, object count and recursively serialized object/mover definitions and references. Versions before 15 use three-byte generic flags; versions before 35 omit the secondary polygon flag byte. The parser consumes the complete stream and checks object and movement references, rather than searching for byte patterns that look like object headers.

Format reference: [PeggleEdit](https://github.com/IntelOrca/PeggleEdit), copyright Ted John (2010–2011) and contributors, GPL-3.0-or-later; [level format documentation](https://intelorca.co.uk/PeggleEdit/LevelFormat.html). The C implementation is written for Q2 and its iPod archive wrapper. No original asset data is distributed.

Private corpus validation of Peggle v1.1: 55/55 adventure files, 5,893 serialized object definitions (including nested destinations), 848 movers. This validates decoding, not every object's original gameplay semantics. Run `make check IPG="/path/to/Peggle (v1.1).ipg"` to repeat the format test. CI tests synthetic fixtures without proprietary files.

Runtime verification (0.13.0-alpha): all 55 layouts and backgrounds loaded using the host C implementation. Motion was sampled at 0.1-second intervals for 60 seconds per board. A twelve-shot varied-angle test per board completed 660 shots without non-finite ball state, shot timeout or mismatch between remaining orange count and live orange objects. These tests do not establish completion or exact original physics.
