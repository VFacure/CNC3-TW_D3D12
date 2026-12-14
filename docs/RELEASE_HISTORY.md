# Release history

The notes of every public release, newest first. Only the newest release stays on the GitHub releases page.

## 1.0.1 (2026-11-30)

Now runs on every player's copy of the game: no lock to one exact executable. The mod detects your game build (retail, The First Decade, Origin/EA App or Steam) and, if a feature can't find what it needs, switches just that feature off instead of refusing to load.

Download the files below and follow the README. Check your download against the SHA256SUMS file.

## 1.0.0 (2026-11-15)

TWD3D12 1.0.0 makes Command & Conquer 3: Tiberium Wars 1.9 draw through Direct3D 12 using D3D9On12, the translation layer that ships inside Windows 10 and 11. Nothing third-party is included. It does not change the game executable, data, saves, replays or the simulation. It is independent of TWEngine and works alone or together with it, installed in either order.

This is the code of 0.1.0, which was played in game, with the version and readme wording updated. Proof: `docs/PRODUCTION_1_0_0.md`.

### Install / rollback
Close the game, run `TWD3D12Setup.exe`, press I to install or U to uninstall. It refuses unsupported executables and any foreign d3d9.dll, and changes nothing. Set `Enabled=0` in TWD3D12.ini to get plain Direct3D 9 without uninstalling. **Rollback = uninstall.**

### SHA-256
```
16d75987957450592314bc4684463a8a18a26ab269b9ce71c15a55d48e927930  TWD3D12Setup.exe
b235fe8a131c28b5fbc3ea2d4bc09c5471f0b3b0d7d0328526ebffc39ae85e25  README-TWD3D12.txt
```
