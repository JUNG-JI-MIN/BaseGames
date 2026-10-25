# Asset loader dependencies

Vendored without local modifications. No runtime package manager or Blender installation is required.

| Dependency | Pinned version | License | SHA-256 of header |
|---|---|---|---|
| [cgltf](https://github.com/jkuhlmann/cgltf/tree/v1.15) | 1.15 | MIT; full notice at end of cgltf/cgltf.h | e378a21c084bf1f288bb799de827bb26906efb024255f1ecf1705ea13f11c6ec |
| [nlohmann/json](https://github.com/nlohmann/json/tree/v3.11.3) | 3.11.3 | MIT; nlohmann/LICENSE.MIT and header notice | 9bea4c8066ef4a1c206b2be5a36302f8926f7fdc6087af5d20b417d0cf103ea6 |

Downloaded from the tagged official GitHub raw sources on 2026-10-25.
cgltf implementation is compiled once in GltfAsset.cpp. MSVC deprecation warnings are disabled only
around that vendor include; project code retains normal warnings.

Format reference: [Khronos glTF 2.0 specification](https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html).
