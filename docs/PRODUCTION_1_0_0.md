# TWD3D12 1.0.0: what changed from 0.1.0

The package is independent of TWEngine. 0.1.0 was installed and played by the owner; 1.0.0 relabels it.

## The complete change
- `src/twd3d12.h`: `TWD_VERSION` "0.1.0" to "1.0.0". No other code changed.
- `README-TWD3D12.txt`: title version; the "not known yet / not yet tested in the game itself" wording removed.
- `build.ps1` (tooling): `Clear-PeTimestamps` also zeroes the 16-byte PDB GUID, which the linker derives from a hash that includes the link timestamp. The 0.1.0 header comment already claimed byte-identical builds; the claim now holds.

## Proof
- Tests: `test.ps1` ALL PASSED (60 PASS, 0 FAIL: headless D3D12 device, FPU control word, TWEngine chaining, installer scenarios alone and with TWEngine in both orders).
- Reproducible: `build.ps1` run twice, `SHA256SUMS.txt` identical.

## Hashes (`dist\TWD3D12-1.0.0\SHA256SUMS.txt`)
```
b235fe8a131c28b5fbc3ea2d4bc09c5471f0b3b0d7d0328526ebffc39ae85e25  README-TWD3D12.txt
16d75987957450592314bc4684463a8a18a26ab269b9ce71c15a55d48e927930  TWD3D12Setup.exe
```
The installed `d3d9.dll` hash is `4e691c4051755f0fbf57e8fe6c07f0007421ae88b61897e5b9efdcda21c7731a`.

## Rollback
`dist\TWD3D12-0.1.0` is kept as the one rollback until the owner has played 1.0.0.
