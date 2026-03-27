# 90 Reference X86

This directory keeps only the small subset of x86 reference code that still helps translate paper ideas to C910.

## Kept references

- `inception_tte_btb/` — asymmetric BTB training experiments from the Inception artifact
- `retbleed_phantom_poc/` — Phantom PoC code path from the Retbleed artifact
- `inception_ARTIFACT_README.md` — original Inception artifact overview
- `retbleed_ARTIFACT_README.md` — original Retbleed artifact overview

## Why only these parts remain

Most of the original x86 repos were exploit pipelines, gadget scanners, or kernel-version-specific code that does not map to the current C910 board work. The retained subset is limited to code that still helps with:
- training/victim layout ideas
- branch-target observation ideas
- Phantom-specific control-flow reasoning

These references are not expected to run on the C910 board as-is.

## Review focus

Treat this directory as reference-only.
- Read `inception_tte_btb/` for train/victim layout ideas.
- Read `retbleed_phantom_poc/` for Phantom-specific reasoning.
- Do not treat these x86 directories as active C910 code to clean up first.
