#!/usr/bin/env python3
"""Copies the DSP of the Ultramaster KR-106 (Juno-60/106 emulation, GPL-3.0) into sketches/synth_wifi/src/kr106/.

    git clone --depth 1 https://github.com/kayrockscreenprinting/ultramaster_kr106.git /tmp/kr106
    python3 tools/vendor_kr106.py /tmp/kr106

INTERNAL TESTS ONLY. GPL-3.0 would require publishing the whole firmware; kr106.ino includes these headers only
without -DTUREMIN_RELEASE, so release builds (tools/build_release.sh) never contain it. Copied as they are: only the
plain C++ headers of Source/DSP (no JUCE) and the factory patch table (Source/KR106_Presets_JUCE.h).
"""
import os
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DST = os.path.join(ROOT, "sketches", "synth_wifi", "src", "kr106")


# The only change: the saw tables were summed with double sin() (~10 million calls). The S3 has no double FPU, so
# Reset() took minutes on the board (the build hung at stage 2, 2026-11-09). Same sum, sin(h x) by the float recurrence
# s(h+1) = 2 cos(x) s(h) - s(h-1): a fraction of a second.
SAW_OLD = """      for (int n = 0; n < kSize; n++) {
        double phase = static_cast<double>(n) / kSize;
        double val = 0.0;
        for (int h = 1; h <= maxH; h++)
          val -= sin(2.0 * M_PI * h * phase) / h;
        val *= 2.0 / M_PI;
        tables[t][n] = static_cast<float>(val);
      }"""
SAW_NEW = """      for (int n = 0; n < kSize; n++) {  // Turemin: float recurrence instead of double sin() (S3: no double FPU)
        float x = 2.f * static_cast<float>(M_PI) * static_cast<float>(n) / kSize;
        float c2 = 2.f * cosf(x), sPrev = 0.f, s = sinf(x), val = 0.f;
        for (int h = 1; h <= maxH; h++) {
          val -= s / static_cast<float>(h);
          float next = c2 * s - sPrev;
          sPrev = s;
          s = next;
        }
        tables[t][n] = val * static_cast<float>(2.0 / M_PI);
      }"""


def patch_saw_tables(path):
    text = open(path).read()
    if SAW_OLD not in text:
        sys.exit("KR106OscillatorsWT.h changed upstream: check the saw table patch")
    open(path, "w").write(text.replace(SAW_OLD, SAW_NEW))


def replace(path, pairs):
    """Each (old, new) must occur exactly once, otherwise upstream changed: stop."""
    text = open(path).read()
    for old, new in pairs:
        if text.count(old) != 1:
            sys.exit(f"{os.path.basename(path)} changed upstream: patch not applicable:\n{old[:120]}")
        text = text.replace(old, new)
    open(path, "w").write(text)


# Measured on the board 2026-11-09 (one voice, 1x): 4 ms per 64-sample block, budget 1.45 ms. Per stage: voice 2211 us,
# chorus 1206 us (runs even when off), floor noise 321 us, LFO/noise 149, rest ~190.
FAST_MATH = """
// Turemin: fast exp2/log2 instead of powf/logf/expf in the per-sample voice loop (each libm call ~1-2 us on the S3).
// Polynomials on the mantissa, relative error ~1e-6 (pitch: < 0.01 cent).
namespace krfast {
inline float exp2(float x) {
  x = x < -126.f ? -126.f : x > 126.f ? 126.f : x;
  float fi = floorf(x), f = x - fi;
  float p = 1.f + f * (0.69314718f + f * (0.24022650f + f * (0.05550411f + f * (0.00961813f + f * (0.00133336f + f * 0.00015404f)))));
  union { float v; int32_t i; } u = {p};
  u.i += (int32_t)fi << 23;
  return u.v;
}
inline float log2(float x) {
  union { float v; int32_t i; } u = {x};
  float e = (float)(((u.i >> 23) & 0xff) - 128);
  u.i = (u.i & 0x007fffff) | 0x3f800000;  // mantissa m in [1, 2), log2(x) = e + 1 + log2(m) - 1
  float m = u.v, t = (m - 1.f) / (m + 1.f), t2 = t * t;
  return e + 1.f + 2.88539008f * t * (1.f + t2 * (0.33333333f + t2 * (0.2f + t2 * (0.14285714f + t2 * 0.11111111f))));
}
inline float exp(float x) { return exp2(x * 1.44269504f); }
inline float tan(float x) {  // 0 <= x < pi/2 (filter warping): odd series on [0, pi/4], tan(x) = 1 / tan(pi/2 - x) above
  bool flip = x > 0.78539816f;
  if (flip) x = 1.57079633f - x;
  float x2 = x * x;
  float t = x * (1.f + x2 * (0.33333333f + x2 * (0.13333334f + x2 * (0.05396825f + x2 * (0.02186949f + x2 * 0.00886323f)))));
  return flip ? 1.f / t : t;
}
inline float log(float x) { return log2(x) * 0.69314718f; }
}  // namespace krfast
"""

PROFILE = (
    '#include "esp_cpu.h"\nextern volatile uint32_t krProf[8];  // Turemin: cycles per stage of ProcessBlock (command kr106)\n'
    '#define KRP(i) do { uint32_t _n = esp_cpu_get_cycle_count(); krProf[i] += _n - _krLast; _krLast = _n; } while (0)\n')


def patch_speed(dst):
    with open(os.path.join(dst, "krfast.h"), "w") as f:
        f.write("#pragma once\n#include <cmath>\n#include <cstdint>\n" + FAST_MATH)
    # VCF coefficients are recomputed every sample while the (slewed) cutoff moves: tanf + 2 expf each time
    replace(os.path.join(dst, "KR106VCF_OPTIMIZED.h"), [
        ("    return kNorm * (expf(kShape * res) - 1.f);", "    return kNorm * (krfast::exp(kShape * res) - 1.f);"),
        ("      mCacheG = tanf(frqOver * static_cast<float>(M_PI) * 0.5f);",
         "      mCacheG = krfast::tan(frqOver * static_cast<float>(M_PI) * 0.5f);"),
        ("      mCacheG *= expf(logM);", "      mCacheG *= krfast::exp(logM);"),
    ])
    text = open(os.path.join(dst, "KR106VCF_OPTIMIZED.h")).read()
    first = text.index("#include")
    open(os.path.join(dst, "KR106VCF_OPTIMIZED.h"), "w").write(text[:first] + '#include "krfast.h"\n' + text[first:])
    replace(os.path.join(dst, "KR106_DSP.h"), [
        ('#include "KR106Resampler.h"\n', '#include "KR106Resampler.h"\n' + PROFILE),
        ("    (void)inputs;\n", "    (void)inputs;\n    uint32_t _krLast = esp_cpu_get_cycle_count();\n"),
        ("    mModulations[kModLFO]    = mLFOBuffer.data();", "    KRP(0);\n    mModulations[kModLFO]    = mLFOBuffer.data();"),
        ("    for (int vi = 0; vi < mActiveVoices; vi++)\n    {\n      auto& v = *mVoices[vi];",
         "    KRP(1);\n    for (int vi = 0; vi < mActiveVoices; vi++)\n    {\n      auto& v = *mVoices[vi];"),
        ("    {\n      const int nOS = nFrames * mOversample;\n      for (int k = 0; k < nOS; k++)",
         "    KRP(2);\n    {\n      const int nOS = nFrames * mOversample;\n      for (int k = 0; k < nOS; k++)"),
        ("    for (int s = 0; s < nFrames; s++)\n      outputs[0][s] = static_cast<T>(mHPF.Process(static_cast<float>(outputs[0][s])));",
         "    KRP(3);\n    for (int s = 0; s < nFrames; s++)\n      outputs[0][s] = static_cast<T>(mHPF.Process(static_cast<float>(outputs[0][s])));\n    KRP(4);"),
        # Turemin: no simulated hiss and mains hum
        ("    for (int s = 0; s < nFrames; s++)\n    {\n      float n = mFloorNoise.Process()",
         "    for (int s = 0; s < 0; s++)  // Turemin: no simulated hiss and mains hum (321 us per block)\n    {\n      float n = mFloorNoise.Process()"),
        ("    for (int s = 0; s < nFrames; s++)\n    {\n      mVcaLevelSmooth +=",
         "    KRP(5);\n    for (int s = 0; s < nFrames; s++)\n    {\n      mVcaLevelSmooth +="),
        # Turemin: its own chorus only when switched on (1206 us per block even when off); Turemin has a JUNO chorus
        ("    for (int s = 0; s < nFrames; s++)\n    {\n      float mono = static_cast<float>(outputs[0][s]);",
         "    KRP(6);\n    if (mChorusI || mChorusII)\n    for (int s = 0; s < nFrames; s++)\n    {\n      float mono = static_cast<float>(outputs[0][s]);"),
        ("      if (nOutputs > 1) outputs[1][s] *= static_cast<T>(mMasterVolSmooth);\n    }\n  }",
         "      if (nOutputs > 1) outputs[1][s] *= static_cast<T>(mMasterVolSmooth);\n    }\n    KRP(7);\n  }"),
    ])
    replace(os.path.join(dst, "KR106Voice.h"), [
        ("template <typename T> class Voice", '#include "krfast.h"\n\ntemplate <typename T> class Voice'),
        ("        baseFreq = 440.f * powf(2.f, mGlidePitch + static_cast<float>(pitchBend));",
         "        baseFreq = 440.f * krfast::exp2(mGlidePitch + static_cast<float>(pitchBend));"),
        ("      float freq = baseFreq * powf(2.f, pitchMod);", "      float freq = baseFreq * krfast::exp2(pitchMod);"),
        ("        float vcfFrq = logf(vcfBaseHz) + mVcfFreqOffset;", "        float vcfFrq = krfast::log(vcfBaseHz) + mVcfFreqOffset;"),
        ("        float kbdFreq = baseFreq * powf(2.f, kbdPitch);", "        float kbdFreq = baseFreq * krfast::exp2(kbdPitch);"),
        ("        vcfFrq += logf(kbdFreq / kbdRef) * mVcfKbd;", "        vcfFrq += krfast::log(kbdFreq / kbdRef) * mVcfKbd;"),
        ("        vcfCPS = expf(vcfFrq) * mInvNyq;", "        vcfCPS = krfast::exp(vcfFrq) * mInvNyq;"),
    ])


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    src = sys.argv[1]
    rev = subprocess.check_output(["git", "-C", src, "log", "-1", "--format=%h %ad", "--date=short"], text=True).strip()
    if os.path.isdir(DST):
        shutil.rmtree(DST)
    os.makedirs(DST)
    dsp = os.path.join(src, "Source", "DSP")
    for f in sorted(os.listdir(dsp)):
        if f.endswith(".h"):
            shutil.copyfile(os.path.join(dsp, f), os.path.join(DST, f))
    shutil.copyfile(os.path.join(src, "Source", "KR106_Presets_JUCE.h"), os.path.join(DST, "KR106_Presets_JUCE.h"))
    patch_saw_tables(os.path.join(DST, "KR106OscillatorsWT.h"))
    patch_speed(DST)
    shutil.copyfile(os.path.join(src, "LICENSE"), os.path.join(DST, "LICENSE-GPL-3.0.txt"))
    with open(os.path.join(DST, "README.md"), "w") as f:
        f.write(f"# KR-106 DSP (vendored, internal tests only)\n\nUltramaster KR-106 by kayrockscreenprinting, GPL-3.0,\n"
                f"https://github.com/kayrockscreenprinting/ultramaster_kr106 (commit {rev}).\n"
                f"Copied by tools/vendor_kr106.py; changes for the S3 (see the script): saw tables by a float recurrence, fast exp2/log in the voice loop, no floor noise, chorus only when on, profiling hooks. Never part of a release build (TUREMIN_RELEASE), see kr106.ino.\n")
    print(f"{len(os.listdir(DST))} files -> {DST} ({rev})")


if __name__ == "__main__":
    main()
