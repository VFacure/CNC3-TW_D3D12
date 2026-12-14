# TWD3D12: Direct3D 12 for C&C 3: Tiberium Wars

**Run a 2007 classic on the graphics path of modern Windows.**

Tiberium Wars draws with Direct3D 9. TWD3D12 makes it draw through **Direct3D 12** instead, using D3D9On12, the
translation layer Microsoft builds into Windows 10 and 11. One installer, one small DLL, nothing third-party.

<!-- Screenshot: Tiberium Wars running under TWD3D12, with TWD3D12.log showing the Direct3D 12 renderer. -->

## What you get

- **A modern renderer for an old game.** The game's Direct3D 9 calls go through Windows' own Direct3D 12 layer.
- **Your game stays your game.** It changes no game file, no saves, no replays and nothing in the simulation. The
  floating-point settings the game relies on are the same as under plain Direct3D 9 (tested).
- **A switch, not a commitment.** Set `Enabled=0` in `TWD3D12.ini` for plain Direct3D 9 without uninstalling.
- **A careful installer.** It checks your game, refuses anything it doesn't recognise, and won't overwrite another
  `d3d9.dll` such as ReShade or DXVK.
- **Plays well with others.** Works on its own or together with the TWEngine engine improvements, installed in either
  order.

Will it be faster? That depends on your PC and graphics driver. On some machines Direct3D 12 handles the game's many
small draw calls better; on others it is slower. `TWD3D12.log` tells you which renderer the game used, so try it and
see.

## Install

1. Close the game.
2. Download `TWD3D12Setup.exe` from [Releases](https://github.com/VFacure/CNC3-TW_D3D12/releases/latest).
3. Run it and press **I**. It finds the game through the registry; otherwise run
   `TWD3D12Setup.exe install --path "<game folder>"`.
4. Start the game as usual.

**Uninstall:** close the game, run `TWD3D12Setup.exe` and press **U**. If you installed TWEngine after this package,
uninstall TWEngine first (the setup tells you).

## Compatibility

- **Tiberium Wars 1.9** (retail, The First Decade, Origin, Steam) and the **2025 update, 1.10** (Steam, EA app),
  including the 4 GB (Large Address Aware) patched game. The layer uses no engine address, so no exact game file is
  required: the installer only notes whether your build is one already tested.
- The setup installs into every build folder it finds: `RetailExe\1.9` (the one mods use) and the 2025 update's
  `RetailExe\1.10`. To install into one folder only, pass it: `--path "<game folder>\RetailExe\1.10"`.
- **Windows 10 or 11** with a Direct3D 12 graphics driver. If D3D9On12 isn't available, the game quietly uses plain
  Direct3D 9.
- Playing **Kane's Wrath**? Get [KWD3D12](https://github.com/VFacure/CNC3-KW_D3D12).
- Found a crash, a missing effect or wrong colours? Please open an issue.

## Credits

- Built on D3D9On12, part of Microsoft Windows.
- Command & Conquer 3 is a trademark of Electronic Arts. This mod is not affiliated with or endorsed by EA.

---

## For modders / building from source

TWD3D12 is shipped and tested separately from the TWEngine engine improvements.

- Back end: Windows' built-in D3D9On12 (no third-party binaries). Details, evidence and the dgVoodoo2/DXVK fallbacks: `docs/D3D9ON12.md`.
- Build: `.\build.ps1` (Zig 0.13.0, reproducible) -> `build\d3d9.dll`, `build\TWD3D12Setup.exe`, player package `dist\TWD3D12-<version>\`.
- Test: `.\test.ps1` (device on D3D12 headlessly, FPU control word, chaining behind TWEngine, installer scenarios alone and with TWEngine in both orders).
- Player readme: `README-TWD3D12.txt`. Release proof: `docs/PRODUCTION_1_0_0.md`.
