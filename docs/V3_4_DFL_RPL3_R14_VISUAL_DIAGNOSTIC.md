# R14-G19 visual diagnostic (not acceptance)

User authorized manual inspection of the failed G19 candidate. Physics and approved R14 launcher/pin remain unchanged. Native source 393633fc0523ea9857b6f0f71e7d1936757066be, run 46975836169, native artifact 15656669046, SHA-256 4A4BE431AFEA7AB77FDC4B8B14152144A7C681C4289E0CBAD7C3D0C1047383FD. Both GPU tests failed; diagnostic-only, NOT_ISSUED.

Fresh clone on Windows; authenticated GitHub CLI and PowerShell 7 required. Close other Godot instances. In the exclusive experimental branch run:

```powershell
pwsh -NoProfile -ExecutionPolicy Bypass -File .\\scripts\\launch-rpl3-r14-diagnostic.ps1
# Optional separate 10x diagnostic after closing 1x:
pwsh -NoProfile -ExecutionPolicy Bypass -File .\\scripts\\launch-rpl3-r14-diagnostic.ps1 -Stress10x
```

F10 toggles planes (refresh once per second only while enabled); F9 retains existing native telemetry. Green: exact recorded certified sill elevation; orange: maximum certified provisional head, NOT a spill threshold; purple: closed domain bound. Pink marker: actual mouth (reason/emitted litres); cyan: accepted exterior witness (not mouth or path). Text: owner, current state, level, volume/capacity. The rectangle is reconstructed from the stored anchor, radius and lattice spacing; radius metadata may be stale after an upgrade and is only an approximate registered search window, not an exact clipped SDF footprint. Fill is depth-tested; the grid and markers are X-ray diagnostic references, not water or terrain. No extra SDF probes, no hydraulic changes, no persistence, independent world/report folder. Compare F9 before and after saturation, screenshot with F10, turn overlay off for FPS. Log folder reports/generated/rpl3-r14-diagnostic-*. Only parser/identity preflight can be checked without interactive GPU; no claim of visual PASS. R14 acceptance gate remains blocked.
