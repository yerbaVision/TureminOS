# KR-106 DSP (vendored, internal tests only)

Ultramaster KR-106 by kayrockscreenprinting, GPL-3.0,
https://github.com/kayrockscreenprinting/ultramaster_kr106 (commit bc15cae 2026-05-07).
Copied by tools/vendor_kr106.py; changes for the S3 (see the script): saw tables by a float recurrence, fast exp2/log in the voice loop, no floor noise, chorus only when on, profiling hooks. Never part of a release build (TUREMIN_RELEASE), see kr106.ino.
