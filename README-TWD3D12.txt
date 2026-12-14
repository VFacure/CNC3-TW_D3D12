TWD3D12 1.0.1 - Direct3D 12 renderer path for Command & Conquer 3: Tiberium Wars
==================================================================================

WHAT IT DOES
The game draws with Direct3D 9. This package makes it draw through Direct3D 12 instead, using
"D3D9On12", the translation layer that Microsoft ships inside Windows 10 and 11. Nothing
third-party is included: it is a small d3d9.dll that asks Windows for the Direct3D 12 path.

It does not change the game executable, the game data, saves, replays or the simulation. The
floating-point settings the game relies on are the same as with plain Direct3D 9 (tested).
Whether it is faster on your PC is not known yet: that is what the test is for. On some
machines Direct3D 12 is faster at many small draw calls; on others it is slower.

REQUIREMENTS
- Tiberium Wars 1.9 or the 2025 update (1.10), from any store, with or without the 4 GB /
  Large Address Aware patch. The layer uses no engine address, so any build of the game works;
  the installer only says whether your exact build is one already tested.
- Windows 10 or 11 with a Direct3D 12 graphics driver.

INSTALL
Close the game. Run TWD3D12Setup.exe and press I (or: TWD3D12Setup.exe install).
It finds the game through the registry (or pass --path "<game folder>") and installs into every
build folder there: RetailExe\1.9 (the one mods use) and the 2025 update's RetailExe\1.10. To
install into one folder only, pass that folder: --path "<game folder>\RetailExe\1.10".
In each folder:
- If no d3d9.dll is there, it installs as d3d9.dll.
- If TWEngine (the engine-improvements package) is installed, it installs as TWD3D12.dll
  and TWEngine loads it. You can install the two packages in either order.
- If another d3d9.dll (ReShade, DXVK, ...) is there, it refuses and changes nothing.

SWITCH IT OFF WITHOUT UNINSTALLING
Edit TWD3D12.ini beside cnc3game.dat: Enabled=0 gives plain Direct3D 9.
TWD3D12.log says which renderer the game used.

UNINSTALL
Close the game. TWD3D12Setup.exe uninstall. It removes its files and restores TWEngine.ini.
If you installed TWEngine after this package, uninstall TWEngine first (the setup tells you).

KNOWN LIMITS
- Not yet tested in the game itself. Report crashes, missing effects, wrong colours, or
  problems with the minimap rotator or the zoom mod.
- If D3D9On12 is not available, the game silently uses plain Direct3D 9 (see the log).
